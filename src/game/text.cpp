#include "game/text.h"

#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

namespace tdgm::game::text {
namespace {

namespace names = sdk::names;

sdk::ue::UFunction* Convert()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kKismetTextLibrary), names::kConvTextToString);
}

}

const char* Missing()
{
    return Convert() ? nullptr : "Needs KismetTextLibrary.Conv_TextToString. Not found in this game build.";
}

std::string Read(const void* text)
{
    // An FText starts with the pointer to its text data. A null one was never built, and the engine would read
    // through it.
    if (!text || !sdk::ue::Read<const void*>(text, 0)) {
        return {};
    }
    // Static, so it is called on the class default object.
    sdk::ue::UObject* library = sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kKismetTextLibrary));
    sdk::call::Params params(Convert());
    if (!params.SetText(names::kInText, text) || !sdk::call::Invoke(library, params)) {
        return {};
    }
    return params.GetString(names::kReturnValue).value_or(std::string());
}

}
