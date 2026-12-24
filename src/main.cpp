#include <windows.h>

#include "pages/pages.h"
#include "start.h"
#include "xt/entry.h"

XT_MOD({
    .game = "Days Gone",
    .version = MOD_VERSION,
    .download = "https://www.nexusmods.com/daysgone/mods/1086",
    .pages = &tdgm::pages::Add,
    .start = &tdgm::start::Start,
    .ticks = {.frame = &tdgm::pages::Frame, .refresh = &tdgm::start::Refresh},
});
