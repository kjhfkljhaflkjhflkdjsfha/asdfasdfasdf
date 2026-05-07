// Offsets.h
#pragma once
#include <cstddef>

namespace Offsets {
    constexpr std::ptrdiff_t UWorld = 0xE0B2F88;  // Updated
    constexpr std::ptrdiff_t GameInstance = 0x4D8;
    constexpr std::ptrdiff_t PersistentLevel = 0x128;  // Updated from 0x118 to 0x128
    constexpr std::ptrdiff_t ActorsArray = 0x100;  // Updated from 0x110
    constexpr std::ptrdiff_t ActorsCount = 0x108;  // New offset
    // Backwards-compatible aliases
    constexpr std::ptrdiff_t AActors = ActorsArray;
    constexpr std::ptrdiff_t LocalPlayers = 0x120;
    constexpr std::ptrdiff_t APlayerController = 0xA0;
    constexpr std::ptrdiff_t APlayerCameraManager = 0xC50;
    constexpr std::ptrdiff_t CameraCachePrivate = 0x10;
    constexpr std::ptrdiff_t ViewTargetTarget = 0xC60;
    constexpr std::ptrdiff_t AcknowledgedPawn = 0x3E8;
    constexpr std::ptrdiff_t PlayerNamePrivate = 0x3F0;
    constexpr std::ptrdiff_t PlayerState = 0x3B0;
    // Backwards-compatible alias
    constexpr std::ptrdiff_t APlayerState = PlayerState;
    constexpr std::ptrdiff_t PlayerNameDataPtr = 0x438;  // New offset
    constexpr std::ptrdiff_t PlayerNameCharCount = 0x440;  // New offset
    constexpr std::ptrdiff_t RootComponent = 0x228;
    constexpr std::ptrdiff_t RelativeLocation = 0x248;
    constexpr std::ptrdiff_t USkeletalMeshComponent = 0x430;
    constexpr std::ptrdiff_t BoundsScale = 0x4A8;
    constexpr std::ptrdiff_t LastSubmitTime = 0x4EC;
    constexpr std::ptrdiff_t LastRenderTimeOnScreen = 0x4F0;
    constexpr std::ptrdiff_t ComponentToWorld = 0x370;  // Updated from 0x360
    constexpr std::ptrdiff_t ActorID = 0x18;
    constexpr std::ptrdiff_t Super = 0xB0;
    constexpr std::ptrdiff_t HealthInfo = 0x530;
    constexpr std::ptrdiff_t HealthComponent = 0xD78;
    constexpr std::ptrdiff_t Health = 0x640;
    constexpr std::ptrdiff_t MaxHealth = 0x2E0;
    constexpr std::ptrdiff_t Shield = 0x140;
    constexpr std::ptrdiff_t TeamID = 0x822;
    constexpr std::ptrdiff_t InventoryComponent = 0xCB0;
    constexpr std::ptrdiff_t LocalCurrentItemActors = 0x4D0;
    constexpr std::ptrdiff_t WeaponQuality = 0x104;
    constexpr std::ptrdiff_t ComponentVelocity = 0x290;
    constexpr std::ptrdiff_t bIsBreaked = 0x1220;
    constexpr std::ptrdiff_t ControlRotation = 0x3F0;

    // New mesh offsets for bone decryption
    constexpr std::ptrdiff_t EncryptedBonePtr = 0x7F0;      // New offset
    constexpr std::ptrdiff_t SlotField = 0x870;             // New offset
    constexpr std::ptrdiff_t bRecentlyRendered = 0xA4F;     // New offset
    constexpr std::ptrdiff_t SourceBoneDataPtr = 0xB78;     // New offset
    constexpr std::ptrdiff_t BoneCount = 0xB80;             // New offset

    // Follow camera offset
    constexpr std::ptrdiff_t FollowCamPosition = 0x390;     // New offset

    // Decryption globals
    constexpr std::ptrdiff_t PlayerNameDecrypt = 0x12B0;
    constexpr std::ptrdiff_t BoneTransformUpdate = 0x2FF9DF0;
    constexpr std::ptrdiff_t BonePshufMask = 0xAD97CC0;
    constexpr std::ptrdiff_t NewShufMask = 0xADEAC80;
    constexpr std::ptrdiff_t ChunkXorMask = 0xADD0CA0;
    constexpr std::ptrdiff_t FNamePool = 0xDBE9E80;
    constexpr std::ptrdiff_t FNameKeyTable = 0xDB2E894;
}