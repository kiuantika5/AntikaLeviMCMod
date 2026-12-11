#pragma once

#include "Config.h"

class MyMod {
public:
    static MyMod& instance();

    bool load();
    bool enable();
    bool disable();
    bool unload();

    ModConfig& mutableConfig() { return mConfig; }
    const ModConfig& config() const { return mConfig; }
    bool& configDirtyFlag() { return mConfigDirty; }

private:
    MyMod() = default;
    ModConfig mConfig{};
    bool mConfigDirty = false;
};
