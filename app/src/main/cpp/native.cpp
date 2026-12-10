#include <jni.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <chrono>
#include <vector>

#include "ui.h"

namespace
{
    std::vector<unsigned char> g_font, g_icons;
    std::chrono::steady_clock::time_point g_last;
    bool g_have_last = false;

    std::vector<unsigned char> load(AAssetManager* am, const char* name)
    {
        std::vector<unsigned char> v;
        AAsset* a = AAssetManager_open(am, name, AASSET_MODE_BUFFER);
        if (!a) return v;
        const off_t n = AAsset_getLength(a);
        v.resize((size_t)n);
        AAsset_read(a, v.data(), (size_t)n);
        AAsset_close(a);
        return v;
    }
}

extern "C"
{
JNIEXPORT void JNICALL Java_com_taizen_sensipanel_Native_nativeInit(JNIEnv* env, jobject, jobject assetMgr, jfloat density)
{
    if (g_font.empty())
    {
        AAssetManager* am = AAssetManager_fromJava(env, assetMgr);
        g_font = load(am, "Inter.ttf");
        g_icons = load(am, "Icons.ttf");
    }
    if (g_font.empty() || g_icons.empty()) return;
    ui::init(g_font.data(), g_font.size(), g_icons.data(), g_icons.size(), density);
}

JNIEXPORT void JNICALL Java_com_taizen_sensipanel_Native_nativeSurfaceCreated(JNIEnv*, jobject)
{
    g_have_last = false;
    ui::gl_created();
}

JNIEXPORT void JNICALL Java_com_taizen_sensipanel_Native_nativeResize(JNIEnv*, jobject, jint w, jint h)
{
    ui::resize(w, h);
}

JNIEXPORT void JNICALL Java_com_taizen_sensipanel_Native_nativeFrame(JNIEnv*, jobject)
{
    const auto now = std::chrono::steady_clock::now();
    float dt = 1.f / 60.f;
    if (g_have_last) dt = std::chrono::duration<float>(now - g_last).count();
    g_last = now;
    g_have_last = true;
    ui::frame(dt);
}

JNIEXPORT void JNICALL Java_com_taizen_sensipanel_Native_nativeTouch(JNIEnv*, jobject, jint action, jfloat x, jfloat y)
{
    ui::touch(action, x, y);
}

JNIEXPORT jint JNICALL Java_com_taizen_sensipanel_Native_nativePollAction(JNIEnv*, jobject)
{
    return ui::poll_action();
}
}
