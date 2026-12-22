#include "game/player_rescue.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

namespace tdgm::game::player_rescue {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

sdk::ue::UFunction* ForceKill()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendPawn), names::kForceKill);
}

}

const char* MissingKill()
{
    const bool found = ForceKill() &&
                       sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kActor), names::kCanBeDamaged);
    return found ? nullptr : "Needs BendPawn.ForceKill and Actor.bCanBeDamaged. Not found in this game build.";
}

bool KillDeacon()
{
    UObject* pawn = session::Pawn();
    if (!pawn) {
        return false;
    }
    // ForceKill returns early while the pawn cannot be damaged, which is how a grab kill gets stuck.
    sdk::reflect::WriteBool(pawn, names::kCanBeDamaged, true);
    sdk::call::Params params(ForceKill());
    if (!params.SetUObject(names::kKiller, pawn) || !params.SetBool(names::kForceRagdoll, true) ||
        !sdk::call::Invoke(pawn, params)) {
        return false;
    }
    xt::log::Info("killed Deacon on request");
    return true;
}

}
