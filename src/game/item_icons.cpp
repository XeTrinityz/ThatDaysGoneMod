#include "game/item_icons.h"

#include "xt/core/log.h"
#include "game/items_kit.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <chrono>
#include <d3d11.h>
#include <unordered_map>

namespace tdgm::game::item_icons {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// IconTexture can load the texture from disk on the game thread. A long list asks for many at once, so only this many
// are asked for in each window. The rest wait for the list's next refresh.
constexpr int kLoadsPerWindow = 12;
constexpr auto kWindow = std::chrono::milliseconds(100);
// A texture is ready a frame or two after it loads. An item still without a view after this many asks has no icon.
constexpr int kMaxTries = 40;

struct Slot {
    Picture picture;
    int tries = 0;
};

// Game thread only. Views are never released, so a handle given to the menu stays good for the run.
std::unordered_map<const UObject*, Slot> slots;
std::chrono::steady_clock::time_point windowStart;
int loadsInWindow = 0;

bool CanLoad()
{
    const auto now = std::chrono::steady_clock::now();
    if (now - windowStart >= kWindow) {
        windowStart = now;
        loadsInWindow = 0;
    }
    return loadsInWindow++ < kLoadsPerWindow;
}

float AspectOf(ID3D11ShaderResourceView* view)
{
    ID3D11Resource* resource = nullptr;
    view->GetResource(&resource);
    ID3D11Texture2D* texture = nullptr;
    float aspect = 1.0f;
    if (resource && SUCCEEDED(resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&texture)))) {
        D3D11_TEXTURE2D_DESC desc;
        texture->GetDesc(&desc);
        if (desc.Width > 0 && desc.Height > 0) {
            aspect = static_cast<float>(desc.Width) / static_cast<float>(desc.Height);
        }
        texture->Release();
    }
    if (resource) {
        resource->Release();
    }
    return aspect;
}

// The texture's own view, AddRef'd, or null while its render resource is not made yet.
void* ViewOf(const UObject* texture)
{
    const auto* resource = sdk::ue::Read<const std::byte*>(texture, sdk::offsets::kTextureResource);
    const auto* rhi = resource ? sdk::ue::Read<const std::byte*>(resource, sdk::offsets::kTextureRhi) : nullptr;
    auto* view = rhi ? sdk::ue::Read<IUnknown*>(rhi, sdk::offsets::kD3D11TextureView) : nullptr;
    if (!view) {
        return nullptr;
    }
    // QueryInterface checks the pointer really is a view and takes the reference the cache keeps.
    ID3D11ShaderResourceView* checked = nullptr;
    if (FAILED(view->QueryInterface(__uuidof(ID3D11ShaderResourceView), reinterpret_cast<void**>(&checked)))) {
        return nullptr;
    }
    return checked;
}

}

const char* Missing()
{
    const bool ok = sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kInventoryItem), names::kIconTexture) &&
                    sdk::reflect::FindClass(names::kTexture2D);
    return ok ? nullptr : "Item icons are not in this game version.";
}

Picture Icon(UObject* item)
{
    if (!item) {
        return {};
    }
    Slot& slot = slots[item];
    slot.picture.waiting = !slot.picture.view && slot.tries < kMaxTries;
    if (!slot.picture.waiting || !CanLoad()) {
        return slot.picture;
    }
    ++slot.tries;
    // Null while the game loads the texture in the background, which the first ask starts.
    const UObject* texture = sdk::call::CallGetter(item, names::kIconTexture);
    if (!texture || !sdk::reflect::IsA(texture, sdk::reflect::FindClass(names::kTexture2D))) {
        if (slot.tries == kMaxTries) {
            xt::log::Info("item icon: {} has none", items_kit::ItemName(item));
        }
        return slot.picture;
    }
    if (sdk::engine::NameEquals(sdk::ue::NameOf(texture), names::kIconSpacer)) {
        xt::log::Info("item icon: {} has a blank one", items_kit::ItemName(item));
        slot.tries = kMaxTries;
        slot.picture.waiting = false;
        return slot.picture;
    }
    auto* view = static_cast<ID3D11ShaderResourceView*>(ViewOf(texture));
    if (view) {
        slot.picture = {view, AspectOf(view), false};
        D3D11_SHADER_RESOURCE_VIEW_DESC desc;
        view->GetDesc(&desc);
        xt::log::Info("item icon: {} ready, {} format {} aspect {:.2f} after {} tries", items_kit::ItemName(item),
                        sdk::engine::ObjectName(texture), static_cast<int>(desc.Format), slot.picture.aspect,
                        slot.tries);
    } else if (slot.tries == kMaxTries) {
        xt::log::Info("item icon: {} gave up, {} has no view", items_kit::ItemName(item),
                        sdk::engine::ObjectName(texture));
    }
    return slot.picture;
}

}
