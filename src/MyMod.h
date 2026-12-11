#pragma once

#include "Config.h"

class MyMod {
public:
    static MyMod& instance();

    bool load();
    bool enable();
    bool disable();
    bool unload();

    const ModConfig& config() const { return mConfig; }

private:
    MyMod() = default;
    ModConfig mConfig{};
};
