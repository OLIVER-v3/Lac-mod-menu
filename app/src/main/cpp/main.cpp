#include <jni.h>
#include <pthread.h>
#include <unistd.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <limits>
#include <mutex>

#include "mod_state.h"
#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"
#include "backends/imgui_impl_android.h"
#include "dobby.h"

#define LOG_TAG "LAC_MOD"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

static bool g_ImGuiInitialized = false;
static uintptr_t g_Il2CppBase = 0;

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

static std::mutex g_PlayersMutex;
static std::vector<void*> g_TrackedPlayers;

// --- រក Base Address របស់ libil2cpp.so ---
uintptr_t getLibBase(const char* libName) {
    std::ifstream maps("/proc/self/maps");
    std::string line;
    while (std::getline(maps, line)) {
        if (line.find(libName) != std::string::npos) {
            size_t dashPos = line.find('-');
            if (dashPos != std::string::npos) {
                return std::stoull(line.substr(0, dashPos), nullptr, 16);
            }
        }
    }
    return 0;
}

// --- Safe Memory Read Helper ---
bool isAddressReadable(uintptr_t addr, size_t size = sizeof(void*)) {
    if (addr == 0 || addr > (std::numeric_limits<uintptr_t>::max() - size)) {
        return false;
    }
    static std::vector<std::pair<uintptr_t, uintptr_t>> ranges;
    static int counter = 0;
    if (ranges.empty() || (++counter % 120) == 0) {
        ranges.clear();
        std::ifstream maps("/proc/self/maps");
        std::string line;
        while (std::getline(maps, line)) {
            if (line.find("r") == std::string::npos) continue;
            size_t dash = line.find('-');
            size_t space = line.find(' ');
            if (dash != std::string::npos && space != std::string::npos) {
                uintptr_t start = std::stoull(line.substr(0, dash), nullptr, 16);
                uintptr_t end = std::stoull(line.substr(dash + 1, space - dash - 1), nullptr, 16);
                ranges.emplace_back(start, end);
            }
        }
    }
    for (const auto& r : ranges) {
        if (addr >= r.first && (addr + size) <= r.second) {
            return true;
        }
    }
    return false;
}

template <typename T>
bool safeRead(uintptr_t addr, T& out) {
    if (!isAddressReadable(addr, sizeof(T))) return false;
    std::memcpy(&out, reinterpret_cast<const void*>(addr), sizeof(T));
    return true;
}

template <typename T>
bool safeWrite(uintptr_t addr, const T& val) {
    if (!isAddressReadable(addr, sizeof(T))) return false;
    std::memcpy(reinterpret_cast<void*>(addr), &val, sizeof(T));
    return true;
}

// --- Math Helpers ---
float dist2D(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    return std::sqrt(dx * dx + dy * dy);
}

float dist3D(const Vec3& a, const Vec3& b) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float dz = b.z - a.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// --- Unity IL2CPP Function Call Wrappers ---
void* getLocalPlayer() {
    if (g_Il2CppBase == 0 || LACOffsets::PlayerControl_GetLocal == 0) return nullptr;
    uintptr_t fnAddr = g_Il2CppBase + LACOffsets::PlayerControl_GetLocal;
    if (!isAddressReadable(fnAddr, 4)) return nullptr;
    typedef void* (*GetLocalPlayerFn)();
    auto fn = reinterpret_cast<GetLocalPlayerFn>(fnAddr);
    return fn();
}

void* getMainCamera() {
    if (g_Il2CppBase == 0 || LACOffsets::Camera_GetMain == 0) return nullptr;
    uintptr_t fnAddr = g_Il2CppBase + LACOffsets::Camera_GetMain;
    if (!isAddressReadable(fnAddr, 4)) return nullptr;
    typedef void* (*CameraGetMainFn)();
    auto fn = reinterpret_cast<CameraGetMainFn>(fnAddr);
    return fn();
}

void* getComponentTransform(void* component) {
    if (!component || g_Il2CppBase == 0 || LACOffsets::Component_GetTransform == 0) return nullptr;
    uintptr_t fnAddr = g_Il2CppBase + LACOffsets::Component_GetTransform;
    if (!isAddressReadable(fnAddr, 4)) return nullptr;
    typedef void* (*GetTransformFn)(void*);
    auto fn = reinterpret_cast<GetTransformFn>(fnAddr);
    return fn(component);
}

