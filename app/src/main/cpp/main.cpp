#include <jni.h>
#include <pthread.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>

#include "mod_state.h"
#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"
#include "backends/imgui_impl_android.h"
#include "dobby.h"

#define LOG_TAG "LAC_MOD"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

static bool g_ImGuiInitialized = false;
static uintptr_t g_Il2CppBase = 0;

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

// --- Safe Memory Read Helpers ---
template <typename T>
bool safeRead(uintptr_t addr, T& out) {
    if (addr == 0) return false;
    out = *reinterpret_cast<T*>(addr);
    return true;
}

// --- Speed Hack Hook ---
float (*orig_GetMoveSpeed)(void* instance) = nullptr;
float hooked_GetMoveSpeed(void* instance) {
    float val = orig_GetMoveSpeed ? orig_GetMoveSpeed(instance) : 0.0f;
    if (instance != nullptr && g_Settings.enableSpeed) {
        return val * g_Settings.speedMultiplier;
    }
    return val;
}

// --- 2D Distance Helper ---
float dist2D(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    return std::sqrt(dx * dx + dy * dy);
}

// --- Draw Floating Button & Mod Menu ---
void drawFloatingButtonAndMenu(ImDrawList* drawList, const ImVec2& displaySize) {
    ImGuiIO& io = ImGui::GetIO();

    if (g_Settings.showFloatingBtn) {
        ImVec2 center(g_Settings.btnX, g_Settings.btnY);

        // អូសប៊ូតុងអណ្តែតពេលចុច Mouse/Touch
        bool hovered = dist2D(io.MousePos.x, io.MousePos.y, center.x, center.y) <= g_Settings.btnRadius;
        if (hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            g_Settings.btnX += io.MouseDelta.x;
            g_Settings.btnY += io.MouseDelta.y;
            center = ImVec2(g_Settings.btnX, g_Settings.btnY);
        }

        // គូរប៊ូតុងអណ្តែត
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

        // ចុចដើម្បីបើក/បិទ Menu (មិនមែនកំពុងអូស)
        if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            g_Settings.showMenu = !g_Settings.showMenu;
        }
    }

    if (g_Settings.showMenu) {
        ImGui::SetNextWindowSize(ImVec2(420, 340), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(displaySize.x * 0.5f - 210, displaySize.y * 0.5f - 170), ImGuiCond_FirstUseEver);

        if (ImGui::Begin("LAC Mod Menu", &g_Settings.showMenu)) {
            if (ImGui::BeginTabBar("MainTabs")) {

                // Tab 1: Combat (Aimbot FOV)
                if (ImGui::BeginTabItem("Aimbot")) {
                    ImGui::Checkbox("Enable Aimbot FOV", &g_Settings.enableAimbot);
                    ImGui::Checkbox("Show FOV Circle", &g_Settings.showFovCircle);
                    ImGui::SliderFloat("FOV Radius", &g_Settings.aimbotFov, 30.0f, 400.0f, "%.0f px");
                    ImGui::SliderFloat("Smoothness", &g_Settings.aimbotSmooth, 0.05f, 1.0f, "%.2f");
                    ImGui::EndTabItem();
                }

                // Tab 2: Visuals (ESP)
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

                // Tab 3: Movement (Speed)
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

    // ១. គូររង្វង់ Aimbot FOV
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

    // ២. ទាញ Local Player តាម Offset 0x14B9FD0 ដែលអ្នករកបាន
    if (g_Il2CppBase != 0 && LACOffsets::GetLocalPlayer != 0) {
        typedef void* (*GetLocalPlayerFn)();
        auto getLocalFn = reinterpret_cast<GetLocalPlayerFn>(g_Il2CppBase + LACOffsets::GetLocalPlayer);
        void* localPlayer = getLocalFn();

        if (localPlayer != nullptr) {
            int localTeam = 0;
            safeRead<int>(reinterpret_cast<uintptr_t>(localPlayer) + LACOffsets::Field_Team, localTeam);
            (void)localTeam;
        }
    }

    // ៣. Loop បញ្ជីអ្នកលេង (ភ្ជាប់ Player List + WorldToScreen + Bones ពិតនៅពេលបំពេញ Offset បន្ថែម)
    // - ឆែក playerHealth (> 0)
    // - ប្រៀបធៀប team សម្រាប់ Team ESP / Enemy filter
    // - គូរ Box / Line / Distance / Health / Skeleton តាម Settings
    // - រកគោលដៅជិត screenCenter ជាងគេក្នុងរង្វង់ aimbotFov សម្រាប់ Aimbot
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

    // Hook eglSwapBuffers សម្រាប់គូរ Floating Button, Menu, ESP, និង FOV Circle
    void* eglSwapAddr = reinterpret_cast<void*>(eglSwapBuffers);
    if (eglSwapAddr != nullptr) {
        DobbyHook(eglSwapAddr, reinterpret_cast<void*>(hooked_eglSwapBuffers), reinterpret_cast<void**>(&orig_eglSwapBuffers));
    }

    // Hook Speed ប្រសិនបើបានបំពេញ Offset ពិតរួចហើយ
    if (LACOffsets::MoveSpeedFunc != 0) {
        void* speedAddr = reinterpret_cast<void*>(g_Il2CppBase + LACOffsets::MoveSpeedFunc);
        DobbyHook(speedAddr, reinterpret_cast<void*>(hooked_GetMoveSpeed), reinterpret_cast<void**>(&orig_GetMoveSpeed));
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
