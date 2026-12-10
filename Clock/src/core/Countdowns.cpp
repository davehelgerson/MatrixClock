#include "Countdowns.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

namespace {

struct Holiday {
  int month;
  int day;
  const char *name;
};

const Holiday DEFAULT_HOLIDAYS[] = {
  { 1,  1, "New Year's Day"},
  { 2, 14, "Valentine's Day"},
  { 3, 17, "St. Patrick's Day"},
  { 4, 22, "Earth Day"},
  { 5,  5, "Cinco de Mayo"},
  { 6,  5, "World Environment Day"},
  { 7,  4, "Independence Day"},
  {10, 31, "Halloween"},
  {12, 25, "Christmas Day"},
};
const size_t DEFAULT_HOLIDAY_COUNT = sizeof(DEFAULT_HOLIDAYS) / sizeof(DEFAULT_HOLIDAYS[0]);

// Longest saved line, so parse() can copy one onto the stack.
const size_t MAX_LINE_LEN = 128;

int32_t occurrenceDay(int year, int month, int day)
{
  if (month == 2 && day == 29 && !Countdowns::isLeapYear(year)) {
    day = 28;
  }
  Countdowns::Date date = {year, month, day};
  return Countdowns::dayNumber(date);
}

bool parseLine(const char *text, size_t len, Countdowns::Event &event)
{
  char line[MAX_LINE_LEN];
  if (len >= sizeof(line)) {
    len = sizeof(line) - 1;  // only the name (the last field) can be this long
  }
  memcpy(line, text, len);
  line[len] = '\0';
  while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == ' ')) {
    line[--len] = '\0';
  }

  // Four '|' separators; the name is everything after the last one.
  char *fields[5];
  fields[0] = line;
  for (int i = 1; i < 5; ++i) {
    char *bar = strchr(fields[i - 1], '|');
    if (!bar) {
      return false;
    }
    *bar = '\0';
    fields[i] = bar + 1;
  }

  int year = 0, month = 0, day = 0;
  char extra = 0;
  if (sscanf(fields[0], "%d-%d-%d%c", &year, &month, &day, &extra) != 3) {
    return false;
  }
  Countdowns::Date date = {year, month, day};
  if (!Countdowns::isValidDate(date)) {
    return false;
  }

  Countdowns::setName(event, fields[4]);
  if (event.name[0] == '\0') {
    return false;
  }
  event.date = date;
  event.everyYear = (fields[1][0] == '1');
  event.active = (fields[2][0] == '1');

  // Anything but a non-negative number means "always".
  event.showDaysBefore = Countdowns::SHOW_ALWAYS;
  if (fields[3][0] != '\0') {
    char *end = nullptr;
    long before = strtol(fields[3], &end, 10);
    if (end != fields[3] && *end == '\0' && before >= 0) {
      if (before > Countdowns::MAX_SHOW_DAYS_BEFORE) {
        before = Countdowns::MAX_SHOW_DAYS_BEFORE;
      }
      event.showDaysBefore = static_cast<int16_t>(before);
    }
  }
  return true;
}

}  // namespace

