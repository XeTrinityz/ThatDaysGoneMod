#include "start.h"

#include "game/session.h"
#include "pages/locks.h"
#include "sdk/engine.h"
#include "sdk/gamethread.h"
#include "sdk/selftest.h"
#include "xt/core/guard.h"
#include "xt/core/log.h"

#include <chrono>
#include <thread>
#include <windows.h>

namespace tdgm::start
{
    namespace
    {
        // PE timestamp of the DaysGone.exe this build was made for.
        constexpr DWORD TargetTimestamp = 0x68754D46;
        // How long to wait for GameEngine, one poll a second.
        constexpr int EnginePolls = 180;

        void LogGameBuild()
        {
            const auto* base = reinterpret_cast<const BYTE*>(GetModuleHandleW(nullptr));
            const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
            const DWORD timestamp = nt->FileHeader.TimeDateStamp;
            if (timestamp == TargetTimestamp)
                xt::log::Info("game build 0x{:08X} match", timestamp);
            else
                xt::log::Warn("game build 0x{:08X} mismatch, made for 0x{:08X}", timestamp, TargetTimestamp);
        }
    }

    void Start()
    {
        LogGameBuild();
        // The selftest needs every native class registered, which is done once GameEngine exists.
        if (sdk::engine::Init())
        {
            for (int poll = 0; poll < EnginePolls; ++poll)
            {
                bool started = false;
                if (!xt::guard::Run("engine wait", [&started] { started = sdk::selftest::EngineStarted(); }) ||
                    started)
                    break;
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
        }

        bool passed = false;
        xt::guard::Run("selftest", [&passed] { passed = sdk::selftest::Run(); });
        // Only now has ProcessEvent been checked against the vtable, so a wrong address is never hooked.
        const bool hooked = sdk::gamethread::Install();
        game::session::SetEngineFailed(!passed || !hooked);
    }

    void Refresh(bool)
    {
        game::session::Tick();
        pages::locks::Refresh();
    }
}