bool getTransformPosition(void* transform, Vec3& outPos) {
    if (!transform || g_Il2CppBase == 0 || LACOffsets::Transform_GetPosition == 0) return false;
    uintptr_t fnAddr = g_Il2CppBase + LACOffsets::Transform_GetPosition;
    if (!isAddressReadable(fnAddr, 4)) return false;
    typedef void (*GetPosFn)(void*, Vec3*);
    auto fn = reinterpret_cast<GetPosFn>(fnAddr);
    fn(transform, &outPos);
    return true;
}

// WorldToScreen ដោយប្រើ Camera.WorldToScreenPoint (RVA 0x29D2624)
bool worldToScreen(void* camera, const Vec3& worldPos, const ImVec2& displaySize, ImVec2& outScreen, bool& outInFront) {
    outScreen = ImVec2(0, 0);
    outInFront = false;
    if (!camera || g_Il2CppBase == 0 || LACOffsets::Camera_WorldToScreenPoint == 0) return false;

    uintptr_t fnAddr = g_Il2CppBase + LACOffsets::Camera_WorldToScreenPoint;
    if (!isAddressReadable(fnAddr, 4)) return false;

    typedef void (*WorldToScreenFn)(void*, Vec3, Vec3*);
    auto fn = reinterpret_cast<WorldToScreenFn>(fnAddr);

    Vec3 screenPos{};
    fn(camera, worldPos, &screenPos);

    if (screenPos.z <= 0.01f) {
        outInFront = false;
        return false;
    }

    // Unity screen space: bottom-left (0,0) -> ImGui top-left (0,0)
    float scaleX = displaySize.x;
    float scaleY = displaySize.y;
    outScreen.x = screenPos.x;
    outScreen.y = scaleY - screenPos.y;
    outInFront = (outScreen.x >= -200.0f && outScreen.x <= scaleX + 200.0f &&
                  outScreen.y >= -200.0f && outScreen.y <= scaleY + 200.0f);
    return true;
}

// អាន Health និង Dead state ពី PlayerControl->playerHealth (0x270)
bool readPlayerHealth(uintptr_t playerAddr, int& outHealth, bool& outDead) {
    outHealth = 0;
    outDead = true;

    uintptr_t hpObj = 0;
    if (!safeRead<uintptr_t>(playerAddr + LACOffsets::Field_PlayerHealth, hpObj) || hpObj == 0) {
        return false;
    }

    int hpVal = 0;
    bool isDead = false;
    bool isLocalDead = false;

    if (!safeRead<int>(hpObj + LACOffsets::Health_Value, hpVal)) {
        return false;
    }
    safeRead<bool>(hpObj + LACOffsets::Health_Dead, isDead);
    safeRead<bool>(hpObj + LACOffsets::Health_LocalDead, isLocalDead);

    outHealth = hpVal;
    outDead = isDead || isLocalDead || (hpVal <= 0);
    return true;
}

// --- Hook PlayerControl.Update (0x14BB8D0) ដើម្បីប្រមូល PlayerControl active និងអនុវត្ត Speed ---
void (*orig_PlayerControl_Update)(void* instance) = nullptr;

void hooked_PlayerControl_Update(void* instance) {
    if (instance != nullptr) {
        {
            std::lock_guard<std::mutex> lock(g_PlayersMutex);
            if (std::find(g_TrackedPlayers.begin(), g_TrackedPlayers.end(), instance) == g_TrackedPlayers.end()) {
                if (g_TrackedPlayers.size() >= 128) {
                    g_TrackedPlayers.erase(g_TrackedPlayers.begin());
                }
                g_TrackedPlayers.push_back(instance);
            }
        }

        uintptr_t pAddr = reinterpret_cast<uintptr_t>(instance);
        if (g_Settings.enableSpeed) {
            float speed = 0.0f;
            if (safeRead<float>(pAddr + LACOffsets::Field_PlayerSpeed, speed) && speed > 0.0f && speed < 100.0f) {
                safeWrite<float>(pAddr + LACOffsets::Field_ClientSpeed, speed * g_Settings.speedMultiplier);
            }
        }
    }

    if (orig_PlayerControl_Update) {
        orig_PlayerControl_Update(instance);
    }
}

void collectPlayers(std::vector<void*>& outPlayers) {
    outPlayers.clear();
    std::lock_guard<std::mutex> lock(g_PlayersMutex);
    for (void* p : g_TrackedPlayers) {
        if (isAddressReadable(reinterpret_cast<uintptr_t>(p), 0x300)) {
            outPlayers.push_back(p);
        }
    }
}

