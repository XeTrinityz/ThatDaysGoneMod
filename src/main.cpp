#include <windows.h>

#include "pages/pages.h"
#include "start.h"
#include "xt/entry.h"

XT_MOD({
    .game = "Days Gone",
    .version = MOD_VERSION,
    .pages = &tdgm::pages::Add,
    .start = &tdgm::start::Start,
    .ticks = {.refresh = &tdgm::start::Refresh},
});
