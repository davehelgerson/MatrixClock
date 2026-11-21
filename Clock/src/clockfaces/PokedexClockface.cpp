#include "PokedexClockface.h"
#include "ClockfaceCommon.h"
#include "../assets/assets.h"
#include "../fonts/PKMN_RBYGSC4pt7b.h"

namespace {
const uint16_t COLOR_LIGHT_GREEN = 0x754D;
const uint16_t COLOR_DARK_GREEN  = 0x0264;
const uint16_t COLOR_DARK_BLUE   = 0x016D;
const uint16_t COLOR_LIGHT_BLUE  = 0x24FE;
const uint16_t COLOR_LIGHT_BLACK = 0x10C4;

const uint16_t* const POKEMONS[] PROGMEM = {
  pokemon1, pokemon2, pokemon3, pokemon4, pokemon5, pokemon6, pokemon7
};
const size_t POKEMON_COUNT = sizeof(POKEMONS) / sizeof(POKEMONS[0]);
}  // namespace

PokedexClockface::PokedexClockface(Adafruit_GFX* display)
    : _display(display)
{
}

void PokedexClockface::setup(CWDateTime *dateTime)
{
  _dateTime = dateTime;
  randomSeed(esp_random());
  _lastHour = -1;
  _lastMinute = -1;
  _lastWeekday = -1;

  if (!_display || !_dateTime) return;

  _display->fillRect(0, 0, 64, 64, 0x0000);
  _display->drawRGBBitmap(0, 0, POKEDEX_BG, 64, 64);
  _display->setTextSize(1);
  _display->setFont(&PKMN_RBYGSC4pt7b);

  TimeSnapshot snap = _dateTime->snapshot();
  refreshTime(snap);
  _lastWeekday = static_cast<int8_t>(snap.weekday);
  refreshDate(static_cast<uint8_t>(_lastWeekday), COLOR_DARK_BLUE);
  updatePokemon();
  updateLoadingBar(static_cast<uint8_t>(snap.second), true);
  _lastSecond = static_cast<int8_t>(snap.second);
}

void PokedexClockface::teardown()
{
  _lastSecond = -1;
  _lastHour = -1;
  _lastMinute = -1;
  _lastWeekday = -1;
  if (_display) {
    _display->fillRect(0, 0, 64, 64, 0x0000);
  }
}

void PokedexClockface::update()
{
  if (!_display || !_dateTime) return;

  // Drive off the clock's second (snapshot() is cached and cheap) rather than
  // a millis() interval, so updates track the displayed time without drift.
  TimeSnapshot snap = _dateTime->snapshot();
  if (snap.second != _lastSecond) {
    // A minute rollover is detected by the second wrapping, so the bar still
    // resets if second 0 itself is skipped (e.g. by an RTC resync).
    bool newMinute = (snap.second < _lastSecond);
    _lastSecond = static_cast<int8_t>(snap.second);

    if (snap.hour != _lastHour || snap.minute != _lastMinute) {
      refreshTime(snap);
    }
    updatePokemon();

    // Track the weekday directly so midnight rollovers never miss even if second 0 is skipped.
    int8_t wd = static_cast<int8_t>(snap.weekday);
    if (wd != _lastWeekday) {
      if (_lastWeekday >= 0) {
        refreshDate(static_cast<uint8_t>(_lastWeekday), COLOR_LIGHT_BLUE);
      }
      refreshDate(static_cast<uint8_t>(wd), COLOR_DARK_BLUE);
      _lastWeekday = wd;
    }

    updateLoadingBar(static_cast<uint8_t>(snap.second), newMinute);

    uint16_t color = static_cast<uint16_t>(random(1, 0x10000));
    _display->fillRect(5, 4, 2, 4, color);
    _display->fillRect(4, 5, 4, 2, color);
  }
}

void PokedexClockface::updatePokemon()
{
  if (!_display) return;
  _display->drawRGBBitmap(8, 21, POKEMONS[random(POKEMON_COUNT)], 16, 16);
}

void PokedexClockface::refreshTime(const TimeSnapshot &snap)
{
  if (!_display) return;
  _lastHour = static_cast<int8_t>(snap.hour);
  _lastMinute = static_cast<int8_t>(snap.minute);
  _display->fillRect(35, 17, 26, 14, COLOR_LIGHT_BLACK);
  drawClockNumber(_display, static_cast<uint8_t>(snap.hour), 36, 17, 0xFFFF);
  drawClockNumber(_display, static_cast<uint8_t>(snap.minute), 49, 24, 0xFFFF);
}

void PokedexClockface::refreshDate(uint8_t weekday, uint16_t color)
{
  if (!_display || weekday > 6) return;
  uint8_t x = 36 + ((weekday > 3 ? (weekday - 4) : weekday) * 6);
  uint8_t y = 35 + (weekday > 3 ? 5 : 0);
  _display->fillRect(x, y, 5, 4, color);
}

void PokedexClockface::updateLoadingBar(uint8_t seconds, bool resetBar)
{
  if (!_display) return;
  if (resetBar) {
    _display->fillRect(9, 53, 11, 5, COLOR_LIGHT_GREEN);
  }
  if (seconds > 0) {
    _display->fillRect(9, 53, ((10 * seconds) / 59) + 1, 5, COLOR_DARK_GREEN);
  }
}
