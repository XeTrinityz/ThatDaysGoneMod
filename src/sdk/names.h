#pragma once

#include <string_view>

namespace tdgm::sdk::names {

constexpr std::string_view kNone = "None";
constexpr std::string_view kDefaultPrefix = "Default__";
constexpr std::string_view kCoreUObjectPackage = "/Script/CoreUObject";

// Classes.
constexpr std::string_view kObject = "Object";
constexpr std::string_view kStruct = "Struct";
constexpr std::string_view kClass = "Class";
constexpr std::string_view kFunction = "Function";
constexpr std::string_view kActor = "Actor";
constexpr std::string_view kGameEngine = "GameEngine";
constexpr std::string_view kGameplayStatics = "GameplayStatics";
constexpr std::string_view kKismetSystemLibrary = "KismetSystemLibrary";
constexpr std::string_view kPawn = "Pawn";
constexpr std::string_view kMovementComponent = "MovementComponent";
constexpr std::string_view kPrimitiveComponent = "PrimitiveComponent";
constexpr std::string_view kPlayerCameraManager = "PlayerCameraManager";

// Property classes.
constexpr std::string_view kBoolProperty = "BoolProperty";
constexpr std::string_view kByteProperty = "ByteProperty";
constexpr std::string_view kIntProperty = "IntProperty";
constexpr std::string_view kFloatProperty = "FloatProperty";
constexpr std::string_view kStructProperty = "StructProperty";
constexpr std::string_view kTextProperty = "TextProperty";
constexpr std::string_view kNameProperty = "NameProperty";
constexpr std::string_view kStrProperty = "StrProperty";
constexpr std::string_view kObjectProperty = "ObjectProperty";
constexpr std::string_view kWeakObjectProperty = "WeakObjectProperty";
constexpr std::string_view kArrayProperty = "ArrayProperty";

// Game classes.
constexpr std::string_view kBendPlayerController = "BendPlayerController";
constexpr std::string_view kBendGameMode = "BendGameMode";
constexpr std::string_view kBendVehicleFuelComponent = "BendVehicleFuelComponent";
constexpr std::string_view kBendVehicleDamage = "BendVehicleDamage";
constexpr std::string_view kBendPawn = "BendPawn";
constexpr std::string_view kBendPlayerPawn = "BendPlayerPawn";
constexpr std::string_view kBendWorldManager = "BendWorldManager";
constexpr std::string_view kBendWeapon = "BendWeapon";
constexpr std::string_view kBendWeaponPart = "BendWeaponPart";
constexpr std::string_view kBendSkillManager = "BendSkillManager";
constexpr std::string_view kPlayerInventoryComponent = "PlayerInventoryComponent";
constexpr std::string_view kBendCamManager = "BendCamManager";
constexpr std::string_view kBendHUD = "BendHUD";
constexpr std::string_view kBendAbilitySystemComponent = "BendAbilitySystemComponent";
constexpr std::string_view kBendAttributeSet = "BendAttributeSet";
constexpr std::string_view kMap3D = "Map3D";
constexpr std::string_view kMapWaypointMarker = "MapWaypointMarker";

// Engine structs.
constexpr std::string_view kVector = "Vector";
constexpr std::string_view kRotator = "Rotator";
constexpr std::string_view kHitResult = "HitResult";

// Functions.
constexpr std::string_view kSetGlobalTimeDilation = "SetGlobalTimeDilation";
constexpr std::string_view kGetGlobalTimeDilation = "GetGlobalTimeDilation";
constexpr std::string_view kSetWeaponInfiniteAmmo = "SetWeaponInfiniteAmmo";
constexpr std::string_view kGetEquippedItemCurrentlyInHand = "GetEquippedItemCurrentlyInHand";
constexpr std::string_view kIsGun = "IsGun";
constexpr std::string_view kIsThrown = "IsThrown";
constexpr std::string_view kIsMelee = "IsMelee";
constexpr std::string_view kForceRebuildWeaponsConfig = "ForceRebuildWeaponsConfig";
constexpr std::string_view kSetCurrentDurability = "SetCurrentDurability";
constexpr std::string_view kSetWeaponHealthToMax = "SetWeaponHealthToMax";
constexpr std::string_view kFindWeaponPart = "FindWeaponPart";
constexpr std::string_view kGetMaxNumOfUses = "GetMaxNumOfUses";
constexpr std::string_view kAwardSkillPoints = "AwardSkillPoints";
constexpr std::string_view kInventoryRecipeStorage = "InventoryRecipeStorage";
constexpr std::string_view kSkills = "Skills";
constexpr std::string_view kSkillPoints = "SkillPoints";
constexpr std::string_view kSkillStatus = "SkillStatus";
constexpr std::string_view kPurchaseSkill = "PurchaseSkill";
constexpr std::string_view kSkillID = "SkillID";
// ESkillStatus entries.
constexpr std::string_view kSkillLocked = "Locked";
constexpr std::string_view kSkillUnlocked = "Unlocked";
constexpr std::string_view kRecipeStorage = "RecipeStorage";
constexpr std::string_view kRecipeItems = "RecipeItems";
constexpr std::string_view kIsRecipeDiscovered = "IsRecipeDiscovered";
constexpr std::string_view kRecipeID = "RecipeID";
constexpr std::string_view kDebugDiscoverAllRecipes = "Debug_DiscoverAllRecipes";
constexpr std::string_view kAdjustScrapCount = "AdjustScrapCount";
constexpr std::string_view kGetScrapCount = "GetScrapCount";
constexpr std::string_view kGetCamManager = "GetCamManager";
constexpr std::string_view kOverrideFOV = "OverrideFOV";
constexpr std::string_view kCancelOverrideFOV = "CancelOverrideFOV";
constexpr std::string_view kSetHudVisible = "SetHudVisible";
constexpr std::string_view kGetInventoryComponent = "GetInventoryComponent";
constexpr std::string_view kGetAssignedVehicle = "GetAssignedVehicle";
constexpr std::string_view kGetMountedVehicle = "GetMountedVehicle";
constexpr std::string_view kGetArcadeDirector = "GetArcadeDirector";
constexpr std::string_view kFillUpFuel = "FillUpFuel";
constexpr std::string_view kResetHealth = "ResetHealth";
constexpr std::string_view kGetFuelRemaining0To1 = "GetFuelRemaining0To1";
constexpr std::string_view kGetHealth = "GetHealth";
constexpr std::string_view kGetMaxHealth = "GetMaxHealth";
constexpr std::string_view kSetDamageEnabled = "SetDamageEnabled";
constexpr std::string_view kIsDamageEnabled = "IsDamageEnabled";
constexpr std::string_view kSetHealth = "SetHealth";
constexpr std::string_view kGetBendPlayerPawn = "GetBendPlayerPawn";
constexpr std::string_view kSetStaminaToMax = "SetStaminaToMax";
constexpr std::string_view kSetFocusToMax = "SetFocusToMax";
constexpr std::string_view kIsAiming = "IsAiming";
// On the pawn. False with a throwable in hand.
constexpr std::string_view kIsAimingGun = "IsAimingGun";
constexpr std::string_view kBendCamFollow = "BendCamFollow";
constexpr std::string_view kGetActiveCam = "GetActiveCam";
constexpr std::string_view kLookAt = "LookAt";
constexpr std::string_view kLookAtPoint = "lookAtPoint";
constexpr std::string_view kLookAtTime = "Time";
constexpr std::string_view kInterruptable = "interruptable";
constexpr std::string_view kInstantUpdate = "InstantUpdate";
constexpr std::string_view kGetSocketLocation = "GetSocketLocation";
constexpr std::string_view kInSocketName = "InSocketName";
constexpr std::string_view kHead = "Head";
constexpr std::string_view kGetAttributePercentage = "GetAttributePercentage";
constexpr std::string_view kSetTakeHalfDamage = "SetTakeHalfDamage";
constexpr std::string_view kGetWorldManager = "GetWorldManager";
constexpr std::string_view kSetWorldTimeHour = "SetWorldTimeHour";
constexpr std::string_view kGetWorldTimeHour = "GetWorldTimeHour";
constexpr std::string_view kSetWorldTimeMultiplier = "SetWorldTimeMultiplier";
constexpr std::string_view kGetWorldTimeMultiplier = "GetWorldTimeMultiplier";
constexpr std::string_view kSetWorldTimeOfDay = "SetWorldTimeOfDay";
constexpr std::string_view kTimeOfDay = "TimeOfDay";
constexpr std::string_view kCanAdvanceDay = "CanAdvanceDay";
constexpr std::string_view kGetUserWaypointEndLocation = "GetUserWaypointEndLocation";
constexpr std::string_view kHasValidNavPath = "HasValidNavPath";
constexpr std::string_view kGetEndLocation = "GetEndLocation";
constexpr std::string_view kTeleportTo = "K2_TeleportTo";
constexpr std::string_view kGetActorLocation = "K2_GetActorLocation";
constexpr std::string_view kGetActorRotation = "K2_GetActorRotation";
constexpr std::string_view kGetRootComponent = "K2_GetRootComponent";
constexpr std::string_view kGetMovementComponent = "GetMovementComponent";
constexpr std::string_view kLineTraceSingle = "LineTraceSingle_NEW";
constexpr std::string_view kSetPhysicsLinearVelocity = "SetPhysicsLinearVelocity";
constexpr std::string_view kSetPhysicsAngularVelocity = "SetPhysicsAngularVelocity";
constexpr std::string_view kGetCameraLocation = "GetCameraLocation";
constexpr std::string_view kGetCameraRotation = "GetCameraRotation";

// Properties.
constexpr std::string_view kCanBeDamaged = "bCanBeDamaged";
// Set by the game's own animations, such as a grab escape. While set the pawn takes no damage and the AI holds attacks.
constexpr std::string_view kIgnoreDamage = "m_bIgnoreDamage";
constexpr std::string_view kIgnoreDamageExit = "IgnoreDamage_AnimNotifyExit";
// Grabs. A won button mash calls AttemptToBreakOutOfGrapple. A lost one plays a kill.
constexpr std::string_view kBendAttackManager = "BendAttackManager";
constexpr std::string_view kAttemptToBreakOutOfGrapple = "AttemptToBreakOutOfGrapple";
constexpr std::string_view kAttackManager = "m_pBendAttackManager";
constexpr std::string_view kIsBeingGrappled = "m_bIsBeingGrappled";
constexpr std::string_view kWillDieFromGrapple = "WillDieFromGrapple";
constexpr std::string_view kBendGrappleButtonPressEvent = "BendGrappleButtonPressEvent";
constexpr std::string_view kCurrentGrappleButtonEvent = "CurrentGrappleButtonEvent";
constexpr std::string_view kCompletionPercent = "CompletionPercent";
constexpr std::string_view kDefaultCompletionPercent = "defaultCompletionPercent";
constexpr std::string_view kOwner = "Owner";
constexpr std::string_view kAbilitySystemComponent = "AbilitySystemComponent";
constexpr std::string_view kStamina = "Stamina";
constexpr std::string_view kFocus = "Focus";
constexpr std::string_view kNoiseVolumeCrouchRun = "NoiseVolumeCrouchRun";
constexpr std::string_view kNoiseVolumeFastWalk = "NoiseVolumeFastWalk";
constexpr std::string_view kNoiseVolumeJog = "NoiseVolumeJog";
constexpr std::string_view kNoiseVolumeRun = "NoiseVolumeRun";
constexpr std::string_view kNoiseVolumeSprint = "NoiseVolumeSprint";
constexpr std::string_view kNoiseVolumeRoll = "NoiseVolumeRoll";
constexpr std::string_view kNoiseVolumeLand = "NoiseVolumeLand";
constexpr std::string_view kNoiseVolumeLadder = "NoiseVolumeLadder";
constexpr std::string_view kWeaponConfig = "WeaponConfig";
constexpr std::string_view kWeaponConfigOverride = "WeaponConfigOverride";
constexpr std::string_view kSoundData = "SoundData";
constexpr std::string_view kFireSoundAIVolume = "FireSoundAIVolume";
constexpr std::string_view kNumberOfUses = "NumberOfUses";
constexpr std::string_view kMissionWaypointMarker = "MissionWaypointMarker";
constexpr std::string_view kUserWaypointMarker = "UserWaypointMarker";
constexpr std::string_view kHealth = "Health";
constexpr std::string_view kMaxHealth = "MaxHealth";
constexpr std::string_view kUnderArmorHealth = "UnderArmorHealth";
constexpr std::string_view kCanTakeFallingDamage = "bCanTakeFallingDamage";
constexpr std::string_view kCanTakeFallingDamageBeforeLanding = "bCanTakeFallingDamageBeforeLanding";

// Parameters.
constexpr std::string_view kReturnValue = "ReturnValue";
constexpr std::string_view kEnabled = "enabled";
constexpr std::string_view kHalfDamage = "HalfDamage";
constexpr std::string_view kName = "Name";
constexpr std::string_view kWorldContext = "WorldContext";
constexpr std::string_view kWorldContextObject = "WorldContextObject";
constexpr std::string_view kHour = "Hour";
constexpr std::string_view kMultiplier = "Multiplier";
constexpr std::string_view kInfiniteAmmo = "InfiniteAmmo";
constexpr std::string_view kNumPoints = "NumPoints";
constexpr std::string_view kDestLocation = "DestLocation";
constexpr std::string_view kDestRotation = "DestRotation";
constexpr std::string_view kStart = "Start";
constexpr std::string_view kEnd = "End";
constexpr std::string_view kActorsToIgnore = "ActorsToIgnore";
constexpr std::string_view kOutHit = "OutHit";
constexpr std::string_view kIgnoreSelf = "bIgnoreSelf";
constexpr std::string_view kNewVel = "NewVel";
constexpr std::string_view kNewAngVel = "NewAngVel";

// Struct members.
constexpr std::string_view kImpactPoint = "ImpactPoint";
constexpr std::string_view kVelocity = "Velocity";
constexpr std::string_view kVectorX = "X";
constexpr std::string_view kVectorY = "Y";
constexpr std::string_view kVectorZ = "Z";
constexpr std::string_view kCount = "Count";
constexpr std::string_view kFOV = "FOV";
constexpr std::string_view kIsVisible = "IsVisible";
constexpr std::string_view kTimeDilation = "TimeDilation";
constexpr std::string_view kDurability = "durability";
constexpr std::string_view kHardPoint = "HardPoint";

// EWeaponHardPoint entry for the suppressor slot.
constexpr std::string_view kHardPointSilencer = "kWeaponHardPoint_Silencer";

// Gamepad key names from the Slate pad handlers. A device may send them with one of the prefixes.
constexpr std::string_view kPs4KeyPrefix = "PS4_";
constexpr std::string_view kXboxOneKeyPrefix = "XBoxOne_";
constexpr std::string_view kGamepadDPadUp = "Gamepad_DPad_Up";
constexpr std::string_view kGamepadDPadDown = "Gamepad_DPad_Down";
constexpr std::string_view kGamepadDPadLeft = "Gamepad_DPad_Left";
constexpr std::string_view kGamepadDPadRight = "Gamepad_DPad_Right";
constexpr std::string_view kGamepadFaceButtonBottom = "Gamepad_FaceButton_Bottom";
constexpr std::string_view kGamepadFaceButtonRight = "Gamepad_FaceButton_Right";
constexpr std::string_view kGamepadFaceButtonTop = "Gamepad_FaceButton_Top";
constexpr std::string_view kGamepadLeftShoulder = "Gamepad_LeftShoulder";
constexpr std::string_view kGamepadRightShoulder = "Gamepad_RightShoulder";
constexpr std::string_view kGamepadLeftThumbstick = "Gamepad_LeftThumbstick";
constexpr std::string_view kGamepadRightThumbstick = "Gamepad_RightThumbstick";
// The triggers also arrive as these digital presses once pulled past the engine's threshold.
constexpr std::string_view kGamepadLeftTrigger = "Gamepad_LeftTrigger";
constexpr std::string_view kGamepadRightTrigger = "Gamepad_RightTrigger";
// The trigger axes, which the game reads to aim and attack.
constexpr std::string_view kGamepadLeftTriggerAxis = "Gamepad_LeftTriggerAxis";
constexpr std::string_view kGamepadRightTriggerAxis = "Gamepad_RightTriggerAxis";

// Camps. Trust lives in the faction manager, credits on each camp's encampment data.
constexpr std::string_view kFactionManager = "FactionManager";
constexpr std::string_view kBendEncampmentData = "BendEncampmentData";
constexpr std::string_view kGetEncampmentDataForFaction = "GetEncampmentDataForFaction";
constexpr std::string_view kGainCredits = "GainCredits";
constexpr std::string_view kModifyTrust = "ModifyTrust";
constexpr std::string_view kSetTrust = "SetTrust";
constexpr std::string_view kGetTrust = "GetTrust";
constexpr std::string_view kCredits = "Credits";
constexpr std::string_view kTrustRequiredForLow = "TrustRequiredForLow";
constexpr std::string_view kTrustRequiredForMedium = "TrustRequiredForMedium";
constexpr std::string_view kTrustRequiredForHigh = "TrustRequiredForHigh";
constexpr std::string_view kTrustTotal = "TrustTotal";
constexpr std::string_view kType = "Type";
constexpr std::string_view kToGain = "toGain";
constexpr std::string_view kModification = "modification";
constexpr std::string_view kNotify = "notify";
constexpr std::string_view kTrust = "Trust";
// EAIFactionType entries. Lost Lake is Iron Mike's camp.
constexpr std::string_view kFactionCopeland = "Copeland";
constexpr std::string_view kFactionHotsprings = "Hotsprings";
constexpr std::string_view kFactionIronMikes = "IronMikes";
constexpr std::string_view kFactionDiamondLake = "DiamondLake";
constexpr std::string_view kFactionWizardIsland = "WizardIsland";

// Bike riding. The ride component sits on the pawn and leads to the bike's movement component.
constexpr std::string_view kBendRideVehicleComponent = "BendRideVehicleComponent";
constexpr std::string_view kBendMovementCompVehicleNoDrive = "BendMovementComp_VehicleNoDrive";
constexpr std::string_view kGetRideVehicleComponent = "GetRideVehicleComponent";
constexpr std::string_view kGetVehicleMovementComponent = "GetVehicleMovementComponent";
constexpr std::string_view kSetCanFallOffVehicle = "SetCanFallOffVehicle";
constexpr std::string_view kGetCanFallOffVehicle = "GetCanFallOffVehicle";
constexpr std::string_view kIsDriver = "IsDriver";
constexpr std::string_view kBoostReserve0To1 = "BoostReserve0To1";
constexpr std::string_view kEnable = "bEnable";
// Bike tuning. The speed override is in cm/s and replaces MaxSpeed while it is above -1.
constexpr std::string_view kVehiclePawn = "VehiclePawn";
constexpr std::string_view kInventoryBikeStorage = "InventoryBikeStorage";
constexpr std::string_view kSetMaxSpeedOverride = "SetMaxSpeedOverride";
constexpr std::string_view kRemoveMaxSpeedOverride = "RemoveMaxSpeedOverride";
constexpr std::string_view kOverrideSpeed = "overrideSpeed";
constexpr std::string_view kMaxSpeed = "MaxSpeed";
constexpr std::string_view kActivateBoostForTime = "ActivateBoostForTime";
// Silent bike. VehiclePawn reports a noise to the AI on its tick only while its speed is at or past this.
constexpr std::string_view kMakeNoiseThreshold = "MakeNoiseThreshold";
// Bike parts. Each camp's BendEncampmentData holds its mechanic's MerchantInventory, whose BikeParts struct has one
// MerchantStockItem list per slot. A stock item names its part by GameplayTag. The item manager also holds parts no
// mechanic sells. The parts you own and have fitted sit in the player's InventoryBikePartStorage.
constexpr std::string_view kBaseValue = "BaseValue";
constexpr std::string_view kMerchantInventory = "MerchantInventory";
constexpr std::string_view kMechanicDataAsset = "MechanicDataAsset";
constexpr std::string_view kEncampments = "Encampments";
constexpr std::string_view kBikeParts = "BikeParts";
constexpr std::string_view kDetails = "Details";
constexpr std::string_view kTrustTier = "TrustTier";
constexpr std::string_view kBikePartByTag = "BikePartByTag";
constexpr std::string_view kDisplayName = "DisplayName";
constexpr std::string_view kStats = "Stats";
constexpr std::string_view kFrame = "Frame";
constexpr std::string_view kTheme = "Theme";
constexpr std::string_view kInventoryItemMotorcyclePart = "InventoryItemMotorcyclePart";
constexpr std::string_view kInventoryBikePartStorage = "InventoryBikePartStorage";
constexpr std::string_view kBikePartStorage = "BikePartStorage";
constexpr std::string_view kAddPartFromInventoryItem = "AddPartFromInventoryItem";
constexpr std::string_view kEquipPartFromInventoryItem = "EquipPartFromInventoryItem";
constexpr std::string_view kEquipDefaultParts = "EquipDefaultParts";
constexpr std::string_view kApplyToVehicle = "ApplyToVehicle";
constexpr std::string_view kItemPart = "ItemPart";
constexpr std::string_view kVehicle = "Vehicle";
constexpr std::string_view kEquipSlots = "EquipSlots";
constexpr std::string_view kPart = "Part";
// Paints are skins, unlocked by tag. ApplyBikeSkin's SkinIndex 0, 1 and 2 write the Parts, Chassis and Tank tags.
constexpr std::string_view kUnlockSkin = "UnlockSkin";
constexpr std::string_view kApplyBikeSkin = "ApplyBikeSkin";
constexpr std::string_view kSkinTag = "SkinTag";
constexpr std::string_view kSkinIndex = "SkinIndex";
constexpr std::string_view kUnlockedSkinTags = "UnlockedSkinTags";
constexpr std::string_view kStoredSkinParts = "Stored_EquippedSkinTagParts";
constexpr std::string_view kStoredSkinChassis = "Stored_EquippedSkinTagChassis";
constexpr std::string_view kStoredSkinTank = "Stored_EquippedSkinTagTank";
constexpr std::string_view kSkinPaintPrefix = "Item.BikePart.Theme.Paint.";
constexpr std::string_view kSkinBasePrefix = "Item.BikePart.Theme.Base.";
constexpr std::string_view kSkinDecalPrefix = "Item.BikePart.Theme.Decal.";
// Custom accents. They go on the decal slot.
constexpr std::string_view kSkinTankPrefix = "Item.BikePart.Theme.Tank.";
// The finish is the tag part after the paint prefix, as in Item.BikePart.Theme.Paint.Matte.Burgundy.
constexpr std::string_view kSkinFinishes[] = {"Gloss", "Matte", "Metallic"};
constexpr std::string_view kHowLong = "HowLong";
constexpr std::string_view kIgnoreBoostDrain = "IgnoreBoostDrain";
constexpr std::string_view kNeedsBoostUnlocked = "NeedsBoostUnlocked";
constexpr std::string_view kBikeStorage = "BikeStorage";
constexpr std::string_view kFillBikeAmmo = "FillBikeAmmo";

// Map markers. The manager files each marker by kind, one bucket per EMiniMapLocation value.
constexpr std::string_view kMapLocationMgr = "MapLocationMgr";
constexpr std::string_view kMapLocation = "MapLocation";
constexpr std::string_view kMiniMapLocationComponent = "MiniMapLocationComponent";
constexpr std::string_view kGetMapLocationMgr = "GetMapLocationMgr";
constexpr std::string_view kGetLocationName = "GetLocationName";
constexpr std::string_view kPosition = "Position";
constexpr std::string_view kMapLocations = "MapLocations";
constexpr std::string_view kLocations = "Locations";
constexpr std::string_view kLocationType = "LocationType";
// Fast travel spots. The player's landing transform is worked out by the actor in world space.
constexpr std::string_view kMapLocationFastTravelActor = "MapLocationFastTravelActor";
constexpr std::string_view kGetMiniMapLocationComponent = "GetMiniMapLocationComponent";
constexpr std::string_view kFastTravelLocation = "FastTravelLocation";
constexpr std::string_view kPlayerFastTravelTransform = "PlayerFastTravelTransform";
constexpr std::string_view kTranslation = "Translation";
// EMiniMapLocation entries. Values are read from the UEnum at run time.
constexpr std::string_view kMapEncampment = "Encampment";
constexpr std::string_view kMapSafeHouse = "SafeHouse";
constexpr std::string_view kMapCampSite = "CampSite";
constexpr std::string_view kMapNeroCheckpoint = "NeroCheckpoint";
constexpr std::string_view kMapNestZone = "NestZone";
constexpr std::string_view kMapAmbushCamp = "AmbushCamp";
constexpr std::string_view kMapBunker = "Bunker";
constexpr std::string_view kMapHistoricalMarker = "HistoricalMarker";
constexpr std::string_view kMapFuelSupply = "FuelSupply";
constexpr std::string_view kMapObjective = "Objective";
constexpr std::string_view kMapSideObjective = "SideObjective";
constexpr std::string_view kMapMission = "Mission";
constexpr std::string_view kMapJob = "Job";
constexpr std::string_view kMapJobObjective = "JobObjective";
constexpr std::string_view kMapJobGiver = "JobGiver";
constexpr std::string_view kMapObjectiveRegion = "ObjectiveRegion";
// Jobs. Each active job's script holds the map markers it uses.
constexpr std::string_view kBendGameplayStatics = "BendGameplayStatics";
constexpr std::string_view kGetBendJobManager = "GetBendJobManager";
constexpr std::string_view kBendJobManager = "BendJobManager";
constexpr std::string_view kJobClassInfo = "JobClassInfo";
constexpr std::string_view kBendJobScript = "BendJobScript";
constexpr std::string_view kJobScriptReference = "JobScriptReference";
constexpr std::string_view kAllMiniMapActors = "AllMiniMapActors";
constexpr std::string_view kMiniMapActorsNotInUse = "MiniMapActorsNotInUse";
// The objective the HUD tracks. Each holder has an InWorldIconComponent, the marker with the distance.
constexpr std::string_view kBendObjective = "BendObjective";
constexpr std::string_view kBendJobMiniMapMarker = "BendJobMiniMapMarker";
constexpr std::string_view kBendGameMissionTrigger = "BendGameMissionTrigger";
constexpr std::string_view kSceneComponent = "SceneComponent";
constexpr std::string_view kIsObjectiveActive = "IsObjectiveActive";
constexpr std::string_view kIsIconActive = "IsIconActive";
constexpr std::string_view kInWorldIconComponent = "InWorldIconComponent";
constexpr std::string_view kIsCurrentlyActive = "IsCurrentlyActive";
constexpr std::string_view kJobHasFocus = "JobHasFocus";
constexpr std::string_view kCurrentlyTracked = "CurrentlyTracked";
// The map card a marker shows, which says what it really is better than its bucket.
constexpr std::string_view kRollOverType = "RollOverType";
constexpr std::string_view kRolloverNeroCheckpoint = "NeroCheckpoint";
constexpr std::string_view kRolloverInfestation = "InfestationZone";
constexpr std::string_view kRolloverAmbushCamp = "AmbushCamp";
constexpr std::string_view kGetLocationDescription = "GetLocationDescription";
// Fog of war over the map. A set bit is explored, and the bits are saved.
constexpr std::string_view kFogOfWar = "FogOfWar";
constexpr std::string_view kFillPixel = "FillPixel";
constexpr std::string_view kWorldLocationToPixel = "WorldLocationToPixel";
constexpr std::string_view kInWorldLocation = "InWorldLocation";
constexpr std::string_view kCopyDataToTexture = "CopyDataToTexture";
constexpr std::string_view kWorldSectorsMax = "WorldSectorsMax";
constexpr std::string_view kSetLocationType = "SetLocationType";

// Weapon handling. Recoil and spread groups on the weapon config and on part overrides.
constexpr std::string_view kCurWeaponConfig = "CurWeaponConfig";
constexpr std::string_view kAmmoData = "AmmoData";
constexpr std::string_view kInfiniteClip = "bInfiniteClip";
// The magazine. Full auto guns copy a looping fire sound's round count into the clip each tick.
constexpr std::string_view kDisableSoundAmmoSync = "DisableTheSoundSystemSettingAmmoInClip";
constexpr std::string_view kUseLoopingFireSound = "UseNewLoopingFireSoundSystem";
constexpr std::string_view kCurrentReloadState = "CurrentReloadState";
constexpr std::string_view kAmmoID = "AmmoID";
constexpr std::string_view kGetAmmoPerClip = "GetAmmoPerClip";
constexpr std::string_view kGetCurrentAmmoInClip = "GetCurrentAmmoInClip";
constexpr std::string_view kSetCurrentAmmoInClip = "SetCurrentAmmoInClip";
constexpr std::string_view kNewClipAmmo = "iNewClipAmmoAmt";
// Reload and fire rate.
constexpr std::string_view kSetReloadSpeedScalar = "SetReloadSpeedScalar";
constexpr std::string_view kScalar = "fScalar";
constexpr std::string_view kTimeBetweenShots = "TimeBetweenShots";
constexpr std::string_view kVehicleTimeBetweenShots = "VehicleTimeBetweenShots";
constexpr std::string_view kFocusModeTimeBetweenShots = "FocusModeTimeBetweenShots";
constexpr std::string_view kVehicleFocusModeTimeBetweenShots = "VehicleFocusModeTimeBetweenShots";
constexpr std::string_view kOverrideCoreWeaponData = "OverrideCoreWeaponData";
// Bike lock-on, which the game calls blindfire. The pawn's skill modifier scales the weapon's hit chance cap.
constexpr std::string_view kGetBlindFireAccuracySkillModifier = "GetBlindFireAccuracySkillModifier";
constexpr std::string_view kSetBlindFireAccuracySkillModifier = "SetBlindFireAccuracySkillModifier";
constexpr std::string_view kBlindFireAccuracyModifier = "BlindFireAccuracyModifier";
constexpr std::string_view kBendAudioManager = "BendAudioManager";
constexpr std::string_view kGetBendAudioManager = "GetBendAudioManager";
constexpr std::string_view kSetSoundsLocalRegisterValue = "SetSoundsLocalRegisterValue";
constexpr std::string_view kAudioComponent = "pAudioComponent";
constexpr std::string_view kRegisterIndex = "RegisterIndex";
constexpr std::string_view kRegisterValue = "RegisterValue";
constexpr std::string_view kGetAmmoCount = "GetAmmoCount";
constexpr std::string_view kGetAmmoMaxCount = "GetAmmoMaxCount";
constexpr std::string_view kSetAmmoCount = "SetAmmoCount";
constexpr std::string_view kItemCount = "ItemCount";
constexpr std::string_view kCoreData = "CoreData";
constexpr std::string_view kWeaponSway = "fWeaponSway";
constexpr std::string_view kWeaponSwayCrouching = "fWeaponSwayCrouching";
constexpr std::string_view kMeleeData = "MeleeData";
constexpr std::string_view kMeleeWearPerHit = "AmtOfHealthToTakeOffOfWpnPerHit";
constexpr std::string_view kRecoilUpData = "RecoilUpData";
constexpr std::string_view kRecoilRightData = "RecoilRightData";
constexpr std::string_view kRecoilShakeData = "RecoilShakeData";
constexpr std::string_view kMinRecoilAngle = "MinRecoilAngle";
constexpr std::string_view kMaxRecoilAngle = "MaxRecoilAngle";
constexpr std::string_view kCameraShakeRightLeftAngle = "CameraShakeRightLeftAngle";
constexpr std::string_view kCameraShakeUpDownAngle = "CameraShakeUpDownAngle";
constexpr std::string_view kAimedAccuracy = "AimedAccuracy";
constexpr std::string_view kVehicleAimedAccuracy = "VehicleAimedAccuracy";
constexpr std::string_view kMinAccuracyRadius = "MinAccuracyRadius";
constexpr std::string_view kMaxAccuracyRadius = "MaxAccuracyRadius";
constexpr std::string_view kNumDegreesIncRadiusPerShot = "NumDegreesIncRadiusPerShot";
constexpr std::string_view kMinReticleSize = "MinReticleSize";
constexpr std::string_view kMaxReticleSize = "MaxReticleSize";
constexpr std::string_view kOverrideUpRecoil = "OverrideUpRecoilWeaponData";
constexpr std::string_view kOverrideRightRecoil = "OverrideRightRecoilWeaponData";
constexpr std::string_view kOverrideRecoilShake = "OverrideRecoilShakeWeaponData";
constexpr std::string_view kOverrideAimedAccuracy = "OverrideAimedAccuracyWeaponData";

// Threats. The ambient event manager runs roadside events. The crowd manager runs the hordes.
constexpr std::string_view kBendAmbientEventManager = "BendAmbientEventManager";
constexpr std::string_view kBlacklistAmbientEvents = "BlacklistAmbientEvents";
constexpr std::string_view kResetBlacklistOfAmbientEvents = "ResetBlacklistOfAmbientEvents";
constexpr std::string_view kPause = "Pause";
constexpr std::string_view kUnpause = "Unpause";
constexpr std::string_view kIsPaused = "IsPaused";
constexpr std::string_view kForceUnload = "ForceUnload";
// Difficulty. BendGameplayStatics statics on the local BendPlayerController's saved difficulty byte. Entries are
// EGameDifficulty::Easy and so on, matched without the scope.
constexpr std::string_view kGetGameDifficulty = "GetGameDifficulty";
constexpr std::string_view kSetGameDifficulty = "SetGameDifficulty";
constexpr std::string_view kInGameDifficulty = "InGameDifficulty";
constexpr std::string_view kDifficultyEasy = "Easy";
constexpr std::string_view kDifficultyNormal = "Normal";
constexpr std::string_view kDifficultyHard = "Hard";
constexpr std::string_view kDifficultySurvival = "Survival";
constexpr std::string_view kDifficultyHard2 = "Hard2";
constexpr std::string_view kDifficultySurvival2 = "Survival2";
constexpr std::string_view kBendAIManager = "BendAIManager";
constexpr std::string_view kCrowdManagerActor = "CrowdManagerActor";
constexpr std::string_view kGetEnemiesWithinRadius = "GetEnemiesWithinRadius";
constexpr std::string_view kForceKill = "ForceKill";
constexpr std::string_view kForceHiddenFromCrowd = "ForceHiddenFromCrowd";
constexpr std::string_view kAllGroupsForceIgnoreAll = "AllGroups_ForceIgnoreAll";
constexpr std::string_view kDist = "Dist";
constexpr std::string_view kKiller = "killer";
constexpr std::string_view kForceRagdoll = "forceRagdoll";
// On-foot movement. The pawn copies BendPawn.MaxDesiredGroundSpeed into its movement's MaxWalkSpeed every frame it
// moves. SetMovementMode takes EMovementMode entries.
constexpr std::string_view kCharacterMovementComponent = "CharacterMovementComponent";
constexpr std::string_view kMaxWalkSpeedCrouched = "MaxWalkSpeedCrouched";
constexpr std::string_view kMaxDesiredGroundSpeed = "MaxDesiredGroundSpeed";
constexpr std::string_view kIsMovingOnGround = "IsMovingOnGround";
constexpr std::string_view kSetMovementMode = "SetMovementMode";
constexpr std::string_view kNewMovementMode = "NewMovementMode";
constexpr std::string_view kMoveNone = "MOVE_None";
constexpr std::string_view kMoveWalking = "MOVE_Walking";
constexpr std::string_view kGetLastMovementInputVector = "GetLastMovementInputVector";
constexpr std::string_view kSetActorEnableCollision = "SetActorEnableCollision";
constexpr std::string_view kNewActorEnableCollision = "bNewActorEnableCollision";
constexpr std::string_view kActorEnableCollision = "bActorEnableCollision";
constexpr std::string_view kSetActorLocation = "K2_SetActorLocation";
constexpr std::string_view kNewLocation = "NewLocation";
constexpr std::string_view kSweep = "bSweep";
constexpr std::string_view kTeleport = "bTeleport";
constexpr std::string_view kGetWorldDeltaSeconds = "GetWorldDeltaSeconds";
constexpr std::string_view kIsGamePaused = "IsGamePaused";
// Survival Vision reach on the BendPlayerController, the distance in use now. Unreal units.
constexpr std::string_view kCurrentFocusModeDistanceSetting = "CurrentFocusModeDistanceSetting";
// Combat. An actor and its components skip their tick while CustomTimeDilation is 0. BendPawn TakeDamage sets
// LastHitBy to the controller of each hit. The game's ApplyDamage has an extra DamagedBodyIndex, left at 0.
constexpr std::string_view kCustomTimeDilation = "CustomTimeDilation";
constexpr std::string_view kController = "Controller";
constexpr std::string_view kLastHitBy = "LastHitBy";
constexpr std::string_view kApplyDamage = "ApplyDamage";
constexpr std::string_view kDamagedActor = "DamagedActor";
constexpr std::string_view kBaseDamage = "BaseDamage";
constexpr std::string_view kEventInstigator = "EventInstigator";
constexpr std::string_view kDamageCauser = "DamageCauser";
constexpr std::string_view kHiddenFromCrowd = "bHiddenFromCrowd";
constexpr std::string_view kForce = "bForce";
constexpr std::string_view kBlacklist = "Blacklist";
constexpr std::string_view kBendAIController = "BendAIController";
constexpr std::string_view kResetDetection = "ResetDetection";
constexpr std::string_view kDude = "dude";
constexpr std::string_view kNPCs = "m_NPCs";
constexpr std::string_view kBendCrowdFunctionLibrary = "BendCrowdFunctionLibrary";
constexpr std::string_view kBendCrowdMemberHandle = "BendCrowdMemberHandle";
constexpr std::string_view kKillCrowdMember = "KillCrowdMember";
constexpr std::string_view kGetCrowdMemberLocation = "GetCrowdMemberLocation";
constexpr std::string_view kGetMaxCrowdMembersActive = "GetMaxCrowdMembersActive";
constexpr std::string_view kSetMaxCrowdMembersActive = "SetMaxCrowdMembersActive";
constexpr std::string_view kMaxActive = "MaxActive";
constexpr std::string_view kHandle = "Handle";
// EAmbientEventClass ambush entries. Values are read from the UEnum at run time.
constexpr std::string_view kAmbientAmbush = "EAmbientEventClass_Ambush";
constexpr std::string_view kAmbientAmbushBuilding = "EAmbientEventClass_AmbushBuilding";
constexpr std::string_view kAmbientAmbushCarCrash = "EAmbientEventClass_AmbushCarCrash";
constexpr std::string_view kAmbientAmbushClothesline = "EAmbientEventClass_AmbushClothesline";
constexpr std::string_view kAmbientAmbushLootNewt = "EAmbientEventClass_AmbushLootNewt";
constexpr std::string_view kAmbientAmbushMotorcycle = "EAmbientEventClass_AmbushMotorcycle";
constexpr std::string_view kAmbientAmbushMotorcycleInProgress = "EAmbientEventClass_AmbushMotorcycleInProgress";
constexpr std::string_view kAmbientAmbushPlayDead = "EAmbientEventClass_AmbushPlayDead";
constexpr std::string_view kAmbientAmbushSnare = "EAmbientEventClass_AmbushSnare";
constexpr std::string_view kAmbientAmbushSniper = "EAmbientEventClass_AmbushSniper";


// Progress completion, collectibles, trophies and the day count.
// Completion. Regions data holds one tag list per collectible kind in each region.
constexpr std::string_view kBendRegionsData = "BendRegionsData";
constexpr std::string_view kRegionsData = "RegionsData";
constexpr std::string_view kRegions = "Regions";
constexpr std::string_view kNeroRecorderCollectibles = "NeroRecorderCollectibles";
constexpr std::string_view kHistoricalMarkerCollectibles = "HistoricalMarkerCollectibles";
constexpr std::string_view kCharacterCollectibles = "CharacterCollectibles";
constexpr std::string_view kHerbologyCollectibles = "HerbologyCollectibles";
constexpr std::string_view kTourismCollectibles = "TourismCollectibles";
constexpr std::string_view kRIPSermonCollectibles = "RIPSermonCollectibles";
constexpr std::string_view kGetNestingZoneCompletedCount = "GetNestingZoneCompletedCount";
constexpr std::string_view kGetNeroCheckpointsCompletedCount = "GetNeroCheckpointsCompletedCount";
constexpr std::string_view kGetBunkersCompletedCount = "GetBunkersCompletedCount";
constexpr std::string_view kTotalCount = "TotalCount";
constexpr std::string_view kInventoryItemManager = "InventoryItemManager";
constexpr std::string_view kInventoryItemCollectible = "InventoryItemCollectible";
constexpr std::string_view kGetInventoryItemManager = "GetInventoryItemManager";
constexpr std::string_view kFindItemByTag = "FindItemByTag";
constexpr std::string_view kGetCollectibleID = "GetCollectibleID";
constexpr std::string_view kUnlockCollectible = "UnlockCollectible";
constexpr std::string_view kHasUnlockedCollectible = "HasUnlockedCollectible";
constexpr std::string_view kCollectibleID = "CollectibleID";
constexpr std::string_view kTag = "Tag";
// GameplayTag is a struct that holds one name.
constexpr std::string_view kGameplayTag = "GameplayTag";
constexpr std::string_view kTagName = "TagName";
constexpr std::string_view kItemTagContainer = "ItemTagContainer";
constexpr std::string_view kBaseTypeCollectible = "kBaseType_Collectible";
// Pieces of a collectible's tag that mark a kind the regions do not list.
constexpr std::string_view kTagFreeOregon = "FreeOregon";
constexpr std::string_view kTagSpeechesOnTheMount = "SpeechesOnTheMount";
constexpr std::string_view kTagSarah = "Radio.Sarah";
constexpr std::string_view kTagGuitar = "Guitar";

// FText to a string through the engine's own conversion.
constexpr std::string_view kKismetTextLibrary = "KismetTextLibrary";
constexpr std::string_view kConvTextToString = "Conv_TextToString";
constexpr std::string_view kInText = "InText";
// Journal storylines. The game mode's mission manager keeps them.
constexpr std::string_view kMissionManager = "MissionManager";
// Set while the title screen is up. A live player pawn and bike already exist behind it.
constexpr std::string_view kIsMainMenuActive = "bIsMainMenuActive";
constexpr std::string_view kBendGameMission = "BendGameMission";
constexpr std::string_view kStoryLineData = "StoryLineData";
constexpr std::string_view kBendStoryLineData = "BendStoryLineData";
constexpr std::string_view kStoryLines = "StoryLines";
constexpr std::string_view kStoryLineTitle = "StoryLineTitle";
constexpr std::string_view kStoryLineAssets = "StoryLineAssets";
constexpr std::string_view kMissionData = "MissionData";
constexpr std::string_view kJobData = "JobData";
constexpr std::string_view kBendMissionData = "BendMissionData";
constexpr std::string_view kCurrentMissionState = "CurrentMissionState";
constexpr std::string_view kMissionNameText = "MissionNameText";
constexpr std::string_view kMissionDescriptionText = "MissionDescriptionText";
constexpr std::string_view kStoredJobData = "StoredJobData";
constexpr std::string_view kJobNameText = "JobNameText";
constexpr std::string_view kJobDescriptionText = "JobDescriptionText";
constexpr std::string_view kPrimaryStoryLine = "PrimaryStoryLine";
// Achievements.
constexpr std::string_view kBendTrophyManager = "BendTrophyManager";
constexpr std::string_view kGetTrophyManager = "GetTrophyManager";
constexpr std::string_view kUnlock = "Unlock";
constexpr std::string_view kTrophies = "Trophies";
constexpr std::string_view kUnlockedFlag = "bUnlocked";
constexpr std::string_view kTrophyTag = "TrophyTag";
constexpr std::string_view kForceUnlock = "forceUnlock";
// Days gone on the pause menu.
constexpr std::string_view kGetWorldDaysGone = "GetWorldDaysGone";
constexpr std::string_view kSetWorldDaysGone = "SetWorldDaysGone";
constexpr std::string_view kDays = "Days";


// Discovery, world stats and the player level.
constexpr std::string_view kBunkers = "Bunkers";
constexpr std::string_view kNeroCheckpoints = "NeroCheckpoints";
constexpr std::string_view kNeroSites = "NeroSites";
constexpr std::string_view kBendBunkerData = "BendBunkerData";
constexpr std::string_view kBendNeroCheckpointData = "BendNeroCheckpointData";
constexpr std::string_view kDiscoverBunker = "DiscoverBunker";
constexpr std::string_view kSetCheckpointDiscovered = "SetCheckpointDiscovered";
constexpr std::string_view kDiscovered = "Discovered";
constexpr std::string_view kSetCheckpointClear = "SetCheckpointClear";
constexpr std::string_view kIsCleared = "IsCleared";
constexpr std::string_view kCleared = "Cleared";
constexpr std::string_view kSetInjectorUsed = "SetInjectorUsed";
constexpr std::string_view kInjectorUsed = "InjectorUsed";
// Horde Assault items. A static with no parameters that writes the Horde Assault profile.
constexpr std::string_view kDLCGameplayStatics = "DLCGameplayStatics";
constexpr std::string_view kGetEquippedBikeSkinBP = "GetEquippedBikeSkinBP";
constexpr std::string_view kEquipBikeSkinBP = "EquipBikeSkinBP";
// The challenge skin that means none is on.
constexpr std::string_view kDlcBikeDefault = "DLC.Bike.Default";
constexpr std::string_view kKey = "Key";
constexpr std::string_view kGiveAllItemsBP = "GiveAllItemsBP";
// XP multiplier. The player pawn's difficulty data scales earned XP by one float per difficulty.
constexpr std::string_view kDifficultyDataAsset = "DifficultyDataAsset";
constexpr std::string_view kBendDifficultyData = "BendDifficultyData";
constexpr std::string_view kExperienceMultiplier = "ExperienceMultiplier";
constexpr std::string_view kExperience = "Experience";
constexpr std::string_view kJobRefsInOrder = "JobRefsInOrder";
constexpr std::string_view kCurrentTrackedJob = "CurrentTrackedJob";
constexpr std::string_view kJobCurrentState = "JobCurrentState";
constexpr std::string_view kGetHordeCompletedCount = "GetHordeCompletedCount";
constexpr std::string_view kGetEncampmentJobCompletedCount = "GetEncampmentJobCompletedCount";
constexpr std::string_view kGetEncampmentDiscoveredCount = "GetEncampmentDiscoveredCount";
constexpr std::string_view kGetCompletionPercentage = "GetCompletionPercentage";
constexpr std::string_view kPlayerExperienceLevel = "PlayerExperienceLevel";
constexpr std::string_view kGetLevel = "GetLevel";
constexpr std::string_view kGetCurrentExperience = "GetCurrentExperience";
constexpr std::string_view kGetNextLevelExperience = "GetNextLevelExperience";
// The player's XP sits on the attribute manager. Its property has the same name as its class.
constexpr std::string_view kCharacterAttributeManager = "CharacterAttributeManager";
constexpr std::string_view kGetAttributeManager = "GetAttributeManager";
constexpr std::string_view kBaseXPForLevel = "BaseXPForLevel";
constexpr std::string_view kRequiredXPForLevel = "RequiredXPForLevel";
constexpr std::string_view kGetMaxLevel = "GetMaxLevel";
constexpr std::string_view kAddXP = "AddXP";
constexpr std::string_view kXp = "xp";
constexpr std::string_view kDebugSetLevel = "Debug_SetLevel";
constexpr std::string_view kNewLevel = "NewLevel";
// NERO injectors raise an attribute's level, which applies that level's row of the attribute table.
constexpr std::string_view kBendAttribute = "BendAttribute";
constexpr std::string_view kGetAttribute = "GetAttribute";
constexpr std::string_view kAdjustAttributeLevel = "AdjustAttributeLevel";
constexpr std::string_view kValue = "Value";
constexpr std::string_view kAttributeLevel = "AttributeLevel";
constexpr std::string_view kMaxAttributeLevel = "MaxAttributeLevel";
// Saving.
constexpr std::string_view kIsSafeForOWSave = "IsSafeForOWSave";
constexpr std::string_view kReasonForFailing = "ReasonForFailing";
constexpr std::string_view kBendQuickSave = "BendQuickSave";

// Items. Throwables, traps and distractions are added as their weapon item, grouped by the item wheel tag on the
// weapon item. Meds are consumables that heal or restore stamina or focus. Materials are what the Materials tab lists.
constexpr std::string_view kInventoryItem = "InventoryItem";
constexpr std::string_view kWeaponTypeRock = "kWeaponType_Rock";
// Item wheel sections. The game copies each weapon's WeaponWheelTag into its ItemTagContainer.
constexpr std::string_view kWheelTagThrow = "WeaponWheel.Throw";
constexpr std::string_view kWheelTagBait = "WeaponWheel.Bait";
constexpr std::string_view kWheelTagTrap = "WeaponWheel.Trap";
// Weapon items refills never add: props carried in the hands, debug flares and AI attacks.
constexpr std::string_view kWeaponIdGasCan = "kWeaponID_Gas_Can";
constexpr std::string_view kWeaponIdOxygenTank = "kWeaponID_Oxygen_Tank";
constexpr std::string_view kWeaponIdBearTrap = "kWeaponID_BearTrap";
constexpr std::string_view kWeaponIdFlare = "kWeaponID_Flare";
constexpr std::string_view kWeaponIdNoCollisionFlare = "kWeaponID_NoPawnCollisionFlare";
constexpr std::string_view kWeaponIdDroppableFlare = "kWeaponID_DroppableFlare";
constexpr std::string_view kWeaponIdFlareWithMap = "kWeaponID_FlareWithMap";
constexpr std::string_view kWeaponIdLantern = "kWeaponID_Lantern";
constexpr std::string_view kWeaponIdLanternWithPistol = "kWeaponID_LanternWithPistol";
constexpr std::string_view kWeaponIdBursterBurst = "kWeaponID_BursterBurst";
constexpr std::string_view kWeaponIdScreamerScream = "kWeaponID_ScreamerScream";
constexpr std::string_view kInventoryItemAmmo = "InventoryItemAmmo";
constexpr std::string_view kInventorySlot = "InventorySlot";
constexpr std::string_view kInventoryLootStorage = "InventoryLootStorage";
constexpr std::string_view kLootStorage = "LootStorage";
constexpr std::string_view kAddItem = "AddItem";
constexpr std::string_view kAddItemQuery = "AddItemQuery";
constexpr std::string_view kOutCountAdded = "OutCountAdded";
constexpr std::string_view kItem = "Item";
constexpr std::string_view kIndex = "Index";
constexpr std::string_view kGetAmmoItem = "GetAmmoItem";
constexpr std::string_view kFindItemByInventoryTypeAndIndex = "FindItemByInventoryTypeAndIndex";
constexpr std::string_view kSlots = "Slots";
constexpr std::string_view kGetInventoryItem = "GetInventoryItem";
constexpr std::string_view kBaseType = "BaseType";
constexpr std::string_view kWeaponType = "WeaponType";
constexpr std::string_view kInventoryWeaponItem = "InventoryWeaponItem";
constexpr std::string_view kInventoryItemConsumable = "InventoryItemConsumable";
constexpr std::string_view kBaseTypeWeapon = "kBaseType_Weapon";
constexpr std::string_view kBaseTypeConsumable = "kBaseType_Consumable";
constexpr std::string_view kGetItemCount = "GetItemCount";
constexpr std::string_view kKeyName = "KeyName";
constexpr std::string_view kInventoryItemRecipe = "InventoryItemRecipe";
constexpr std::string_view kCraftItem = "CraftItem";
constexpr std::string_view kGetRecipeID = "GetRecipeID";
constexpr std::string_view kRemoveItem = "RemoveItem";
constexpr std::string_view kBaseTypeRecipe = "kBaseType_Recipe";
constexpr std::string_view kBaseTypeCraftComponentType = "kBaseType_CraftComponentType";
constexpr std::string_view kBaseTypeUtility = "kBaseType_Utility";
constexpr std::string_view kBaseTypeCraftComponent = "kBaseType_CraftComponent";
constexpr std::string_view kCraftComponent = "CraftComponent";
constexpr std::string_view kWeaponPartLinkItem = "WeaponPartLinkItem";
// Materials tab entries that are not crafting components, and the link types that group items.
constexpr std::string_view kConsumableIdWaterHemlock = "kConsumableID_Herb_WaterHemlock";
constexpr std::string_view kConsumableIdCedarSapling = "kConsumableID_Cedar_Sapling";
constexpr std::string_view kUtilityIdPolystyrene = "kUtilityID_Polystyrene";
constexpr std::string_view kCraftComponentTypeHealth = "kCraftComponentType_Health";
constexpr std::string_view kCraftComponentTypeCocktail = "kCraftComponentType_Cocktail";
constexpr std::string_view kCraftComponentTypeValuable = "kCraftComponentType_Valuable";
constexpr std::string_view kCraftComponentTypeGunAccessory = "kCraftComponentType_GunAccessory";
constexpr std::string_view kCraftComponentTypeHerb = "kCraftComponentType_Herb";
constexpr std::string_view kCraftComponentTypeBerry = "kCraftComponentType_Berry";
constexpr std::string_view kCraftComponentTypeMushroom = "kCraftComponentType_Mushroom";
// Consumables the player never sees. Refills skip them.
constexpr std::string_view kConsumableIdTest = "kConsumableID_TestConsumable";
constexpr std::string_view kConsumableIdHeal = "kConsumableID_Heal";
constexpr std::string_view kConsumableIdBandageLarge = "kConsumableID_Bandage_Large";
constexpr std::string_view kConsumableIdBerry = "kConsumableID_Berry";
constexpr std::string_view kConsumableIdHerb = "kConsumableID_Herb";
constexpr std::string_view kConsumableIdMushroom = "kConsumableID_Mushroom";
constexpr std::string_view kConsumableIdMedkitSmall = "kConsumableID_Medkit_Small";
// Refill Ammo fills only gun and bow ammo.
constexpr std::string_view kWeaponTypePistol = "kWeaponType_Pistol";
constexpr std::string_view kWeaponTypeRifle = "kWeaponType_Rifle";
constexpr std::string_view kWeaponTypeAssault = "kWeaponType_Assault";
constexpr std::string_view kWeaponTypeSniper = "kWeaponType_Sniper";
constexpr std::string_view kWeaponTypeShotgun = "kWeaponType_Shotgun";
constexpr std::string_view kWeaponTypeHeavyMachineGun = "kWeaponType_HeavyMachineGun";
constexpr std::string_view kWeaponTypeSubMachineGun = "kWeaponType_SubMachineGun";
constexpr std::string_view kWeaponTypeSpecial = "kWeaponType_Special";
constexpr std::string_view kWeaponTypeCrossbow = "kWeaponType_Crossbow";
constexpr std::string_view kWeaponTypeMelee = "kWeaponType_Melee";
// The camp gun locker. A camp merchant buy adds the weapon item through AddInventoryWeaponToLocker, the same native
// the locker unlock calls. The locker is the player's InventoryEquipmentStorage. Its weapon list is native, see offsets.h.
constexpr std::string_view kInventoryGameplayStatics = "InventoryGameplayStatics";
constexpr std::string_view kInventoryEquipmentStorage = "InventoryEquipmentStorage";
constexpr std::string_view kGetPlayerEquipmentStorage = "GetPlayerEquipmentStorage";
constexpr std::string_view kAddInventoryWeaponToLocker = "AddInventoryWeaponToLocker";
constexpr std::string_view kRemoveInventoryWeaponFromLocker = "RemoveInventoryWeaponFromLocker";
// PlayerInventoryComponent. True for a story item, by its flag or the story items the game registered.
constexpr std::string_view kIsMissionItem = "IsMissionItem";
constexpr std::string_view kInventoryWeapon = "InventoryWeapon";
// The guns a player can own in the locker, by item key. The item manager also holds test guns, variants and NPC guns with player
// names, so the locker and the browser take only these. SMP9 and Lil' Stubby come in three conditions, marked with
// + and ++. Checked against three weapon guides, see .claude/notes/weapons-0011.md. 40 guns, 44 keys.
inline constexpr std::string_view kPlayerGuns[] = {
    // Sidearms.
    "kWeaponID_M9", "kWeaponID_SMP9", "kWeaponID_SMP9+", "kWeaponID_SMP9++", "kWeaponID_LilStubby",
    "kWeaponID_LilStubby+", "kWeaponID_LilStubby++", "kWeaponID_WessenPPC", "kWeaponID_P226", "kWeaponID_DesertEagle",
    "kWeaponID_TheMayor", "kWeaponID_FN57",
    // Primary.
    "kWeaponID_SavageM7", "kWeaponID_BoozersShotgun", "kWeaponID_AK47", "kWeaponID_Ruger22", "kWeaponID_ScorpionEvo",
    "kWeaponID_Mossberg590", "kWeaponID_Steyr_AUG", "kWeaponID_TOZ194", "kWeaponID_M4A1", "kWeaponID_M14",
    "kWeaponID_M50", "kWeaponID_M4Super90", "kWeaponID_MP5", "kWeaponID_DP12", "kWeaponID_PPSh-41",
    "kWeaponID_ColtRevolvingRifle", "kWeaponID_HenryBB", "kWeaponID_Thompson", "kWeaponID_NockVolley",
    "kWeaponID_BenelliNova", "kWeaponID_Tavor", "kWeaponID_HoneyBadger",
    // Special.
    "kWeaponID_M40", "kWeaponID_MG45", "kWeaponID_MSG90", "kWeaponID_Sako_TRG", "kWeaponID_RPD", "kWeaponID_AS50",
    "kWeaponID_MK43", "kWeaponID_CrossbowNormal", "kWeaponID_Crossbow_PreOrder", "kWeaponID_Dragunov",
};
// Guns a player crafts and uses from the item wheel. They go to the inventory, never the locker. The IPCA Stun Gun's
// recipe comes with the 18 pieces of IPCA tech.
inline constexpr std::string_view kCraftedGuns[] = {"kWeaponID_AirTaser"};
// Melee weapons a player can pick up or craft. The rest of the melee type are creature attacks, props and fists.
inline constexpr std::string_view kPlayerMelee[] = {
    "kWeaponID_BootKnife", "kWeaponID_2x4", "kWeaponID_FencePost", "kWeaponID_StoolLeg", "kWeaponID_BaseballBat",
    "kWeaponID_AluminumBaseballBat", "kWeaponID_FireAxe", "kWeaponID_Hatchet", "kWeaponID_MowerMachete",
    "kWeaponID_SledgeHammer", "kWeaponID_PickAxe", "kWeaponID_2x4_Spiked", "kWeaponID_SpikedBat",
    "kWeaponID_FencePost_Spiked", "kWeaponID_StoolLeg_Spiked", "kWeaponID_2x4_Axe", "kWeaponID_BatAxe",
    "kWeaponID_FencePost_Axe", "kWeaponID_StoolLeg_Axe", "kWeaponID_RipperAxe", "kWeaponID_RipperBladed",
    "kWeaponID_RipperBlunt", "kWeaponID_BaseballBat_Superior", "kWeaponID_SpikedBat_Superior",
    "kWeaponID_BatAxe_Superior",
};
// The boot knife is always carried, apart from the one melee weapon. Giving a melee weapon never takes it away.
inline constexpr std::string_view kBootKnives[] = {"kWeaponID_BootKnife", "kWeaponID_BootKnifeOBR"};
// A gun's condition, EWeaponRarity on its item, matched without the scope.
constexpr std::string_view kWeaponRarity = "WeaponRarity";
constexpr std::string_view kRarityDilapidated = "Dilapidated";
constexpr std::string_view kRarityCommon = "Common";
constexpr std::string_view kRarityUncommon = "Uncommon";
constexpr std::string_view kRarityRare = "Rare";
constexpr std::string_view kRarityMythicRare = "MythicRare";
constexpr std::string_view kRarityUnique = "Unique";
// An item's menu icon. IconTexture loads it when it is not loaded yet and returns the Texture2D.
constexpr std::string_view kIconTexture = "IconTexture";
constexpr std::string_view kTexture2D = "Texture2D";
// The blank texture the game gives an item that has no icon of its own.
constexpr std::string_view kIconSpacer = "Spacer";

// Camera. The free camera is the game's own debug camera switch.
constexpr std::string_view kSwitchCameraDebugMode = "SwitchCameraDebugMode";
constexpr std::string_view kIsDebugCamActive = "IsDebugCamActive";
constexpr std::string_view kGetDebugCam = "GetDebugCam";
// Held flags the player tick reads to move the debug camera up or down.
constexpr std::string_view kDebugCamUp = "DebugCamUp";
constexpr std::string_view kDebugCamDown = "DebugCamDown";
constexpr std::string_view kPressed = "pressed";
// The game's custom input blocker lets only the listed actions through. The free camera keeps move and look open.
constexpr std::string_view kEnablePlayerInputBlockerCustom = "EnablePlayerInputBlockerCustom";
constexpr std::string_view kDisablePlayerInputBlockerCustom = "DisablePlayerInputBlockerCustom";
constexpr std::string_view kAllowedActions = "AllowedActions";
constexpr std::string_view kMoveForwardAction = "MoveForward";
constexpr std::string_view kMoveRightAction = "MoveRight";
constexpr std::string_view kMoveForwardKeyAction = "MoveForwardKey";
constexpr std::string_view kMoveBackwardKeyAction = "MoveBackwardKey";
constexpr std::string_view kMoveLeftKeyAction = "MoveLeftKey";
constexpr std::string_view kMoveRightKeyAction = "MoveRightKey";
constexpr std::string_view kTurnAction = "Turn";
constexpr std::string_view kLookUpAction = "LookUp";
constexpr std::string_view kTurnDeltaAction = "TurnDelta";
constexpr std::string_view kLookUpDeltaAction = "LookUpDelta";
constexpr std::string_view kTogglePhotoMode = "TogglePhotoMode";
constexpr std::string_view kIsPhotoModeAvailable = "IsPhotoModeAvailable";
// The flashlight is a spot light on the player pawn.
constexpr std::string_view kSpotLightComponent = "SpotLightComponent";
constexpr std::string_view kSetIntensity = "SetIntensity";
constexpr std::string_view kSetOuterConeAngle = "SetOuterConeAngle";
constexpr std::string_view kSetInnerConeAngle = "SetInnerConeAngle";
constexpr std::string_view kSetAttenuationRadius = "SetAttenuationRadius";
constexpr std::string_view kNewIntensity = "NewIntensity";
constexpr std::string_view kNewOuterConeAngle = "NewOuterConeAngle";
constexpr std::string_view kNewInnerConeAngle = "NewInnerConeAngle";
constexpr std::string_view kNewRadius = "NewRadius";
constexpr std::string_view kIntensity = "Intensity";
constexpr std::string_view kOuterConeAngle = "OuterConeAngle";
constexpr std::string_view kInnerConeAngle = "InnerConeAngle";
constexpr std::string_view kAttenuationRadius = "AttenuationRadius";

// Markers. A pickup is loot or a plant in the world. Its item says what it is.
constexpr std::string_view kLevel = "Level";
constexpr std::string_view kBendInventoryPickup = "BendInventoryPickup";
constexpr std::string_view kDidPickup = "DidPickup";
constexpr std::string_view kIsAPlant = "IsAPlant";
// The blueprint classes of traps that have been set, and whether one is the player's. Only loaded where there's one, so
// the selftest can't look for them.
constexpr std::string_view kSetTraps[] = {"BP_BendInventoryPickup_Trap_C", "BP_BendInventoryPickup_Mine_C",
                                          "BP_BendInventoryPickup_IED_C"};
constexpr std::string_view kFriendlyTrap = "FriendlyTrap";
constexpr std::string_view kBendNest = "BendNest";
constexpr std::string_view kNestDestroyed = "m_Destroyed";
constexpr std::string_view kNestCompleted = "NestCompleted";
constexpr std::string_view kBurningInitiated = "BurningInitiated";
constexpr std::string_view kHidden = "bHidden";
constexpr std::string_view kCameraCache = "CameraCache";
constexpr std::string_view kPOV = "POV";
constexpr std::string_view kPlayerController = "PlayerController";
constexpr std::string_view kProjectWorldLocationToScreen = "ProjectWorldLocationToScreen";
constexpr std::string_view kWorldLocation = "WorldLocation";
constexpr std::string_view kScreenLocation = "ScreenLocation";
constexpr std::string_view kLocation = "Location";
constexpr std::string_view kRotation = "Rotation";
// EAIFactionType entries, matched without the scope.
constexpr std::string_view kGetFactionType = "GetFactionType";
constexpr std::string_view kAISwarmer = "Swarmer";
constexpr std::string_view kAINewt = "Newt";
constexpr std::string_view kAILootNewt = "LootNewt";
constexpr std::string_view kAIRagerBear = "RagerBear";
constexpr std::string_view kAIFreakCougar = "FreakCougar";
constexpr std::string_view kAIFreakWolf = "FreakWolf";
constexpr std::string_view kAIFreakCrow = "FreakCrow";
constexpr std::string_view kAIFreakDeer = "FreakDeer";
constexpr std::string_view kAIHorde = "Horde";
constexpr std::string_view kAIScreamer = "Screamer";
constexpr std::string_view kAIBreaker = "Breaker";
constexpr std::string_view kAIReacher = "Reacher";
constexpr std::string_view kAIBleacher = "Bleacher";
constexpr std::string_view kAIBurster = "Burster";
constexpr std::string_view kAISpitter = "Spitter";
constexpr std::string_view kAIPreBerserk = "PreBerserk";
constexpr std::string_view kAIBerserk = "Berserk";
constexpr std::string_view kAICannibal = "Cannibal";
constexpr std::string_view kAIMarauder = "Marauder";
constexpr std::string_view kAIMilitia = "Militia";
constexpr std::string_view kAIRipper = "RIP";
constexpr std::string_view kAIWolf = "Wolf";
constexpr std::string_view kAIBear = "Bear";
constexpr std::string_view kAICrow = "Crow";
constexpr std::string_view kAICougar = "Cougar";
constexpr std::string_view kAIDeer = "Deer";
// Deacon's model. A look is the asset with a character's body, parts and materials.
constexpr std::string_view kCharacter = "Character";
constexpr std::string_view kMesh = "Mesh";
constexpr std::string_view kSkinnedMeshComponent = "SkinnedMeshComponent";
constexpr std::string_view kSkeletalMeshComponent = "SkeletalMeshComponent";
constexpr std::string_view kSkeletalMesh = "SkeletalMesh";
constexpr std::string_view kSkeleton = "Skeleton";
constexpr std::string_view kRuntimeCompatibleSkeletons = "RuntimeCompatibleSkeletons";
constexpr std::string_view kPhysicsAsset = "PhysicsAsset";
constexpr std::string_view kBendSkeletalMeshLookBase = "BendSkeletalMeshLookBase";
constexpr std::string_view kSetVisibility = "SetVisibility";
constexpr std::string_view kNewVisibility = "bNewVisibility";
constexpr std::string_view kSetRelativeScale = "SetRelativeScale3D";
constexpr std::string_view kNewScale = "NewScale3D";
constexpr std::string_view kRelativeScale = "RelativeScale3D";
// The bone every character's height is told by.
constexpr std::string_view kHips = "hips";
constexpr std::string_view kPropagateToChildren = "bPropagateToChildren";
constexpr std::string_view kVisible = "bVisible";
constexpr std::string_view kMeshComponentUpdateFlag = "MeshComponentUpdateFlag";
constexpr std::string_view kAlwaysTickPoseAndRefreshBones = "AlwaysTickPoseAndRefreshBones";
constexpr std::string_view kLook = "Look";
constexpr std::string_view kSetLook = "SetLook";
constexpr std::string_view kNewLook = "NewLook";
constexpr std::string_view kNeedsToWorkWithRagdoll = "bNeedsToWorkWithRagdoll";
constexpr std::string_view kSetPhysicsAsset = "SetPhysicsAsset";
constexpr std::string_view kNewPhysicsAsset = "NewPhysicsAsset";
constexpr std::string_view kForceReInit = "bForceReInit";

}