// --- Draw Floating Button & Mod Menu ---
void drawFloatingButtonAndMenu(ImDrawList* drawList, const ImVec2& displaySize) {
    ImGuiIO& io = ImGui::GetIO();

    if (g_Settings.showFloatingBtn) {
        ImVec2 center(g_Settings.btnX, g_Settings.btnY);

        bool hovered = dist2D(io.MousePos.x, io.MousePos.y, center.x, center.y) <= g_Settings.btnRadius;
        if (hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            g_Settings.btnX += io.MouseDelta.x;
            g_Settings.btnY += io.MouseDelta.y;
            center = ImVec2(g_Settings.btnX, g_Settings.btnY);
        }

        ImU32 btnColor = g_Settings.showMenu ? IM_COL32(220, 60, 60, 230) : IM_COL32(45, 130, 230, 230);
        drawList->AddCircleFilled(center, g_Settings.btnRadius, btnColor, 36);
        drawList->AddCircle(center, g_Settings.btnRadius, IM_COL32(255, 255, 255, 220), 36, 2.5f);

        const char* label = g_Settings.showMenu ? "X" : "LAC";
        ImVec2 textSize = ImGui::CalcTextSize(label);
        drawList->AddText(
            ImVec2(center.x - textSize.x * 0.5f, center.y - textSize.y * 0.5f),
            IM_COL32(255, 255, 255, 255),
            label
        );

        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            g_Settings.showMenu = !g_Settings.showMenu;
        }
    }

    if (g_Settings.showMenu) {
        ImGui::SetNextWindowSize(ImVec2(430, 360), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(displaySize.x * 0.5f - 215, displaySize.y * 0.5f - 180), ImGuiCond_FirstUseEver);

        if (ImGui::Begin("LAC Mod Menu", &g_Settings.showMenu)) {
            if (ImGui::BeginTabBar("MainTabs")) {

                if (ImGui::BeginTabItem("Aimbot")) {
                    ImGui::Checkbox("Enable Aimbot FOV", &g_Settings.enableAimbot);
                    ImGui::Checkbox("Show FOV Circle", &g_Settings.showFovCircle);
                    ImGui::Checkbox("Team Check", &g_Settings.aimTeamCheck);
                    ImGui::SliderFloat("FOV Radius", &g_Settings.aimbotFov, 30.0f, 400.0f, "%.0f px");
                    ImGui::SliderFloat("Smoothness", &g_Settings.aimbotSmooth, 0.05f, 1.0f, "%.2f");
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("ESP")) {
                    ImGui::Checkbox("Enable ESP", &g_Settings.enableESP);
                    ImGui::Separator();
                    ImGui::Checkbox("Box ESP", &g_Settings.espBox);
                    ImGui::Checkbox("Line ESP", &g_Settings.espLine);
                    ImGui::Checkbox("Distance ESP", &g_Settings.espDistance);
                    ImGui::Checkbox("Health ESP", &g_Settings.espHealth);
                    ImGui::Checkbox("Team ESP", &g_Settings.espTeam);
                    ImGui::Checkbox("Skeleton ESP", &g_Settings.espSkeleton);
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("Speed")) {
                    ImGui::Checkbox("Enable Speed Multiplier", &g_Settings.enableSpeed);
                    ImGui::SliderFloat("Speed Multiplier", &g_Settings.speedMultiplier, 1.0f, 5.0f, "%.1fx");
                    ImGui::EndTabItem();
                }

                ImGui::EndTabBar();
            }
        }
        ImGui::End();
    }
}

