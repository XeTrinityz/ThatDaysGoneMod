#pragma once

#include "sdk/ue.h"

#include <string_view>

// Game thread helpers shared by the weapon files.
namespace tdgm::game::weapons_kit {

sdk::ue::UClass* WeaponClass();

// True when the class has the function in this game build.
bool Has(std::string_view className, std::string_view function);

// Calls a function that takes nothing. Ask also wants a true return value.
bool Call(sdk::ue::UObject* object, std::string_view function);
bool Ask(sdk::ue::UObject* object, std::string_view function);

// True when the functions behind WeaponInHand and GunInHand exist.
bool HasInHand();

// The player's weapon in hand, or null.
sdk::ue::UObject* WeaponInHand();
// The same, but only when it is a gun.
sdk::ue::UObject* GunInHand();

}
