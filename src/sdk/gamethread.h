#pragma once

// Where the kit's ticks and jobs run in Days Gone. ProcessEvent runs on the game thread many times a frame, and its
// detour hands each call on the game thread to xt::ticker::Tick.
namespace tdgm::sdk::gamethread {

// Finds GGameThreadId and hooks ProcessEvent. Call after the selftest, which checks the ProcessEvent pattern against
// the vtable. Nothing is hooked when that check did not pass.
bool Install();

// True on the engine's game thread. False on every thread until PreInit has set GGameThreadId.
bool IsGameThread();

}
