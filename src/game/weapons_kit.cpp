#include "game/weapons_kit.h"

#include "game/session.h"
#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

namespace tdgm::game::weapons_kit {

namespace names = sdk::names;
using sdk::ue::UObject;

sdk::ue::UClass* WeaponClass()
{
    return sdk::reflect::FindClass(names::kBendWeapon);
}

bool Has(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool Call(UObject* object, std::string_view function)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params);
}

bool Ask(UObject* object, std::string_view function)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) && params.GetBool(names::kReturnValue) == true;
}

bool HasInHand()
{
    return Has(names::kBendPawn, names::kGetEquippedItemCurrentlyInHand) && Has(names::kBendWeapon, names::kIsGun);
}

UObject* WeaponInHand()
{
    UObject* item = sdk::call::CallGetter(session::Pawn(), names::kGetEquippedItemCurrentlyInHand);
    return item && sdk::reflect::IsA(item, WeaponClass()) ? item : nullptr;
}

UObject* GunInHand()
{
    UObject* weapon = WeaponInHand();
    return weapon && Ask(weapon, names::kIsGun) ? weapon : nullptr;
}

}
