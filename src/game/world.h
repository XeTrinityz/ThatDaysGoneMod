#pragma once

#include <optional>

namespace tdgm::game::world {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingTime();
const char* MissingTimeSpeed();
const char* MissingGameSpeed();
const char* MissingDaysGone();
const char* MissingSyncClock();

// Game thread. Each returns false or empty when it could not act, for example before the world is loaded.
std::optional<int> Hour();
bool SetHour(int hour);
// hours runs from 0 to 24 with the minutes as a fraction. canAdvanceDay adds a day when hours is earlier than the
// clock, as the game's own clock does at midnight.
bool SetTimeOfDay(float hours, bool canAdvanceDay);
// scale multiplies the game's own clock speed, so 1 puts it back.
bool SetTimeSpeed(float scale);
// Stops the clock. Off lets it run again at the time speed set above.
bool SetClockFrozen(bool frozen);
bool SetGameSpeed(float dilation);
// The day count on the pause menu. Setting it keeps the time of day. It is saved with the game.
std::optional<int> DaysGone();
bool SetDaysGone(int days);

}
