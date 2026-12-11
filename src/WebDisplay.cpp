#include "WebDisplay.h"
#include <android/log.h>

#define LOG_TAG "AntikaLeviMCMod-WebDisplay"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

WebDisplay& WebDisplay::instance() {
    static WebDisplay inst;
    return inst;
}

void WebDisplay::ensureTextureAllocated() {
    if (mTextureId != 0) {
        return;
    }

    glGenTextures(1, &mTextureId);
    glBindTexture(GL_TEXTURE_2D, mTextureId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void WebDisplay::releaseTexture() {
    if (mTextureId != 0) {
        glDeleteTextures(1, &mTextureId);
        mTextureId = 0;
    }
}

void WebDisplay::applyConfig(const WebDisplayConfig& cfg) {
    bool wasEnabled = mActive;
    mActive = cfg.enabled;
    mTargetBlock = cfg.targetBlock.empty() ? "minecraft:black_concrete" : cfg.targetBlock;
    mMaxWidth = cfg.maxScreenWidth > 0 ? cfg.maxScreenWidth : 16;
    mMaxHeight = cfg.maxScreenHeight > 0 ? cfg.maxScreenHeight : 9;
    mAutoPlay = cfg.autoPlay;

    if (!cfg.defaultUrl.empty() && cfg.defaultUrl != mCurrentUrl) {
        mCurrentUrl = cfg.defaultUrl;
    }

    if (!mActive && wasEnabled) {
        mHasScreen = false;
        releaseTexture();
        LOGI("WebDisplay turned OFF");
    } else if (mActive) {
        LOGI("WebDisplay synced: block=%s, size=%dx%d, url=%s",
             mTargetBlock.c_str(), mMaxWidth, mMaxHeight, mCurrentUrl.c_str());
    }
}

bool WebDisplay::onBlockInteract(const BlockPos3& pos, const std::string& blockId) {
    if (!mActive || blockId != mTargetBlock) {
        return false;
    }

    mAnchorPos = pos;
    mHasScreen = true;
    LOGI("WebDisplay screen anchored at (%d, %d, %d) on %s -> %s",
         pos.x, pos.y, pos.z, blockId.c_str(), mCurrentUrl.c_str());
    return true;
}

void WebDisplay::setUrl(const std::string& url) {
    if (url.empty()) {
        return;
    }
    mCurrentUrl = url;
    if (mActive && mHasScreen) {
        LOGI("WebDisplay navigating to %s", mCurrentUrl.c_str());
    }
}

void WebDisplay::updateFrame(bool glContextReady) {
    if (!mActive || !mHasScreen || !glContextReady) {
        return;
    }
    ensureTextureAllocated();
}