// --- ESP & Aimbot FOV Render Loop ---
void renderESPAndAimbot(ImDrawList* drawList, const ImVec2& displaySize) {
    ImVec2 screenCenter(displaySize.x * 0.5f, displaySize.y * 0.5f);

    if (g_Settings.enableAimbot && g_Settings.showFovCircle) {
        drawList->AddCircle(
            screenCenter,
            g_Settings.aimbotFov,
            IM_COL32(255, 220, 50, 210),
            64,
            2.0f
        );
    }

    if (!g_Settings.enableESP && !g_Settings.enableAimbot) {
        return;
    }

    void* localPlayer = getLocalPlayer();
    if (!localPlayer) return;

    uintptr_t localTeamPtr = 0;
    safeRead<uintptr_t>(reinterpret_cast<uintptr_t>(localPlayer) + LACOffsets::Field_Team, localTeamPtr);

    Vec3 localPos{};
    void* localTransform = getComponentTransform(localPlayer);
    bool hasLocalPos = getTransformPosition(localTransform, localPos);

    void* mainCam = getMainCamera();

    std::vector<void*> players;
    collectPlayers(players);

    float bestFovDist = g_Settings.aimbotFov;
    ImVec2 bestTargetScreen(0, 0);
    bool foundTarget = false;

    for (void* p : players) {
        if (!p || p == localPlayer) continue;

        uintptr_t pAddr = reinterpret_cast<uintptr_t>(p);

        int health = 0;
        bool isDead = true;
        if (!readPlayerHealth(pAddr, health, isDead) || isDead) {
            continue;
        }

        uintptr_t pTeamPtr = 0;
        safeRead<uintptr_t>(pAddr + LACOffsets::Field_Team, pTeamPtr);
        bool isTeammate = (localTeamPtr != 0 && pTeamPtr == localTeamPtr);

        if (g_Settings.enableAimbot && g_Settings.aimTeamCheck && isTeammate) {
            continue;
        }

        void* chestBone = nullptr;
        void* hipsBone = nullptr;
        safeRead<void*>(pAddr + LACOffsets::Field_ChestBone, chestBone);
        safeRead<void*>(pAddr + LACOffsets::Field_Hips, hipsBone);

        Vec3 chestWorld{}, hipsWorld{};
        bool hasChest = getTransformPosition(chestBone, chestWorld);
        bool hasHips = getTransformPosition(hipsBone, hipsWorld);

        if (!hasChest && !hasHips) {
            void* pTrans = getComponentTransform(p);
            if (!getTransformPosition(pTrans, hipsWorld)) continue;
            chestWorld = Vec3{hipsWorld.x, hipsWorld.y + 1.2f, hipsWorld.z};
            hasChest = true;
            hasHips = true;
        }

        ImVec2 headScreen{}, feetScreen{}, aimScreen{};
        bool headInFront = false, feetInFront = false, aimInFront = false;

        Vec3 headEstimate = hasChest ? Vec3{chestWorld.x, chestWorld.y + 0.35f, chestWorld.z}
                                     : Vec3{hipsWorld.x, hipsWorld.y + 1.55f, hipsWorld.z};
        Vec3 feetEstimate = hasHips  ? Vec3{hipsWorld.x, hipsWorld.y - 0.85f, hipsWorld.z}
                                     : Vec3{chestWorld.x, chestWorld.y - 1.2f, chestWorld.z};
        Vec3 aimWorld = hasChest ? chestWorld : hipsWorld;

        bool okHead = worldToScreen(mainCam, headEstimate, displaySize, headScreen, headInFront);
        bool okFeet = worldToScreen(mainCam, feetEstimate, displaySize, feetScreen, feetInFront);
        bool okAim  = worldToScreen(mainCam, aimWorld, displaySize, aimScreen, aimInFront);

        if (g_Settings.enableAimbot && okAim && aimInFront) {
            float fovDist = dist2D(screenCenter.x, screenCenter.y, aimScreen.x, aimScreen.y);
            if (fovDist <= g_Settings.aimbotFov && fovDist < bestFovDist) {
                bestFovDist = fovDist;
                bestTargetScreen = aimScreen;
                foundTarget = true;
            }
        }

        if (g_Settings.enableESP && okHead && okFeet && headInFront && feetInFront) {
            float boxHeight = std::fabs(feetScreen.y - headScreen.y);
            float boxWidth = boxHeight * 0.5f;
            float left = headScreen.x - boxWidth * 0.5f;
            float top = headScreen.y;
            float right = headScreen.x + boxWidth * 0.5f;
            float bottom = feetScreen.y;

            ImU32 espColor = (g_Settings.espTeam && isTeammate)
                ? IM_COL32(70, 180, 255, 230)
                : IM_COL32(255, 70, 70, 230);

            if (g_Settings.espBox) {
                drawList->AddRect(ImVec2(left, top), ImVec2(right, bottom), espColor, 0.0f, 0, 2.0f);
            }

            if (g_Settings.espLine) {
                drawList->AddLine(ImVec2(screenCenter.x, displaySize.y), ImVec2(headScreen.x, bottom), espColor, 1.5f);
            }

            if (g_Settings.espHealth) {
                float hpRatio = std::fmax(0.0f, std::fmin(1.0f, static_cast<float>(health) / 100.0f));
                float barX = left - 6.0f;
                drawList->AddRectFilled(ImVec2(barX - 2.0f, top), ImVec2(barX + 2.0f, bottom), IM_COL32(0, 0, 0, 160));
                drawList->AddRectFilled(
                    ImVec2(barX - 2.0f, bottom - boxHeight * hpRatio),
                    ImVec2(barX + 2.0f, bottom),
                    IM_COL32(60, 230, 90, 230)
                );
            }

            if (g_Settings.espDistance && hasLocalPos) {
                Vec3 refWorld = hasHips ? hipsWorld : chestWorld;
                float meters = dist3D(localPos, refWorld);
                char infoBuf[64];
                if (g_Settings.espTeam) {
                    std::snprintf(infoBuf, sizeof(infoBuf), "%s | %.0fm", isTeammate ? "TEAM" : "ENEMY", meters);
                } else {
                    std::snprintf(infoBuf, sizeof(infoBuf), "%.0fm", meters);
                }
                drawList->AddText(ImVec2(left, bottom + 3.0f), IM_COL32(255, 255, 255, 240), infoBuf);
            }

            if (g_Settings.espSkeleton && okAim && aimInFront) {
                drawList->AddLine(headScreen, aimScreen, IM_COL32(255, 255, 255, 210), 1.5f);
                ImVec2 hipsScreen{};
                bool hipsInFront = false;
                if (worldToScreen(mainCam, hipsWorld, displaySize, hipsScreen, hipsInFront) && hipsInFront) {
                    drawList->AddLine(aimScreen, hipsScreen, IM_COL32(255, 255, 255, 210), 1.5f);
                }
            }
        }
    }

    if (g_Settings.enableAimbot && foundTarget) {
        drawList->AddLine(screenCenter, bestTargetScreen, IM_COL32(255, 220, 50, 220), 1.5f);
        drawList->AddCircle(bestTargetScreen, 8.0f, IM_COL32(255, 220, 50, 240), 20, 2.0f);
    }
}

