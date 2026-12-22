#pragma once

namespace tdgm::sdk::selftest {

// True once a GameEngine instance exists, so every native class is registered.
bool EngineStarted();

// Writes the selftest block to the log. True when every check passed.
bool Run();

}
