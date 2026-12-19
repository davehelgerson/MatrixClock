#include "WifiClockface.h"
#include "../core/WifiConfig.h"
#include "../core/WifiRadio.h"
#include "../core/Diagnostics.h"
#include "../core/Countdowns.h"
#include <WiFi.h>
#include <vector>
#include <algorithm>

namespace {
const uint16_t COLOR_BG        = 0x0000;
const uint16_t COLOR_WHITE     = 0xFFFF;
const uint16_t COLOR_CYAN      = 0x07FF;
const uint16_t COLOR_BLUE      = 0x3C9F;
const uint16_t COLOR_DIM_BLUE  = 0x1188;
const uint16_t COLOR_GREEN     = 0x07E0;
const uint16_t COLOR_AMBER     = 0xFD20;
const uint16_t COLOR_GRAY      = 0x8410;

const IPAddress AP_IP(192, 168, 4, 1);
const IPAddress AP_NETMASK(255, 255, 255, 0);
const uint16_t DNS_PORT  = 53;
const uint16_t HTTP_PORT = 80;
const unsigned long ANIM_INTERVAL_MS = 300;
const unsigned long STA_TEST_TIMEOUT_MS = 8000;
const unsigned long TZ_SYNC_TIMEOUT_MS  = 6000;
const unsigned long NTP_SYNC_TIMEOUT_MS = 5000;
// Delay between sending the HTTP response and starting the STA connection, so
// the response reaches the phone before the SoftAP can change channel.
const unsigned long STA_TEST_START_DELAY_MS = 500;
// WiFi.begin() during an active scan can fail or stall, so a pending test waits
// for the scan to finish. (WiFi.scanDelete() only frees results; it does not
// stop a running scan.) A full async scan takes a couple of seconds; this cap
// only guards against a scan that never reports completion.
const unsigned long STA_TEST_SCAN_WAIT_MAX_MS = 6000;

// Result page script: polls /status until the background test finishes.
const char STATUS_POLL_SCRIPT[] PROGMEM = R"rawliteral(
(function(){
  var el=document.getElementById('result');
  var tries=0;
  function esc(s){var d=document.createElement('div');d.textContent=s||'';return d.innerHTML;}
  function render(d){
    var h='';
    if(d.purpose==='wifi'){
      if(d.connected){
        h="<h3 style='color:#4ade80;margin:12px 0 0'>Connected!</h3>"+
          "<p>IP Address: <code>"+esc(d.ip)+"</code></p>"+
          "<p>Clock NTP sync: <strong>"+(d.ntp?'Updated':'Pending')+"</strong></p>";
      }else{
        h="<h3 style='color:#fbbf24;margin:12px 0 0'>Connection not confirmed</h3>"+
          "<p>Could not confirm the connection within 8 seconds. Double-check the password or switch away from Settings when done.</p>";
      }
    }else{
      var m=d.ntp?'Clock updated via NTP now.'
        :d.tzApplied?'Clock adjusted to the new time zone immediately.'
        :d.hasWifi?'Saved, but WiFi/NTP could not be reached right now; will apply on next boot/NTP sync.'
        :'Saved. Connect WiFi above or restart once WiFi is configured to sync the clock.';
      h='<p>'+m+'</p>';
    }
    h+="<p>Clock display time: <strong>"+esc(d.time)+"</strong></p>";
    el.innerHTML=h;
  }
  function poll(){
    fetch('/status').then(function(r){return r.json();}).then(function(d){
      if(d.state==='done'){render(d);return;}
      if(d.state==='idle'){
        // Only happens for a stale page: a fresh save is pending/done before the first poll.
        el.innerHTML="<p>No result available: Settings was closed since this page loaded. Your settings were saved; open Settings again to retest.</p>";
        return;
      }
      if(++tries>60){el.textContent='Still working. Check the clock display for the result.';return;}
      setTimeout(poll,1000);
    }).catch(function(){
      if(++tries>60){el.textContent='Lost connection to the clock. Reconnect to MatrixWiFi to see the result.';return;}
      setTimeout(poll,1500);
    });
  }
  setTimeout(poll,800);
})();
)rawliteral";

struct ScannedNetwork {
  String ssid;
  int32_t rssi;
  bool secure;
};

