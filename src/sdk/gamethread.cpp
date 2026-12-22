#include "sdk/gamethread.h"

#include "sdk/engine.h"
#include "sdk/offsets.h"
#include "xt/core/hooks.h"
#include "xt/core/log.h"
#include "xt/features/ticker.h"

#include <atomic>
#include <windows.h>

namespace tdgm::sdk::gamethread {
namespace {

engine::ProcessEventFn realProcessEvent = nullptr;

// The engine's GGameThreadId. Zero until PreInit sets it.
std::atomic<const DWORD*> engineGameThread = nullptr;

void ProcessEventDetour(ue::UObject* object, ue::UFunction* function, void* parms)
{
    xt::hooks::Guard guard;
    if (IsGameThread()) {
        xt::ticker::Tick();
    }
    realProcessEvent(object, function, parms);
}

}

bool Install()
{
    const auto* global = reinterpret_cast<const DWORD*>(engine::Resolve(offsets::kGGameThreadId).address);
    if (!global) {
        xt::log::Error("GGameThreadId MISSING, game features are off");
        return false;
    }
    engineGameThread.store(global, std::memory_order_relaxed);

    void* target = reinterpret_cast<void*>(engine::ProcessEvent());
    if (!target) {
        xt::log::Error("ProcessEvent MISSING or not checked, game features are off");
        return false;
    }
    return xt::hooks::Create("ProcessEvent", target, &ProcessEventDetour, &realProcessEvent);
}

bool IsGameThread()
{
    const DWORD* global = engineGameThread.load(std::memory_order_relaxed);
    if (!global) {
        return false;
    }
    const DWORD id = *static_cast<const volatile DWORD*>(global);
    return id != 0 && id == GetCurrentThreadId();
}

}
