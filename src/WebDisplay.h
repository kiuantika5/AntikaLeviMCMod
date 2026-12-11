#pragma once

#include "Config.h"
#include <GLES3/gl3.h>
#include <string>

struct BlockPos3 {
    int x = 0;
    int y = 0;
    int z = 0;
};

class WebDisplay {
public:
    static WebDisplay& instance();

    void applyConfig(const WebDisplayConfig& cfg);
    void updateFrame(bool glContextReady);
    bool onBlockInteract(const BlockPos3& pos, const std::string& blockId);

    void setUrl(const std::string& url);
    const std::string& currentUrl() const { return mCurrentUrl; }
    bool isActive() const { return mActive; }
    GLuint textureId() const { return mTextureId; }

private:
    WebDisplay() = default;

    void ensureTextureAllocated();
    void releaseTexture();

    bool mActive = false;
    std::string mTargetBlock = "minecraft:black_concrete";
    std::string mCurrentUrl = "https://www.youtube.com";
    int mMaxWidth = 16;
    int mMaxHeight = 9;
    bool mAutoPlay = true;

    bool mHasScreen = false;
    BlockPos3 mAnchorPos{};
    GLuint mTextureId = 0;
};
