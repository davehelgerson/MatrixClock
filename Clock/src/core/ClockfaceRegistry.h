#ifndef CLOCKFACE_REGISTRY_H
#define CLOCKFACE_REGISTRY_H

#include <stdint.h>

/**
 * Single source of truth for clockface ordering, counts, and default menu labels.
 * Keep ClockApp::initClockfaces() aligned with FaceIndex below.
 */
namespace ClockfaceRegistry {

enum FaceIndex : int {
  FACE_MARIO         = 0,
  FACE_PACMAN        = 1,
  FACE_POKEDEX       = 2,
  FACE_MAPLE         = 3,
  FACE_MESSAGES      = 4,
  FACE_STARS         = 5,
  FACE_PIPES         = 6,
  FACE_ANALOG        = 7,
  FACE_MATRIX        = 8,
  FACE_INVADERS      = 9,
  FACE_JOKE          = 10,
  FACE_HOURGLASS     = 11,
  FACE_AQUARIUM      = 12,
  FACE_HAUNTED_HOUSE = 13,
  FACE_CHRISTMAS     = 14,
  FACE_SNOOPY        = 15,
  FACE_DAYS_UNTIL    = 16,
  FACE_DANDYS_WORLD  = 17,
  FACE_MAGIC8        = 18,
  FACE_SETTINGS      = 19,
  COUNT              = 20
};

static constexpr int MESSAGES_INDEX   = FACE_MESSAGES;
static constexpr int JOKE_INDEX       = FACE_JOKE;
static constexpr int DAYS_UNTIL_INDEX = FACE_DAYS_UNTIL;
static constexpr int SETTINGS_INDEX   = FACE_SETTINGS;
static constexpr int SELECTABLE_COUNT = FACE_SETTINGS; // All faces except always-on Settings

// Historical layouts for WifiConfig::migrateFaceIndicesIfNeeded(). These
// describe saved preferences from older firmware and must NEVER change when
// faces are added: unlike SETTINGS_INDEX / SELECTABLE_COUNT, they are not the
// current layout.
static constexpr int SCHEMA_V1_SETTINGS_INDEX = 15; // Settings index in face schema v1

static_assert(COUNT <= 32, "Enabled faces mask supports up to 32 faces");

inline const char *defaultLabel(int index)
{
  static const char *const LABELS[COUNT] = {
    "Mario",
    "Pacman",
    "Pokedex",
    "Maple",
    "Messages",
    "Stars",
    "Pipes",
    "Analog",
    "Matrix",
    "Invaders",
    "Joke",
    "Hourglass",
    "Aquarium",
    "Haunted House",
    "Christmas",
    "Snoopy",
    "Days Until",
    "Dandy's World",
    "Magic 8 Ball",
    "Settings"
  };
  return (index >= 0 && index < COUNT) ? LABELS[index] : "";
}

}  // namespace ClockfaceRegistry

#endif
