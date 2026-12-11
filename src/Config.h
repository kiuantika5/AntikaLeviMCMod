#pragma once

#include <string>
#include <unordered_map>

struct EnchantConfig {
    bool enabled = true;
    int maxLevel = 255;
    bool allowUnsafeCombinations = true;
    std::unordered_map<std::string, int> perEnchantMax = {
        {"sharpness", 255},
        {"protection", 255},
        {"efficiency", 255},
        {"unbreaking", 255},
        {"fortune", 10},
        {"looting", 10}
    };
};

struct WebDisplayConfig {
    bool enabled = true;
    std::string targetBlock = "minecraft:black_concrete";
    std::string defaultUrl = "https://www.youtube.com";
    int maxScreenWidth = 16;
    int maxScreenHeight = 9;
    bool autoPlay = true;
};

struct ModConfig {
    int version = 1;
    EnchantConfig enchant{};
    WebDisplayConfig webDisplay{};
};