namespace Countdowns {

bool isLeapYear(int year)
{
  return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int daysInMonth(int year, int month)
{
  static const uint8_t DAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) {
    return 0;
  }
  return (month == 2 && isLeapYear(year)) ? 29 : DAYS[month - 1];
}

bool isValidDate(const Date &date)
{
  return date.year >= 1 && date.year <= 9999 &&
         date.month >= 1 && date.month <= 12 &&
         date.day >= 1 && date.day <= daysInMonth(date.year, date.month);
}

bool isKnownDate(const Date &today)
{
  return isValidDate(today) && today.year >= MIN_KNOWN_YEAR;
}

int32_t dayNumber(const Date &date)
{
  // Howard Hinnant's days_from_civil.
  const int y = date.year - (date.month <= 2 ? 1 : 0);
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned mp = static_cast<unsigned>(date.month > 2 ? date.month - 3 : date.month + 9);
  const unsigned doy = (153 * mp + 2) / 5 + static_cast<unsigned>(date.day) - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return static_cast<int32_t>(era) * 146097 + static_cast<int32_t>(doe) - 719468;
}

int32_t daysUntil(const Event &event, const Date &today)
{
  const int32_t todayNum = dayNumber(today);
  if (!event.everyYear) {
    return dayNumber(event.date) - todayNum;
  }
  int32_t next = occurrenceDay(today.year, event.date.month, event.date.day);
  if (next < todayNum) {
    next = occurrenceDay(today.year + 1, event.date.month, event.date.day);
  }
  return next - todayNum;
}

bool isPast(const Event &event, const Date &today)
{
  return !event.everyYear && daysUntil(event, today) < 0;
}

bool isShowing(const Event &event, const Date &today)
{
  if (!event.active) {
    return false;
  }
  const int32_t days = daysUntil(event, today);
  if (days < 0) {
    return false;
  }
  return event.showDaysBefore == SHOW_ALWAYS || days <= event.showDaysBefore;
}

bool anyShowing(const Event *events, size_t count, const Date &today)
{
  const bool known = isKnownDate(today);
  for (size_t i = 0; i < count; ++i) {
    if (known ? isShowing(events[i], today) : events[i].active) {
      return true;
    }
  }
  return false;
}

size_t showingOrder(const Event *events, size_t count, const Date &today, uint8_t *order)
{
  int32_t days[MAX_EVENTS];
  size_t n = 0;
  for (size_t i = 0; i < count && i < MAX_EVENTS; ++i) {
    if (isShowing(events[i], today)) {
      days[i] = daysUntil(events[i], today);
      order[n++] = static_cast<uint8_t>(i);
    }
  }
  std::stable_sort(order, order + n, [&days](uint8_t a, uint8_t b) { return days[a] < days[b]; });
  return n;
}

bool deactivatePast(Event *events, size_t count, const Date &today)
{
  if (!isKnownDate(today)) {
    return false;
  }
  bool changed = false;
  for (size_t i = 0; i < count; ++i) {
    if (events[i].active && isPast(events[i], today)) {
      events[i].active = false;
      changed = true;
    }
  }
  return changed;
}

void formatCount(int32_t days, char *buf, size_t len)
{
  if (days == 0) {
    snprintf(buf, len, "Today!");
  } else if (days == 1) {
    snprintf(buf, len, "Tomorrow!");
  } else {
    snprintf(buf, len, "%ld days", static_cast<long>(days));
  }
}

void setName(Event &event, const char *name)
{
  size_t n = 0;
  if (name) {
    while (*name == ' ') {
      ++name;
    }
    for (; *name && n < MAX_NAME_LEN; ++name) {
      const unsigned char c = static_cast<unsigned char>(*name);
      if (c < 0x20 || c > 0x7E) {
        continue;  // the matrix fonts are ASCII; callers convert smart quotes first
      }
      event.name[n++] = (c == '|') ? '/' : static_cast<char>(c);
    }
  }
  while (n > 0 && event.name[n - 1] == ' ') {
    --n;
  }
  event.name[n] = '\0';
}

size_t parse(const char *text, Event *out, size_t maxEvents)
{
  size_t n = 0;
  const char *p = text;
  while (p && *p && n < maxEvents) {
    const char *end = strchr(p, '\n');
    const size_t len = end ? static_cast<size_t>(end - p) : strlen(p);
    if (parseLine(p, len, out[n])) {
      ++n;
    }
    p = end ? end + 1 : nullptr;
  }
  return n;
}

bool serialize(const Event *events, size_t count, char *buf, size_t bufLen)
{
  if (!buf || bufLen == 0) {
    return false;
  }
  size_t used = 0;
  buf[0] = '\0';
  for (size_t i = 0; i < count; ++i) {
    const Event &e = events[i];
    char before[8] = "";
    if (e.showDaysBefore != SHOW_ALWAYS) {
      snprintf(before, sizeof(before), "%d", static_cast<int>(e.showDaysBefore));
    }
    const int written = snprintf(buf + used, bufLen - used, "%s%04d-%02d-%02d|%d|%d|%s|%s",
                                 (i > 0) ? "\n" : "", e.date.year, e.date.month, e.date.day,
                                 e.everyYear ? 1 : 0, e.active ? 1 : 0, before, e.name);
    if (written < 0 || static_cast<size_t>(written) >= bufLen - used) {
      buf[0] = '\0';
      return false;
    }
    used += static_cast<size_t>(written);
  }
  return true;
}

size_t defaults(Event *out, size_t maxEvents, int year)
{
  if (year < 1 || year > 9999) {
    year = 2000;
  }
  size_t n = 0;
  for (size_t i = 0; i < DEFAULT_HOLIDAY_COUNT && n < maxEvents; ++i) {
    Event &e = out[n++];
    setName(e, DEFAULT_HOLIDAYS[i].name);
    e.date.year = year;
    e.date.month = DEFAULT_HOLIDAYS[i].month;
    e.date.day = DEFAULT_HOLIDAYS[i].day;
    e.everyYear = true;
    e.active = true;
    e.showDaysBefore = SHOW_ALWAYS;
  }
  return n;
}

}  // namespace Countdowns
