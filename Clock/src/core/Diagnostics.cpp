#include "Diagnostics.h"
#include <Preferences.h>
#include <esp_attr.h>
#include <esp_rom_sys.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <esp_timer.h>

namespace {
const char *PREF_NAMESPACE = "diag";
const char *KEY_COUNT      = "count";
const char *KEY_REASON     = "reason";
const char *KEY_UPTIME     = "uptime";
const char *KEY_FREE       = "free";
const char *KEY_MIN_FREE   = "minFree";
const char *KEY_BLOCK      = "block";
const char *KEY_WHEN       = "when";

const uint32_t SNAPSHOT_MAGIC = 0x4D434447UL;
const uint8_t  MAX_TASKS = 4;

struct Snapshot {
  uint32_t magic;
  uint32_t uptimeSec;
  uint32_t freeHeap;
  uint32_t minFreeHeap;
  uint32_t largestBlock;
};

// Not cleared by panic/watchdog/software resets: after a crash it still holds
// the last heartbeat of the run that crashed. Garbage after power-on, hence the magic.
RTC_NOINIT_ATTR Snapshot s_snapshot;

esp_reset_reason_t s_bootReason = ESP_RST_UNKNOWN;
// IDF 4.4 reports a reset sent over USB (uploading, or a serial monitor
// opening) as ESP_RST_UNKNOWN; the ROM's own reason tells it apart.
bool s_bootFromUsb = false;
TaskHandle_t s_tasks[MAX_TASKS] = {nullptr};
uint8_t s_taskCount = 0;

const char *reasonName(esp_reset_reason_t reason)
{
  switch (reason) {
    case ESP_RST_POWERON:   return "power-on";
    case ESP_RST_EXT:       return "external reset";
    case ESP_RST_SW:        return "software restart";
    case ESP_RST_PANIC:     return "crash (panic)";
    case ESP_RST_INT_WDT:   return "interrupt watchdog";
    case ESP_RST_TASK_WDT:  return "task watchdog";
    case ESP_RST_WDT:       return "other watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake";
    case ESP_RST_BROWNOUT:  return "brownout (supply voltage dip)";
    case ESP_RST_SDIO:      return "SDIO";
    default:                return "unknown";
  }
}

bool isAbnormal(esp_reset_reason_t reason)
{
  switch (reason) {
    case ESP_RST_PANIC:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
    case ESP_RST_BROWNOUT:
      return true;
    default:
      return false;
  }
}

// Preferences logs an error when removing a key that isn't there.
void removeKey(Preferences &prefs, const char *key)
{
  if (prefs.isKey(key)) {
    prefs.remove(key);
  }
}
}  // namespace

void Diagnostics::recordBoot()
{
  s_bootReason = esp_reset_reason();
  if (s_bootReason == ESP_RST_UNKNOWN) {
    soc_reset_reason_t rom = esp_rom_get_reset_reason(0);
    s_bootFromUsb = (rom == RESET_REASON_CORE_USB_UART || rom == RESET_REASON_CORE_USB_JTAG);
  }
  Serial.printf("Reset reason: %s\n",
                s_bootFromUsb ? "reset over USB" : reasonName(s_bootReason));

  if (isAbnormal(s_bootReason)) {
    const bool haveSnapshot = (s_snapshot.magic == SNAPSHOT_MAGIC);
    Snapshot last = haveSnapshot ? s_snapshot : Snapshot{};
    Preferences prefs;
    if (prefs.begin(PREF_NAMESPACE, false)) {
      prefs.putUInt(KEY_COUNT, prefs.getUInt(KEY_COUNT, 0) + 1);
      prefs.putUChar(KEY_REASON, static_cast<uint8_t>(s_bootReason));
      if (haveSnapshot) {
        prefs.putUInt(KEY_UPTIME, last.uptimeSec);
        prefs.putUInt(KEY_FREE, last.freeHeap);
        prefs.putUInt(KEY_MIN_FREE, last.minFreeHeap);
        prefs.putUInt(KEY_BLOCK, last.largestBlock);
      } else {
        // RTC memory didn't survive (e.g. a deep brownout): report "unknown"
        // rather than the previous restart's figures or zeros.
        removeKey(prefs, KEY_UPTIME);
        removeKey(prefs, KEY_FREE);
        removeKey(prefs, KEY_MIN_FREE);
        removeKey(prefs, KEY_BLOCK);
      }
      // Set by stampUnexpectedRestart() once the time is known; until then
      // (or if this run crashes first) the time of an older restart is wrong.
      removeKey(prefs, KEY_WHEN);
      prefs.end();
    }
    if (haveSnapshot) {
      Serial.printf("Previous run: up %lus, free heap %lu (min %lu, largest block %lu)\n",
                    (unsigned long)last.uptimeSec, (unsigned long)last.freeHeap,
                    (unsigned long)last.minFreeHeap, (unsigned long)last.largestBlock);
    }
  }

  s_snapshot = Snapshot{};
  s_snapshot.magic = SNAPSHOT_MAGIC;
  heartbeat();
}

