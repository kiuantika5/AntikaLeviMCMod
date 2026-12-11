#pragma once

#include "Config.h"
#include <GLES3/gl3.h>
#include <jni.h>
#include <string>

struct BlockPos3 {
    int x = 0;
    int y = 0;
    int z = 0;
};

class WebDisplay {
public:
    static WebDisplay& instance();

    static void setJavaVM(JavaVM* vm);
    static JavaVM* javaVM();

    void applyConfig(const WebDisplayConfig& cfg);
    void updateFrame(bool glContextReady);
    bool onBlockInteract(const BlockPos3& pos, const std::string& blockId);
    bool checkAndActivateOakGrid4x4(const BlockPos3& anchor, const std::string& blockId);

    void setUrl(const std::string& url);
    void openWebViewJni(const std::string& url);
    void closeWebViewJni();

    const std::string& currentUrl() const { return mCurrentUrl; }
    bool isActive() const { return mActive; }
    bool isOverlayVisible() const { return mOverlayVisible; }
    GLuint textureId() const { return mTextureId; }

private:
    WebDisplay() = default;

    void ensureTextureAllocated();
    void releaseTexture();
    jobject getCurrentActivity(JNIEnv* env);
    bool attachOrLoadWebView(JNIEnv* env, const std::string& url);

    static JavaVM* sVm;

    bool mActive = false;
    std::string mTargetBlock = "minecraft:oak_planks";
    std::string mCurrentUrl = "https://www.youtube.com";
    int mMaxWidth = 16;
    int mMaxHeight = 9;
    bool mAutoPlay = true;

    bool mHasScreen = false;
    bool mOverlayVisible = false;
    BlockPos3 mAnchorPos{};
    GLuint mTextureId = 0;

    jobject mGlobalWebView = nullptr;
};