const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>MatrixClock Settings</title>
<style>
  *{box-sizing:border-box;font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif}
  body{margin:0;padding:16px;background:#0f172a;color:#e2e8f0;display:flex;justify-content:center}
  .stack{width:100%;max-width:440px;display:flex;flex-direction:column;gap:12px}
  .card{width:100%;background:#1e293b;border:1px solid #334155;border-radius:14px;padding:20px;box-shadow:0 10px 25px rgba(0,0,0,.35)}
  h1{margin:0 0 10px;font-size:1.25rem;color:#38bdf8}
  h2{margin:0 0 8px;font-size:1.05rem;color:#38bdf8}
  p.sub{margin:0 0 14px;font-size:.9rem;color:#94a3b8}
  .tabs{display:flex;flex-wrap:wrap;gap:6px;background:#1e293b;border:1px solid #334155;border-radius:12px;padding:6px}
  .tab{flex:1 1 auto;white-space:nowrap;padding:9px 6px;border:0;border-radius:8px;background:transparent;color:#94a3b8;font-size:.9rem;font-weight:600;cursor:pointer}
  .tab.active{background:#0284c7;color:#fff}
  .panel{display:none}
  .panel.active{display:block}
  .saved{background:#0f172a;border:1px solid #334155;border-radius:8px;padding:10px 12px;margin-bottom:14px;font-size:.88rem}
  label{display:block;font-size:.85rem;color:#cbd5e1;margin:12px 0 6px}
  select,input,textarea{width:100%;padding:10px 12px;border-radius:8px;border:1px solid #475569;background:#0f172a;color:#f8fafc;font-size:1rem}
  .row{display:flex;gap:8px;align-items:center}
  .btn{width:100%;margin-top:16px;padding:11px;border:0;border-radius:8px;font-size:1rem;font-weight:600;cursor:pointer;background:#0284c7;color:#fff}
  .btn:hover{background:#0369a1}
  .btn-sec{width:auto;margin-top:0;padding:10px 12px;background:#334155;color:#e2e8f0;white-space:nowrap}
  .btn-sec:hover{background:#475569}
  .btn-del{width:auto;margin-top:0;padding:9px 12px;background:#7f1d1d;color:#fecaca;border:0;border-radius:8px;cursor:pointer;font-weight:700}
  .btn-del:hover{background:#991b1b}
  .saying-list{display:flex;flex-direction:column;gap:8px;margin-top:6px}
  .chk{display:flex;align-items:center;gap:8px;margin-top:8px;font-size:.85rem;color:#94a3b8}
  .chk input{width:auto}
  .status{margin-top:10px;font-size:.85rem;color:#38bdf8;min-height:1.2em}
  h3{margin:18px 0 4px;font-size:.95rem;color:#cbd5e1}
  .kv{display:flex;justify-content:space-between;gap:12px;padding:7px 0;border-bottom:1px solid #334155;font-size:.9rem}
  .kv span{color:#94a3b8}
  .kv strong{text-align:right}
  .ok{color:#4ade80}
  .warn{color:#fbbf24}
  a.link{color:#38bdf8;font-size:.85rem}
  .day-list{display:flex;flex-direction:column;gap:8px;margin-top:6px}
  .day-card{background:#0f172a;border:1px solid #334155;border-radius:10px}
  .day-card.open{border-color:#0284c7}
  .day-sum{display:flex;align-items:center;gap:8px;padding:6px 6px 6px 0}
  .day-toggle{flex:1;min-width:0;display:flex;align-items:center;gap:8px;margin:0;padding:4px 0 4px 12px;border:0;background:none;color:inherit;font-size:1rem;text-align:left;cursor:pointer}
  .day-main{flex:1;min-width:0}
  .day-name{display:block;font-weight:600;overflow-wrap:anywhere}
  .day-when{display:block;margin-top:2px;font-size:.8rem;color:#94a3b8}
  .day-card.off .day-name,.day-card.off .day-when{color:#64748b}
  .day-badge{flex:none;padding:3px 9px;border-radius:999px;font-size:.8rem;font-weight:700;white-space:nowrap;background:#1e293b;color:#94a3b8}
  .day-badge.on{background:#14532d;color:#86efac}
  .day-badge.warn{background:#451a03;color:#fbbf24}
  .day-badge.off{color:#64748b}
  .day-chev{flex:none;width:12px;font-size:.7rem;color:#64748b;text-align:center}
  .day-edit{padding:10px 12px 12px;border-top:1px solid #334155}
  .day-opts{flex-wrap:wrap;margin-top:8px;column-gap:14px;row-gap:6px}
  .day-opts input[type=date]{width:auto;flex:1 1 150px}
  .day-opts select{width:auto;flex:1 1 150px}
  .day-opts .chk{margin-top:0}
  .day-lbl{flex:none;width:40px;font-size:.85rem;color:#cbd5e1}
  .day-custom{padding-left:54px;font-size:.85rem;color:#94a3b8}
  .day-card input[type=number]{width:80px;padding:8px 10px}
  .day-note{margin-top:8px;font-size:.85rem;color:#94a3b8}
  .day-note.ok{color:#4ade80}
  .day-note.warn{color:#fbbf24}
  @media (max-width:359px){body{padding:10px}.card{padding:14px}}
</style>
</head>
<body>
<div class="stack">
<div class="tabs" role="tablist">
  <button type="button" class="tab active" data-tab="wifi" onclick="switchTab('wifi')">WiFi</button>
  <button type="button" class="tab" data-tab="display" onclick="switchTab('display')">Display</button>
  <button type="button" class="tab" data-tab="time" onclick="switchTab('time')">Time</button>
  <button type="button" class="tab" data-tab="messages" onclick="switchTab('messages')">Messages</button>
  <button type="button" class="tab" data-tab="magic8" onclick="switchTab('magic8')">Magic 8 Ball</button>
  <button type="button" class="tab" data-tab="days" onclick="switchTab('days')">Days Until</button>
  <button type="button" class="tab" data-tab="faces" onclick="switchTab('faces')">Faces</button>
  <button type="button" class="tab" data-tab="demo" onclick="switchTab('demo')">Demo Mode</button>
  <button type="button" class="tab" data-tab="diag" onclick="switchTab('diag')">Diagnostics</button>
</div>

<div class="card panel active" id="panel-wifi">
  <h1>MatrixClock WiFi</h1>
  <p class="sub">Select your home WiFi network and save credentials.</p>
  <div class="saved">Saved network: <strong id="savedSsid">__SAVED_SSID__</strong></div>
  <form method="POST" action="/save">
    <label for="netList">Available Networks</label>
    <div class="row">
      <select id="netList" onchange="pickNetwork(this.value)">
        <option value="">Scanning...</option>
      </select>
      <button type="button" class="btn btn-sec" onclick="loadScan(true)">Rescan</button>
    </div>
    <div class="status" id="scanMsg">Scanning nearby WiFi networks...</div>

    <label for="ssid">WiFi Name (SSID)</label>
    <input id="ssid" name="ssid" type="text" required maxlength="32" value="__SAVED_SSID_ATTR__" placeholder="Enter or pick WiFi name">

    <label for="password">Password</label>
    <input id="password" name="password" type="password" maxlength="64" placeholder="Leave blank if open network">
    <label class="chk"><input type="checkbox" onclick="document.getElementById('password').type=this.checked?'text':'password'"> Show password</label>

    <button type="submit" class="btn">Save &amp; Test WiFi</button>
  </form>
</div>

<div class="card panel" id="panel-display">
  <h2>Display &amp; Power</h2>
  <p class="sub">Rotate the menu dial or adjust idle dim and display off timers.</p>
  <form method="POST" action="/display">
    <label for="rotation">Menu Dial Rotation</label>
    <select id="rotation" name="rotation">
      <option value="3"__ROT_3__>0&deg; (Default)</option>
      <option value="0"__ROT_0__>90&deg; Clockwise</option>
      <option value="1"__ROT_1__>180&deg; (Upside Down)</option>
      <option value="2"__ROT_2__>270&deg; Clockwise</option>
    </select>

    <label for="mxRotation">LED Matrix Rotation</label>
    <select id="mxRotation" name="mxRotation">
      <option value="0"__MX_ROT_0__>0&deg; (Default)</option>
      <option value="1"__MX_ROT_1__>90&deg; Clockwise</option>
      <option value="2"__MX_ROT_2__>180&deg; (Upside Down)</option>
      <option value="3"__MX_ROT_3__>270&deg; Clockwise</option>
    </select>

    <label for="dimMinutes">Dim Clock After (1&ndash;720 min)</label>
    <input id="dimMinutes" name="dimMinutes" type="number" min="1" max="720" required value="__DIM_MIN__">

    <label for="offMinutes">Turn Display Off After (1&ndash;720 min)</label>
    <input id="offMinutes" name="offMinutes" type="number" min="1" max="720" required value="__OFF_MIN__">

    <h3>LED Matrix Timing (HUB75)</h3>
    <p class="sub" style="margin-bottom:8px">Tune these if a panel shows ghosting, shifted rows, or flicker. Changes apply after reboot.</p>

    <label for="mxClkPhase">Clock Phase</label>
    <select id="mxClkPhase" name="mxClkPhase">
      <option value="0"__MX_CLK_0__>Inverted / Negative Edge (Default)</option>
      <option value="1"__MX_CLK_1__>Standard / Positive Edge</option>
    </select>

    <label for="mxLatBlk">Latch Blanking</label>
    <select id="mxLatBlk" name="mxLatBlk">
      <option value="1"__MX_LAT_1__>1 clock (Default &mdash; best for Chipone/ICN panels)</option>
      <option value="2"__MX_LAT_2__>2 clocks (library default)</option>
      <option value="3"__MX_LAT_3__>3 clocks</option>
      <option value="4"__MX_LAT_4__>4 clocks (max blanking)</option>
    </select>

    <label for="mxSpeed">Clock Speed</label>
    <select id="mxSpeed" name="mxSpeed">
      <option value="5"__MX_SPD_5__>5.0 MHz (slowest &mdash; widest timing margin)</option>
      <option value="6"__MX_SPD_6__>6.4 MHz (extra settling margin)</option>
      <option value="8"__MX_SPD_8__>8.0 MHz (Default &mdash; true 8 MHz)</option>
      <option value="10"__MX_SPD_10__>10.0 MHz (library HZ_8M speed)</option>
      <option value="16"__MX_SPD_16__>16.0 MHz</option>
      <option value="20"__MX_SPD_20__>20.0 MHz</option>
    </select>

    <label for="mxDrive">GPIO Drive Strength (Ribbon Crosstalk)</label>
    <select id="mxDrive" name="mxDrive">
      <option value="0"__MX_DRV_0__>5 mA (Weak &mdash; least ribbon crosstalk)</option>
      <option value="1"__MX_DRV_1__>10 mA (Medium-Low &mdash; low crosstalk)</option>
      <option value="2"__MX_DRV_2__>20 mA (Default &mdash; standard ESP32 drive)</option>
      <option value="3"__MX_DRV_3__>40 mA (Max &mdash; library default, sharpest edges)</option>
    </select>

    <label for="mxDepth">Color Depth</label>
    <select id="mxDepth" name="mxDepth">
      <option value="8"__MX_DEP_8__>8-bit (Default &mdash; smoothest colors)</option>
      <option value="7"__MX_DEP_7__>7-bit</option>
      <option value="6"__MX_DEP_6__>6-bit (less ghosting / faster refresh)</option>
      <option value="5"__MX_DEP_5__>5-bit (least ghosting / fastest refresh)</option>
    </select>

    <button type="submit" class="btn">Apply &amp; Save Settings</button>
  </form>
</div>

<div class="card panel" id="panel-time">
  <h2>Time Zone &amp; DST</h2>
  <p class="sub">Choose your time zone and whether Daylight Saving Time adjusts automatically.</p>
  <div class="saved">Clock display time: <strong id="clockTime">__CLOCK_TIME__</strong></div>
  <form method="POST" action="/timezone">
    <label for="tzIndex">Time Zone</label>
    <select id="tzIndex" name="tzIndex">
      __TZ_OPTIONS__
    </select>
    <label class="chk"><input type="checkbox" name="dst" value="1"__DST_CHECKED__> Automatic Daylight Saving Time (DST)</label>
    <button type="submit" class="btn">Save Time Zone</button>
  </form>
</div>

<div class="card panel" id="panel-messages">
  <h2>Messages Clock Face</h2>
  <p class="sub">Customize the menu name, header/footer text, and scrolling sayings.</p>
  <form method="POST" action="/messages" onsubmit="return prepareMessagesForm()">
    <label for="msgMenu">Menu Name</label>
    <input id="msgMenu" name="menuName" type="text" required maxlength="24" value="__MSG_MENU__" placeholder="Messages">

    <label for="msgTop">Top Text</label>
    <input id="msgTop" name="topText" type="text" maxlength="20" value="__MSG_TOP__" placeholder="To Logan:">

    <label for="msgBot">Bottom Text</label>
    <input id="msgBot" name="bottomText" type="text" maxlength="16" value="__MSG_BOT__" placeholder="- Dad">

    <label>Scrolling Sayings</label>
    <div id="sayingList" class="saying-list"></div>

    <label for="newSaying">Add Saying</label>
    <div class="row">
      <input id="newSaying" type="text" maxlength="120" placeholder="Enter a new saying...">
      <button type="button" class="btn btn-sec" onclick="addSaying()">Add</button>
    </div>

    <textarea id="sayingsHidden" name="sayings" style="display:none"></textarea>
    <div class="row" style="margin-top:16px">
      <button type="button" class="btn btn-sec" onclick="resetMessagesDefaults()">Reset Defaults</button>
      <button type="submit" class="btn" style="margin-top:0">Save Message Settings</button>
    </div>
  </form>
</div>

<div class="card panel" id="panel-magic8">
  <h2>Magic 8 Ball</h2>
  <p class="sub">Customize the answer display time and the answers shown when you press the dial to shake (up to 40).</p>
  <form method="POST" action="/magic8" onsubmit="return prepareMagic8Form()">
    <label for="magic8Hold">Answer Display Time (seconds, 3–120)</label>
    <input id="magic8Hold" name="holdSec" type="number" min="3" max="120" required value="__MAGIC8_HOLD__">

    <label>Answers</label>
    <div id="magic8List" class="saying-list"></div>

    <label for="newMagic8">Add Answer</label>
    <div class="row">
      <input id="newMagic8" type="text" maxlength="48" placeholder="Enter a custom answer...">
      <button type="button" class="btn btn-sec" onclick="addMagic8()">Add</button>
    </div>

    <textarea id="magic8Hidden" name="answers" style="display:none"></textarea>
    <div class="row" style="margin-top:16px">
      <button type="button" class="btn btn-sec" onclick="resetMagic8Defaults()">Reset Defaults</button>
      <button type="submit" class="btn" style="margin-top:0">Save 8 Ball Answers</button>
    </div>
  </form>
</div>

<div class="card panel" id="panel-days">
  <h2>Days Until</h2>
  <p class="sub">Tap an event to change it. Green counts are on the clock now. One-time events switch off the day after; give one a new date to reuse it. Nothing changes until you press Save.</p>
  __DAYS_STATUS__
  <form method="POST" action="/days" onsubmit="return prepareDaysForm()">
    <div id="dayList" class="day-list"></div>
    <div class="row" style="margin-top:10px;justify-content:space-between">
      <button type="button" class="btn btn-sec" id="dayAdd" onclick="addDay()">Add Event</button>
      <span class="sub" style="margin:0" id="dayCount"></span>
    </div>
    <div class="status" id="daysMsg"></div>
    <textarea id="daysHidden" name="events" style="display:none"></textarea>
    <div class="row" style="margin-top:12px">
      <button type="button" class="btn btn-sec" onclick="resetDaysDefaults()">Reset Defaults</button>
      <button type="submit" class="btn" style="margin-top:0">Save Days Until</button>
    </div>
  </form>
</div>

<div class="card panel" id="panel-faces">
  <h2>Menu Faces</h2>
  <p class="sub">Choose which clock faces appear in the menu dial. Settings is always enabled.</p>
  <form method="POST" action="/faces">
    <div id="faceChecks" style="display:flex;flex-direction:column;gap:6px">
      __FACE_CHECKBOXES__
    </div>
    <div class="row" style="margin-top:16px">
      <button type="button" class="btn btn-sec" onclick="toggleAllFaces(true)">Enable All</button>
      <button type="submit" class="btn" style="margin-top:0">Save Menu Faces</button>
    </div>
  </form>
</div>

<div class="card panel" id="panel-demo">
  <h2>Demo Mode</h2>
  <p class="sub">Show off a face: instead of waiting for their normal schedule, its events play one after another with a 5 second pause between each, then repeat.</p>
  <form method="POST" action="/demo">
    <label class="chk"><input type="checkbox" name="aquarium" value="1"__DEMO_AQ_CHECKED__> Aquarium</label>
    <label class="chk"><input type="checkbox" name="haunted" value="1"__DEMO_HH_CHECKED__> Haunted House</label>
    <label class="chk"><input type="checkbox" name="christmas" value="1"__DEMO_XMAS_CHECKED__> Christmas</label>
    <label class="chk"><input type="checkbox" name="snoopy" value="1"__DEMO_SNOOPY_CHECKED__> Snoopy</label>
    <label class="chk"><input type="checkbox" name="dandy" value="1"__DEMO_DANDY_CHECKED__> Dandy's World</label>
    <button type="submit" class="btn">Save Demo Mode</button>
  </form>
</div>

<div class="card panel" id="panel-diag">
  <h2>Diagnostics</h2>
  <p class="sub">Shows whether the clock has restarted on its own (a crash, a watchdog reset or a power dip). The history is kept when the clock is unplugged.</p>
  <div id="diagBody"><p class="sub">Loading...</p></div>
  <div class="row" style="margin-top:16px">
    <button type="button" class="btn btn-sec" onclick="loadDiag()">Refresh</button>
    <form method="POST" action="/diag/reset" style="margin:0">
      <button type="submit" class="btn btn-sec">Clear History</button>
    </form>
  </div>
  <p style="margin:14px 0 0"><a class="link" href="/diag">Raw data (JSON)</a></p>
</div>
</div>
<script>
var msgSayings=__MSG_SAYINGS_JSON__;
var msgDefaultSayings=__MSG_DEFAULT_SAYINGS_JSON__;
var magic8Answers=__MAGIC8_ANSWERS_JSON__;
var magic8DefaultAnswers=__MAGIC8_DEFAULT_ANSWERS_JSON__;
var daysEvents=__DAYS_JSON__;
var daysDefaults=__DAYS_DEFAULTS_JSON__;
var daysToday='__DAYS_TODAY__';
var DAYS_MAX=30;
function dayIndex(y,m,d){var t=new Date(0);t.setUTCFullYear(y,m-1,d);return Math.round(t.getTime()/864e5);}
function isLeapYear(y){return (y%4===0&&y%100!==0)||y%400===0;}
// Same rule as the clock: days to the date, or for an every-year event to its
// next occurrence (Feb 29 falls on Feb 28 in other years). null if unknown.
function eventDays(ev){
  if(!daysToday||!/^\d{4}-\d{2}-\d{2}$/.test(ev.date||'')){return null;}
  var t=daysToday.split('-').map(Number),d=ev.date.split('-').map(Number);
  var today=dayIndex(t[0],t[1],t[2]);
  if(!ev.yearly){return dayIndex(d[0],d[1],d[2])-today;}
  function on(y){return dayIndex(y,d[1],(d[1]===2&&d[2]===29&&!isLeapYear(y))?28:d[2]);}
  var next=on(t[0]);
  if(next<today){next=on(t[0]+1);}
  return next-today;
}
function daysAway(n){return n===0?'today':n===1?'tomorrow':n+' days away';}
function eventNote(ev){
  if(!ev.date){return ['Pick a date.','warn'];}
  var n=eventDays(ev);
  if(n===null){return ['',''];}
  if(n<0){return ev.active?['Past: it will be saved as inactive.','warn']:['Past. Give it a new date to use it again.',''];}
  if(!ev.active){return ['Inactive: not shown ('+daysAway(n)+').',''];}
  var b=parseInt(ev.before,10);
  if(!isNaN(b)&&n>b){var w=n-b;return ['Starts showing in '+w+' day'+(w===1?'':'s')+' ('+daysAway(n)+').',''];}
  return ['Showing now: '+(n===0?'Today!':n===1?'Tomorrow!':n+' days'),'ok'];
}
var daysOpen=-1;
var DAY_MONTHS=['Jan','Feb','Mar','Apr','May','Jun','Jul','Aug','Sep','Oct','Nov','Dec'];
var DAY_SHOW=[['','Always'],['0','On the day only'],['7','1 week before'],['14','2 weeks before'],['30','30 days before'],['60','60 days before'],['90','90 days before']];
// The second line of an event's row: the date, "every year" and the show
// window, each kept on one line so it only wraps at the dots.
function dayWhen(ev){
  if(!/^\d{4}-\d{2}-\d{2}$/.test(ev.date||'')){return 'No date yet';}
  var d=ev.date.split('-').map(Number);
  var parts=[DAY_MONTHS[d[1]-1]+' '+d[2]+(ev.yearly?'':', '+d[0])];
  if(ev.yearly){parts.push('every year');}
  var b=parseInt(ev.before,10);
  if(!isNaN(b)){parts.push('shows '+(b===0?'on the day':b+' day'+(b===1?'':'s')+' before'));}
  return parts.map(function(p){return p.replace(/ /g,'\u00a0');}).join(' \u00b7 ');
}
// The count on an event's row and its style: green ('on') while it's on the clock.
function dayBadge(ev){
  if(!ev.date){return ['No date','warn'];}
  var n=eventDays(ev);
  if(n===null){return ev.active?['','']:['Off','off'];}
  if(n<0){return ['Past',ev.active?'warn':'off'];}
  if(!ev.active){return ['Off','off'];}
  var b=parseInt(ev.before,10);
  return [n===0?'Today!':n===1?'Tomorrow!':n+' days',(!isNaN(b)&&n>b)?'wait':'on'];
}
function dayCheck(text,checked){
  var label=document.createElement('label');
  label.className='chk';
  var box=document.createElement('input');
  box.type='checkbox';
  box.checked=checked;
  label.appendChild(box);
  label.appendChild(document.createTextNode(text));
  return {label:label,box:box};
}
function dayEditor(ev,changed){
  var box=document.createElement('div');
  box.className='day-edit';
  var name=document.createElement('input');
  name.type='text';
  name.maxLength=32;
  name.placeholder='Event name';
  name.value=ev.name;
  name.oninput=function(){ev.name=this.value;changed();};
  var dateRow=document.createElement('div');
  dateRow.className='row day-opts';
  var date=document.createElement('input');
  date.type='date';
  date.value=ev.date;
  var yearly=dayCheck('Every year',ev.yearly);
  dateRow.appendChild(date);
  dateRow.appendChild(yearly.label);
  var showRow=document.createElement('div');
  showRow.className='row day-opts';
  var showLbl=document.createElement('span');
  showLbl.className='day-lbl';
  showLbl.textContent='Show';
  var show=document.createElement('select');
  DAY_SHOW.concat([['custom','Custom\u2026']]).forEach(function(o){
    var opt=document.createElement('option');
    opt.value=o[0];
    opt.textContent=o[1];
    show.appendChild(opt);
  });
  showRow.appendChild(showLbl);
  showRow.appendChild(show);
  var customRow=document.createElement('div');
  customRow.className='row day-opts day-custom';
  var days=document.createElement('input');
  days.type='number';
  days.min='0';
  days.max='999';
  customRow.appendChild(days);
  customRow.appendChild(document.createTextNode('days before'));
  var active=dayCheck('Active',ev.active);
  var note=document.createElement('div');
  var b=String(ev.before==null?'':ev.before).trim();
  var preset=DAY_SHOW.some(function(o){return o[0]===b;});
  show.value=preset?b:'custom';
  days.value=preset?'':b;
  customRow.style.display=preset?'none':'';
  date.onchange=function(){
    ev.date=this.value;
    // Reusing a past one-time event, e.g. next year's last day of school.
    var n=eventDays(ev);
    if(!ev.yearly&&!ev.active&&n!==null&&n>=0){ev.active=true;}
    changed();
  };
  yearly.box.onchange=function(){ev.yearly=this.checked;changed();};
  active.box.onchange=function(){ev.active=this.checked;changed();};
  show.onchange=function(){
    if(this.value==='custom'){
      if(days.value===''){var cur=parseInt(ev.before,10);days.value=isNaN(cur)?'30':String(cur);}
      customRow.style.display='';
      ev.before=days.value;
      days.focus();
    }else{
      customRow.style.display='none';
      ev.before=this.value;
    }
    changed();
  };
  days.oninput=function(){ev.before=this.value;changed();};
  days.onchange=function(){if(this.value===''){show.value='';customRow.style.display='none';}};
  box.appendChild(name);
  box.appendChild(dateRow);
  box.appendChild(showRow);
  box.appendChild(customRow);
  box.appendChild(active.label);
  box.appendChild(note);
  return {box:box,name:name,refresh:function(){
    active.box.checked=ev.active;
    var r=eventNote(ev);
    note.textContent=r[0];
    note.className='day-note'+(r[1]?' '+r[1]:'');
  }};
}
// One event: a row with its name, date and count (tap it to edit), and the
// same X as a Messages saying.
function dayCard(ev,idx){
  var open=daysOpen===idx;
  var card=document.createElement('div');
  var sum=document.createElement('div');
  sum.className='day-sum';
  var toggle=document.createElement('button');
  toggle.type='button';
  toggle.className='day-toggle';
  var main=document.createElement('span');
  main.className='day-main';
  var title=document.createElement('span');
  title.className='day-name';
  var when=document.createElement('span');
  when.className='day-when';
  main.appendChild(title);
  main.appendChild(when);
  var badge=document.createElement('span');
  var chev=document.createElement('span');
  chev.className='day-chev';
  chev.textContent=open?'\u25b2':'\u25bc';
  toggle.appendChild(main);
  toggle.appendChild(badge);
  toggle.appendChild(chev);
  toggle.onclick=function(){daysOpen=open?-1:idx;showDayCard(renderDays());};
  var del=document.createElement('button');
  del.type='button';
  del.className='btn-del';
  del.textContent='X';
  del.title='Delete event';
  del.onclick=function(){
    daysEvents.splice(idx,1);
    if(daysOpen===idx){daysOpen=-1;}else if(daysOpen>idx){daysOpen--;}
    renderDays();
  };
  sum.appendChild(toggle);
  sum.appendChild(del);
  card.appendChild(sum);
  var edit=open?dayEditor(ev,refresh):null;
  if(edit){
    card.appendChild(edit.box);
    card.dayName=edit.name;
  }
  function refresh(){
    title.textContent=(ev.name||'').trim()||'New event';
    when.textContent=dayWhen(ev);
    var bd=dayBadge(ev);
    badge.textContent=bd[0];
    badge.className='day-badge'+(bd[1]?' '+bd[1]:'');
    badge.style.display=bd[0]?'':'none';
    card.className='day-card'+(ev.active?'':' off')+(open?' open':'');
    if(edit){edit.refresh();}
  }
  refresh();
  return card;
}
// Draws the list; returns the open event's card, if any.
function renderDays(){
  var list=document.getElementById('dayList');
  list.innerHTML='';
  var openCard=null;
  if(!daysEvents.length){
    var empty=document.createElement('p');
    empty.className='sub';
    empty.textContent='No events. Add one, or press Reset Defaults for the holidays.';
    list.appendChild(empty);
  }
  daysEvents.forEach(function(ev,idx){
    var card=dayCard(ev,idx);
    if(idx===daysOpen){openCard=card;}
    list.appendChild(card);
  });
  document.getElementById('dayAdd').disabled=daysEvents.length>=DAYS_MAX;
  document.getElementById('dayCount').textContent=daysEvents.length+' of '+DAYS_MAX+' events';
  return openCard;
}
function showDayCard(card){
  if(card&&card.scrollIntoView){card.scrollIntoView({block:'nearest'});}
}
function setDaysMsg(text){document.getElementById('daysMsg').textContent=text;}
function addDay(){
  if(daysEvents.length>=DAYS_MAX){return;}
  daysEvents.push({name:'',date:'',yearly:false,active:true,before:''});
  daysOpen=daysEvents.length-1;
  var card=renderDays();
  showDayCard(card);
  if(card&&card.dayName){card.dayName.focus();}
}
function resetDaysDefaults(){
  daysEvents=daysDefaults.map(function(e){return {name:e.name,date:e.date,yearly:e.yearly,active:e.active,before:e.before};});
  daysOpen=-1;
  renderDays();
  setDaysMsg('The list now holds just the default holidays. Press Save to keep it.');
}
function sortDays(){
  // Showing and upcoming events first, soonest first; inactive and past ones after.
  function key(ev){var n=eventDays(ev);if(n===null){return 0;}return (ev.active&&n>=0)?n:100000+Math.abs(n);}
  daysEvents.sort(function(a,b){return key(a)-key(b);});
}
function prepareDaysForm(){
  var lines=[];
  for(var i=0;i<daysEvents.length;i++){
    var ev=daysEvents[i];
    var name=(ev.name||'').replace(/[\r\n]+/g,' ').replace(/\|/g,'/').trim();
    if(!name&&!ev.date){continue;}
    if(!name||!ev.date){
      daysOpen=i;
      showDayCard(renderDays());
      setDaysMsg(name?'Pick a date for "'+name+'" (opened above).':'An event needs a name (opened above).');
      return false;
    }
    var b=String(ev.before==null?'':ev.before).trim();
    if(b!==''){b=parseInt(b,10);b=isNaN(b)?'':String(Math.max(0,Math.min(999,b)));}
    lines.push(ev.date+'|'+(ev.yearly?1:0)+'|'+(ev.active?1:0)+'|'+b+'|'+name);
  }
  document.getElementById('daysHidden').value=lines.join('\n');
  return true;
}
function switchTab(name){
  var tabs=document.querySelectorAll('.tab');
  var panels=document.querySelectorAll('.panel');
  tabs.forEach(function(t){t.classList.toggle('active',t.getAttribute('data-tab')===name);});
  panels.forEach(function(p){p.classList.toggle('active',p.id==='panel-'+name);});
  if(name==='diag'){loadDiag();}
}
function esc(s){var d=document.createElement('div');d.textContent=s==null?'':String(s);return d.innerHTML;}
function fmtDur(s){
  s=Math.floor(s||0);
  var d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);
  if(d>0){return d+'d '+h+'h '+m+'m';}
  if(h>0){return h+'h '+m+'m';}
  if(m>0){return m+'m '+(s%60)+'s';}
  return s+'s';
}
function fmtKb(b){return Math.round((b||0)/1024)+' KB';}
function kv(label,value){return "<div class='kv'><span>"+label+"</span><strong>"+value+"</strong></div>";}
function loadDiag(){
  var el=document.getElementById('diagBody');
  fetch('/diag').then(function(r){return r.json();}).then(function(d){
    var n=d.abnormalResets||0;
    var h=n===0
      ?"<div class='saved ok'>No unexpected restarts recorded.</div>"
      :"<div class='saved warn'>"+n+" unexpected restart"+(n===1?'':'s')+" recorded.</div>";
    h+=kv('Running for',fmtDur(d.uptimeSec));
    h+=kv('Last started by',esc(d.bootReason));
    var l=d.lastAbnormalReset;
    if(l){
      h+="<h3>Last unexpected restart</h3>";
      h+=kv('Cause',esc(l.reason));
      h+=kv('When (about)',l.when?esc(l.when):'Not recorded');
      if(l.uptimeSec!=null){
        h+=kv('Had been running',fmtDur(l.uptimeSec));
        h+=kv('Free memory then',fmtKb(l.heapFree));
        h+=kv('Lowest free memory',fmtKb(l.heapMinFree));
      }else{
        h+=kv('Had been running','Unknown');
      }
    }
    h+="<h3>Memory now</h3>";
    h+=kv('Free',fmtKb(d.heap.free));
    h+=kv('Lowest since start',fmtKb(d.heap.minFree));
    h+=kv('Largest free block',fmtKb(d.heap.largestBlock));
    el.innerHTML=h;
  }).catch(function(){
    el.innerHTML="<p class='sub'>Could not load diagnostics. Tap Refresh to try again.</p>";
  });
}
function renderSayings(){
  var list=document.getElementById('sayingList');
  list.innerHTML='';
  msgSayings.forEach(function(text,idx){
    var row=document.createElement('div');
    row.className='row';
    var inp=document.createElement('input');
    inp.type='text';
    inp.maxLength=120;
    inp.value=text;
    inp.oninput=function(){msgSayings[idx]=this.value;};
    var del=document.createElement('button');
    del.type='button';
    del.className='btn-del';
    del.textContent='X';
    del.title='Remove saying';
    del.onclick=function(){msgSayings.splice(idx,1);renderSayings();};
    row.appendChild(inp);
    row.appendChild(del);
    list.appendChild(row);
  });
}
function addSaying(){
  var inp=document.getElementById('newSaying');
  var val=inp.value.trim();
  if(!val){return;}
  msgSayings.push(val);
  inp.value='';
  renderSayings();
}
function resetMessagesDefaults(){
  document.getElementById('msgMenu').value='Messages';
  document.getElementById('msgTop').value='To Logan:';
  document.getElementById('msgBot').value='- Dad';
  msgSayings=msgDefaultSayings.slice();
  renderSayings();
}
function prepareMessagesForm(){
  var cleaned=msgSayings.map(function(s){return s.replace(/[\r\n]+/g,' ').trim();}).filter(function(s){return s.length>0;});
  document.getElementById('sayingsHidden').value=cleaned.join('\n');
  return true;
}
function renderMagic8(){
  var list=document.getElementById('magic8List');
  list.innerHTML='';
  magic8Answers.forEach(function(text,idx){
    var row=document.createElement('div');
    row.className='row';
    var inp=document.createElement('input');
    inp.type='text';
    inp.maxLength=48;
    inp.value=text;
    inp.oninput=function(){magic8Answers[idx]=this.value;};
    var del=document.createElement('button');
    del.type='button';
    del.className='btn-del';
    del.textContent='X';
    del.title='Remove answer';
    del.onclick=function(){magic8Answers.splice(idx,1);renderMagic8();};
    row.appendChild(inp);
    row.appendChild(del);
    list.appendChild(row);
  });
}
function addMagic8(){
  var inp=document.getElementById('newMagic8');
  var val=inp.value.trim();
  if(!val||magic8Answers.length>=40){return;}
  magic8Answers.push(val);
  inp.value='';
  renderMagic8();
}
function resetMagic8Defaults(){
  document.getElementById('magic8Hold').value='__MAGIC8_DEFAULT_HOLD__';
  magic8Answers=magic8DefaultAnswers.slice();
  renderMagic8();
}
function prepareMagic8Form(){
  var cleaned=magic8Answers.map(function(s){return s.replace(/[\r\n]+/g,' ').trim();}).filter(function(s){return s.length>0;});
  document.getElementById('magic8Hidden').value=cleaned.join('\n');
  return true;
}
function toggleAllFaces(checked){
  document.querySelectorAll('#faceChecks input[type="checkbox"]').forEach(function(cb){cb.checked=checked;});
}
function pickNetwork(val){
  if(val){document.getElementById('ssid').value=val;}
}
function loadScan(force){
  var msg=document.getElementById('scanMsg');
  var sel=document.getElementById('netList');
  msg.textContent='Scanning nearby WiFi networks...';
  fetch(force?'/scan?rescan=1':'/scan')
    .then(function(r){return r.json();})
    .then(function(data){
      if(data.scanning){
        setTimeout(function(){loadScan(false);},700);
        return;
      }
      var cur=document.getElementById('ssid').value;
      sel.innerHTML='<option value="">-- Choose a network --</option>';
      if(!data.networks||data.networks.length===0){
        msg.textContent='No networks found. Tap Rescan or type SSID manually.';
        return;
      }
      data.networks.forEach(function(n){
        var opt=document.createElement('option');
        opt.value=n.ssid;
        opt.textContent=n.ssid+' ('+n.rssi+' dBm'+(n.secure?', lock':'')+')';
        if(n.ssid===cur){opt.selected=true;}
        sel.appendChild(opt);
      });
      msg.textContent='Found '+data.networks.length+' network(s).';
    })
    .catch(function(){
      msg.textContent='Scan error. Tap Rescan to try again.';
    });
}
function pollClockTime(){
  fetch('/time')
    .then(function(r){return r.json();})
    .then(function(data){
      if(data&&data.time){
        document.getElementById('clockTime').textContent=data.time;
      }
      setTimeout(pollClockTime,1000);
    })
    .catch(function(){
      setTimeout(pollClockTime,2000);
    });
}
renderSayings();
renderMagic8();
sortDays();
renderDays();
var params=new URLSearchParams(window.location.search);
var startTab=params.get('tab');
if(startTab&&document.getElementById('panel-'+startTab)){switchTab(startTab);}
loadScan(false);
setTimeout(pollClockTime,1000);
</script>
</body>
</html>)rawliteral";
}

WifiClockface::WifiClockface(Adafruit_GFX *display,
                             RotationCallback onRotationChanged,
                             PowerTimeoutCallback onPowerTimeoutsChanged,
                             MenuSettingsCallback onMenuSettingsChanged)
  : _display(display),
    _onRotationChanged(onRotationChanged),
    _onPowerTimeoutsChanged(onPowerTimeoutsChanged),
    _onMenuSettingsChanged(onMenuSettingsChanged)
{
}

WifiClockface::~WifiClockface()
{
  stopServices();
}

void WifiClockface::setup(CWDateTime *dateTime)
{
  teardown();

  _dateTime = dateTime;
  _active = true;
  _animFrame = 0;
  _lastAnimMillis = 0;
  _statusLine = "SETTINGS";
  _statusColor = COLOR_GREEN;
  _dirtyDisplay = true;

  String dummyPass;
  WifiConfig::load(_savedSsid, dummyPass);

  {
    // Claim the radio so the background joke fetch neither reconfigures it
    // nor powers it down while the SoftAP is up.
    WifiRadio::Guard radio;
    WifiRadio::setSettingsActive(true);
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAPConfig(AP_IP, AP_IP, AP_NETMASK);
    WiFi.softAP(AP_SSID);
  }

  _dnsServer.reset(new DNSServer());
  _dnsServer->start(DNS_PORT, "*", AP_IP);

  _server.reset(new WebServer(HTTP_PORT));
  _server->on("/", HTTP_GET, [this]() { handleRoot(); });
  _server->on("/scan", HTTP_GET, [this]() { handleScan(); });
  _server->on("/save", HTTP_POST, [this]() { handleSave(); });
  _server->on("/display", HTTP_POST, [this]() { handleDisplay(); });
  _server->on("/reboot", HTTP_POST, [this]() { handleReboot(); });
  _server->on("/timezone", HTTP_POST, [this]() { handleTimeZone(); });
  _server->on("/messages", HTTP_POST, [this]() { handleMessages(); });
  _server->on("/magic8", HTTP_POST, [this]() { handleMagic8(); });
  _server->on("/faces", HTTP_POST, [this]() { handleFaces(); });
  _server->on("/demo", HTTP_POST, [this]() { handleDemo(); });
  _server->on("/days", HTTP_POST, [this]() { handleDaysUntil(); });
  _server->on("/time", HTTP_GET, [this]() { handleTime(); });
  _server->on("/status", HTTP_GET, [this]() { handleStatus(); });
  _server->on("/diag", HTTP_GET, [this]() {
    _server->send(200, "application/json", Diagnostics::toJson());
  });
  _server->on("/diag/reset", HTTP_POST, [this]() { handleDiagReset(); });
  _server->onNotFound([this]() { handleNotFound(); });
  _server->begin();

  {
    WifiRadio::Guard radio;
    WiFi.scanDelete();
    WiFi.scanNetworks(true);
  }

  drawScreen();
}

void WifiClockface::update()
{
  if (!_active) {
    return;
  }

  if (_dnsServer) {
    _dnsServer->processNextRequest();
  }
  if (_server) {
    _server->handleClient();
  }
  pollStaTest();

  unsigned long now = millis();
  if (_rebootPending && (now - _rebootRequestMillis >= 600UL)) {
    ESP.restart();
  }
  if (_dirtyDisplay || (now - _lastAnimMillis >= ANIM_INTERVAL_MS)) {
    _lastAnimMillis = now;
    if (_dirtyDisplay) {
      drawScreen();
      _dirtyDisplay = false;
    } else {
      _animFrame = (_animFrame + 1) % 4;
      drawAntennaIcon(_animFrame);
    }
  }
}

void WifiClockface::stopServices()
{
  _active = false;
  _rebootPending = false;
  resetStaTest();

  if (_server) {
    _server->stop();
    _server.reset();
  }
  if (_dnsServer) {
    _dnsServer->stop();
    _dnsServer.reset();
  }

  WifiRadio::Guard radio;
  WiFi.scanDelete();
  WiFi.softAPdisconnect(true);
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  WifiRadio::setSettingsActive(false);
}

void WifiClockface::teardown()
{
  bool wasActive = _active;
  stopServices();

  if (wasActive && _display) {
    _display->fillScreen(COLOR_BG);
  }
}

String WifiClockface::buildCardPage(const char *title, const String &bodyHtml,
                                    const char *backHref, const char *backLabel,
                                    const char *script)
{
  String page;
  page.reserve(bodyHtml.length() + 512);
  page += "<!DOCTYPE html><html><head><meta charset='utf-8'>"
          "<meta name='viewport' content='width=device-width,initial-scale=1'><title>";
  page += title;
  page += "</title><style>body{font-family:sans-serif;background:#0f172a;color:#e2e8f0;padding:20px;display:flex;justify-content:center}"
          ".card{max-width:420px;width:100%;background:#1e293b;border:1px solid #334155;border-radius:14px;padding:20px}"
          "a{display:inline-block;margin-top:16px;padding:10px 14px;background:#0284c7;color:#fff;text-decoration:none;border-radius:8px}</style>"
          "</head><body><div class='card'>";
  page += bodyHtml;
  page += "<a href='";
  page += backHref;
  page += "'>";
  page += backLabel;
  page += "</a></div>";
  if (script) {
    page += "<script>";
    page += FPSTR(script);
    page += "</script>";
  }
  page += "</body></html>";
  return page;
}

void WifiClockface::handleRoot()
{
  String dummyPass;
  WifiConfig::load(_savedSsid, dummyPass);

  String html;
  // Room for what the placeholders expand to (sayings, faces, time zones and
  // Days Until events), so the ~30 KB page isn't reallocated as it's filled.
  html.reserve(sizeof(INDEX_HTML) + 10240);
  html = FPSTR(INDEX_HTML);

  uint8_t rot = WifiConfig::loadTftRotation();
  html.replace("__ROT_3__", (rot == 3) ? " selected" : "");
  html.replace("__ROT_0__", (rot == 0) ? " selected" : "");
  html.replace("__ROT_1__", (rot == 1) ? " selected" : "");
  html.replace("__ROT_2__", (rot == 2) ? " selected" : "");

  uint8_t mxRot = WifiConfig::loadMatrixRotation();
  html.replace("__MX_ROT_0__", (mxRot == 0) ? " selected" : "");
  html.replace("__MX_ROT_1__", (mxRot == 1) ? " selected" : "");
  html.replace("__MX_ROT_2__", (mxRot == 2) ? " selected" : "");
  html.replace("__MX_ROT_3__", (mxRot == 3) ? " selected" : "");
  html.replace("__DIM_MIN__", String(WifiConfig::loadDimMinutes()));
  html.replace("__OFF_MIN__", String(WifiConfig::loadOffMinutes()));

  bool mxClk = WifiConfig::loadMatrixClkPhase();
  uint8_t mxLat = WifiConfig::loadMatrixLatchBlanking();
  uint8_t mxSpd = WifiConfig::loadMatrixSpeedMhz();
  uint8_t mxDep = WifiConfig::loadMatrixColorDepth();
  uint8_t mxDrv = WifiConfig::loadMatrixDriveStrength();
  html.replace("__MX_CLK_0__", !mxClk ? " selected" : "");
  html.replace("__MX_CLK_1__",  mxClk ? " selected" : "");
  html.replace("__MX_LAT_1__", (mxLat == 1) ? " selected" : "");
  html.replace("__MX_LAT_2__", (mxLat == 2) ? " selected" : "");
  html.replace("__MX_LAT_3__", (mxLat == 3) ? " selected" : "");
  html.replace("__MX_LAT_4__", (mxLat == 4) ? " selected" : "");
  html.replace("__MX_SPD_5__",  (mxSpd == 5)  ? " selected" : "");
  html.replace("__MX_SPD_6__",  (mxSpd == 6)  ? " selected" : "");
  html.replace("__MX_SPD_8__",  (mxSpd == 8)  ? " selected" : "");
  html.replace("__MX_SPD_10__", (mxSpd == 10) ? " selected" : "");
  html.replace("__MX_SPD_16__", (mxSpd == 16) ? " selected" : "");
  html.replace("__MX_SPD_20__", (mxSpd == 20) ? " selected" : "");
  html.replace("__MX_DRV_0__", (mxDrv == 0) ? " selected" : "");
  html.replace("__MX_DRV_1__", (mxDrv == 1) ? " selected" : "");
  html.replace("__MX_DRV_2__", (mxDrv == 2) ? " selected" : "");
  html.replace("__MX_DRV_3__", (mxDrv == 3) ? " selected" : "");
  html.replace("__MX_DEP_8__", (mxDep == 8) ? " selected" : "");
  html.replace("__MX_DEP_7__", (mxDep == 7) ? " selected" : "");
  html.replace("__MX_DEP_6__", (mxDep == 6) ? " selected" : "");
  html.replace("__MX_DEP_5__", (mxDep == 5) ? " selected" : "");

  uint8_t tzIdx = WifiConfig::loadTimeZoneIndex();
  uint8_t tzCount = WifiConfig::getTimeZoneCount();
  String tzOptions;
  for (uint8_t i = 0; i < tzCount; ++i) {
    tzOptions += "<option value='";
    tzOptions += String(i);
    tzOptions += "'";
    if (i == tzIdx) {
      tzOptions += " selected";
    }
    tzOptions += ">";
    tzOptions += escapeHtml(WifiConfig::getTimeZoneLabel(i));
    tzOptions += "</option>";
  }
  html.replace("__TZ_OPTIONS__", tzOptions);
  html.replace("__DST_CHECKED__", WifiConfig::loadDstEnabled() ? " checked" : "");
  html.replace("__CLOCK_TIME__", escapeHtml(formatClockTime()));

  auto buildSayingsJson = [](const std::vector<String> &items) {
    String json = "[";
    for (size_t i = 0; i < items.size(); ++i) {
      if (i > 0) json += ",";
      json += "\"";
      json += escapeJson(items[i]);
      json += "\"";
    }
    json += "]";
    return json;
  };

  std::vector<String> msgDefaults;
  WifiConfig::loadDefaultMessages(msgDefaults);
  html.replace("__MSG_DEFAULT_SAYINGS_JSON__", buildSayingsJson(msgDefaults));

  std::vector<String> m8Defaults;
  WifiConfig::loadDefaultMagic8Answers(m8Defaults);
  html.replace("__MAGIC8_DEFAULT_ANSWERS_JSON__", buildSayingsJson(m8Defaults));
  html.replace("__MAGIC8_HOLD__", String(WifiConfig::loadMagic8HoldSeconds()));
  html.replace("__MAGIC8_DEFAULT_HOLD__", String(WifiConfig::DEFAULT_MAGIC8_HOLD_SECONDS));

  html.replace("__DEMO_AQ_CHECKED__", WifiConfig::loadDemoAquarium() ? " checked" : "");
  html.replace("__DEMO_HH_CHECKED__", WifiConfig::loadDemoHauntedHouse() ? " checked" : "");
  html.replace("__DEMO_XMAS_CHECKED__", WifiConfig::loadDemoChristmas() ? " checked" : "");
  html.replace("__DEMO_SNOOPY_CHECKED__", WifiConfig::loadDemoSnoopy() ? " checked" : "");
  html.replace("__DEMO_DANDY_CHECKED__", WifiConfig::loadDemoDandysWorld() ? " checked" : "");

  // Non-user Days Until placeholders first, then all user-editable fields last
  // so user text can't accidentally expand any fixed placeholder.
  TimeSnapshot snap = _dateTime ? _dateTime->snapshot() : TimeSnapshot();
  Countdowns::Date today = {snap.year, snap.month, snap.day};
  char todayText[12] = "";
  if (Countdowns::isKnownDate(today)) {
    snprintf(todayText, sizeof(todayText), "%04d-%02d-%02d", today.year, today.month, today.day);
  }
  html.replace("__DAYS_TODAY__", todayText);

  Countdowns::Event events[Countdowns::MAX_EVENTS];
  size_t count = WifiConfig::loadCountdowns(events, Countdowns::MAX_EVENTS, today.year);
  bool inMenu = false;
  String status = daysUntilStatus(events, count, today, inMenu);
  html.replace("__DAYS_STATUS__", String("<div class='saved ") + (inMenu ? "ok" : "warn") + "'>" +
                                  escapeHtml(status) + "</div>");
  String eventsJson = buildCountdownsJson(events, count);
  size_t defaultCount = Countdowns::defaults(events, Countdowns::MAX_EVENTS, today.year);
  html.replace("__DAYS_DEFAULTS_JSON__", buildCountdownsJson(events, defaultCount));

  String messagesName = WifiConfig::loadMessagesMenuName();
  uint32_t faceMask = WifiConfig::loadEnabledFacesMask();
  String faceCheckboxes;
  for (int i = 0; i < ClockfaceRegistry::SELECTABLE_COUNT; ++i) {
    bool checked = WifiConfig::isFaceEnabled(faceMask, i, WifiConfig::SETTINGS_FACE_INDEX);
    const char *label = (i == ClockfaceRegistry::MESSAGES_INDEX)
                        ? messagesName.c_str()
                        : ClockfaceRegistry::defaultLabel(i);
    faceCheckboxes += "<label class='chk'><input type='checkbox' name='face_";
    faceCheckboxes += String(i);
    faceCheckboxes += "' value='1'";
    if (checked) faceCheckboxes += " checked";
    faceCheckboxes += "> ";
    faceCheckboxes += escapeHtml(label);
    if (i == ClockfaceRegistry::DAYS_UNTIL_INDEX) {
      faceCheckboxes += " <span style='color:#64748b'>(on days it has something to show)</span>";
    }
    faceCheckboxes += "</label>";
  }

  std::vector<String> msgSayings;
  WifiConfig::loadMessages(msgSayings);
  std::vector<String> m8Answers;
  WifiConfig::loadMagic8Answers(m8Answers);

  String savedLabel = (_savedSsid.length() > 0) ? escapeHtml(_savedSsid) : String("Not configured");
  html.replace("__SAVED_SSID__", savedLabel);
  html.replace("__SAVED_SSID_ATTR__", escapeHtml(_savedSsid));
  html.replace("__MSG_MENU__", escapeHtml(messagesName));
  html.replace("__MSG_TOP__", escapeHtml(WifiConfig::loadMessagesTopText()));
  html.replace("__MSG_BOT__", escapeHtml(WifiConfig::loadMessagesBottomText()));
  html.replace("__FACE_CHECKBOXES__", faceCheckboxes);
  html.replace("__MSG_SAYINGS_JSON__", buildSayingsJson(msgSayings));
  html.replace("__MAGIC8_ANSWERS_JSON__", buildSayingsJson(m8Answers));
  html.replace("__DAYS_JSON__", eventsJson);

  _server->send(200, "text/html", html);
}

void WifiClockface::handleScan()
{
  if (_staState != STA_TEST_IDLE && _staState != STA_TEST_DONE) {
    // Don't scan while a test is in flight: a scan hops the radio off-channel,
    // which can break the STA join or drop the SNTP reply. The page retries.
    _server->send(200, "application/json", "{\"scanning\":true,\"networks\":[]}");
    return;
  }

  if (_server->hasArg("rescan") && _server->arg("rescan") == "1") {
    WifiRadio::Guard radio;
    int state = WiFi.scanComplete();
    if (state != WIFI_SCAN_RUNNING) {
      WiFi.scanDelete();
      WiFi.scanNetworks(true);
    }
  }

  String json = buildScanJson();
  _server->send(200, "application/json", json);
}

void WifiClockface::handleSave()
{
  String ssid = _server->hasArg("ssid") ? _server->arg("ssid") : "";
  String password = _server->hasArg("password") ? _server->arg("password") : "";
  ssid.trim();

  if (ssid.length() == 0) {
    _server->send(400, "text/html",
      "<html><body style='font-family:sans-serif;background:#0f172a;color:#f87171;padding:20px'>"
      "<h2>Missing WiFi Name</h2><p>Please enter or select a WiFi SSID.</p>"
      "<a href='/' style='color:#38bdf8'>Back</a></body></html>");
    return;
  }

  bool saved = WifiConfig::save(ssid, password);
  if (!saved) {
    _server->send(500, "text/html",
      "<html><body style='font-family:sans-serif;background:#0f172a;color:#f87171;padding:20px'>"
      "<h2>Save Failed</h2><p>Could not write WiFi credentials to flash.</p>"
      "<a href='/' style='color:#38bdf8'>Back</a></body></html>");
    return;
  }

  _savedSsid = ssid;

  String body;
  body += "<h2 style='color:#4ade80;margin-top:0'>Credentials Saved</h2>";
  body += "<p>Network: <strong>" + escapeHtml(ssid) + "</strong></p>";
  body += "<div id='result'><p>Testing the connection&hellip; your phone may briefly "
          "drop off MatrixWiFi while the clock joins your network.</p></div>";
  body += "<p style='color:#94a3b8;font-size:.9rem'>Turn the dial to any clock face when finished to turn off the WiFi antenna.</p>";

  _server->send(200, "text/html",
                buildCardPage("WiFi Saved", body, "/", "Back to Settings", STATUS_POLL_SCRIPT));

  // Connect in the background (pollStaTest) once the response has gone out.
  startStaTest(STA_PURPOSE_WIFI, ssid, password, STA_TEST_TIMEOUT_MS);
}

namespace {
bool parseNonNegativeIntArg(WebServer &server, const char *name, int maxVal, int &outVal)
{
  if (!server.hasArg(name)) {
    return false;
  }
  String raw = server.arg(name);
  raw.trim();
  if (raw.length() == 0) {
    return false;
  }
  for (size_t i = 0; i < raw.length(); ++i) {
    if (!isDigit(raw[i])) {
      return false;
    }
  }
  long val = raw.toInt();
  if (val < 0 || val > maxVal) {
    return false;
  }
  outVal = static_cast<int>(val);
  return true;
}
} // namespace

void WifiClockface::handleDisplay()
{
  int rot = -1;
  int mxRot = WifiConfig::loadMatrixRotation();
  int dimMin = -1;
  int offMin = -1;
  int mxClk = WifiConfig::loadMatrixClkPhase() ? 1 : 0;
  int mxLat = WifiConfig::loadMatrixLatchBlanking();
  int mxSpd = WifiConfig::loadMatrixSpeedMhz();
  int mxDep = WifiConfig::loadMatrixColorDepth();
  int mxDrv = WifiConfig::loadMatrixDriveStrength();

  bool rotOk = parseNonNegativeIntArg(*_server, "rotation", 3, rot);
  bool mxRotOk = !_server->hasArg("mxRotation") || parseNonNegativeIntArg(*_server, "mxRotation", 3, mxRot);
  bool dimOk = parseNonNegativeIntArg(*_server, "dimMinutes", WifiConfig::MAX_TIMEOUT_MINUTES, dimMin);
  bool offOk = parseNonNegativeIntArg(*_server, "offMinutes", WifiConfig::MAX_TIMEOUT_MINUTES, offMin);
  bool mxClkOk = !_server->hasArg("mxClkPhase") || parseNonNegativeIntArg(*_server, "mxClkPhase", 1, mxClk);
  bool mxLatOk = !_server->hasArg("mxLatBlk") ||
                 (parseNonNegativeIntArg(*_server, "mxLatBlk", WifiConfig::MAX_MATRIX_LATCH_BLANKING, mxLat) &&
                  mxLat >= WifiConfig::MIN_MATRIX_LATCH_BLANKING);
  bool mxSpdOk = !_server->hasArg("mxSpeed") ||
                 (parseNonNegativeIntArg(*_server, "mxSpeed", 20, mxSpd) &&
                  (mxSpd == 5 || mxSpd == 6 || mxSpd == 8 || mxSpd == 10 || mxSpd == 16 || mxSpd == 20));
  bool mxDepOk = !_server->hasArg("mxDepth") ||
                 (parseNonNegativeIntArg(*_server, "mxDepth", WifiConfig::MAX_MATRIX_COLOR_DEPTH, mxDep) &&
                  mxDep >= WifiConfig::MIN_MATRIX_COLOR_DEPTH);
  bool mxDrvOk = !_server->hasArg("mxDrive") ||
                 parseNonNegativeIntArg(*_server, "mxDrive", WifiConfig::MAX_MATRIX_DRIVE_STRENGTH, mxDrv);

  bool prevClk = WifiConfig::loadMatrixClkPhase();
  uint8_t prevLat = WifiConfig::loadMatrixLatchBlanking();
  uint8_t prevSpd = WifiConfig::loadMatrixSpeedMhz();
  uint8_t prevDep = WifiConfig::loadMatrixColorDepth();
  uint8_t prevDrv = WifiConfig::loadMatrixDriveStrength();
  bool newClk = (mxClk != 0);
  uint8_t newLat = static_cast<uint8_t>(mxLat);
  uint8_t newSpd = static_cast<uint8_t>(mxSpd);
  uint8_t newDep = static_cast<uint8_t>(mxDep);
  uint8_t newDrv = static_cast<uint8_t>(mxDrv);

  if (!rotOk || !mxRotOk || !dimOk || !offOk || !mxClkOk || !mxLatOk || !mxSpdOk || !mxDepOk || !mxDrvOk ||
      !WifiConfig::saveTftRotation(static_cast<uint8_t>(rot)) ||
      !WifiConfig::saveMatrixRotation(static_cast<uint8_t>(mxRot)) ||
      !WifiConfig::savePowerTimeouts(static_cast<uint16_t>(dimMin), static_cast<uint16_t>(offMin)) ||
      !WifiConfig::saveMatrixTiming(newClk, newLat, newSpd, newDep, newDrv)) {
    _server->send(400, "text/html",
      "<html><body style='font-family:sans-serif;background:#0f172a;color:#f87171;padding:20px'>"
      "<h2>Invalid Settings</h2><p>Please enter valid values.</p>"
      "<a href='/?tab=display' style='color:#38bdf8'>Back</a></body></html>");
    return;
  }

  uint16_t normalizedDim = WifiConfig::normalizeTimeoutMinutes(static_cast<uint16_t>(dimMin));
  uint16_t normalizedOff = WifiConfig::normalizeTimeoutMinutes(static_cast<uint16_t>(offMin));
  bool timingChanged = (newClk != prevClk) || (newLat != prevLat) ||
                       (newSpd != prevSpd) || (newDep != prevDep) ||
                       (newDrv != prevDrv);

  if (_onRotationChanged) {
    _onRotationChanged(static_cast<uint8_t>(rot));
  }
  if (_display) {
    _display->setRotation(static_cast<uint8_t>(mxRot));
    _display->fillRect(0, 0, _display->width(), _display->height(), 0x0000);
  }
  if (_onPowerTimeoutsChanged) {
    _onPowerTimeoutsChanged(normalizedDim, normalizedOff);
  }

  _statusLine = "SAVED";
  _statusColor = COLOR_GREEN;
  _dirtyDisplay = true;

  const char *degLabel = "0&deg; (Default)";
  if (rot == 0) degLabel = "90&deg; Clockwise";
  else if (rot == 1) degLabel = "180&deg; (Upside Down)";
  else if (rot == 2) degLabel = "270&deg; Clockwise";

  const char *mxDegLabel = "0&deg; (Default)";
  if (mxRot == 1) mxDegLabel = "90&deg; Clockwise";
  else if (mxRot == 2) mxDegLabel = "180&deg; (Upside Down)";
  else if (mxRot == 3) mxDegLabel = "270&deg; Clockwise";

  String dimLabel = String(normalizedDim) + " min";
  String offLabel = String(normalizedOff) + " min";
  const char *clkLabel = newClk ? "Standard / Positive Edge" : "Inverted / Negative Edge";

  const char *spdLabel = "8.0 MHz";
  if (newSpd == 5)       spdLabel = "5.0 MHz";
  else if (newSpd == 6)  spdLabel = "6.4 MHz";
  else if (newSpd == 10) spdLabel = "10.0 MHz";
  else if (newSpd == 16) spdLabel = "16.0 MHz";
  else if (newSpd == 20) spdLabel = "20.0 MHz";

  const char *drvLabel = "20 mA";
  if (newDrv == 0)      drvLabel = "5 mA";
  else if (newDrv == 1) drvLabel = "10 mA";
  else if (newDrv == 3) drvLabel = "40 mA";

  String body = "<h2 style='color:#4ade80;margin-top:0'>Display &amp; Power Saved</h2>"
                "<p>Dial orientation: <strong>" + String(degLabel) + "</strong><br>"
                "LED matrix orientation: <strong>" + String(mxDegLabel) + "</strong><br>"
                "Dim clock after: <strong>" + dimLabel + "</strong><br>"
                "Turn display off after: <strong>" + offLabel + "</strong></p>"
                "<p>Matrix clock phase: <strong>" + String(clkLabel) + "</strong><br>"
                "Matrix latch blanking: <strong>" + String(newLat) + "</strong><br>"
                "Matrix clock speed: <strong>" + String(spdLabel) + "</strong><br>"
                "Matrix GPIO drive: <strong>" + String(drvLabel) + "</strong><br>"
                "Matrix color depth: <strong>" + String(newDep) + "-bit</strong></p>";

  if (timingChanged) {
    body += "<p style='color:#fbbf24;font-size:.9rem'>LED matrix timing changes take effect after reboot.</p>"
            "<form method='POST' action='/reboot' style='margin:12px 0'>"
            "<button type='submit' class='btn'>Reboot Clock Now</button></form>";
  } else {
    body += "<p style='color:#94a3b8;font-size:.9rem'>Changes applied immediately and saved permanently across reboots.</p>";
  }

  _server->send(200, "text/html", buildCardPage("Settings Saved", body, "/?tab=display", "Back to Display Settings"));
}

void WifiClockface::handleReboot()
{
  _rebootPending = true;
  _rebootRequestMillis = millis();
  _statusLine = "REBOOTING";
  _statusColor = COLOR_AMBER;
  _dirtyDisplay = true;

  String body = "<h2 style='color:#38bdf8;margin-top:0'>Rebooting Clock...</h2>"
                "<p>The clock is restarting to apply your new LED matrix timing settings.</p>"
                "<p style='color:#94a3b8;font-size:.9rem'>You can close this page now.</p>";
  _server->send(200, "text/html", buildCardPage("Rebooting", body, "/", "Back to Settings"));
}

void WifiClockface::resetStaTest()
{
  _staState = STA_TEST_IDLE;
  _staSsid = "";
  _staPassword = "";
  _staIp = "";
  _staHasWifi = false;
  _staConnected = false;
  _staNtpSynced = false;
  _staTzApplied = false;
}

void WifiClockface::startStaTest(StaTestPurpose purpose, const String &ssid,
                                 const String &password, unsigned long connectTimeoutMs)
{
  resetStaTest();
  _staPurpose = purpose;
  _staHasWifi = true;
  _staSsid = ssid;
  _staPassword = password;
  _staConnectTimeoutMs = connectTimeoutMs;
  _staPhaseStart = millis();
  _staState = STA_TEST_PENDING;

  _statusLine = (purpose == STA_PURPOSE_WIFI) ? "TESTING..." : "SYNCING...";
  _statusColor = COLOR_AMBER;
  _dirtyDisplay = true;
}

void WifiClockface::pollStaTest()
{
  unsigned long now = millis();
  switch (_staState) {
    case STA_TEST_PENDING: {
      unsigned long waited = now - _staPhaseStart;
      bool scanRunning = (WiFi.scanComplete() == WIFI_SCAN_RUNNING);
      if (waited >= STA_TEST_START_DELAY_MS &&
          (!scanRunning || waited >= STA_TEST_START_DELAY_MS + STA_TEST_SCAN_WAIT_MAX_MS)) {
        {
          WifiRadio::Guard radio;
          WiFi.disconnect(false);
          WiFi.begin(_staSsid.c_str(), _staPassword.c_str());
        }
        _staPassword = "";  // Copied into the WiFi driver; don't keep it around
        _staPhaseStart = now;
        _staState = STA_TEST_CONNECTING;
      }
      break;
    }

    case STA_TEST_CONNECTING:
      if (WiFi.status() == WL_CONNECTED) {
        _staConnected = true;
        _staIp = WiFi.localIP().toString();
        if (_dateTime && _dateTime->startNtpSync()) {
          _staPhaseStart = now;
          _staState = STA_TEST_NTP;
        } else {
          finishStaTest();
        }
      } else if (now - _staPhaseStart >= _staConnectTimeoutMs) {
        finishStaTest();
      }
      break;

    case STA_TEST_NTP:
      if (_dateTime->pollNtpSync()) {
        _staNtpSynced = true;
        finishStaTest();
      } else if (now - _staPhaseStart >= NTP_SYNC_TIMEOUT_MS) {
        finishStaTest();
      }
      break;

    default:
      break;
  }
}

void WifiClockface::finishStaTest()
{
  if (_staHasWifi) {
    WifiRadio::Guard radio;
    WiFi.disconnect(false);
  }
  if (_staPurpose == STA_PURPOSE_TZ && !_staNtpSynced && _dateTime) {
    _staTzApplied = _dateTime->applyTimeZone();
  }

  if (_staPurpose == STA_PURPOSE_WIFI) {
    _statusLine = _staConnected ? "SAVED OK!" : "SAVED";
    _statusColor = _staConnected ? COLOR_GREEN : COLOR_AMBER;
  } else {
    _statusLine = (_staNtpSynced || _staTzApplied) ? "SYNCED!" : "SAVED";
    _statusColor = COLOR_GREEN;
  }

  _staSsid = "";
  _staPassword = "";
  _staState = STA_TEST_DONE;
  _dirtyDisplay = true;
}

void WifiClockface::handleStatus()
{
  const char *state = (_staState == STA_TEST_IDLE) ? "idle"
                    : (_staState == STA_TEST_DONE) ? "done"
                    : "testing";
  String json;
  json.reserve(200);
  json += "{\"state\":\"";
  json += state;
  json += "\",\"purpose\":\"";
  json += (_staPurpose == STA_PURPOSE_TZ) ? "tz" : "wifi";
  json += "\",\"hasWifi\":";
  json += _staHasWifi ? "true" : "false";
  json += ",\"connected\":";
  json += _staConnected ? "true" : "false";
  json += ",\"ntp\":";
  json += _staNtpSynced ? "true" : "false";
  json += ",\"tzApplied\":";
  json += _staTzApplied ? "true" : "false";
  json += ",\"ip\":\"";
  json += escapeJson(_staIp);
  json += "\",\"time\":\"";
  json += escapeJson(formatClockTime());
  json += "\"}";
  _server->send(200, "application/json", json);
}

void WifiClockface::handleMessages()
{
  String menuName = _server->hasArg("menuName") ? _server->arg("menuName") : "";
  String topText  = _server->hasArg("topText")  ? _server->arg("topText")  : "";
  String botText  = _server->hasArg("bottomText") ? _server->arg("bottomText") : "";
  String rawSayings = _server->hasArg("sayings") ? _server->arg("sayings") : "";

  // The matrix fonts are ASCII-only: convert phone-keyboard smart quotes etc.
  // before applying length limits so the limits count displayable characters.
  menuName = WifiConfig::toDisplayAscii(menuName);
  menuName.trim();
  if (menuName.length() > 24) menuName = menuName.substring(0, 24);
  if (menuName.length() == 0) {
    menuName = WifiConfig::DEFAULT_MSG_MENU_NAME;
  }
  topText = WifiConfig::toDisplayAscii(topText, 20);
  botText = WifiConfig::toDisplayAscii(botText, 16);

  std::vector<String> sayings;
  int start = 0;
  while (start <= (int)rawSayings.length() && sayings.size() < 30) {
    int nl = rawSayings.indexOf('\n', start);
    String line = WifiConfig::toDisplayAscii(
        (nl < 0) ? rawSayings.substring(start) : rawSayings.substring(start, nl));
    line.trim();
    if (line.length() > 120) line = line.substring(0, 120);
    if (line.length() > 0) {
      sayings.push_back(line);
    }
    if (nl < 0) break;
    start = nl + 1;
  }

  if (sayings.empty()) {
    WifiConfig::loadDefaultMessages(sayings);
  }

  WifiConfig::saveMessagesMenuName(menuName);
  WifiConfig::saveMessagesTopText(topText);
  WifiConfig::saveMessagesBottomText(botText);
  WifiConfig::saveMessages(sayings);

  if (_onMenuSettingsChanged) {
    _onMenuSettingsChanged();
  }

  _statusLine = "SAVED";
  _statusColor = COLOR_GREEN;
  _dirtyDisplay = true;

  String body = "<h2 style='color:#4ade80;margin-top:0'>Message Settings Saved!</h2>"
                "<p>Menu Name: <strong>" + escapeHtml(WifiConfig::loadMessagesMenuName()) + "</strong></p>"
                "<p>Top Text: <strong>" + escapeHtml(topText) + "</strong></p>"
                "<p>Bottom Text: <strong>" + escapeHtml(botText) + "</strong></p>"
                "<p>Sayings saved: <strong>" + String(sayings.size()) + "</strong></p>";

  _server->send(200, "text/html", buildCardPage("Message Settings Saved", body, "/?tab=messages", "Back to Message Settings"));
}

void WifiClockface::handleMagic8()
{
  String raw = _server->hasArg("answers") ? _server->arg("answers") : "";
  std::vector<String> answers;
  int start = 0;
  while (start < (int)raw.length() && answers.size() < 40) {
    int nl = raw.indexOf('\n', start);
    if (nl < 0) nl = raw.length();
    String line = WifiConfig::toDisplayAscii(raw.substring(start, nl), 48);
    line.replace("\r", "");
    line.trim();
    if (line.length() > 0) {
      answers.push_back(line);
    }
    start = nl + 1;
  }

  if (answers.empty()) {
    WifiConfig::loadDefaultMagic8Answers(answers);
  }

  uint16_t holdSec = WifiConfig::DEFAULT_MAGIC8_HOLD_SECONDS;
  if (_server->hasArg("holdSec")) {
    long parsed = _server->arg("holdSec").toInt();
    if (parsed < WifiConfig::MIN_MAGIC8_HOLD_SECONDS) parsed = WifiConfig::MIN_MAGIC8_HOLD_SECONDS;
    if (parsed > WifiConfig::MAX_MAGIC8_HOLD_SECONDS) parsed = WifiConfig::MAX_MAGIC8_HOLD_SECONDS;
    holdSec = static_cast<uint16_t>(parsed);
  }

  bool okAnswers = WifiConfig::saveMagic8Answers(answers);
  bool okHold = WifiConfig::saveMagic8HoldSeconds(holdSec);
  bool ok = okAnswers && okHold;
  _statusLine = ok ? "SAVED" : "NOT SAVED";
  _statusColor = ok ? COLOR_GREEN : COLOR_AMBER;
  _dirtyDisplay = true;

  String body = ok
      ? String("<h2 style='color:#4ade80;margin-top:0'>Magic 8 Ball Saved!</h2>")
      : String("<h2 style='color:#f87171;margin-top:0'>Could Not Save Settings</h2>");
  body += "<p>Answer display time: <strong>" + String(holdSec) + " s</strong><br>"
          "Answers saved: <strong>" + String(answers.size()) + "</strong></p>"
          "<p style='color:#94a3b8;font-size:.9rem'>Takes effect the next time Magic 8 Ball is opened.</p>";

  _server->send(200, "text/html", buildCardPage("Magic 8 Ball Saved", body, "/?tab=magic8", "Back to Magic 8 Ball"));
}

void WifiClockface::handleFaces()
{
  uint32_t mask = 0;
  int enabledCount = 0;
  for (int i = 0; i < ClockfaceRegistry::SELECTABLE_COUNT; ++i) {
    String argName = "face_" + String(i);
    if (_server->hasArg(argName)) {
      mask |= (1UL << i);
      enabledCount++;
    }
  }

  WifiConfig::saveEnabledFacesMask(mask, WifiConfig::SETTINGS_FACE_INDEX);
  if (_onMenuSettingsChanged) {
    _onMenuSettingsChanged();
  }

  _statusLine = "SAVED";
  _statusColor = COLOR_GREEN;
  _dirtyDisplay = true;

  String body = "<h2 style='color:#4ade80;margin-top:0'>Menu Faces Saved!</h2>"
                "<p>Enabled clock faces: <strong>" + String(enabledCount) + " of " +
                String(ClockfaceRegistry::SELECTABLE_COUNT) + "</strong> (+ Settings)</p>";

  _server->send(200, "text/html", buildCardPage("Menu Faces Saved", body, "/?tab=faces", "Back to Faces Settings"));
}

void WifiClockface::handleDemo()
{
  bool aquarium = _server->hasArg("aquarium");
  bool haunted = _server->hasArg("haunted");
  bool christmas = _server->hasArg("christmas");
  bool snoopy = _server->hasArg("snoopy");
  bool dandy = _server->hasArg("dandy");
  bool ok = WifiConfig::saveDemoModes(aquarium, haunted, christmas, snoopy, dandy);

  _statusLine = ok ? "SAVED" : "NOT SAVED";
  _statusColor = ok ? COLOR_GREEN : COLOR_AMBER;
  _dirtyDisplay = true;

  auto onOff = [](bool on) { return on ? String("<strong style='color:#4ade80'>On</strong>")
                                       : String("<strong>Off</strong>"); };
  String body = ok
      ? String("<h2 style='color:#4ade80;margin-top:0'>Demo Mode Saved!</h2>")
      : String("<h2 style='color:#f87171;margin-top:0'>Could Not Save Demo Mode</h2>");
  body += "<p>Aquarium: " + onOff(aquarium) + "<br>Haunted House: " + onOff(haunted) +
          "<br>Christmas: " + onOff(christmas) + "<br>Snoopy: " + onOff(snoopy) +
          "<br>Dandy's World: " + onOff(dandy) + "</p>"
          "<p style='color:#94a3b8;font-size:.9rem'>Takes effect the next time that face is shown.</p>";

  _server->send(200, "text/html", buildCardPage("Demo Mode Saved", body, "/?tab=demo", "Back to Demo Mode"));
}

void WifiClockface::handleDiagReset()
{
  bool ok = Diagnostics::clearHistory();

  _statusLine = ok ? "CLEARED" : "NOT SAVED";
  _statusColor = ok ? COLOR_GREEN : COLOR_AMBER;
  _dirtyDisplay = true;

  String body = ok
      ? String("<h2 style='color:#4ade80;margin-top:0'>Restart History Cleared</h2>"
               "<p>The unexpected restart count is back to 0.</p>")
      : String("<h2 style='color:#f87171;margin-top:0'>Could Not Clear History</h2>"
               "<p>Writing to the clock's storage failed. Please try again.</p>");
  _server->send(200, "text/html", buildCardPage("Diagnostics", body, "/?tab=diag", "Back to Diagnostics"));
}

void WifiClockface::handleDaysUntil()
{
  String raw = _server->hasArg("events") ? _server->arg("events") : "";
  TimeSnapshot snap = _dateTime ? _dateTime->snapshot() : TimeSnapshot();
  Countdowns::Date today = {snap.year, snap.month, snap.day};
  const bool knownDate = Countdowns::isKnownDate(today);

  // One event per line, in the saved format (see Countdowns::parse()).
  Countdowns::Event events[Countdowns::MAX_EVENTS];
  size_t count = 0;
  size_t skipped = 0;
  size_t madeInactive = 0;
  int start = 0;
  while (start < static_cast<int>(raw.length())) {
    int nl = raw.indexOf('\n', start);
    // Names arrive as UTF-8: convert phone smart quotes etc. like Messages.
    String line = WifiConfig::toDisplayAscii((nl < 0) ? raw.substring(start) : raw.substring(start, nl));
    line.trim();
    if (line.length() > 0) {
      if (count < Countdowns::MAX_EVENTS && Countdowns::parse(line.c_str(), &events[count], 1) == 1) {
        Countdowns::Event &event = events[count++];
        if (knownDate && event.active && Countdowns::isPast(event, today)) {
          event.active = false;
          ++madeInactive;
        }
      } else {
        ++skipped;
      }
    }
    if (nl < 0) break;
    start = nl + 1;
  }

  bool ok = WifiConfig::saveCountdowns(events, count);
  if (ok && _onMenuSettingsChanged) {
    _onMenuSettingsChanged();
  }

  _statusLine = ok ? "SAVED" : "NOT SAVED";
  _statusColor = ok ? COLOR_GREEN : COLOR_AMBER;
  _dirtyDisplay = true;

  auto events_ = [](size_t n) { return String(n) + (n == 1 ? " event" : " events"); };
  String body;
  if (ok) {
    bool inMenu = false;
    body = "<h2 style='color:#4ade80;margin-top:0'>Days Until Saved!</h2>"
           "<p>Saved: <strong>" + events_(count) + "</strong></p>";
    if (madeInactive > 0) {
      body += "<p>" + events_(madeInactive) + " already past, so saved as inactive. "
              "Give it a new date to use it again.</p>";
    }
    if (skipped > 0) {
      body += "<p style='color:#fbbf24'>" + events_(skipped) + " couldn't be read and weren't saved.</p>";
    }
    body += "<p>" + escapeHtml(daysUntilStatus(events, count, today, inMenu)) + "</p>";
  } else {
    body = "<h2 style='color:#f87171;margin-top:0'>Could Not Save Days Until</h2>"
           "<p>Writing to the clock's storage failed. Please try again.</p>";
  }
  _server->send(200, "text/html", buildCardPage("Days Until Saved", body, "/?tab=days", "Back to Days Until"));
}

String WifiClockface::buildCountdownsJson(const Countdowns::Event *events, size_t count)
{
  String json = "[";
  char date[12];
  for (size_t i = 0; i < count; ++i) {
    const Countdowns::Event &e = events[i];
    if (i > 0) json += ",";
    snprintf(date, sizeof(date), "%04d-%02d-%02d", e.date.year, e.date.month, e.date.day);
    json += "{\"name\":\"";
    json += escapeJson(e.name);
    json += "\",\"date\":\"";
    json += date;
    json += "\",\"yearly\":";
    json += e.everyYear ? "true" : "false";
    json += ",\"active\":";
    json += e.active ? "true" : "false";
    json += ",\"before\":";
    if (e.showDaysBefore == Countdowns::SHOW_ALWAYS) {
      json += "\"\"";
    } else {
      json += String(e.showDaysBefore);
    }
    json += "}";
  }
  json += "]";
  return json;
}

String WifiClockface::daysUntilStatus(const Countdowns::Event *events, size_t count,
                                      const Countdowns::Date &today, bool &inMenu)
{
  // Mirrors ClockApp::rebuildVisibleMenu(): enabled on the Faces tab, and
  // Countdowns::anyShowing().
  inMenu = false;
  uint32_t mask = WifiConfig::loadEnabledFacesMask();
  if (!WifiConfig::isFaceEnabled(mask, ClockfaceRegistry::DAYS_UNTIL_INDEX, WifiConfig::SETTINGS_FACE_INDEX)) {
    return "Not in the dial menu: it's turned off on the Faces tab.";
  }
  size_t active = 0;
  size_t showing = 0;
  for (size_t i = 0; i < count; ++i) {
    if (events[i].active) ++active;
    if (Countdowns::isShowing(events[i], today)) ++showing;
  }
  if (!Countdowns::isKnownDate(today)) {
    inMenu = active > 0;
    return inMenu ? "In the dial menu, but the clock doesn't know today's date yet."
                  : "Not in the dial menu: no active events.";
  }
  if (showing > 0) {
    inMenu = true;
    return String("In the dial menu: ") + String(showing) +
           (showing == 1 ? " event showing today." : " events showing today.");
  }
  if (active == 0) {
    return "Not in the dial menu: no active events.";
  }
  return "Not in the dial menu today: no active event is inside its show window yet.";
}

void WifiClockface::handleTimeZone()
{
  int tzIndex = -1;
  uint8_t maxIndex = (WifiConfig::getTimeZoneCount() > 0)
                       ? static_cast<uint8_t>(WifiConfig::getTimeZoneCount() - 1)
                       : 0;
  bool tzOk = parseNonNegativeIntArg(*_server, "tzIndex", maxIndex, tzIndex);
  bool dstEnabled = _server->hasArg("dst");

  if (!tzOk || !WifiConfig::saveTimeZone(static_cast<uint8_t>(tzIndex), dstEnabled)) {
    _server->send(400, "text/html",
      "<html><body style='font-family:sans-serif;background:#0f172a;color:#f87171;padding:20px'>"
      "<h2>Invalid Time Zone</h2><p>Please select a valid time zone.</p>"
      "<a href='/' style='color:#38bdf8'>Back</a></body></html>");
    return;
  }

  String tzLabel = escapeHtml(WifiConfig::getTimeZoneLabel(static_cast<uint8_t>(tzIndex)));
  String dstLabel = dstEnabled ? "Automatic (POSIX rule)" : "Off (Standard time year-round)";

  String body = "<h2 style='color:#4ade80;margin-top:0'>Time Zone Saved</h2>"
                "<p>Time zone: <strong>" + tzLabel + "</strong></p>"
                "<p>Daylight Saving Time: <strong>" + dstLabel + "</strong></p>"
                "<div id='result'><p>Syncing the clock&hellip;</p></div>";

  _server->send(200, "text/html",
                buildCardPage("Time Zone Saved", body, "/", "Back to Settings", STATUS_POLL_SCRIPT));

  String ssid;
  String pass;
  if (WifiConfig::load(ssid, pass)) {
    // NTP sync in the background (pollStaTest); falls back to re-deriving local
    // time from the system clock if NTP can't be reached.
    startStaTest(STA_PURPOSE_TZ, ssid, pass, TZ_SYNC_TIMEOUT_MS);
  } else {
    resetStaTest();
    _staPurpose = STA_PURPOSE_TZ;
    finishStaTest();  // Applies the zone from the system clock immediately
  }
}

String WifiClockface::formatClockTime() const
{
  if (!_dateTime) {
    return "Unavailable";
  }
  char buf[40];
  _dateTime->formatDateTime(buf, sizeof(buf));
  return String(buf);
}

void WifiClockface::handleTime()
{
  String json = "{\"time\":\"" + escapeJson(formatClockTime()) + "\"}";
  _server->send(200, "application/json", json);
}

void WifiClockface::handleNotFound()
{
  _server->sendHeader("Location", String("http://") + AP_IP.toString() + "/", true);
  _server->send(302, "text/plain", "");
}

void WifiClockface::drawScreen()
{
  if (!_display) {
    return;
  }

  _display->fillScreen(COLOR_BG);
  drawAntennaIcon(_animFrame);
  drawCenteredText(26, AP_SSID, COLOR_CYAN);
  drawCompactIp(36, "192.168.4.1", COLOR_WHITE);
  drawCenteredText(46, _statusLine, _statusColor);

  String footer = (_savedSsid.length() > 0) ? _savedSsid : String("NO WIFI");
  if (footer.length() > 10) {
    footer = footer.substring(0, 10);
  }
  drawCenteredText(55, footer, COLOR_GRAY);
}

void WifiClockface::drawAntennaIcon(uint8_t waveStep)
{
  if (!_display) {
    return;
  }

  _display->fillRect(16, 2, 32, 21, COLOR_BG);

  // Antenna mast + base
  _display->drawFastVLine(31, 9, 11, COLOR_WHITE);
  _display->drawFastVLine(32, 9, 11, COLOR_WHITE);
  _display->drawLine(27, 21, 31, 17, COLOR_GRAY);
  _display->drawLine(36, 21, 32, 17, COLOR_GRAY);
  _display->drawFastHLine(27, 21, 10, COLOR_GRAY);

  // Glowing feedpoint tip
  uint16_t tipColor = (waveStep == 0) ? COLOR_CYAN : COLOR_GREEN;
  _display->fillRect(31, 7, 2, 2, tipColor);

  // Animated left/right RF waves (3 concentric arcs)
  const uint8_t radii[3] = {4, 7, 10};
  for (uint8_t ring = 0; ring < 3; ++ring) {
    uint16_t color = (waveStep > ring) ? COLOR_CYAN : COLOR_DIM_BLUE;
    uint8_t r = radii[ring];
    for (int dy = -static_cast<int>(r); dy <= static_cast<int>(r); ++dy) {
      int dxSq = static_cast<int>(r) * static_cast<int>(r) - dy * dy;
      if (dxSq <= 0) {
        continue;
      }
      int dx = 0;
      while ((dx + 1) * (dx + 1) <= dxSq) {
        ++dx;
      }
      if (abs(dy) <= dx + 1) {
        _display->drawPixel(31 - dx, 8 + dy, color);
        _display->drawPixel(32 + dx, 8 + dy, color);
      }
    }
  }
}

void WifiClockface::drawCenteredText(int16_t y, const String &text, uint16_t color)
{
  if (!_display || text.length() == 0) {
    return;
  }

  String shown = text;
  if (shown.length() > 10) {
    shown = shown.substring(0, 10);
  }

  int16_t width = static_cast<int16_t>(shown.length()) * 6 - 1;
  int16_t x = (64 - width) / 2;
  if (x < 0) {
    x = 0;
  }

  _display->setFont();
  _display->setTextSize(1);
  _display->setTextWrap(false);
  _display->setTextColor(color);
  _display->setCursor(x, y);
  _display->print(shown);
}

void WifiClockface::drawCompactIp(int16_t y, const char *ipText, uint16_t color)
{
  if (!_display || !ipText) {
    return;
  }

  int16_t totalWidth = 0;
  for (const char *p = ipText; *p; ++p) {
    totalWidth += (*p == '.') ? 3 : 6;
  }
  if (totalWidth > 0) {
    totalWidth -= 1;
  }

  int16_t x = (64 - totalWidth) / 2;
  if (x < 0) {
    x = 0;
  }

  _display->setFont();
  _display->setTextSize(1);
  _display->setTextWrap(false);
  _display->setTextColor(color);

  for (const char *p = ipText; *p; ++p) {
    if (*p == '.') {
      _display->fillRect(x, y + 5, 2, 2, color);
      x += 3;
    } else {
      _display->setCursor(x, y);
      _display->print(*p);
      x += 6;
    }
  }
}

String WifiClockface::escapeHtml(const String &src)
{
  String out;
  out.reserve(src.length() + 8);
  for (size_t i = 0; i < src.length(); ++i) {
    char c = src[i];
    switch (c) {
      case '&':  out += "&amp;"; break;
      case '<':  out += "&lt;"; break;
      case '>':  out += "&gt;"; break;
      case '"':  out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default:   out += c; break;
    }
  }
  return out;
}

String WifiClockface::escapeJson(const String &src)
{
  String out;
  out.reserve(src.length() + 8);
  for (size_t i = 0; i < src.length(); ++i) {
    char c = src[i];
    if (c == '\\' || c == '"') {
      out += '\\';
      out += c;
    } else if (c == '<') {
      out += "\\u003c";
    } else if (c == '>') {
      out += "\\u003e";
    } else if (c == '&') {
      out += "\\u0026";
    } else if (static_cast<unsigned char>(c) >= 0x20) {
      out += c;
    }
  }
  return out;
}

String WifiClockface::buildScanJson()
{
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) {
    return "{\"scanning\":true,\"networks\":[]}";
  }
  if (n < 0) {
    WifiRadio::Guard radio;
    WiFi.scanNetworks(true);
    return "{\"scanning\":true,\"networks\":[]}";
  }

  std::vector<ScannedNetwork> uniqueNets;
  uniqueNets.reserve(n);

  for (int i = 0; i < n; ++i) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) {
      continue;
    }
    int32_t rssi = WiFi.RSSI(i);
    bool secure = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);

    auto existing = std::find_if(uniqueNets.begin(), uniqueNets.end(),
      [&ssid](const ScannedNetwork &item) { return item.ssid == ssid; });

    if (existing != uniqueNets.end()) {
      if (rssi > existing->rssi) {
        existing->rssi = rssi;
        existing->secure = secure;
      }
    } else {
      uniqueNets.push_back({ssid, rssi, secure});
    }
  }

  std::sort(uniqueNets.begin(), uniqueNets.end(),
    [](const ScannedNetwork &a, const ScannedNetwork &b) { return a.rssi > b.rssi; });

  String json = "{\"scanning\":false,\"networks\":[";
  for (size_t i = 0; i < uniqueNets.size(); ++i) {
    if (i > 0) {
      json += ',';
    }
    json += "{\"ssid\":\"";
    json += escapeJson(uniqueNets[i].ssid);
    json += "\",\"rssi\":";
    json += String(uniqueNets[i].rssi);
    json += ",\"secure\":";
    json += uniqueNets[i].secure ? "true" : "false";
    json += "}";
  }
  json += "]}";
  return json;
}
