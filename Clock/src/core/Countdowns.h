#ifndef COUNTDOWNS_H
#define COUNTDOWNS_H

#include <stddef.h>
#include <stdint.h>

/**
 * Events for the Days Until clockface: the date counting, which events show
 * on a given day, and the text format they are saved in.
 *
 * Plain C++ with no Arduino dependencies, so it can be tested on a computer.
 * Dates are local calendar dates: counts change at local midnight.
 */
namespace Countdowns {

const size_t  MAX_EVENTS           = 30;
const size_t  MAX_NAME_LEN         = 32;
const int16_t SHOW_ALWAYS          = -1;
const int16_t MAX_SHOW_DAYS_BEFORE = 999;
// The clock reads 2000 when it has neither its time chip nor WiFi time.
const int     MIN_KNOWN_YEAR       = 2024;
// Longest serialize() output, including the terminating NUL.
const size_t  MAX_SERIALIZED_LEN   = MAX_EVENTS * (MAX_NAME_LEN + 20) + 1;

struct Date {
  int year;
  int month;  // 1-12
  int day;    // 1-31
};

struct Event {
  char name[MAX_NAME_LEN + 1];  // printable ASCII, never contains '|'
  Date date;                    // for every-year events only the month and day count
  bool everyYear;
  bool active;
  int16_t showDaysBefore;       // SHOW_ALWAYS, or show only this many days ahead
};

bool isLeapYear(int year);
int daysInMonth(int year, int month);
bool isValidDate(const Date &date);
// True if `today` looks like a real current date rather than the clock's
// "time not set" fallback.
bool isKnownDate(const Date &today);
// Days since 1970-01-01 (negative before it).
int32_t dayNumber(const Date &date);

// Days from `today` to the event: to its date, or for an every-year event to
// its next occurrence (0 on the day). Negative only for a one-time event that
// has passed. Every-year events on Feb 29 fall on Feb 28 in common years.
int32_t daysUntil(const Event &event, const Date &today);
// A one-time event whose date is before today.
bool isPast(const Event &event, const Date &today);
// Active, not past, and within its show window.
bool isShowing(const Event &event, const Date &today);
// Whether Days Until has anything to show. If today's date isn't known, any
// active event counts, so the face stays reachable (it says it's waiting).
bool anyShowing(const Event *events, size_t count, const Date &today);
// Writes the indexes of the events showing today into `order`, soonest first
// (ties keep list order), and returns how many there are.
size_t showingOrder(const Event *events, size_t count, const Date &today, uint8_t *order);
// Unchecks Active on one-time events that have passed. Returns true if any
// changed. Does nothing unless `today` is a known date.
bool deactivatePast(Event *events, size_t count, const Date &today);

// The count part of an item: "Today!", "Tomorrow!" or "15 days".
void formatCount(int32_t days, char *buf, size_t len);

// Copies `name` into the event: printable ASCII only, '|' becomes '/', spaces
// trimmed, cut to MAX_NAME_LEN.
void setName(Event &event, const char *name);

// Saved format, one event per line: "YYYY-MM-DD|everyYear|active|daysBefore|name",
// e.g. "2026-12-25|1|1||Christmas Day" (empty daysBefore = always).
// Lines that don't parse are skipped; returns how many events were read.
size_t parse(const char *text, Event *out, size_t maxEvents);
// Returns false (and leaves `buf` empty) if the text doesn't fit.
bool serialize(const Event *events, size_t count, char *buf, size_t bufLen);

// The default holidays, dated in `year`.
size_t defaults(Event *out, size_t maxEvents, int year);

}  // namespace Countdowns

#endif
