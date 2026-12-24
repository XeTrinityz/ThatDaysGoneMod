#pragma once

#include <cstddef>
#include <cstdint>

// RVAs in comments say where a pattern matched in the build with PE timestamp 0x68754D46.
// They are never used at runtime.
namespace tdgm::sdk::offsets {

constexpr int kFunctionStart = -1;

struct Pattern {
    const char* name;
    const char* bytes;
    // Offset of a RIP-relative disp32 in the hit, or kFunctionStart when the hit itself is the address.
    int dispOffset;
    int length;
};

// 0x1A72738, resolves to 0x4C12290
inline constexpr Pattern kGUObjectArray{"GUObjectArray", "4C 8D 05 ?? ?? ?? ?? 4C 89 01 B8 FF FF FF FF", 3, 7};
// 0x19F88AD, resolves to 0x4C0DC48, a pointer to the name chunk table
inline constexpr Pattern kGNames{"GNames", "48 8B 35 ?? ?? ?? ?? 48 85 F6 75 ?? 33 D2 B9 08 04 00 00", 3, 7};
// 0x1AC2A20. Hooked, so jobs and ticks run on the game thread.
inline constexpr Pattern kProcessEvent{"ProcessEvent", "40 55 56 57 41 54 41 55 41 56 41 57 48 81 EC F0 00 00 00",
                                kFunctionStart, 0};
// The Slate input path below isn't hooked or checked, since the kit reads input itself. It stays for the day a pad
// needs the game's own input path.
// 0x1BA0F20, resolves to 0x41BCD38, the vtable FSlateApplication writes at this + 0xD8
inline constexpr Pattern kSlateHandlerVtable{"SlateHandlerVtable", "48 8D 05 ?? ?? ?? ?? 48 89 86 D8 00 00 00", 3, 7};
// 0x1BBDA50, must equal Slate slot 12
inline constexpr Pattern kOnControllerAnalog{
    "OnControllerAnalog", "48 8B C4 48 89 58 10 48 89 70 18 48 89 78 20 55 48 8D 68 A1 48 81 EC E0 00 00 00",
    kFunctionStart, 0};
// 0x1BBDC20, must equal Slate slot 13
inline constexpr Pattern kOnControllerButtonPressed{
    "OnControllerButtonPressed",
    "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 41 56 41 57 48 8D 6C 24 C1 48 81 EC E0 00 00 00", kFunctionStart,
    0};
// 0x1BBDDE0, must equal Slate slot 14
inline constexpr Pattern kOnControllerButtonReleased{
    "OnControllerButtonReleased",
    "48 89 5C 24 10 48 89 74 24 18 48 89 7C 24 20 55 48 8D 6C 24 A9 48 81 EC C0 00 00 00", kFunctionStart, 0};
// 0x1BBB69, resolves to 0x4AEAE14, GGameThreadId. PreInit (0x1BB5E0) stores GetCurrentThreadId here and then sets
// GIsGameThreadIdInitialized. It stays zero until then.
inline constexpr Pattern kGGameThreadId{"GGameThreadId", "FF 15 ?? ?? ?? ?? 89 05 ?? ?? ?? ?? C6 05 ?? ?? ?? ?? 01", 8,
                                        12};
// 0x82E73A, resolves to 0x4AA6E70, the int behind Game/Bike/Disable Fuel Consumption. The fuel tick at 0x82E610
// skips consumption while it is not zero.
inline constexpr Pattern kFuelDebugVar{"FuelDebugVar", "83 3D ?? ?? ?? ?? 00 0F 85 ?? ?? ?? ?? 48 8B CF", 2, 7};
// 0x19FA820, reference only. Its lea rsi, [rcx+12h] is the name text offset
inline constexpr Pattern kGetPlainNameString{
    "FNameEntry::GetPlainNameString",
    "48 89 5C 24 08 48 89 74 24 18 48 89 54 24 10 57 48 83 EC 30 48 8B FA 48 8D 71 12", kFunctionStart, 0};
// 0x1E078A0, reference only
inline constexpr Pattern kPlatformCreateDynamicRHI{"PlatformCreateDynamicRHI", "40 53 55 56 57 41 56 48 81 EC B0 00 00 00 E8",
                                            kFunctionStart, 0};

// 0x196A140, FMemory::Free. It creates GMalloc if needed, then calls its slot 5. That slot in the thread safe proxy
// vtable (0x41873C8) is 0x196A0D0, which counts frees and forwards to the inner slot 5. About 42,000 callers.
inline constexpr Pattern kFMemoryFree{
    "FMemory::Free",
    "40 53 48 83 EC 20 48 8B D9 48 8B 0D ?? ?? ?? ?? 48 85 C9 75 0C E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 48 "
    "8B D3 48 83 C4 20 5B 48 FF 60 28",
    kFunctionStart, 0};

// 0x2B1D50, resolves to 0x4D05C88, AAIController::bAIIgnorePlayers. The NPC sight check at 0x2B1D20 and the hearing
// check at 0x249C890 fail for a pawn a player controls while it is set. Only the AIIgnorePlayers cheat at 0x2431540
// writes it.
inline constexpr Pattern kAIIgnorePlayers{
    "AIIgnorePlayers",
    "F6 C1 02 74 0C 84 C0 75 0C 32 C0 48 83 C4 20 5B C3 84 C0 74 0D 80 3D ?? ?? ?? ?? 00 75 EB", 23, 28};
// 0x4BFE30, resolves to 0x4AA0290, the crowd manager. This is the body of KillCrowdMember. It kills through the
// crowd sim at manager + kCrowdSim.
inline constexpr Pattern kCrowdManager{
    "CrowdManager",
    "48 89 4C 24 08 53 48 83 EC 20 48 8B D9 48 8B 0D ?? ?? ?? ?? 48 85 C9 74 10 48 83 C1 10 45 33 C0 48 8B D3 E8", 16,
    20};
// 0x6CE820. What the player holds toward one recipe requirement. Its only callers are the craft menu (0x6C6170), the
// craftable checks (0x6C47E0, 0x6C4500, 0x6C69F0) and CraftRecipe (0x6C63D0). Hooked by free crafting.
inline constexpr Pattern kCraftHeldCount{
    "CraftHeldCount",
    "48 89 5C 24 10 55 56 57 48 8D 6C 24 B9 48 81 EC A0 00 00 00 48 8B F2 48 8B F9 33 DB 44 8B C3 89 5D D7 C7 45 DB "
    "01 00 00 00 48 8D 51 10",
    kFunctionStart, 0};
// 0x6C1C10. Adds scrap for a positive count and removes it for a negative one. AdjustScrapCount (0x6C1CD0),
// RemoveScrapCount (0x6D40B0) and the bike repair tick (0x60A2B0) end here. Hooked by free crafting.
inline constexpr Pattern kScrapAdjust{
    "ScrapAdjust",
    "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 30 8B FA 48 8B F1 48 8B 41 50 48 85 C0 0F 84 ?? ?? ?? ?? 85 D2 7E ?? "
    "48 8D 0D",
    kFunctionStart, 0};

// 0x753480, BendPawn::TakeDamage. Every NPC TakeDamage and BendPlayerPawn::TakeDamage (0x778D70) end here before
// health drops. Hooked by Damage Multiplier.
inline constexpr Pattern kPawnTakeDamage{
    "PawnTakeDamage",
    "48 8B C4 48 89 58 ?? 4C 89 48 ?? 4C 89 40 ?? 55 56 57 41 54 41 55 41 56 41 57 48 8D 68 ?? 48 81 EC 30 01 00 00",
    kFunctionStart, 0};

// 0x1AC83A0, StaticLoadObject. Finds an asset by path and loads its package first when it has to.
inline constexpr Pattern kStaticLoadObject{
    "StaticLoadObject",
    "40 55 53 56 57 41 54 41 56 41 57 48 8D AC 24 E0 FD FF FF 48 81 EC 20 03 00 00 48 8B", kFunctionStart, 0};

// 0x2B74350, UpdateRefToLocalMatrices. Works out where every bone takes the skin of a mesh before it's drawn. Hooked by
// the Model tab.
inline constexpr Pattern kSkinMatrices{
    "SkinMatrices",
    "48 8B C4 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 98 48 81 EC 68 01 00 00 0F 29 70 A8 0F 29 78 98 "
    "44 0F 29 40 88 44 0F 29 88 78 FF FF FF 44 0F 29 90 68 FF FF FF 44 0F 29 98 58 FF FF FF 44 0F 29 A0 48 FF FF FF "
    "44 0F 29 A8 38 FF FF FF 48 8B 05 ?? ?? ?? ?? 48 33 C4 48 89 45 D8 4D 63 F1 49 8B F0 48 8B DA 48 8B F9",
    kFunctionStart, 0};

inline constexpr const Pattern* kAllPatterns[] = {
    &kStaticLoadObject,   &kSkinMatrices,
    &kGUObjectArray,      &kGNames,       &kProcessEvent,
    &kFuelDebugVar,       &kGetPlainNameString,                   &kPlatformCreateDynamicRHI,
    &kGGameThreadId,      &kFMemoryFree,          &kAIIgnorePlayers,     &kCrowdManager,
    &kCraftHeldCount,     &kScrapAdjust,          &kPawnTakeDamage,
};

// Crowd sim. A crowd handle is an index into its member records, a std::vector of kCrowdMemberSize byte records.
// KillAllCrowdMembers (0x4EFA00) walks it by index from begin to end.
constexpr std::size_t kCrowdSim = 0x10;
constexpr std::size_t kCrowdMembersBegin = 0x1D8;
constexpr std::size_t kCrowdMembersEnd = 0x1E0;
constexpr std::size_t kCrowdMemberSize = 0x150;
// The kill at 0x4EFC90 runs only while this bit is clear, and sets it.
constexpr std::size_t kCrowdMemberFlags = 0x146;
constexpr std::uint8_t kCrowdMemberDead = 0x02;
// Member poses, kCrowdPoseSize bytes each, by the same index. GetCrowdMemberLocation (0x4BE860) reads them through
// the pointer at manager + kCrowdPoses, at 0x310 + 8 for begin and 0x310 + 0x10 for end.
constexpr std::size_t kCrowdPoses = 0xD08;
constexpr std::size_t kCrowdPosesBegin = 0x318;
constexpr std::size_t kCrowdPosesEnd = 0x320;
constexpr std::size_t kCrowdPoseSize = 0x40;
// The last row of the pose matrix, which GetCrowdMemberLocation returns.
constexpr std::size_t kCrowdPoseLocation = 0x30;

// BendSkeletalMeshLookBase, as SetLook applies it (0x278E4F0). A TArray of parts, each with its mesh, and the index of
// the part that's the body, read by 0x223FF60.
constexpr std::size_t kLookParts = 0x58;
// Set on a look whose parts need bones the body doesn't. Without it those bones are never worked out (0x27F4670).
constexpr std::size_t kLookFlags = 0x48;
constexpr std::uint8_t kLookPartsNeedBones = 0x02;
constexpr std::size_t kLookPartSize = 0x30;
constexpr std::size_t kLookPartMesh = 0x8;
constexpr std::size_t kLookMainPart = 0x68;
// SkeletalMeshComponent, the TArray of components SetLook makes for the parts that aren't the body (0x278E4F0).
constexpr std::size_t kLookComponents = 0xEF0;
// SkinnedMeshComponent, for one that follows another. A TArray with the leader's bone for each of its own, -1 where the
// leader has none by that name, and a count the renderer compares to know it changed. Built by 0x27FD230.
constexpr std::size_t kMasterBoneMap = 0x798;
constexpr std::size_t kMasterBoneMapVersion = 0x7A8;
// PrimitiveComponent, a float in game seconds after LastRenderTime and LastRenderTimeOnScreen. Once it's a second old
// the mesh loses the flag (0x27FAAD0) that the foot placement needs, and both feet go to the mesh's origin (0x3A7BE0).
constexpr std::size_t kLastDrawnTime = 0x440;
// SkinnedMeshComponent, the pose. Two TArrays of transforms and the index of the finished one (0x27EC660).
constexpr std::size_t kPoses = 0x710;
constexpr std::size_t kPoseIndex = 0x734;
constexpr std::size_t kPoseBoneSize = 0x30;
constexpr std::size_t kPoseBonePlace = 0x10;
// SkeletalMeshComponent. The bit is clear when the list of bones to work out has to be made again (0x27F4670).
constexpr std::size_t kNeededBones = 0xA28;
constexpr std::uint8_t kNeededBonesReady = 0x10;
// SkeletalMesh. A TArray of bones, each a name and its parent's index (0x27FD230), and a TArray of matrices from the
// mesh's rest pose into each bone (0x27EE6F0).
constexpr std::size_t kMeshBones = 0x200;
constexpr std::size_t kMeshBoneSize = 0x10;
constexpr std::size_t kMeshBoneParent = 0x8;
constexpr std::size_t kMeshInverseRest = 0x2D0;

// Full auto fire. BendWeapon_Tick (0x8B50C7) copies the looping fire sound's round count into the clip. The weapon
// holds a handle to that sound at kWeaponFireLoopHandle, and the audio component sits kFireLoopHandleField before the
// handle's target. Local register kFireLoopRoundsRegister holds the rounds left.
constexpr std::size_t kWeaponFireLoopHandle = 0x2798;
constexpr std::size_t kFireLoopHandleField = 0x30;
constexpr std::int32_t kFireLoopRoundsRegister = 2;

// Vtable slots.
constexpr std::size_t kProcessEventSlot = 60;
constexpr std::size_t kSlateOnKeyDownSlot = 3;
constexpr std::size_t kSlateOnKeyUpSlot = 4;
constexpr std::size_t kSlateOnControllerAnalogSlot = 12;
constexpr std::size_t kSlateOnControllerButtonPressedSlot = 13;
constexpr std::size_t kSlateOnControllerButtonReleasedSlot = 14;

// FUObjectArray. Flat, not chunked.
constexpr std::size_t kObjectArrayObjects = 0x10;
constexpr std::size_t kObjectArrayNum = 0x1C;

// FUObjectItem
constexpr std::size_t kObjectItemSize = 0x10;
constexpr std::size_t kObjectItemObject = 0x00;
constexpr std::size_t kObjectItemFlags = 0x08;
constexpr std::int32_t kObjectItemUnreachable = 1 << 29;

// Name table: chunk pointers, then entries. Bend moved the text from +0x10 to +0x12.
constexpr std::int32_t kNameChunks = 128;
constexpr std::int32_t kNamesPerChunk = 0x4000;
constexpr std::size_t kNameEntryIndex = 0x00;
constexpr std::size_t kNameEntryText = 0x12;

// UObject. Name and Outer were checked in StaticFindObjectFast (0x1AD2310).
constexpr std::size_t kObjectInternalIndex = 0x0C;
constexpr std::size_t kObjectClass = 0x10;
constexpr std::size_t kObjectName = 0x18;
constexpr std::size_t kObjectOuter = 0x20;

// UField
constexpr std::size_t kFieldNext = 0x28;

// UStruct. SuperStruct was checked in UFunction::Invoke (0x1A67A60) and the UStruct GC token list (0x1A6FCA0).
constexpr std::size_t kStructSuper = 0x30;
constexpr std::size_t kStructChildren = 0x38;
constexpr std::size_t kStructPropertiesSize = 0x40;

// UProperty. ElementSize is also written by the UBoolProperty constructor (0x1AA4140). ArrayDim is the length of a C
// array property: UHT writes 29 there for BendStoryLineData.StoryLines (0xE83352).
constexpr std::size_t kPropertyArrayDim = 0x30;
constexpr std::size_t kPropertyElementSize = 0x34;
constexpr std::size_t kPropertyFlags = 0x38;
constexpr std::size_t kPropertyOffset = 0x50;

// UBoolProperty, stock 4.11 order but 8 bytes later than stock. Read from its constructor (0x1AA4140), which
// writes all four. The class is 0x80 bytes (0x1AACA20).
constexpr std::size_t kBoolFieldSize = 0x78;
constexpr std::size_t kBoolByteOffset = 0x79;
constexpr std::size_t kBoolByteMask = 0x7A;
constexpr std::size_t kBoolFieldMask = 0x7B;

// UByteProperty, 0x80 bytes (0x1AACAC0). Its AddReferencedObjects (0x1A92290) reports Enum at this offset.
constexpr std::size_t kByteEnum = 0x78;

// UStructProperty. Its constructor (0x1AA5620) stores Struct here and copies Struct->PropertiesSize into ElementSize.
constexpr std::size_t kStructPropertyStruct = 0x78;

// UArrayProperty, 0x80 bytes (0x1A96D10). Its AddReferencedObjects is the same function as UByteProperty's
// (0x1A92290), which reports the object at this offset, so Inner is here.
constexpr std::size_t kArrayPropertyInner = 0x78;

// FScriptArray, stock 4.11: the data pointer, then Num and Max.
constexpr std::size_t kScriptArrayData = 0x00;
constexpr std::size_t kScriptArrayNum = 0x08;
constexpr std::size_t kScriptArrayMax = 0x0C;
constexpr std::int32_t kScriptArraySize = 0x10;

// UEnum, 0x58 bytes (0x1A80260). Its constructor (0x1A71AA0) clears CppType and Names at 0x30 and 0x40. Names is
// taken to follow CppType as in stock 4.11, and the selftest checks it.
constexpr std::size_t kEnumNames = 0x40;
constexpr std::size_t kEnumEntrySize = 0x10;
constexpr std::size_t kEnumEntryName = 0x00;
constexpr std::size_t kEnumEntryValue = 0x08;

// FWeakObjectPtr, stock 4.11: the object index, then a serial number that is not checked here.
constexpr std::size_t kWeakObjectIndex = 0x00;

// UFunction. Func was checked in UFunction::Invoke (0x1A67A60).
constexpr std::size_t kFunctionFlags = 0x88;
constexpr std::size_t kFunctionParmsSize = 0x90;
constexpr std::size_t kFunctionFunc = 0xB0;
constexpr std::uint32_t kFuncNative = 0x400;

// BendPawn reload play rate. SetReloadSpeedScalar (0x749060) writes it and the constructor sets 1.0. It is not
// reflected and has no getter, so it is read here.
constexpr std::size_t kPawnReloadSpeedScalar = 0xA3C;

// BendWeapon bike lock-on hit chance, 0 to 1. BendWeapon_Tick (0x8B4850) raises it toward its cap while the rider is
// locked on. The shot (0x8C43C0) goes to the target only when it beats a random roll, and 0x8AADE0 lowers it per
// shot. Not reflected.
constexpr std::size_t kWeaponLockOnHitChance = 0x29A8;

// BendPlayerController. TogglePhotoMode (0x7A4460) flips the open flag. BendGameplayStatics.EnablePhotoMode
// (0x5A9F40) writes the allowed flag, which missions clear. Only IsPhotoModeAvailable (0x796C80) reads it.
constexpr std::size_t kPhotoModeOpen = 0x1900;
constexpr std::size_t kPhotoModeAllowed = 0x1901;

// UBendCamDebug, the free camera. Its constructor (0x44AF90) sets this flying speed scale to 1. Move input (vtable
// +0x3A8, 0x456F80) and up and down input (+0x3B0, 0x457160) are multiplied by it.
constexpr std::size_t kDebugCamSpeed = 0xC4;

// InventoryStorageItem, the base of InventoryPart. The item it holds is a native pointer at +0x8. Count at +0x10 is
// reflected. AddPartFromInventoryItem (0x6A3860) builds one with the item at +0x8 and EquipBikePart (0x6A7D10) reads
// it there.
constexpr std::size_t kStorageItemObject = 0x8;

// InventoryBikePartStorage keeps the parts you own natively: a TArray at +0x58 of one 0x18 byte list per part slot,
// each with a TArray of 0x40 byte InventoryParts at +0x8. AddPartFromInventoryItem (0x6C11E0) appends there and
// EquipDefaultParts (0x6A7DE0) fits the first part of each list.
constexpr std::size_t kOwnedPartLists = 0x58;
constexpr std::size_t kOwnedPartListSize = 0x18;
constexpr std::size_t kOwnedPartListParts = 0x8;
constexpr std::size_t kOwnedPartSize = 0x40;

// InventoryEquipmentStorage keeps the camp gun locker natively: a TArray at +0x50 of 0x50 byte InventoryStorageItems,
// the weapon item at kStorageItemObject. AddInventoryWeaponToLocker (0x6A3530) appends there and skips a weapon
// already in it.
constexpr std::size_t kLockerEntries = 0x50;
constexpr std::size_t kLockerEntrySize = 0x50;

// From a UTexture2D to its D3D11 view, read in plan 0002. UTexture::Resource is an FTextureResource (AHUD
// DrawTextureSimple at 0x28EA250 passes it). FTexture::TextureRHI (FTexture2DResource::InitRHI at 0x2BD4F50). On D3D11
// that is an FD3D11Texture2D with its shader resource view at +0xA8 (CreateD3D11Texture2D at 0x1D45880).
constexpr std::size_t kTextureResource = 0x50;
constexpr std::size_t kTextureRhi = 0x30;
constexpr std::size_t kD3D11TextureView = 0xA8;

// BendPlayerPawn. SetFlashlightRef (0x776360) stores the flashlight's spot light here. The pawn tick (0x76AF50) aims
// it every frame but never changes its brightness, cone or reach.
constexpr std::size_t kPlayerFlashlight = 0x3178;

// FText: a shared ref to its text data (object and controller) and a flags word. Conv_TextToString takes InText at 0
// and returns its string at 0x18 (0x32D3B70).
constexpr std::size_t kTextSize = 0x18;

// FGameplayTagContainer, 0x30 bytes by reflection. Two FNames come first, then GameplayTags, a native
// TArray<FGameplayTag>, then ParentTags. Read from a live collectible item: +0x10 a pointer, +0x18 Num 2 and Max 4.
// A tag is one FName: AddGameplayTag (0x12B92D0) reads it as 8 bytes.
constexpr std::size_t kTagContainerTags = 0x10;
constexpr std::size_t kTagContainerSize = 0x30;
constexpr std::size_t kGameplayTagSize = 0x8;

// A recipe requirement as the craft code copies it: a 0x20 byte FGameplayTagContainer, then the count it needs.
constexpr std::size_t kCraftNeedCount = 0x20;

}
