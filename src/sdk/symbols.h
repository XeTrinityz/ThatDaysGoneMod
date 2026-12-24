#pragma once

#include "sdk/names.h"

#include <span>
#include <string_view>

// Every game class, function, property and enum entry a feature uses. The selftest checks and logs each one.
namespace tdgm::sdk::symbols {

struct Member {
    std::string_view type;
    std::string_view name;
};

inline constexpr std::string_view kClasses[] = {
    names::kInventoryItemMotorcyclePart, names::kInventoryBikePartStorage, names::kMerchantInventory,
    names::kInventoryGameplayStatics, names::kInventoryEquipmentStorage, names::kTexture2D,
    names::kCharacterMovementComponent,
    names::kInventoryRecipeStorage, names::kBendDifficultyData, names::kDLCGameplayStatics,
    names::kObject,          names::kStruct,      names::kClass,
    names::kFunction,        names::kActor,       names::kGameEngine,
    names::kGameplayStatics, names::kBendPlayerController, names::kBendGameMode,
    names::kBendVehicleFuelComponent, names::kBendVehicleDamage, names::kBendPawn,
    names::kBendWorldManager, names::kBendWeapon, names::kBendWeaponPart, names::kBendSkillManager,
    names::kPlayerInventoryComponent, names::kBendCamManager, names::kBendCamFollow, names::kBendHUD, names::kBendAbilitySystemComponent,
    names::kBendAttributeSet, names::kBendPlayerPawn, names::kMap3D,
    names::kKismetSystemLibrary, names::kPawn, names::kMovementComponent, names::kPrimitiveComponent,
    names::kFactionManager, names::kBendEncampmentData, names::kBendRideVehicleComponent,
    names::kBendMovementCompVehicleNoDrive, names::kMapLocationMgr, names::kMapLocation,
    names::kMiniMapLocationComponent, names::kBendAmbientEventManager, names::kBendAIManager, names::kCrowdManagerActor,
    names::kMapLocationFastTravelActor, names::kFogOfWar,
    names::kBendGameplayStatics, names::kBendJobManager, names::kJobClassInfo, names::kBendJobScript,
    names::kPlayerCameraManager, names::kMapWaypointMarker,
    names::kBendRegionsData, names::kInventoryItemManager, names::kInventoryItemCollectible, names::kBendTrophyManager,
    names::kBendBunkerData, names::kBendNeroCheckpointData, names::kPlayerExperienceLevel,
    names::kCharacterAttributeManager, names::kVehiclePawn, names::kInventoryBikeStorage, names::kBendAttribute,
    names::kInventoryItem, names::kInventoryItemAmmo, names::kInventoryWeaponItem, names::kInventoryItemConsumable,
    names::kInventoryItemRecipe, names::kInventorySlot, names::kInventoryLootStorage, names::kSpotLightComponent,
    names::kKismetTextLibrary, names::kBendGameMission, names::kBendStoryLineData, names::kBendMissionData, names::kBendAIController, names::kBendCrowdFunctionLibrary,
    names::kBendObjective, names::kBendJobMiniMapMarker, names::kBendGameMissionTrigger, names::kSceneComponent,
    names::kBendAttackManager,
    names::kBendGrappleButtonPressEvent,
    names::kBendAudioManager,
    names::kLevel, names::kController, names::kBendInventoryPickup, names::kBendNest,
    names::kCharacter, names::kSkinnedMeshComponent,
    names::kSkeletalMeshComponent, names::kSkeletalMesh, names::kSkeleton, names::kBendSkeletalMeshLookBase,
};

inline constexpr Member kFunctions[] = {
    {names::kBendInventoryPickup, names::kGetInventoryItem},
    {names::kPlayerController, names::kProjectWorldLocationToScreen},
    {names::kBendPawn, names::kGetFactionType},
    {names::kBendPawn, names::kIsAimingGun},
    {names::kBendCamManager, names::kGetActiveCam},
    {names::kBendCamFollow, names::kLookAt},
    {names::kBendCamFollow, names::kInstantUpdate},
    {names::kSceneComponent, names::kGetSocketLocation},
    {names::kSkeletalMeshComponent, names::kSetLook},
    {names::kSkinnedMeshComponent, names::kSetPhysicsAsset},
    {names::kSceneComponent, names::kSetVisibility},
    {names::kSceneComponent, names::kSetRelativeScale},
    {names::kBendWeapon, names::kIsThrown},
    {names::kPlayerInventoryComponent, names::kBikePartStorage},
    {names::kInventoryBikePartStorage, names::kAddPartFromInventoryItem},
    {names::kInventoryBikePartStorage, names::kEquipPartFromInventoryItem},
    {names::kInventoryItemManager, names::kBikePartByTag},
    {names::kInventoryBikePartStorage, names::kEquipDefaultParts},
    {names::kInventoryBikePartStorage, names::kApplyToVehicle},
    {names::kInventoryBikePartStorage, names::kUnlockSkin},
    {names::kInventoryBikePartStorage, names::kApplyBikeSkin},
    {names::kDLCGameplayStatics, names::kGetEquippedBikeSkinBP},
    {names::kDLCGameplayStatics, names::kEquipBikeSkinBP},
    {names::kCharacterMovementComponent, names::kSetMovementMode},
    {names::kCharacterMovementComponent, names::kIsMovingOnGround},
    {names::kPawn, names::kGetLastMovementInputVector},
    {names::kActor, names::kSetActorEnableCollision},
    {names::kActor, names::kSetActorLocation},
    {names::kGameplayStatics, names::kGetWorldDeltaSeconds},
    {names::kGameplayStatics, names::kIsGamePaused},
    {names::kBendCamManager, names::kGetDebugCam},
    {names::kBendPlayerController, names::kDebugCamUp},
    {names::kBendPlayerController, names::kDebugCamDown},
    {names::kCrowdManagerActor, names::kGetMaxCrowdMembersActive},
    {names::kCrowdManagerActor, names::kSetMaxCrowdMembersActive},
    {names::kBendWorldManager, names::kSetWorldTimeOfDay},
    {names::kGameplayStatics, names::kApplyDamage},
    {names::kBendNeroCheckpointData, names::kSetCheckpointClear},
    {names::kBendNeroCheckpointData, names::kSetInjectorUsed},
    {names::kDLCGameplayStatics, names::kGiveAllItemsBP},
    {names::kFactionManager, names::kGetEncampmentDataForFaction},
    {names::kMapLocationMgr, names::kGetMapLocationMgr},
    {names::kMapLocation, names::kGetMiniMapLocationComponent},
    {names::kBendAmbientEventManager, names::kBlacklistAmbientEvents},
    {names::kBendAmbientEventManager, names::kResetBlacklistOfAmbientEvents},
    {names::kBendAIManager, names::kGetEnemiesWithinRadius},
    {names::kBendPawn, names::kForceKill},
    {names::kBendPawn, names::kForceHiddenFromCrowd},
    {names::kCrowdManagerActor, names::kAllGroupsForceIgnoreAll},
    {names::kMapLocation, names::kGetLocationName},
    {names::kMapLocation, names::kGetLocationDescription},
    {names::kBendGameplayStatics, names::kGetBendJobManager},
    {names::kFogOfWar, names::kFillPixel},
    {names::kFogOfWar, names::kWorldLocationToPixel},
    {names::kFogOfWar, names::kCopyDataToTexture},
    {names::kMapLocation, names::kPosition},
    {names::kBendPawn, names::kGetRideVehicleComponent},
    {names::kBendRideVehicleComponent, names::kGetVehicleMovementComponent},
    {names::kBendRideVehicleComponent, names::kSetCanFallOffVehicle},
    {names::kBendRideVehicleComponent, names::kGetCanFallOffVehicle},
    {names::kBendRideVehicleComponent, names::kIsDriver},
    {names::kBendEncampmentData, names::kGainCredits},
    {names::kBendEncampmentData, names::kModifyTrust},
    {names::kBendEncampmentData, names::kSetTrust},
    {names::kBendEncampmentData, names::kGetTrust},
    {names::kGameplayStatics, names::kSetGlobalTimeDilation},
    {names::kGameplayStatics, names::kGetGlobalTimeDilation},
    {names::kBendWeapon, names::kSetWeaponInfiniteAmmo},
    {names::kBendWeapon, names::kIsGun},
    {names::kBendWeapon, names::kIsMelee},
    {names::kBendWeapon, names::kForceRebuildWeaponsConfig},
    {names::kBendWeapon, names::kSetCurrentDurability},
    {names::kBendWeapon, names::kSetWeaponHealthToMax},
    {names::kBendWeapon, names::kFindWeaponPart},
    {names::kBendWeaponPart, names::kGetMaxNumOfUses},
    {names::kBendSkillManager, names::kAwardSkillPoints},
    {names::kBendPlayerController, names::kGetInventoryComponent},
    {names::kPlayerInventoryComponent, names::kAdjustScrapCount},
    {names::kPlayerInventoryComponent, names::kGetScrapCount},
    {names::kBendSkillManager, names::kSkillStatus},
    {names::kBendSkillManager, names::kPurchaseSkill},
    {names::kPlayerInventoryComponent, names::kRecipeStorage},
    {names::kInventoryRecipeStorage, names::kIsRecipeDiscovered},
    {names::kInventoryRecipeStorage, names::kDebugDiscoverAllRecipes},
    {names::kBendPlayerController, names::kGetCamManager},
    {names::kBendCamManager, names::kOverrideFOV},
    {names::kBendCamManager, names::kCancelOverrideFOV},
    {names::kBendHUD, names::kSetHudVisible},
    {names::kBendPlayerController, names::kGetAssignedVehicle},
    {names::kBendPlayerController, names::kGetMountedVehicle},
    {names::kBendGameMode, names::kGetArcadeDirector},
    {names::kBendVehicleFuelComponent, names::kFillUpFuel},
    {names::kBendVehicleDamage, names::kResetHealth},
    {names::kBendVehicleDamage, names::kSetDamageEnabled},
    {names::kBendVehicleDamage, names::kIsDamageEnabled},
    {names::kBendVehicleDamage, names::kSetHealth},
    {names::kBendVehicleFuelComponent, names::kGetFuelRemaining0To1},
    {names::kBendVehicleDamage, names::kGetHealth},
    {names::kBendVehicleDamage, names::kGetMaxHealth},
    {names::kBendPlayerController, names::kGetBendPlayerPawn},
    {names::kBendPlayerController, names::kSetStaminaToMax},
    {names::kBendPlayerController, names::kSetFocusToMax},
    {names::kBendPlayerController, names::kIsAiming},
    {names::kBendAbilitySystemComponent, names::kGetAttributePercentage},
    {names::kBendPawn, names::kSetTakeHalfDamage},
    {names::kBendPawn, names::kGetEquippedItemCurrentlyInHand},
    {names::kBendWorldManager, names::kGetWorldManager},
    {names::kBendWorldManager, names::kSetWorldTimeHour},
    {names::kBendWorldManager, names::kGetWorldTimeHour},
    {names::kBendWorldManager, names::kSetWorldTimeMultiplier},
    {names::kBendWorldManager, names::kGetWorldTimeMultiplier},
    {names::kMap3D, names::kGetUserWaypointEndLocation},
    {names::kMapWaypointMarker, names::kHasValidNavPath},
    {names::kMapWaypointMarker, names::kGetEndLocation},
    {names::kActor, names::kTeleportTo},
    {names::kActor, names::kGetActorLocation},
    {names::kActor, names::kGetActorRotation},
    {names::kActor, names::kGetRootComponent},
    {names::kPawn, names::kGetMovementComponent},
    {names::kKismetSystemLibrary, names::kLineTraceSingle},
    {names::kPrimitiveComponent, names::kSetPhysicsLinearVelocity},
    {names::kPrimitiveComponent, names::kSetPhysicsAngularVelocity},
    {names::kPlayerCameraManager, names::kGetCameraLocation},
    {names::kPlayerCameraManager, names::kGetCameraRotation},
    {names::kBendWorldManager, names::kGetWorldDaysGone},
    {names::kBendWorldManager, names::kSetWorldDaysGone},
    {names::kInventoryItemManager, names::kGetInventoryItemManager},
    {names::kInventoryItemManager, names::kFindItemByTag},
    {names::kInventoryItemCollectible, names::kGetCollectibleID},
    {names::kPlayerInventoryComponent, names::kUnlockCollectible},
    {names::kPlayerInventoryComponent, names::kHasUnlockedCollectible},
    {names::kBendTrophyManager, names::kGetTrophyManager},
    {names::kBendTrophyManager, names::kUnlock},
    {names::kBendRegionsData, names::kGetNestingZoneCompletedCount},
    {names::kBendRegionsData, names::kGetNeroCheckpointsCompletedCount},
    {names::kBendRegionsData, names::kGetBunkersCompletedCount},
    {names::kBendBunkerData, names::kDiscoverBunker},
    {names::kBendNeroCheckpointData, names::kSetCheckpointDiscovered},
    {names::kBendRegionsData, names::kGetHordeCompletedCount},
    {names::kBendRegionsData, names::kGetEncampmentJobCompletedCount},
    {names::kBendRegionsData, names::kGetEncampmentDiscoveredCount},
    {names::kBendRegionsData, names::kGetCompletionPercentage},
    {names::kPlayerExperienceLevel, names::kGetLevel},
    {names::kPlayerExperienceLevel, names::kGetCurrentExperience},
    {names::kPlayerExperienceLevel, names::kGetNextLevelExperience},
    {names::kBendPlayerController, names::kGetAttributeManager},
    {names::kBendMovementCompVehicleNoDrive, names::kSetMaxSpeedOverride},
    {names::kBendMovementCompVehicleNoDrive, names::kRemoveMaxSpeedOverride},
    {names::kVehiclePawn, names::kActivateBoostForTime},
    {names::kPlayerInventoryComponent, names::kBikeStorage},
    {names::kInventoryBikeStorage, names::kFillBikeAmmo},
    {names::kBendAmbientEventManager, names::kPause},
    {names::kBendAmbientEventManager, names::kUnpause},
    {names::kBendAmbientEventManager, names::kIsPaused},
    {names::kBendGameplayStatics, names::kGetGameDifficulty},
    {names::kBendGameplayStatics, names::kSetGameDifficulty},
    {names::kBendPawn, names::kSetReloadSpeedScalar},
    {names::kBendPlayerPawn, names::kGetBlindFireAccuracySkillModifier},
    {names::kBendPlayerPawn, names::kSetBlindFireAccuracySkillModifier},
    {names::kCharacterAttributeManager, names::kAddXP},
    {names::kCharacterAttributeManager, names::kDebugSetLevel},
    {names::kPlayerExperienceLevel, names::kGetMaxLevel},
    {names::kBendAbilitySystemComponent, names::kGetAttribute},
    {names::kBendAttribute, names::kAdjustAttributeLevel},
    {names::kBendGameMode, names::kIsSafeForOWSave},
    {names::kBendGameplayStatics, names::kBendQuickSave},
    {names::kPlayerInventoryComponent, names::kAddItem},
    {names::kPlayerInventoryComponent, names::kAddItemQuery},
    {names::kPlayerInventoryComponent, names::kLootStorage},
    {names::kInventoryItemManager, names::kGetAmmoItem},
    {names::kInventoryItemManager, names::kFindItemByInventoryTypeAndIndex},
    {names::kInventorySlot, names::kGetInventoryItem},
    {names::kPlayerInventoryComponent, names::kGetItemCount},
    {names::kInventoryItemRecipe, names::kGetRecipeID},
    {names::kPlayerInventoryComponent, names::kRemoveItem},
    {names::kBendPlayerController, names::kSwitchCameraDebugMode},
    {names::kBendCamManager, names::kIsDebugCamActive},
    {names::kKismetTextLibrary, names::kConvTextToString},
    {names::kBendPlayerController, names::kEnablePlayerInputBlockerCustom},
    {names::kBendPlayerController, names::kDisablePlayerInputBlockerCustom},
    {names::kBendPlayerController, names::kTogglePhotoMode},
    {names::kBendPlayerController, names::kIsPhotoModeAvailable},
    {names::kSpotLightComponent, names::kSetIntensity},
    {names::kSpotLightComponent, names::kSetOuterConeAngle},
    {names::kSpotLightComponent, names::kSetInnerConeAngle},
    {names::kSpotLightComponent, names::kSetAttenuationRadius},
    {names::kBendAIController, names::kResetDetection},
    {names::kBendCrowdFunctionLibrary, names::kKillCrowdMember},
    {names::kBendCrowdFunctionLibrary, names::kGetCrowdMemberLocation},
    {names::kSceneComponent, names::kIsVisible},
    {names::kBendAttackManager, names::kAttemptToBreakOutOfGrapple},
    {names::kBendWeapon, names::kGetAmmoPerClip},
    {names::kBendWeapon, names::kGetCurrentAmmoInClip},
    {names::kBendWeapon, names::kSetCurrentAmmoInClip},
    {names::kBendAudioManager, names::kGetBendAudioManager},
    {names::kBendAudioManager, names::kSetSoundsLocalRegisterValue},
    {names::kPlayerInventoryComponent, names::kGetAmmoCount},
    {names::kPlayerInventoryComponent, names::kGetAmmoMaxCount},
    {names::kPlayerInventoryComponent, names::kSetAmmoCount},
    {names::kBendPawn, names::kIgnoreDamageExit},
    {names::kInventoryGameplayStatics, names::kGetPlayerEquipmentStorage},
    {names::kInventoryEquipmentStorage, names::kAddInventoryWeaponToLocker},
    {names::kInventoryEquipmentStorage, names::kRemoveInventoryWeaponFromLocker},
    {names::kPlayerInventoryComponent, names::kIsMissionItem},
    {names::kInventoryItem, names::kIconTexture},
};

// Properties a feature reads or writes directly.
inline constexpr Member kProperties[] = {
    {names::kController, names::kPawn},
    {names::kActor, names::kHidden},
    {names::kBendInventoryPickup, names::kDidPickup},
    {names::kBendInventoryPickup, names::kIsAPlant},
    {names::kBendNest, names::kNestDestroyed},
    {names::kBendNest, names::kNestCompleted},
    {names::kBendNest, names::kBurningInitiated},
    {names::kCharacter, names::kMesh},
    {names::kSkinnedMeshComponent, names::kSkeletalMesh},
    {names::kSkinnedMeshComponent, names::kMeshComponentUpdateFlag},
    {names::kSceneComponent, names::kVisible},
    {names::kSceneComponent, names::kRelativeScale},
    {names::kSkeletalMeshComponent, names::kLook},
    {names::kSkeletalMesh, names::kSkeleton},
    {names::kSkeletalMesh, names::kPhysicsAsset},
    {names::kSkeleton, names::kRuntimeCompatibleSkeletons},
    {names::kVehiclePawn, names::kMakeNoiseThreshold},
    {names::kInventoryItem, names::kBaseValue},
    {names::kInventoryBikePartStorage, names::kEquipSlots},
    {names::kInventoryBikePartStorage, names::kUnlockedSkinTags},
    {names::kInventoryBikePartStorage, names::kStoredSkinParts},
    {names::kInventoryBikePartStorage, names::kStoredSkinChassis},
    {names::kInventoryBikePartStorage, names::kStoredSkinTank},
    {names::kBendEncampmentData, names::kMechanicDataAsset},
    {names::kMerchantInventory, names::kBikeParts},
    {names::kInventoryItem, names::kDisplayName},
    {names::kInventoryItemMotorcyclePart, names::kStats},
    {names::kBendPawn, names::kMaxDesiredGroundSpeed},
    {names::kCharacterMovementComponent, names::kMaxWalkSpeedCrouched},
    {names::kActor, names::kActorEnableCollision},
    {names::kBendPlayerController, names::kCurrentFocusModeDistanceSetting},
    {names::kActor, names::kCustomTimeDilation},
    {names::kPawn, names::kController},
    {names::kPawn, names::kLastHitBy},
    {names::kBendNeroCheckpointData, names::kCleared},
    {names::kBendNeroCheckpointData, names::kInjectorUsed},
    {names::kBendPlayerPawn, names::kDifficultyDataAsset},
    {names::kCharacterAttributeManager, names::kPlayerExperienceLevel},
    {names::kBendGameMode, names::kMissionManager},
    {names::kBendGameMode, names::kIsMainMenuActive},
    {names::kBendGameMission, names::kStoryLineData},
    {names::kBendStoryLineData, names::kStoryLines},
    {names::kPlayerExperienceLevel, names::kBaseXPForLevel},
    {names::kPlayerExperienceLevel, names::kRequiredXPForLevel},
    {names::kBendMovementCompVehicleNoDrive, names::kMaxSpeed},
    {names::kBendAttribute, names::kAttributeLevel},
    {names::kBendAttribute, names::kMaxAttributeLevel},
    {names::kBendAttributeSet, names::kHealth},
    {names::kInventoryLootStorage, names::kSlots},
    {names::kInventoryItemRecipe, names::kCraftItem},
    {names::kInventoryItem, names::kItemTagContainer},
    {names::kInventoryItem, names::kCraftComponent},
    {names::kInventoryItem, names::kWeaponPartLinkItem},
    {names::kSpotLightComponent, names::kIntensity},
    {names::kSpotLightComponent, names::kOuterConeAngle},
    {names::kSpotLightComponent, names::kInnerConeAngle},
    {names::kSpotLightComponent, names::kAttenuationRadius},
    {names::kFogOfWar, names::kWorldSectorsMax},
    {names::kBendJobManager, names::kJobRefsInOrder},
    {names::kBendJobManager, names::kCurrentTrackedJob},
    {names::kJobClassInfo, names::kJobScriptReference},
    {names::kBendJobScript, names::kAllMiniMapActors},
    {names::kBendJobScript, names::kMiniMapActorsNotInUse},
    {names::kMiniMapLocationComponent, names::kRollOverType},
    {names::kBendSkillManager, names::kSkills},
    {names::kBendSkillManager, names::kSkillPoints},
    {names::kInventoryRecipeStorage, names::kRecipeItems},
    {names::kBendEncampmentData, names::kCredits},
    {names::kMapLocationMgr, names::kMapLocations},
    {names::kMiniMapLocationComponent, names::kLocationType},
    {names::kBendMovementCompVehicleNoDrive, names::kBoostReserve0To1},
    {names::kFactionManager, names::kTrustRequiredForLow},
    {names::kFactionManager, names::kTrustRequiredForMedium},
    {names::kFactionManager, names::kTrustRequiredForHigh},
    {names::kFactionManager, names::kTrustTotal},
    {names::kActor, names::kCanBeDamaged},
    {names::kActor, names::kOwner},
    {names::kBendPawn, names::kNoiseVolumeCrouchRun},
    {names::kBendPawn, names::kNoiseVolumeFastWalk},
    {names::kBendPawn, names::kNoiseVolumeJog},
    {names::kBendPawn, names::kNoiseVolumeRun},
    {names::kBendPawn, names::kNoiseVolumeSprint},
    {names::kBendPawn, names::kNoiseVolumeRoll},
    {names::kBendPawn, names::kNoiseVolumeLand},
    {names::kBendPawn, names::kNoiseVolumeLadder},
    {names::kBendWeaponPart, names::kNumberOfUses},
    {names::kBendPlayerPawn, names::kAbilitySystemComponent},
    {names::kBendAttributeSet, names::kStamina},
    {names::kBendAttributeSet, names::kFocus},
    {names::kMovementComponent, names::kVelocity},
    {names::kMap3D, names::kMissionWaypointMarker},
    {names::kMap3D, names::kUserWaypointMarker},
    {names::kBendPawn, names::kHealth},
    {names::kBendPawn, names::kMaxHealth},
    {names::kBendPawn, names::kUnderArmorHealth},
    {names::kBendPawn, names::kCanTakeFallingDamage},
    {names::kBendPawn, names::kCanTakeFallingDamageBeforeLanding},
    {names::kBendGameMode, names::kRegionsData},
    {names::kBendTrophyManager, names::kTrophies},
    {names::kBendBunkerData, names::kDiscovered},
    {names::kBendNeroCheckpointData, names::kDiscovered},
    {names::kJobClassInfo, names::kJobCurrentState},
    {names::kBendAIManager, names::kNPCs},
    {names::kBendObjective, names::kIsObjectiveActive},
    {names::kBendObjective, names::kIsIconActive},
    {names::kBendObjective, names::kInWorldIconComponent},
    {names::kBendJobMiniMapMarker, names::kIsCurrentlyActive},
    {names::kBendJobMiniMapMarker, names::kJobHasFocus},
    {names::kBendJobMiniMapMarker, names::kInWorldIconComponent},
    {names::kBendGameMissionTrigger, names::kCurrentlyTracked},
    {names::kBendGameMissionTrigger, names::kInWorldIconComponent},
    {names::kBendPawn, names::kAttackManager},
    {names::kBendAttackManager, names::kIsBeingGrappled},
    {names::kBendPlayerPawn, names::kWillDieFromGrapple},
    {names::kBendPlayerController, names::kCurrentGrappleButtonEvent},
    {names::kBendGrappleButtonPressEvent, names::kCompletionPercent},
    {names::kBendWeapon, names::kDisableSoundAmmoSync},
    {names::kBendWeapon, names::kUseLoopingFireSound},
    {names::kBendPawn, names::kIgnoreDamage},
};

// A property inside nested struct properties.
struct Path {
    std::string_view type;
    std::span<const std::string_view> path;
    std::string_view propertyClass;
};

// How loud a shot is to the AI. The weapon works out its live value from this one when its config is rebuilt.
inline constexpr std::string_view kFireNoise[] = {names::kWeaponConfig, names::kSoundData, names::kFireSoundAIVolume};
// A part such as a suppressor can bring its own, which replaces the gun's on a rebuild.
inline constexpr std::string_view kPartFireNoise[] = {names::kWeaponConfigOverride, names::kSoundData,
                                                      names::kFireSoundAIVolume};

// The fire path reads this flag straight from the live config. A rebuild clears it.
// Reload state and ammo type on the weapon itself.
inline constexpr std::string_view kReloadState[] = {names::kCurrentReloadState};
inline constexpr std::string_view kWeaponAmmoType[] = {names::kAmmoID};
inline constexpr std::string_view kEndlessClip[] = {names::kCurWeaponConfig, names::kAmmoData, names::kInfiniteClip};
// Aim sway, read from the live config when aiming starts. A rebuild puts the game's value back.
inline constexpr std::string_view kAimSway[] = {names::kCurWeaponConfig, names::kCoreData, names::kWeaponSway};
inline constexpr std::string_view kAimSwayCrouching[] = {names::kCurWeaponConfig, names::kCoreData,
                                                         names::kWeaponSwayCrouching};
// What a melee hit takes off the weapon's health, read from the live config on each hit. A rebuild puts it back.
inline constexpr std::string_view kMeleeWearPerHit[] = {names::kCurWeaponConfig, names::kMeleeData,
                                                        names::kMeleeWearPerHit};

// The delay between shots the weapon bakes from its config on a rebuild. A part's own core data replaces the gun's.
inline constexpr std::string_view kShotGap[] = {names::kWeaponConfig, names::kCoreData, names::kTimeBetweenShots};
inline constexpr std::string_view kBikeShotGap[] = {names::kWeaponConfig, names::kCoreData,
                                                    names::kVehicleTimeBetweenShots};
inline constexpr std::string_view kFocusShotGap[] = {names::kWeaponConfig, names::kCoreData,
                                                     names::kFocusModeTimeBetweenShots};
inline constexpr std::string_view kBikeFocusShotGap[] = {names::kWeaponConfig, names::kCoreData,
                                                         names::kVehicleFocusModeTimeBetweenShots};
inline constexpr std::string_view kPartShotGapFlag[] = {names::kWeaponConfigOverride, names::kOverrideCoreWeaponData};
inline constexpr std::string_view kPartShotGap[] = {names::kWeaponConfigOverride, names::kCoreData,
                                                    names::kTimeBetweenShots};
inline constexpr std::string_view kPartBikeShotGap[] = {names::kWeaponConfigOverride, names::kCoreData,
                                                        names::kVehicleTimeBetweenShots};
inline constexpr std::string_view kPartFocusShotGap[] = {names::kWeaponConfigOverride, names::kCoreData,
                                                         names::kFocusModeTimeBetweenShots};
inline constexpr std::string_view kPartBikeFocusShotGap[] = {names::kWeaponConfigOverride, names::kCoreData,
                                                             names::kVehicleFocusModeTimeBetweenShots};

// The item wheel groups throwables, traps and distractions by the weapon type of their ammo item.
inline constexpr std::string_view kAmmoWeaponType[] = {names::kWeaponType};
inline constexpr std::string_view kWeaponItemType[] = {names::kWeaponType};
inline constexpr std::string_view kWeaponItemAmmo[] = {names::kAmmoID};
inline constexpr std::string_view kItemKeyName[] = {names::kKeyName};
inline constexpr std::string_view kItemBaseType[] = {names::kBaseType};

// Recoil and spread the weapon bakes from its config on a rebuild. A part brings its own copy of a whole group, which
// replaces the gun's when the part's override flag is set.
inline constexpr std::string_view kRecoilUpMin[] = {names::kWeaponConfig, names::kRecoilUpData, names::kMinRecoilAngle};
inline constexpr std::string_view kRecoilUpMax[] = {names::kWeaponConfig, names::kRecoilUpData, names::kMaxRecoilAngle};
inline constexpr std::string_view kRecoilRightMin[] = {names::kWeaponConfig, names::kRecoilRightData,
                                                       names::kMinRecoilAngle};
inline constexpr std::string_view kRecoilRightMax[] = {names::kWeaponConfig, names::kRecoilRightData,
                                                       names::kMaxRecoilAngle};
inline constexpr std::string_view kRecoilShakeSide[] = {names::kWeaponConfig, names::kRecoilShakeData,
                                                        names::kCameraShakeRightLeftAngle};
inline constexpr std::string_view kRecoilShakeUp[] = {names::kWeaponConfig, names::kRecoilShakeData,
                                                      names::kCameraShakeUpDownAngle};
inline constexpr std::string_view kPartRecoilUpFlag[] = {names::kWeaponConfigOverride, names::kOverrideUpRecoil};
inline constexpr std::string_view kPartRecoilUpMin[] = {names::kWeaponConfigOverride, names::kRecoilUpData,
                                                        names::kMinRecoilAngle};
inline constexpr std::string_view kPartRecoilUpMax[] = {names::kWeaponConfigOverride, names::kRecoilUpData,
                                                        names::kMaxRecoilAngle};
inline constexpr std::string_view kPartRecoilRightFlag[] = {names::kWeaponConfigOverride, names::kOverrideRightRecoil};
inline constexpr std::string_view kPartRecoilRightMin[] = {names::kWeaponConfigOverride, names::kRecoilRightData,
                                                           names::kMinRecoilAngle};
inline constexpr std::string_view kPartRecoilRightMax[] = {names::kWeaponConfigOverride, names::kRecoilRightData,
                                                           names::kMaxRecoilAngle};
inline constexpr std::string_view kPartRecoilShakeFlag[] = {names::kWeaponConfigOverride, names::kOverrideRecoilShake};
inline constexpr std::string_view kPartRecoilShakeSide[] = {names::kWeaponConfigOverride, names::kRecoilShakeData,
                                                            names::kCameraShakeRightLeftAngle};
inline constexpr std::string_view kPartRecoilShakeUp[] = {names::kWeaponConfigOverride, names::kRecoilShakeData,
                                                          names::kCameraShakeUpDownAngle};

inline constexpr std::string_view kSpreadMin[] = {names::kWeaponConfig, names::kAimedAccuracy,
                                                  names::kMinAccuracyRadius};
inline constexpr std::string_view kSpreadMax[] = {names::kWeaponConfig, names::kAimedAccuracy,
                                                  names::kMaxAccuracyRadius};
inline constexpr std::string_view kSpreadGrowth[] = {names::kWeaponConfig, names::kAimedAccuracy,
                                                     names::kNumDegreesIncRadiusPerShot};
inline constexpr std::string_view kBikeSpreadMin[] = {names::kWeaponConfig, names::kVehicleAimedAccuracy,
                                                      names::kMinAccuracyRadius};
inline constexpr std::string_view kBikeSpreadMax[] = {names::kWeaponConfig, names::kVehicleAimedAccuracy,
                                                      names::kMaxAccuracyRadius};
inline constexpr std::string_view kBikeSpreadGrowth[] = {names::kWeaponConfig, names::kVehicleAimedAccuracy,
                                                         names::kNumDegreesIncRadiusPerShot};
inline constexpr std::string_view kPartSpreadFlag[] = {names::kWeaponConfigOverride, names::kOverrideAimedAccuracy};
inline constexpr std::string_view kPartSpreadMin[] = {names::kWeaponConfigOverride, names::kAimedAccuracy,
                                                      names::kMinAccuracyRadius};
inline constexpr std::string_view kPartSpreadMax[] = {names::kWeaponConfigOverride, names::kAimedAccuracy,
                                                      names::kMaxAccuracyRadius};
inline constexpr std::string_view kPartSpreadGrowth[] = {names::kWeaponConfigOverride, names::kAimedAccuracy,
                                                         names::kNumDegreesIncRadiusPerShot};
// The crosshair's size range. No Spread pins the top to the bottom so it stays tight.
inline constexpr std::string_view kReticleMin[] = {names::kWeaponConfig, names::kAimedAccuracy, names::kMinReticleSize};
inline constexpr std::string_view kReticleMax[] = {names::kWeaponConfig, names::kAimedAccuracy, names::kMaxReticleSize};
inline constexpr std::string_view kBikeReticleMin[] = {names::kWeaponConfig, names::kVehicleAimedAccuracy,
                                                       names::kMinReticleSize};
inline constexpr std::string_view kBikeReticleMax[] = {names::kWeaponConfig, names::kVehicleAimedAccuracy,
                                                       names::kMaxReticleSize};
inline constexpr std::string_view kPartReticleMin[] = {names::kWeaponConfigOverride, names::kAimedAccuracy,
                                                       names::kMinReticleSize};
inline constexpr std::string_view kPartReticleMax[] = {names::kWeaponConfigOverride, names::kAimedAccuracy,
                                                       names::kMaxReticleSize};

// Where fast travel puts the player, in world space.
inline constexpr std::string_view kPlayerFastTravelSpot[] = {names::kFastTravelLocation,
                                                             names::kPlayerFastTravelTransform, names::kTranslation};

// Each region keeps the ambush camps and NERO places the save writes.
inline constexpr std::string_view kBunkerList[] = {names::kRegions, names::kBunkers};
inline constexpr std::string_view kNeroCheckpointList[] = {names::kRegions, names::kNeroCheckpoints};
inline constexpr std::string_view kNeroSiteList[] = {names::kRegions, names::kNeroSites};

// Each region keeps one tag list per collectible kind.
inline constexpr std::string_view kNeroIntelTags[] = {names::kRegions, names::kNeroRecorderCollectibles};
inline constexpr std::string_view kMarkerTags[] = {names::kRegions, names::kHistoricalMarkerCollectibles};
inline constexpr std::string_view kCharacterTags[] = {names::kRegions, names::kCharacterCollectibles};
inline constexpr std::string_view kHerbologyTags[] = {names::kRegions, names::kHerbologyCollectibles};
inline constexpr std::string_view kTourismTags[] = {names::kRegions, names::kTourismCollectibles};
inline constexpr std::string_view kSermonTags[] = {names::kRegions, names::kRIPSermonCollectibles};

// Journal storylines and the text of their missions and jobs.
inline constexpr std::string_view kStoryLineTitle[] = {names::kStoryLines, names::kStoryLineTitle};
inline constexpr std::string_view kStoryLineAssets[] = {names::kStoryLines, names::kStoryLineAssets};
inline constexpr std::string_view kJobName[] = {names::kStoredJobData, names::kJobNameText};
inline constexpr std::string_view kJobDescription[] = {names::kStoredJobData, names::kJobDescriptionText};
inline constexpr std::string_view kMissionName[] = {names::kMissionNameText};
inline constexpr std::string_view kMissionDescription[] = {names::kMissionDescriptionText};
inline constexpr std::string_view kMissionState[] = {names::kCurrentMissionState};
inline constexpr std::string_view kJobPrimaryStoryLine[] = {names::kStoredJobData, names::kPrimaryStoryLine};
inline constexpr std::string_view kMissionPrimaryStoryLine[] = {names::kPrimaryStoryLine};

// Earned XP is scaled by one of these, picked by the difficulty.
inline constexpr std::string_view kXpEasy[] = {names::kExperienceMultiplier, names::kExperience,
    names::kDifficultyEasy};
inline constexpr std::string_view kXpNormal[] = {names::kExperienceMultiplier, names::kExperience,
    names::kDifficultyNormal};
inline constexpr std::string_view kXpHard[] = {names::kExperienceMultiplier, names::kExperience,
    names::kDifficultyHard};
inline constexpr std::string_view kXpSurvival[] = {names::kExperienceMultiplier, names::kExperience,
    names::kDifficultySurvival};
inline constexpr std::string_view kXpHard2[] = {names::kExperienceMultiplier, names::kExperience,
    names::kDifficultyHard2};
inline constexpr std::string_view kXpSurvival2[] = {names::kExperienceMultiplier, names::kExperience,
    names::kDifficultySurvival2};
inline constexpr std::span<const std::string_view> kXpMultipliers[] = {kXpEasy,     kXpNormal, kXpHard,
                                                                       kXpSurvival, kXpHard2,  kXpSurvival2};

// Each camp's list in each region, and the mechanic stock list of paints.
inline constexpr std::string_view kRegionEncampments[] = {names::kRegions, names::kEncampments};
inline constexpr std::string_view kStockPaints[] = {names::kBikeParts, names::kTheme};

// What the last frame was drawn from.
inline constexpr std::string_view kViewLocation[] = {names::kCameraCache, names::kPOV, names::kLocation};
inline constexpr std::string_view kViewRotation[] = {names::kCameraCache, names::kPOV, names::kRotation};

inline constexpr Path kPaths[] = {
    {names::kPlayerCameraManager, kViewLocation, names::kStructProperty},
    {names::kPlayerCameraManager, kViewRotation, names::kStructProperty},
    {names::kBendRegionsData, kRegionEncampments, names::kArrayProperty},
    {names::kMerchantInventory, kStockPaints, names::kArrayProperty},
    {names::kBendDifficultyData, kXpEasy, names::kFloatProperty},
    {names::kBendDifficultyData, kXpNormal, names::kFloatProperty},
    {names::kBendDifficultyData, kXpHard, names::kFloatProperty},
    {names::kBendDifficultyData, kXpSurvival, names::kFloatProperty},
    {names::kBendDifficultyData, kXpHard2, names::kFloatProperty},
    {names::kBendDifficultyData, kXpSurvival2, names::kFloatProperty},
    {names::kBendWeapon, kFireNoise, names::kFloatProperty},
    {names::kBendWeaponPart, kPartFireNoise, names::kFloatProperty},
    {names::kMapLocationFastTravelActor, kPlayerFastTravelSpot, names::kStructProperty},
    {names::kBendWeapon, kEndlessClip, names::kBoolProperty},
    {names::kBendWeapon, kAimSway, names::kFloatProperty},
    {names::kBendWeapon, kAimSwayCrouching, names::kFloatProperty},
    {names::kBendWeapon, kMeleeWearPerHit, names::kIntProperty},
    {names::kBendWeapon, kRecoilUpMin, names::kFloatProperty},
    {names::kBendWeapon, kRecoilUpMax, names::kFloatProperty},
    {names::kBendWeapon, kRecoilRightMin, names::kFloatProperty},
    {names::kBendWeapon, kRecoilRightMax, names::kFloatProperty},
    {names::kBendWeapon, kRecoilShakeSide, names::kFloatProperty},
    {names::kBendWeapon, kRecoilShakeUp, names::kFloatProperty},
    {names::kBendWeapon, kSpreadMin, names::kFloatProperty},
    {names::kBendWeapon, kSpreadMax, names::kFloatProperty},
    {names::kBendWeapon, kSpreadGrowth, names::kFloatProperty},
    {names::kBendWeapon, kBikeSpreadMin, names::kFloatProperty},
    {names::kBendWeapon, kBikeSpreadMax, names::kFloatProperty},
    {names::kBendWeapon, kBikeSpreadGrowth, names::kFloatProperty},
    {names::kBendWeaponPart, kPartRecoilUpFlag, names::kBoolProperty},
    {names::kBendWeaponPart, kPartRecoilUpMin, names::kFloatProperty},
    {names::kBendWeaponPart, kPartRecoilUpMax, names::kFloatProperty},
    {names::kBendWeaponPart, kPartRecoilRightFlag, names::kBoolProperty},
    {names::kBendWeaponPart, kPartRecoilRightMin, names::kFloatProperty},
    {names::kBendWeaponPart, kPartRecoilRightMax, names::kFloatProperty},
    {names::kBendWeaponPart, kPartRecoilShakeFlag, names::kBoolProperty},
    {names::kBendWeaponPart, kPartRecoilShakeSide, names::kFloatProperty},
    {names::kBendWeaponPart, kPartRecoilShakeUp, names::kFloatProperty},
    {names::kBendWeaponPart, kPartSpreadFlag, names::kBoolProperty},
    {names::kBendWeaponPart, kPartSpreadMin, names::kFloatProperty},
    {names::kBendWeaponPart, kPartSpreadMax, names::kFloatProperty},
    {names::kBendWeaponPart, kPartSpreadGrowth, names::kFloatProperty},
    {names::kBendWeapon, kReticleMin, names::kFloatProperty},
    {names::kBendWeapon, kReticleMax, names::kFloatProperty},
    {names::kBendWeapon, kBikeReticleMin, names::kFloatProperty},
    {names::kBendWeapon, kBikeReticleMax, names::kFloatProperty},
    {names::kBendWeaponPart, kPartReticleMin, names::kFloatProperty},
    {names::kBendWeaponPart, kPartReticleMax, names::kFloatProperty},
    {names::kBendRegionsData, kNeroIntelTags, names::kArrayProperty},
    {names::kBendRegionsData, kBunkerList, names::kArrayProperty},
    {names::kBendRegionsData, kNeroCheckpointList, names::kArrayProperty},
    {names::kBendRegionsData, kNeroSiteList, names::kArrayProperty},
    {names::kBendRegionsData, kMarkerTags, names::kArrayProperty},
    {names::kBendRegionsData, kCharacterTags, names::kArrayProperty},
    {names::kBendRegionsData, kHerbologyTags, names::kArrayProperty},
    {names::kBendRegionsData, kTourismTags, names::kArrayProperty},
    {names::kBendRegionsData, kSermonTags, names::kArrayProperty},
    {names::kBendWeapon, kReloadState, names::kByteProperty},
    {names::kBendWeapon, kWeaponAmmoType, names::kByteProperty},
    {names::kBendWeapon, kShotGap, names::kFloatProperty},
    {names::kBendWeapon, kBikeShotGap, names::kFloatProperty},
    {names::kBendWeapon, kFocusShotGap, names::kFloatProperty},
    {names::kBendWeapon, kBikeFocusShotGap, names::kFloatProperty},
    {names::kBendWeaponPart, kPartShotGapFlag, names::kBoolProperty},
    {names::kBendWeaponPart, kPartShotGap, names::kFloatProperty},
    {names::kBendWeaponPart, kPartBikeShotGap, names::kFloatProperty},
    {names::kBendWeaponPart, kPartFocusShotGap, names::kFloatProperty},
    {names::kBendWeaponPart, kPartBikeFocusShotGap, names::kFloatProperty},
    {names::kInventoryItemAmmo, kAmmoWeaponType, names::kByteProperty},
    {names::kInventoryWeaponItem, kWeaponItemType, names::kByteProperty},
    {names::kInventoryWeaponItem, kWeaponItemAmmo, names::kByteProperty},
    {names::kInventoryItem, kItemKeyName, names::kNameProperty},
    {names::kInventoryItem, kItemBaseType, names::kByteProperty},
    {names::kBendStoryLineData, kStoryLineTitle, names::kTextProperty},
    {names::kBendStoryLineData, kStoryLineAssets, names::kArrayProperty},
    {names::kJobClassInfo, kJobName, names::kTextProperty},
    {names::kJobClassInfo, kJobDescription, names::kTextProperty},
    {names::kBendMissionData, kMissionName, names::kTextProperty},
    {names::kBendMissionData, kMissionDescription, names::kTextProperty},
    {names::kBendMissionData, kMissionState, names::kByteProperty},
    {names::kJobClassInfo, kJobPrimaryStoryLine, names::kByteProperty},
    {names::kBendMissionData, kMissionPrimaryStoryLine, names::kByteProperty},
};

// Entries of the enum behind a byte parameter of a function.
struct EnumCheck {
    std::string_view type;
    std::string_view function;
    std::string_view param;
    std::span<const std::string_view> entries;
};

inline constexpr std::string_view kHardPointEntries[] = {names::kHardPointSilencer};

inline constexpr std::string_view kFactionEntries[] = {names::kFactionCopeland, names::kFactionHotsprings,
                                                       names::kFactionIronMikes, names::kFactionDiamondLake,
                                                       names::kFactionWizardIsland};

inline constexpr std::string_view kDifficultyEntries[] = {
    names::kDifficultyEasy,     names::kDifficultyNormal, names::kDifficultyHard,
    names::kDifficultySurvival, names::kDifficultyHard2,  names::kDifficultySurvival2};

inline constexpr std::string_view kBaseTypeEntries[] = {names::kBaseTypeWeapon, names::kBaseTypeConsumable,
                                                        names::kBaseTypeRecipe, names::kBaseTypeCraftComponentType,
                                                        names::kBaseTypeUtility, names::kBaseTypeCraftComponent,
                                                        names::kBaseTypeCollectible};

inline constexpr std::string_view kSkillStatusEntries[] = {names::kSkillLocked, names::kSkillUnlocked};

inline constexpr std::string_view kMovementModeEntries[] = {names::kMoveNone, names::kMoveWalking};

inline constexpr std::string_view kMapKindEntries[] = {
    names::kMapEncampment, names::kMapSafeHouse, names::kMapCampSite, names::kMapNeroCheckpoint,   names::kMapNestZone,
    names::kMapAmbushCamp, names::kMapBunker,   names::kMapHistoricalMarker, names::kMapFuelSupply,
    names::kMapJob,        names::kMapJobObjective, names::kMapJobGiver, names::kMapObjectiveRegion};

inline constexpr std::string_view kAIFactionEntries[] = {
    names::kAISwarmer,   names::kAINewt,      names::kAILootNewt,  names::kAIRagerBear,  names::kAIFreakCougar,
    names::kAIFreakWolf, names::kAIFreakCrow, names::kAIFreakDeer, names::kAIHorde,      names::kAIScreamer,
    names::kAIBreaker,   names::kAIReacher,   names::kAIBleacher,  names::kAIBurster,    names::kAISpitter,
    names::kAIPreBerserk, names::kAIBerserk,  names::kAICannibal,  names::kAIMarauder,   names::kAIMilitia,
    names::kAIRipper,    names::kAIWolf,      names::kAIBear,      names::kAICrow,       names::kAICougar,
    names::kAIDeer};

inline constexpr EnumCheck kEnums[] = {
    {names::kBendPawn, names::kGetFactionType, names::kReturnValue, kAIFactionEntries},
    {names::kCharacterMovementComponent, names::kSetMovementMode, names::kNewMovementMode, kMovementModeEntries},
    {names::kMiniMapLocationComponent, names::kSetLocationType, names::kType, kMapKindEntries},
    {names::kBendSkillManager, names::kSkillStatus, names::kReturnValue, kSkillStatusEntries},
    {names::kFactionManager, names::kGetEncampmentDataForFaction, names::kType, kFactionEntries},
    {names::kBendWeapon, names::kFindWeaponPart, names::kHardPoint, kHardPointEntries},
    {names::kBendGameplayStatics, names::kSetGameDifficulty, names::kInGameDifficulty, kDifficultyEntries},
    {names::kInventoryItemManager, names::kFindItemByInventoryTypeAndIndex, names::kType, kBaseTypeEntries},
};

}
