#include "MyMod.h"
#include "ModMenu.h"
#include "WebDisplay.h"
#include <android/input.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <dlfcn.h>
#include <jni.h>
#include <nlohmann/json.hpp>
#include <shadowhook.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using json = nlohmann::json;

#define LOG_TAG "AntikaLeviMCMod"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static const std::string kConfigPath = "/storage/emulated/0/games/com.mojang/mods/AntikaLeviMCMod/config/config.json";

static constexpr uintptr_t kGetMaxLevelOffset = 0x0;
static constexpr uintptr_t kBlockUseOffset = 0x0;

namespace {

using EglSwapBuffersFn = EGLBoolean (*)(EGLDisplay dpy, EGLSurface surface);
using AInputQueueGetEventFn = int32_t (*)(AInputQueue* queue, AInputEvent** outEvent);

EglSwapBuffersFn gOrigEglSwapBuffers = nullptr;
AInputQueueGetEventFn gOrigAInputQueueGetEvent = nullptr;

void* gEglSwapStub = nullptr;
void* gInputQueueStub = nullptr;

uintptr_t getLibraryBaseAddress(const char* libName) {
    FILE* fp = std::fopen("/proc/self/maps", "r");
    if (!fp) {
        return 0;
    }

    char line[512];
    uintptr_t baseAddr = 0;

    while (std::fgets(line, sizeof(line), fp)) {
        if (std::strstr(line, libName)) {
            unsigned long start = 0;
            if (std::sscanf(line, "%lx-", &start) == 1) {
                baseAddr = static_cast<uintptr_t>(start);
                break;
            }
        }
    }

    std::fclose(fp);
    return baseAddr;
}

void saveConfigFile(const std::string& path, const ModConfig& cfg) {
    fs::create_directories(fs::path(path).parent_path());

    json j;
    j["version"] = cfg.version;
    j["enchant"] = {
        {"enabled", cfg.enchant.enabled},
        {"maxLevel", cfg.enchant.maxLevel},
        {"allowUnsafeCombinations", cfg.enchant.allowUnsafeCombinations},
        {"perEnchantMax", cfg.enchant.perEnchantMax}
    };
    j["webDisplay"] = {
        {"enabled", cfg.webDisplay.enabled},
        {"targetBlock", cfg.webDisplay.targetBlock},
        {"defaultUrl", cfg.webDisplay.defaultUrl},
        {"maxScreenWidth", cfg.webDisplay.maxScreenWidth},
        {"maxScreenHeight", cfg.webDisplay.maxScreenHeight},
        {"autoPlay", cfg.webDisplay.autoPlay}
    };

    std::ofstream out(path);
    if (out.is_open()) {
        out << j.dump(4);
    }
}

EGLBoolean hookedEglSwapBuffers(EGLDisplay dpy, EGLSurface surface) {
    SHADOWHOOK_STACK_SCOPE();

    auto& mod = MyMod::instance();
    auto& menu = ModMenu::instance();

    if (!menu.isInitialized()) {
        menu.init(dpy, surface);
    }

    bool& dirty = mod.configDirtyFlag();
    menu.render(mod.mutableConfig(), dirty);
    if (dirty) {
        saveConfigFile(kConfigPath, mod.config());
        WebDisplay::instance().applyConfig(mod.config().webDisplay);
        dirty = false;
        LOGI("Saved and applied updated config.json");
    }

    WebDisplay::instance().updateFrame(menu.isInitialized());

    if (gOrigEglSwapBuffers) {
        return gOrigEglSwapBuffers(dpy, surface);
    }
    return EGL_FALSE;
}

int32_t hookedAInputQueueGetEvent(AInputQueue* queue, AInputEvent** outEvent) {
    SHADOWHOOK_STACK_SCOPE();

    if (!gOrigAInputQueueGetEvent) {
        return -1;
    }

    int32_t status = gOrigAInputQueueGetEvent(queue, outEvent);
    if (status >= 0 && *outEvent != nullptr) {
        if (AInputEvent_getType(*outEvent) == AINPUT_EVENT_TYPE_MOTION) {
            int32_t actionMasked = AMotionEvent_getAction(*outEvent) & AMOTION_EVENT_ACTION_MASK;
            float x = AMotionEvent_getX(*outEvent, 0);
            float y = AMotionEvent_getY(*outEvent, 0);
            ModMenu::instance().onTouchEvent(actionMasked, x, y);
        }
    }
    return status;
}

void installSystemHooks() {
    int initRet = shadowhook_init(SHADOWHOOK_MODE_SHARED, false);
    if (initRet != 0) {
        LOGE("shadowhook_init failed: %s", shadowhook_to_errmsg(initRet));
        return;
    }

    gEglSwapStub = shadowhook_hook_sym_name(
        "libEGL.so",
        "eglSwapBuffers",
        reinterpret_cast<void*>(&hookedEglSwapBuffers),
        reinterpret_cast<void**>(&gOrigEglSwapBuffers)
    );
    if (gEglSwapStub) {
        LOGI("ShadowHook installed eglSwapBuffers hook successfully");
    } else {
        LOGE("Failed to hook eglSwapBuffers: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
    }

    gInputQueueStub = shadowhook_hook_sym_name(
        "libandroid.so",
        "AInputQueue_getEvent",
        reinterpret_cast<void*>(&hookedAInputQueueGetEvent),
        reinterpret_cast<void**>(&gOrigAInputQueueGetEvent)
    );
    if (gInputQueueStub) {
        LOGI("ShadowHook installed AInputQueue_getEvent hook successfully");
    } else {
        LOGE("Failed to hook AInputQueue_getEvent: %s", shadowhook_to_errmsg(shadowhook_get_errno()));
    }
}

} // namespace

MyMod& MyMod::instance() {
    static MyMod inst;
    return inst;
}

bool MyMod::load() {
    LOGI("Loading AntikaLeviMCMod config...");

    if (!fs::exists(kConfigPath)) {
        saveConfigFile(kConfigPath, mConfig);
        WebDisplay::instance().applyConfig(mConfig.webDisplay);
        LOGI("Created default config at %s", kConfigPath.c_str());
        return true;
    }

    try {
        std::ifstream in(kConfigPath);
        json j = json::parse(in);

        if (j.contains("enchant")) {
            auto& e = j["enchant"];
            mConfig.enchant.enabled = e.value("enabled", mConfig.enchant.enabled);
            mConfig.enchant.maxLevel = e.value("maxLevel", mConfig.enchant.maxLevel);
            mConfig.enchant.allowUnsafeCombinations = e.value("allowUnsafeCombinations", mConfig.enchant.allowUnsafeCombinations);
            if (e.contains("perEnchantMax") && e["perEnchantMax"].is_object()) {
                mConfig.enchant.perEnchantMax = e["perEnchantMax"].get<std::unordered_map<std::string, int>>();
            }
        }

        if (j.contains("webDisplay")) {
            auto& w = j["webDisplay"];
            mConfig.webDisplay.enabled = w.value("enabled", mConfig.webDisplay.enabled);
            mConfig.webDisplay.targetBlock = w.value("targetBlock", mConfig.webDisplay.targetBlock);
            mConfig.webDisplay.defaultUrl = w.value("defaultUrl", mConfig.webDisplay.defaultUrl);
            mConfig.webDisplay.maxScreenWidth = w.value("maxScreenWidth", mConfig.webDisplay.maxScreenWidth);
            mConfig.webDisplay.maxScreenHeight = w.value("maxScreenHeight", mConfig.webDisplay.maxScreenHeight);
            mConfig.webDisplay.autoPlay = w.value("autoPlay", mConfig.webDisplay.autoPlay);
        }

        WebDisplay::instance().applyConfig(mConfig.webDisplay);

        LOGI("Config loaded: enchant.maxLevel=%d, webDisplay.enabled=%d (%s)",
             mConfig.enchant.maxLevel,
             mConfig.webDisplay.enabled,
             mConfig.webDisplay.targetBlock.c_str());
    } catch (const std::exception& ex) {
        LOGE("Failed to parse config.json: %s", ex.what());
    }

    return true;
}

bool MyMod::enable() {
    installSystemHooks();

    uintptr_t base = getLibraryBaseAddress("libminecraftpe.so");
    if (base == 0) {
        LOGE("libminecraftpe.so not yet mapped in /proc/self/maps");
        return true;
    }

    if (mConfig.enchant.enabled) {
        if (kGetMaxLevelOffset == 0) {
            LOGI("libminecraftpe.so base=0x%zx; set kGetMaxLevelOffset for your Minecraft version to activate enchant hook",
                 static_cast<size_t>(base));
        } else {
            LOGI("Enchant hook target=0x%zx", static_cast<size_t>(base + kGetMaxLevelOffset));
        }
    }

    if (mConfig.webDisplay.enabled) {
        if (kBlockUseOffset == 0) {
            LOGI("WebDisplay enabled on %s; set kBlockUseOffset to hook block interactions",
                 mConfig.webDisplay.targetBlock.c_str());
        } else {
            LOGI("WebDisplay block interact hook target=0x%zx", static_cast<size_t>(base + kBlockUseOffset));
        }
    }

    return true;
}

bool MyMod::disable() {
    if (gEglSwapStub) {
        shadowhook_unhook(gEglSwapStub);
        gEglSwapStub = nullptr;
    }
    if (gInputQueueStub) {
        shadowhook_unhook(gInputQueueStub);
        gInputQueueStub = nullptr;
    }
    return true;
}

bool MyMod::unload() { return true; }

extern "C" {
    JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
        WebDisplay::setJavaVM(vm);
        return JNI_VERSION_1_6;
    }

    __attribute__((visibility("default"))) void mod_load() { MyMod::instance().load(); }
    __attribute__((visibility("default"))) void mod_enable() { MyMod::instance().enable(); }
    __attribute__((visibility("default"))) void mod_disable() { MyMod::instance().disable(); }
    __attribute__((visibility("default"))) void mod_unload() { MyMod::instance().unload(); }
}
