#pragma once
#include <cstddef>

// SensiPanel UI (Dear ImGui draw-list based, Android overlay)
namespace ui
{
    // font/icon data must stay alive for the whole process
    void init(const unsigned char* font, size_t font_size,
              const unsigned char* icons, size_t icons_size, float density);
    void gl_created();                 // (re)create GL objects (new EGL context)
    void resize(int w, int h);
    void frame(float dt);              // build UI + render
    void touch(int android_action, float x, float y);
    int  poll_action();                // 0 none, 1 hide panel, 2 close overlay
    void shutdown();

    void debug_select_tab(int i);      // host preview helper
    void debug_set_scale(float s);
}
