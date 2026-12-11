#include "WebDisplay.h"
#include <android/log.h>

#define LOG_TAG "AntikaLeviMCMod-WebDisplay"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

JavaVM* WebDisplay::sVm = nullptr;

void WebDisplay::setJavaVM(JavaVM* vm) {
    sVm = vm;
    LOGI("Captured JavaVM=%p", reinterpret_cast<void*>(vm));
}

JavaVM* WebDisplay::javaVM() {
    return sVm;
}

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
    mTargetBlock = cfg.targetBlock.empty() ? "minecraft:oak_planks" : cfg.targetBlock;
    mMaxWidth = cfg.maxScreenWidth > 0 ? cfg.maxScreenWidth : 16;
    mMaxHeight = cfg.maxScreenHeight > 0 ? cfg.maxScreenHeight : 9;
    mAutoPlay = cfg.autoPlay;

    if (!cfg.defaultUrl.empty() && cfg.defaultUrl != mCurrentUrl) {
        mCurrentUrl = cfg.defaultUrl;
    }

    if (!mActive && wasEnabled) {
        mHasScreen = false;
        releaseTexture();
        closeWebViewJni();
        LOGI("WebDisplay turned OFF");
    } else if (mActive) {
        LOGI("WebDisplay synced: block=%s, size=%dx%d, url=%s",
             mTargetBlock.c_str(), mMaxWidth, mMaxHeight, mCurrentUrl.c_str());
    }
}

jobject WebDisplay::getCurrentActivity(JNIEnv* env) {
    jclass activityThreadCls = env->FindClass("android/app/ActivityThread");
    if (!activityThreadCls) {
        env->ExceptionClear();
        return nullptr;
    }

    jmethodID currentThreadMid = env->GetStaticMethodID(
        activityThreadCls, "currentActivityThread", "()Landroid/app/ActivityThread;");
    jobject activityThread = env->CallStaticObjectMethod(activityThreadCls, currentThreadMid);
    if (!activityThread) {
        env->ExceptionClear();
        return nullptr;
    }

    jfieldID mActivitiesFid = env->GetFieldID(
        activityThreadCls, "mActivities", "Landroid/util/ArrayMap;");
    if (!mActivitiesFid) {
        env->ExceptionClear();
        return nullptr;
    }

    jobject activitiesMap = env->GetObjectField(activityThread, mActivitiesFid);
    if (!activitiesMap) {
        env->ExceptionClear();
        return nullptr;
    }

    jclass mapCls = env->FindClass("java/util/Map");
    jmethodID valuesMid = env->GetMethodID(mapCls, "values", "()Ljava/util/Collection;");
    jobject valuesCol = env->CallObjectMethod(activitiesMap, valuesMid);

    jclass colCls = env->FindClass("java/util/Collection");
    jmethodID iterMid = env->GetMethodID(colCls, "iterator", "()Ljava/util/Iterator;");
    jobject iter = env->CallObjectMethod(valuesCol, iterMid);

    jclass iterCls = env->FindClass("java/util/Iterator");
    jmethodID hasNextMid = env->GetMethodID(iterCls, "hasNext", "()Z");
    jmethodID nextMid = env->GetMethodID(iterCls, "next", "()Ljava/lang/Object;");

    jobject foundActivity = nullptr;
    while (env->CallBooleanMethod(iter, hasNextMid)) {
        jobject record = env->CallObjectMethod(iter, nextMid);
        jclass recordCls = env->GetObjectClass(record);
        jfieldID pausedFid = env->GetFieldID(recordCls, "paused", "Z");
        jboolean paused = env->GetBooleanField(record, pausedFid);
        if (!paused) {
            jfieldID activityFid = env->GetFieldID(recordCls, "activity", "Landroid/app/Activity;");
            foundActivity = env->GetObjectField(record, activityFid);
            break;
        }
    }

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        return nullptr;
    }
    return foundActivity;
}

