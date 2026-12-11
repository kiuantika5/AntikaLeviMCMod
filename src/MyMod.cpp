#include "MyMod.h"
#include <android/log.h>

#define LOG_TAG "AntikaLeviMCMod"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

MyMod& MyMod::instance() {
    static MyMod inst;
    return inst;
}

bool MyMod::load() {
    LOGI("Loading AntikaLeviMCMod...");
    return true;
}

bool MyMod::enable() {
    LOGI("%s", mConfig.welcomeMessage.c_str());
    return true;
}

bool MyMod::disable() {
    LOGI("Disabling AntikaLeviMCMod...");
    return true;
}

bool MyMod::unload() {
    LOGI("Unloading AntikaLeviMCMod...");
    return true;
}

extern "C" {
    __attribute__((visibility("default"))) void mod_load() {
        MyMod::instance().load();
    }

    __attribute__((visibility("default"))) void mod_enable() {
        MyMod::instance().enable();
    }

    __attribute__((visibility("default"))) void mod_disable() {
        MyMod::instance().disable();
    }

    __attribute__((visibility("default"))) void mod_unload() {
        MyMod::instance().unload();
    }
}