void Diagnostics::heartbeat()
{
  s_snapshot.uptimeSec    = static_cast<uint32_t>(esp_timer_get_time() / 1000000LL);
  s_snapshot.freeHeap     = esp_get_free_heap_size();
  s_snapshot.minFreeHeap  = esp_get_minimum_free_heap_size();
  s_snapshot.largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
}

bool Diagnostics::restartedUnexpectedly()
{
  return isAbnormal(s_bootReason);
}

void Diagnostics::stampUnexpectedRestart(const char *localTime)
{
  if (!isAbnormal(s_bootReason) || !localTime || !localTime[0]) {
    return;
  }
  Preferences prefs;
  if (prefs.begin(PREF_NAMESPACE, false)) {
    prefs.putString(KEY_WHEN, localTime);
    prefs.end();
  }
}

bool Diagnostics::clearHistory()
{
  Preferences prefs;
  if (!prefs.begin(PREF_NAMESPACE, false)) {
    return false;
  }
  bool ok = prefs.clear();
  prefs.end();
  return ok;
}

void Diagnostics::watchTask(TaskHandle_t handle)
{
  if (handle && s_taskCount < MAX_TASKS) {
    s_tasks[s_taskCount++] = handle;
  }
}

String Diagnostics::toJson()
{
  heartbeat();

  String json;
  json.reserve(512);
  json += "{\"uptimeSec\":";
  json += (unsigned long)s_snapshot.uptimeSec;
  json += ",\"bootReason\":\"";
  json += s_bootFromUsb ? "reset over USB" : reasonName(s_bootReason);
  json += "\",\"heap\":{\"free\":";
  json += (unsigned long)s_snapshot.freeHeap;
  json += ",\"minFree\":";
  json += (unsigned long)s_snapshot.minFreeHeap;
  json += ",\"largestBlock\":";
  json += (unsigned long)s_snapshot.largestBlock;
  json += "},\"tasks\":[";
  for (uint8_t i = 0; i < s_taskCount; ++i) {
    if (i > 0) json += ",";
    json += "{\"name\":\"";
    json += pcTaskGetName(s_tasks[i]);
    json += "\",\"minFreeStackBytes\":";
    json += (unsigned long)uxTaskGetStackHighWaterMark(s_tasks[i]);
    json += "}";
  }
  json += "]";

  uint32_t count = 0;
  Preferences prefs;
  // Read-only open fails until the first abnormal reset creates the namespace.
  if (prefs.begin(PREF_NAMESPACE, true)) {
    count = prefs.getUInt(KEY_COUNT, 0);
    if (count > 0) {
      json += ",\"lastAbnormalReset\":{\"reason\":\"";
      json += reasonName(static_cast<esp_reset_reason_t>(prefs.getUChar(KEY_REASON, 0)));
      json += "\"";
      if (prefs.isKey(KEY_WHEN)) {
        // Written only by stampUnexpectedRestart() from formatDateTime():
        // letters, digits and punctuation that need no JSON escaping.
        json += ",\"when\":\"";
        json += prefs.getString(KEY_WHEN);
        json += "\"";
      }
      if (prefs.isKey(KEY_UPTIME)) {
        json += ",\"uptimeSec\":";
        json += (unsigned long)prefs.getUInt(KEY_UPTIME, 0);
        json += ",\"heapFree\":";
        json += (unsigned long)prefs.getUInt(KEY_FREE, 0);
        json += ",\"heapMinFree\":";
        json += (unsigned long)prefs.getUInt(KEY_MIN_FREE, 0);
        json += ",\"heapLargestBlock\":";
        json += (unsigned long)prefs.getUInt(KEY_BLOCK, 0);
      }
      json += "}";
    }
    prefs.end();
  }
  json += ",\"abnormalResets\":";
  json += (unsigned long)count;
  json += "}";
  return json;
}