bool WebDisplay::attachOrLoadWebView(JNIEnv* env, const std::string& url) {
    jobject activity = getCurrentActivity(env);
    if (!activity) {
        LOGE("Could not find resumed Activity to attach WebView");
        return false;
    }

    jclass webViewCls = env->FindClass("android/webkit/WebView");
    if (!webViewCls) {
        env->ExceptionClear();
        return false;
    }

    if (!mGlobalWebView) {
        jmethodID webViewCtor = env->GetMethodID(webViewCls, "<init>", "(Landroid/content/Context;)V");
        jobject localWebView = env->NewObject(webViewCls, webViewCtor, activity);
        if (!localWebView) {
            LOGE("Failed to create WebView instance");
            env->ExceptionClear();
            return false;
        }

        jmethodID getSettingsMid = env->GetMethodID(webViewCls, "getSettings", "()Landroid/webkit/WebSettings;");
        jobject settings = env->CallObjectMethod(localWebView, getSettingsMid);
        if (settings) {
            jclass settingsCls = env->FindClass("android/webkit/WebSettings");
            jmethodID setJsMid = env->GetMethodID(settingsCls, "setJavaScriptEnabled", "(Z)V");
            jmethodID setDomMid = env->GetMethodID(settingsCls, "setDomStorageEnabled", "(Z)V");
            jmethodID setMediaMid = env->GetMethodID(settingsCls, "setMediaPlaybackRequiresUserGesture", "(Z)V");
            if (setJsMid) env->CallVoidMethod(settings, setJsMid, JNI_TRUE);
            if (setDomMid) env->CallVoidMethod(settings, setDomMid, JNI_TRUE);
            if (setMediaMid) env->CallVoidMethod(settings, setMediaMid, mAutoPlay ? JNI_FALSE : JNI_TRUE);
        }

        jclass webViewClientCls = env->FindClass("android/webkit/WebViewClient");
        jmethodID clientCtor = env->GetMethodID(webViewClientCls, "<init>", "()V");
        jobject client = env->NewObject(webViewClientCls, clientCtor);
        jmethodID setClientMid = env->GetMethodID(webViewCls, "setWebViewClient", "(Landroid/webkit/WebViewClient;)V");
        if (client && setClientMid) {
            env->CallVoidMethod(localWebView, setClientMid, client);
        }

        jclass activityCls = env->FindClass("android/app/Activity");
        jclass lpCls = env->FindClass("android/widget/FrameLayout$LayoutParams");
        jmethodID lpCtor = env->GetMethodID(lpCls, "<init>", "(II)V");
        jobject layoutParams = env->NewObject(lpCls, lpCtor, 640, 360);

        jmethodID addContentViewMid = env->GetMethodID(
            activityCls, "addContentView", "(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V");
        env->CallVoidMethod(activity, addContentViewMid, localWebView, layoutParams);

        if (env->ExceptionCheck()) {
            LOGE("Exception while attaching WebView to Activity");
            env->ExceptionClear();
            return false;
        }

        mGlobalWebView = env->NewGlobalRef(localWebView);
        mOverlayVisible = true;
        LOGI("Attached WebView (640x360) to Activity content view");
    }

    jmethodID setVisMid = env->GetMethodID(webViewCls, "setVisibility", "(I)V");
    if (setVisMid) {
        env->CallVoidMethod(mGlobalWebView, setVisMid, 0);
        mOverlayVisible = true;
    }

    jmethodID loadUrlMid = env->GetMethodID(webViewCls, "loadUrl", "(Ljava/lang/String;)V");
    jstring jUrl = env->NewStringUTF(url.c_str());
    if (loadUrlMid && jUrl) {
        env->CallVoidMethod(mGlobalWebView, loadUrlMid, jUrl);
        LOGI("WebView loaded URL: %s", url.c_str());
    }
    if (jUrl) {
        env->DeleteLocalRef(jUrl);
    }

    if (env->ExceptionCheck()) {
        LOGE("Exception during WebView loadUrl");
        env->ExceptionClear();
        return false;
    }

    return true;
}

void WebDisplay::openWebViewJni(const std::string& url) {
    if (!sVm) {
        LOGW("JavaVM not captured yet");
        return;
    }

    JNIEnv* env = nullptr;
    jint status = sVm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
    bool didAttach = false;

    if (status == JNI_EDETACHED) {
        if (sVm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
            LOGE("AttachCurrentThread failed");
            return;
        }
        didAttach = true;
    } else if (status != JNI_OK) {
        return;
    }

    jclass looperCls = env->FindClass("android/os/Looper");
    if (looperCls) {
        jmethodID myLooperMid = env->GetStaticMethodID(looperCls, "myLooper", "()Landroid/os/Looper;");
        jmethodID prepareMid = env->GetStaticMethodID(looperCls, "prepare", "()V");
        if (myLooperMid && prepareMid && !env->CallStaticObjectMethod(looperCls, myLooperMid)) {
            env->CallStaticVoidMethod(looperCls, prepareMid);
        }
        env->ExceptionClear();
    }

    attachOrLoadWebView(env, url);

    if (didAttach) {
        sVm->DetachCurrentThread();
    }
}

