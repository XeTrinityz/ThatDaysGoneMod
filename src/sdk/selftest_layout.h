#pragma once

#include "sdk/ue.h"

#include <string>

// The selftest checks of the engine layout offsets against live objects.
namespace tdgm::sdk::selftest_layout {

const char* PassFail(bool ok);
std::string PropertyClassName(const ue::UProperty* property);

// Each logs a line per offset and returns how many checks failed.
int CheckObject();
int CheckStruct();
int CheckProperties();
int CheckFunction();

}
