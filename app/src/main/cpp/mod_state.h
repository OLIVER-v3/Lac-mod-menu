#pragma once
#include <cstdint>

namespace LACOffsets {
    // ពី PlayerControl ដែលអ្នករកបាន
    constexpr uintptr_t GetLocalPlayer = 0x14B9FD0; // RVA / Offset តាម Dump map
    constexpr uintptr_t Field_Team       = 0x70;
    constexpr uintptr_t Field_PlayerID   = 0x78;
    constexpr uintptr_t Field_SkinNameId = 0x80;
    constexpr uintptr_t Field_Role       = 0x98;
    constexpr uintptr_t Field_ChestBone  = 0x130;
    constexpr uintptr_t Field_IsGrounded = 0x1B9;
    constexpr uintptr_t Field_Health     = 0x270;
    constexpr uintptr_t Field_BodyParts  = 0x288;
    constexpr uintptr_t Field_Hips       = 0x290;

    // Placeholder Offsets (ត្រូវបំពេញបន្ថែមពី dump.cs របស់អ្នក)
    constexpr uintptr_t MoveSpeedFunc    = 0x000000; // ជំនួសដោយ Offset Speed ពិត
    constexpr uintptr_t PlayerListPtr    = 0x000000; // ជំនួសដោយ Offset Player List (PauseMenu / TeamListUI)
}

struct ModSettings {
    // Floating Button & Menu
    bool showFloatingBtn = true;
    bool showMenu = false;
    float btnX = 80.0f;
    float btnY = 220.0f;
    float btnRadius = 36.0f;

    // Speed
    bool enableSpeed = false;
    float speedMultiplier = 1.5f;

    // ESP
    bool enableESP = false;
    bool espBox = true;
    bool espLine = true;
    bool espDistance = true;
    bool espHealth = true;
    bool espTeam = true;
    bool espSkeleton = false;

    // Aimbot FOV
    bool enableAimbot = false;
    bool showFovCircle = true;
    float aimbotFov = 140.0f;
    float aimbotSmooth = 0.25f;
};

inline ModSettings g_Settings;