void WebDisplay::closeWebViewJni() {
    if (!sVm || !mGlobalWebView) {
        return;
    }

    JNIEnv* env = nullptr;
    bool didAttach = false;
    if (sVm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (sVm->AttachCurrentThread(&env, nullptr) != JNI_OK) return;
        didAttach = true;
    }

    jclass webViewCls = env->FindClass("android/webkit/WebView");
    jmethodID setVisMid = env->GetMethodID(webViewCls, "setVisibility", "(I)V");
    if (setVisMid) {
        env->CallVoidMethod(mGlobalWebView, setVisMid, 8);
    }
    env->ExceptionClear();
    mOverlayVisible = false;

    if (didAttach) {
        sVm->DetachCurrentThread();
    }
}

bool WebDisplay::checkAndActivateOakGrid4x4(const BlockPos3& anchor, const std::string& blockId) {
    if (!mActive) {
        return false;
    }

    if (blockId != "minecraft:oak_planks" && blockId != mTargetBlock) {
        return false;
    }

    // Replace with live world block lookup once libminecraftpe.so block offsets are mapped.
    auto isOakPlankAt = [&](int x, int y, int z) -> bool {
        (void)x;
        (void)y;
        (void)z;
        return blockId == "minecraft:oak_planks";
    };

    // Check horizontal 4x4 (X by Z)
    for (int ox = -3; ox <= 0; ++ox) {
        for (int oz = -3; oz <= 0; ++oz) {
            bool matchXZ = true;
            for (int dx = 0; dx < 4 && matchXZ; ++dx) {
                for (int dz = 0; dz < 4; ++dz) {
                    if (!isOakPlankAt(anchor.x + ox + dx, anchor.y, anchor.z + oz + dz)) {
                        matchXZ = false;
                        break;
                    }
                }
            }
            if (matchXZ) {
                mAnchorPos = anchor;
                mHasScreen = true;
                LOGI("4x4 horizontal oak planks matched at (%d, %d, %d)", anchor.x, anchor.y, anchor.z);
                openWebViewJni(mCurrentUrl);
                return true;
            }
        }
    }

    // Check vertical 4x4 wall (X by Y)
    for (int ox = -3; ox <= 0; ++ox) {
        for (int oy = -3; oy <= 0; ++oy) {
            bool matchXY = true;
            for (int dx = 0; dx < 4 && matchXY; ++dx) {
                for (int dy = 0; dy < 4; ++dy) {
                    if (!isOakPlankAt(anchor.x + ox + dx, anchor.y + oy + dy, anchor.z)) {
                        matchXY = false;
                        break;
                    }
                }
            }
            if (matchXY) {
                mAnchorPos = anchor;
                mHasScreen = true;
                LOGI("4x4 vertical oak plank wall matched at (%d, %d, %d)", anchor.x, anchor.y, anchor.z);
                openWebViewJni(mCurrentUrl);
                return true;
            }
        }
    }

    return false;
}

bool WebDisplay::onBlockInteract(const BlockPos3& pos, const std::string& blockId) {
    if (!mActive) {
        return false;
    }

    if (blockId == "minecraft:oak_planks") {
        return checkAndActivateOakGrid4x4(pos, blockId);
    }

    if (blockId != mTargetBlock) {
        return false;
    }

    mAnchorPos = pos;
    mHasScreen = true;
    openWebViewJni(mCurrentUrl);
    return true;
}

void WebDisplay::setUrl(const std::string& url) {
    if (url.empty()) return;
    mCurrentUrl = url;
    if (mActive) {
        openWebViewJni(mCurrentUrl);
    }
}

void WebDisplay::updateFrame(bool glContextReady) {
    if (!mActive || !mHasScreen || !glContextReady) {
        return;
    }
    ensureTextureAllocated();
}
