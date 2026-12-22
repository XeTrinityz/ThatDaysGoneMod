#pragma once

#include "sdk/ue.h"

#include <cstdint>
#include <string>
#include <vector>

// The parts and paints the camp mechanics sell. Every mechanic's stock lists parts by GameplayTag, one list per slot.
// The item manager also holds parts no mechanic sells, such as a second nitrous, so only these count as real.
namespace tdgm::game::bike_parts_shop {

// The paint slot a skin goes on, in the order InventoryBikePartStorage.ApplyBikeSkin numbers them.
enum class Skin : std::uint8_t { None, Paint, Frame, Decal, Other };

struct Part {
    sdk::ue::FName tag;
    // The tag as text. Unique, so it is also the list key.
    std::string key;
    std::string label;
    // The mechanic slot it fits, as the menu heading.
    std::string heading;
    // Null for a paint the item manager has no item for.
    sdk::ue::UObject* item = nullptr;
    // The part's numeral, from the end of its tag (Item.BikePart.Nitrous.3) or a roman numeral ending its name.
    // -1 when it has none.
    std::int32_t number = -1;
    // The slot's place in the mechanic's list, for sorting.
    std::int32_t slot = 0;
    // The lowest camp trust tier any mechanic asks for it.
    std::uint8_t tier = 0;
    std::int32_t price = 0;
    // True when any part of its slot changes a bike stat, such as speed or durability.
    bool slotHasStats = false;
    Skin skin = Skin::None;
    // The paint's finish, as an index into names::kSkinFinishes. -1 for a part, and for a paint with none, such as
    // Standard.
    std::int8_t finish = -1;
};

// Null when everything the shop read needs exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread. Every part and paint of every mechanic, sorted by slot, then numeral, then trust tier, then name.
// Paints go by finish, then name. Read once per loaded save and kept. Null until the save and the mechanics are
// loaded.
const std::vector<Part>* Parts();

}
