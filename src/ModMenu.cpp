#include "ModMenu.h"
#include "WebDisplay.h"
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <cstring>

ModMenu& ModMenu::instance() {
    static ModMenu inst;
    return inst;
}

void ModMenu::init(EGLDisplay display, EGLSurface surface) {
    if (mInitialized) {
        return;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.FontGlobalScale = 2.2f;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 12.0f;
    style.FrameRounding = 8.0f;
    style.GrabMinSize = 28.0f;
    style.ScrollbarSize = 28.0f;

    ImGui_ImplOpenGL3_Init("#version 300 es");

    EGLint width = 0, height = 0;
    eglQuerySurface(display, surface, EGL_WIDTH, &width);
    eglQuerySurface(display, surface, EGL_HEIGHT, &height);
    if (width > 0 && height > 0) {
        io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    }

    mInitialized = true;
}

bool ModMenu::wantsTouchCapture() const {
    if (!mInitialized) {
        return false;
    }
    return ImGui::GetIO().WantCaptureMouse;
}

void ModMenu::onTouchEvent(int action, float x, float y) {
    if (!mInitialized) {
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent(x, y);

    if (action == 0) {
        io.AddMouseButtonEvent(0, true);
    } else if (action == 1 || action == 3) {
        io.AddMouseButtonEvent(0, false);
    }
}

void ModMenu::render(ModConfig& config, bool& configDirty) {
    if (!mInitialized) {
        return;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();

    ImGui::SetNextWindowPos(ImVec2(40.0f, 120.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(540.0f, 660.0f), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("Antika Menu (Drag Me)", &mMenuOpen, ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextColored(ImVec4(0.4f, 0.9f, 0.6f, 1.0f), "Enchantment Limits");
        ImGui::Separator();

        if (ImGui::Checkbox("Enable Custom Enchant Limits", &config.enchant.enabled)) {
            configDirty = true;
        }
        if (ImGui::SliderInt("Max Enchant Level", &config.enchant.maxLevel, 5, 255)) {
            configDirty = true;
        }
        if (ImGui::Checkbox("Allow Unsafe Combinations", &config.enchant.allowUnsafeCombinations)) {
            configDirty = true;
        }

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f), "4x4 Oak Planks / WebDisplay");
        ImGui::Separator();

        if (ImGui::Checkbox("Turn On WebDisplay", &config.webDisplay.enabled)) {
            configDirty = true;
        }

        const char* blockTargets[] = {
            "minecraft:oak_planks",
            "minecraft:black_concrete",
            "minecraft:black_wool",
            "minecraft:obsidian",
            "minecraft:crying_obsidian",
            "minecraft:coal_block"
        };
        static int selectedBlock = 0;
        if (ImGui::Combo("Attach Block (4x4)", &selectedBlock, blockTargets, IM_ARRAYSIZE(blockTargets))) {
            config.webDisplay.targetBlock = blockTargets[selectedBlock];
            configDirty = true;
        }

        static char urlBuf[256] = "https://www.youtube.com";
        if (ImGui::InputText("Display URL", urlBuf, sizeof(urlBuf))) {
            config.webDisplay.defaultUrl = urlBuf;
            configDirty = true;
        }

        if (ImGui::Button("Attach Antika Menu (4x4 Oak Planks)", ImVec2(-1.0f, 52.0f))) {
            WebDisplay::instance().checkAndActivateOakGrid4x4({0, 64, 0}, "minecraft:oak_planks");
        }

        if (ImGui::Button("Hide Display", ImVec2(-1.0f, 48.0f))) {
            WebDisplay::instance().closeWebViewJni();
        }

        ImGui::Spacing();
        if (ImGui::Button("Save Config to Disk", ImVec2(-1.0f, 52.0f))) {
            configDirty = true;
        }
    }
    ImGui::End();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
