#pragma once

#include "Config.h"
#include <EGL/egl.h>

class ModMenu {
public:
    static ModMenu& instance();

    void init(EGLDisplay display, EGLSurface surface);
    void onTouchEvent(int action, float x, float y);
    void render(ModConfig& config, bool& configDirty);

    bool isInitialized() const { return mInitialized; }
    bool wantsTouchCapture() const;

private:
    ModMenu() = default;
    bool mInitialized = false;
    bool mMenuOpen = true;
};
