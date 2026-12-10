#pragma once
#include <cstdint>

struct ModSettings {
    // Floating Button & Menu
    bool showFloatingBtn = true;
    bool showMenu = false;
    float btnX = 120.0f;
    float btnY = 260.0f;
    float btnRadius = 34.0f;

    // Aimbot FOV
    bool enableAimbot = false;
    bool showFovCircle = true;
    float aimbotFov = 140.0f;
    float aimbotSmooth = 0.25f;
    bool aimTeamCheck = true;

    // ESP
    bool enableESP = false;
    bool espBox = true;
    bool espLine = true;
    bool espDistance = true;
    bool espHealth = true;
    bool espTeam = true;
    bool espSkeleton = true;

    // Speed Hack
    bool enableSpeed = false;
    float speedMultiplier = 1.5f;
};

inline ModSettings g_Settings;

namespace LACOffsets {
    // Camera & Transform RVA (relative to libil2cpp.so base)
    inline uintptr_t Camera_GetMain                = 0x29D28A4;
    inline uintptr_t Camera_WorldToScreenPoint     = 0x29D2624;
    inline uintptr_t Camera_WorldToScreenPoint_Eye = 0x29D2414;
    inline uintptr_t Camera_GetWorldToCameraMatrix = 0x29D1EF8;
    inline uintptr_t Camera_GetProjectionMatrix    = 0x29D20A8;
    inline uintptr_t Component_GetTransform        = 0x2A08CB4;
    inline uintptr_t Transform_GetPosition         = 0x2A183B8;
    inline uintptr_t Transform_GetRotation         = 0x2A18754;
    inline uintptr_t Transform_SetRotation         = 0x2A18838;
    inline uintptr_t Transform_LookAt              = 0x2A19CC4;

    // PlayerControl & PlayersManager RVA
    inline uintptr_t PlayerControl_GetLocal        = 0x14B9FD0;
    inline uintptr_t PlayerControl_FixedUpdate     = 0x14BB1D4;
    inline uintptr_t PlayerControl_Update          = 0x14BB8D0;
    inline uintptr_t PlayerControl_GetPosition     = 0x14CF6B0;
    inline uintptr_t PlayerControl_ApplyPosRot     = 0x14CF32C;
    inline uintptr_t PlayerControl_ApplyRot      = 0x14CF5CC;

    inline uintptr_t PlayersManager_RegisterPlayer = 0x15763E0;
    inline uintptr_t PlayersManager_GetPlayer      = 0x157673C;
    inline uintptr_t PlayersManager_Unregister     = 0x157664C;

    // Optional: ប្រសិនបើមាន Static Class TypeInfo pointer សម្រាប់ PauseMenu / TeamListUI / PlayersManager
    inline uintptr_t PlayersManager_TypeInfo       = 0x0;
    inline uintptr_t PauseMenu_InstancePtr         = 0x0;
    inline uintptr_t TeamListUI_InstancePtr        = 0x0;

    // PlayerControl fields
    inline uintptr_t Field_Team                    = 0x70;
    inline uintptr_t Field_PlayerID                = 0x78;
    inline uintptr_t Field_SkinNameID              = 0x80;
    inline uintptr_t Field_Role                    = 0x98;
    inline uintptr_t Field_Status                  = 0xA0;
    inline uintptr_t Field_InputX                  = 0x10C;
    inline uintptr_t Field_InputY                  = 0x110;
    inline uintptr_t Field_MoveDirection           = 0x114;
    inline uintptr_t Field_CurrentVel              = 0xDC;
    inline uintptr_t Field_ChestBone               = 0x130;
    inline uintptr_t Field_HandRotOffset           = 0x13C;
    inline uintptr_t Field_AimAngle                = 0x148;
    inline uintptr_t Field_RecivedAngle            = 0x14C;
    inline uintptr_t Field_PlayerSpeed             = 0x164;
    inline uintptr_t Field_IsGrounded              = 0x1B9;
    inline uintptr_t Field_IsRunning               = 0x1BB;
    inline uintptr_t Field_Aiming                  = 0x260;
    inline uintptr_t Field_RecivedAiming           = 0x261;
    inline uintptr_t Field_OrbitCamera             = 0x268;
    inline uintptr_t Field_PlayerHealth            = 0x270;
    inline uintptr_t Field_PlayerWeapon            = 0x278;
    inline uintptr_t Field_BodyParts               = 0x288;
    inline uintptr_t Field_Hips                    = 0x290;
    inline uintptr_t Field_ClientSpeed             = 0x2DC;

    // PlayerHealth fields (PlayerControl + 0x270 -> PlayerHealth*)
    inline uintptr_t Health_PlayerControl          = 0x68;
    inline uintptr_t Health_Value                  = 0x70; // int
    inline uintptr_t Health_LocalDead              = 0x74; // bool
    inline uintptr_t Health_Dead                   = 0x75; // bool
    inline uintptr_t Health_JustGotDmg             = 0x76; // bool
    inline uintptr_t Health_HitInvincible          = 0x10E; // bool

    // Instance list fields (from dump)
    inline uintptr_t TeamList_PlayerControlsBlue   = 0x28;
    inline uintptr_t TeamList_PlayerControlsRed    = 0x30;
    inline uintptr_t PauseMenu_PlayerControls      = 0x40;
}
