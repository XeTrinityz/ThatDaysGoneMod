#include "game/map_reveal.h"

#include "xt/core/log.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "xt/features/game.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>

namespace tdgm::game::map_reveal {
namespace {

namespace names = sdk::names;
using sdk::ue::FVector;
using sdk::ue::UObject;

// The fog is a square grid a few hundred pixels a side. A size outside this is a bad read.
constexpr int kMinRows = 16;
constexpr int kMaxRows = 4096;
// Each pixel is one call, so the work is spread over frames to keep them smooth.
constexpr int kPixelsPerFrame = 16384;

struct Grid {
    int columns;
    int rows;
};

struct Job {
    UObject* fog;
    Grid grid;
    int next;
};

// Game thread only.
UObject* fogActor = nullptr;
std::optional<Job> job;

UObject* Fog()
{
    if (!sdk::engine::IsLive(fogActor)) {
        fogActor = sdk::reflect::FindInstance(sdk::reflect::FindClass(names::kFogOfWar));
    }
    return fogActor;
}

// The pixel the game fills for the far corner of the world. The game squeezes the world into part of the grid across,
// so this gives both the columns it uses and the rows.
std::optional<Grid> GridOf(UObject* fog)
{
    sdk::ue::UClass* type = sdk::ue::ClassOf(fog);
    const std::array corner{names::kWorldSectorsMax};
    const auto cornerAt = sdk::reflect::PathOffset(type, corner, names::kStructProperty);
    sdk::call::Params params(sdk::reflect::FindFunction(type, names::kWorldLocationToPixel));
    const sdk::ue::UProperty* result = sdk::reflect::FindProperty(params.Function(), names::kReturnValue);
    std::array<float, 2> pixel{};
    // The return value is a 2D vector, which Params has no getter for, so it is read at its reflected offset.
    const std::int32_t resultAt = result ? sdk::ue::OffsetOf(result) : -1;
    const std::int32_t pixelSize = static_cast<std::int32_t>(sizeof(pixel));
    if (!cornerAt || resultAt < 0 || sdk::ue::ElementSizeOf(result) != pixelSize ||
        resultAt + pixelSize > sdk::ue::ParmsSizeOf(params.Function()) ||
        !params.SetVector(names::kInWorldLocation, sdk::ue::Read<FVector>(fog, *cornerAt)) ||
        !sdk::call::Invoke(fog, params)) {
        return std::nullopt;
    }
    std::memcpy(pixel.data(), static_cast<const std::byte*>(params.Data()) + resultAt, sizeof(pixel));
    if (!std::isfinite(pixel[0]) || !std::isfinite(pixel[1])) {
        return std::nullopt;
    }
    const int rows = static_cast<int>(std::lround(pixel[1]));
    const int columns = std::min(rows, static_cast<int>(std::floor(pixel[0])) + 1);
    if (rows < kMinRows || rows > kMaxRows || columns < 1) {
        xt::log::Warn("map reveal: fog grid {:.0f} by {:.0f} is not usable", pixel[0], pixel[1]);
        return std::nullopt;
    }
    return Grid{columns, rows};
}

void Step()
{
    if (!job) {
        return;
    }
    if (Fog() != job->fog) {
        xt::log::Warn("map reveal: the fog went away at pixel {}, stopped", job->next);
        job.reset();
        return;
    }
    sdk::ue::UClass* type = sdk::ue::ClassOf(job->fog);
    sdk::call::Params fill(sdk::reflect::FindFunction(type, names::kFillPixel));
    const int total = job->grid.columns * job->grid.rows;
    const int end = std::min(total, job->next + kPixelsPerFrame);
    for (int i = job->next; i < end; ++i) {
        const bool ready = fill.SetInt(names::kVectorX, i % job->grid.columns) &&
                           fill.SetInt(names::kVectorY, i / job->grid.columns);
        if (!ready || !sdk::call::Invoke(job->fog, fill)) {
            xt::log::Warn("map reveal: FillPixel failed at pixel {}, stopped", i);
            job.reset();
            return;
        }
    }
    job->next = end;
    if (end < total) {
        xt::game::Post(Step);
        return;
    }
    // The map shows a texture made from the fog data. This brings it up to date now rather than at the next update.
    sdk::call::Params copy(sdk::reflect::FindFunction(type, names::kCopyDataToTexture));
    const bool copied = sdk::call::Invoke(job->fog, copy);
    xt::log::Info("map reveal: filled {} by {} fog pixels, texture {}", job->grid.columns, job->grid.rows,
                    copied ? "updated" : "not updated");
    job.reset();
}

}

const char* Missing()
{
    sdk::ue::UClass* type = sdk::reflect::FindClass(names::kFogOfWar);
    const bool found = sdk::reflect::FindFunction(type, names::kFillPixel) &&
                       sdk::reflect::FindFunction(type, names::kWorldLocationToPixel) &&
                       sdk::reflect::FindFunction(type, names::kCopyDataToTexture) &&
                       sdk::reflect::FindProperty(type, names::kWorldSectorsMax);
    return found ? nullptr : "Needs FogOfWar.FillPixel. Not found in this game build.";
}

const char* Reveal()
{
    if (job) {
        return "Already revealing.";
    }
    UObject* fog = Fog();
    if (!fog) {
        return "Map not loaded yet.";
    }
    const auto grid = GridOf(fog);
    if (!grid) {
        return "Fog size not found.";
    }
    xt::log::Info("map reveal: {} on a {} by {} grid", sdk::engine::ObjectName(fog), grid->columns, grid->rows);
    job = Job{fog, *grid, 0};
    Step();
    return nullptr;
}

}
