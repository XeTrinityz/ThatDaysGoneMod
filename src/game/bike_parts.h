#pragma once

#include "game/readout.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Bike parts and paints as the camp mechanics sell them. Everything here is free, needs no trust and saves for good.
namespace tdgm::game::bike_parts {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingParts();
const char* MissingPaints();
const char* MissingReset();

// The Parts list filter. Stats are slots where a part changes speed, durability or the like.
enum class Show : std::uint8_t { All, Stats, Looks };
// The Paint list filter.
enum class Paints : std::uint8_t { All, Paint, Frame, Decals };

struct Row {
    std::string key;
    std::string label;
    // Fitted, Owned or Locked.
    std::string value;
    std::string slot;
};

// Game thread. Every part the mechanics sell, grouped by slot. Empty before the save is loaded.
std::vector<Row> Rows(Show show);

// Display names of the paint finishes. PaintRows takes an index into this list.
std::span<const std::string_view> Finishes();

// Game thread. Every paint, frame paint and tank decal the mechanics sell. Paint comes in one finish at a time. A
// paint with no finish, such as Standard, shows under every finish. Empty before the save is loaded.
std::vector<Row> PaintRows(Paints show, std::size_t finish);

// Game thread. Owns and fits the part, or unlocks and applies the paint. Null when it did, else why not.
const char* Fit(std::string_view key);

struct Upgrade {
    // Why nothing was fitted, or null.
    const char* failure = nullptr;
    // Parts newly fitted. Slots that already had their best part are not counted.
    int fitted = 0;
};

// Game thread. For every slot where a part changes a stat, owns and fits the part that needs the most trust, the
// dearest on a tie. Looks only slots and paint are left alone. Logs every part.
Upgrade MaxBike();

// Game thread. Fits the stock parts and the standard paint again. Null when it did, else why not.
const char* ResetBike();

struct Unlock {
    const char* failure = nullptr;
    int added = 0;
};

// Game thread. Owns every part, or unlocks every paint, the mechanics sell. Nothing is fitted.
Unlock UnlockAllParts();
Unlock UnlockAllPaints();

// Game thread. Owned out of all the mechanics sell, for the unlock rows.
std::optional<readout::Value> OwnedParts();
std::optional<readout::Value> UnlockedPaints();

}
