#pragma once
#include "imgui.h"

// Minimal OpenGL ES 3 renderer for Dear ImGui draw data.
namespace glb
{
    bool init();                       // needs a current GL context + built font atlas
    void shutdown();
    void render(ImDrawData* dd);       // clears to transparent and draws
}