// --- EGL SwapBuffers Hook ---
EGLBoolean (*orig_eglSwapBuffers)(EGLDisplay dpy, EGLSurface surface) = nullptr;

EGLBoolean hooked_eglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    EGLint w = 0, h = 0;
    eglQuerySurface(dpy, surface, EGL_WIDTH, &w);
    eglQuerySurface(dpy, surface, EGL_HEIGHT, &h);

    if (w > 0 && h > 0) {
        if (!g_ImGuiInitialized) {
            ImGui::CreateContext();
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.DisplaySize = ImVec2(static_cast<float>(w), static_cast<float>(h));

            ImGui::StyleColorsDark();
            ImGui_ImplAndroid_Init(nullptr);
            ImGui_ImplOpenGL3_Init("#version 300 es");
            g_ImGuiInitialized = true;
            LOGI("ImGui initialized (%dx%d)", w, h);
        }

        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(w), static_cast<float>(h));

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplAndroid_NewFrame();
        ImGui::NewFrame();

        ImDrawList* bgDraw = ImGui::GetBackgroundDrawList();
        renderESPAndAimbot(bgDraw, io.DisplaySize);
        drawFloatingButtonAndMenu(bgDraw, io.DisplaySize);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    return orig_eglSwapBuffers(dpy, surface);
}

void* modThread(void*) {
    while (g_Il2CppBase == 0) {
        g_Il2CppBase = getLibBase("libil2cpp.so");
        usleep(500000);
    }
    LOGI("Found libil2cpp.so at 0x%lx", static_cast<unsigned long>(g_Il2CppBase));

    void* eglSwapAddr = reinterpret_cast<void*>(eglSwapBuffers);
    if (eglSwapAddr != nullptr) {
        DobbyHook(eglSwapAddr, reinterpret_cast<void*>(hooked_eglSwapBuffers), reinterpret_cast<void**>(&orig_eglSwapBuffers));
    }

    if (LACOffsets::PlayerControl_Update != 0) {
        void* updateAddr = reinterpret_cast<void*>(g_Il2CppBase + LACOffsets::PlayerControl_Update);
        DobbyHook(updateAddr, reinterpret_cast<void*>(hooked_PlayerControl_Update), reinterpret_cast<void**>(&orig_PlayerControl_Update));
    }

    return nullptr;
}

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void* reserved) {
    (void)vm;
    (void)reserved;
    pthread_t t;
    pthread_create(&t, nullptr, modThread, nullptr);
    return JNI_VERSION_1_6;
}
