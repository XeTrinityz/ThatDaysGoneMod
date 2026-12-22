#include "sdk/selftest_layout.h"

#include "xt/core/log.h"
#include "xt/core/scan.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <bit>
#include <cstdint>
#include <string_view>

namespace tdgm::sdk::selftest_layout {
namespace {

namespace log = xt::log;

constexpr int kMaxFailureLines = 5;

struct ExpectedSize {
    std::string_view propertyClass;
    std::int32_t size;
};

constexpr ExpectedSize kExpectedSizes[] = {
    {names::kByteProperty, 1},  {names::kIntProperty, 4},    {names::kFloatProperty, 4},
    {names::kNameProperty, 8},  {names::kObjectProperty, 8}, {names::kStrProperty, 16},
    {names::kArrayProperty, offsets::kScriptArraySize},
};

int failures = 0;

void Expect(bool ok)
{
    if (!ok) {
        ++failures;
    }
}

bool IsFunction(const ue::UField* field)
{
    return engine::NameEquals(ue::NameOf(ue::ClassOf(field)), names::kFunction);
}

void LayoutObject()
{
    const ue::UClass* objectClass = reflect::FindClass(names::kObject);
    const ue::UClass* classClass = objectClass ? ue::ClassOf(objectClass) : nullptr;
    const bool nameOk = classClass && engine::NameEquals(ue::NameOf(classClass), names::kClass) &&
                        ue::ClassOf(classClass) == classClass;
    log::Info("layout UObject.Name +0x{:X} {}", offsets::kObjectName, PassFail(nameOk));
    Expect(nameOk);

    const ue::UObject* outer = objectClass ? ue::OuterOf(objectClass) : nullptr;
    const bool outerOk = outer && engine::NameEquals(ue::NameOf(outer), names::kCoreUObjectPackage);
    log::Info("layout UObject.Outer +0x{:X} {} (Object is in {})", offsets::kObjectOuter, PassFail(outerOk),
              engine::ObjectName(outer));
    Expect(outerOk);
}

void LayoutStruct()
{
    ue::UClass* objectClass = reflect::FindClass(names::kObject);
    ue::UClass* actorClass = reflect::FindClass(names::kActor);
    ue::UClass* classClass = reflect::FindClass(names::kClass);
    const bool ok = objectClass && actorClass && classClass && ue::SuperOf(objectClass) == nullptr &&
                    ue::SuperOf(actorClass) == objectClass && ue::SuperOf(classClass) &&
                    engine::NameEquals(ue::NameOf(ue::SuperOf(classClass)), names::kStruct);
    log::Info("layout UStruct.SuperStruct +0x{:X} {}", offsets::kStructSuper, PassFail(ok));
    Expect(ok);
}

void LayoutProperties()
{
    ue::UClass* actorClass = reflect::FindClass(names::kActor);
    if (!actorClass) {
        log::Error("layout checks have no Actor class");
        ++failures;
        return;
    }

    int sizesChecked = 0;
    int sizesFailed = 0;
    int boolsChecked = 0;
    int boolsFailed = 0;
    int structsChecked = 0;
    int structsFailed = 0;
    int arraysChecked = 0;
    int arraysFailed = 0;
    for (const ue::UField* field = ue::ChildrenOf(actorClass); field; field = ue::NextOf(field)) {
        if (IsFunction(field)) {
            continue;
        }
        const std::string type = PropertyClassName(field);
        const std::int32_t size = ue::ElementSizeOf(field);

        for (const ExpectedSize& expected : kExpectedSizes) {
            if (type != expected.propertyClass) {
                continue;
            }
            ++sizesChecked;
            if (size != expected.size && sizesFailed++ < kMaxFailureLines) {
                log::Error("  Actor.{} {} size {} expected {}", engine::ObjectName(field), type, size, expected.size);
            }
        }

        if (type == names::kStructProperty) {
            ++structsChecked;
            const ue::UStruct* inner = ue::StructOf(field);
            if (!inner || ue::PropertiesSizeOf(inner) != size) {
                if (structsFailed++ < kMaxFailureLines) {
                    log::Error("  Actor.{} struct size {} expected {}", engine::ObjectName(field),
                               inner ? ue::PropertiesSizeOf(inner) : -1, size);
                }
            }
        }

        if (type == names::kArrayProperty) {
            ++arraysChecked;
            const ue::UProperty* inner = ue::InnerOf(field);
            // The engine creates the inner property inside the array property.
            if (!engine::IsLive(inner) || ue::OuterOf(inner) != field) {
                if (arraysFailed++ < kMaxFailureLines) {
                    log::Error("  Actor.{} has no inner property", engine::ObjectName(field));
                }
            }
        }

        if (type == names::kBoolProperty) {
            ++boolsChecked;
            const ue::BoolMask mask = ue::BoolMaskOf(field);
            const bool nativeBool = mask.fieldMask == 0xFF && mask.byteMask == 1;
            const bool bitField = mask.fieldMask == mask.byteMask && std::has_single_bit(mask.byteMask);
            const bool ok = mask.fieldSize == size && mask.byteOffset < mask.fieldSize && (nativeBool || bitField);
            if (boolsChecked == 1 || (!ok && boolsFailed < kMaxFailureLines)) {
                log::Info("  Actor.{} size {} field size {} byte offset {} byte mask 0x{:02X} field mask 0x{:02X}",
                          engine::ObjectName(field), size, mask.fieldSize, mask.byteOffset, mask.byteMask,
                          mask.fieldMask);
            }
            if (!ok) {
                ++boolsFailed;
            }
        }
    }

    const bool sizesOk = sizesChecked > 0 && sizesFailed == 0;
    log::Info("layout UProperty.ElementSize +0x{:X} {} ({} checked, {} failed)", offsets::kPropertyElementSize,
              PassFail(sizesOk), sizesChecked, sizesFailed);
    Expect(sizesOk);

    const bool structsOk = structsChecked > 0 && structsFailed == 0;
    log::Info("layout UStructProperty.Struct +0x{:X} {} ({} checked, {} failed)", offsets::kStructPropertyStruct,
              PassFail(structsOk), structsChecked, structsFailed);
    Expect(structsOk);

    const bool arraysOk = arraysChecked > 0 && arraysFailed == 0;
    log::Info("layout UArrayProperty.Inner +0x{:X} {} ({} checked, {} failed)", offsets::kArrayPropertyInner,
              PassFail(arraysOk), arraysChecked, arraysFailed);
    Expect(arraysOk);

    const bool boolsOk = boolsChecked > 0 && boolsFailed == 0;
    log::Info("layout UBoolProperty masks +0x{:X} {} ({} checked, {} failed)", offsets::kBoolFieldSize,
              PassFail(boolsOk), boolsChecked, boolsFailed);
    Expect(boolsOk);
}

void LayoutFunction()
{
    ue::UFunction* function =
        reflect::FindFunction(reflect::FindClass(names::kGameplayStatics), names::kSetGlobalTimeDilation);
    const bool ok = function && (ue::FunctionFlagsOf(function) & offsets::kFuncNative) &&
                    xt::scan::InText(ue::NativeFuncOf(function));
    log::Info("layout UFunction.Func +0x{:X} {}", offsets::kFunctionFunc, PassFail(ok));
    Expect(ok);
}

int Counted(void (*check)())
{
    failures = 0;
    check();
    return failures;
}

}

const char* PassFail(bool ok)
{
    return ok ? "pass" : "FAIL";
}

std::string PropertyClassName(const ue::UProperty* property)
{
    return engine::ObjectName(ue::ClassOf(property));
}

int CheckObject()
{
    return Counted(LayoutObject);
}

int CheckStruct()
{
    return Counted(LayoutStruct);
}

int CheckProperties()
{
    return Counted(LayoutProperties);
}

int CheckFunction()
{
    return Counted(LayoutFunction);
}

}
