# SensiPanel (Dear ImGui, Android)

Floating ImGui panel (OpenGL ES 3, custom GLES backend, stb_truetype fonts).
UI demo only: all switches are plain bools. No voice. No game access.

## Build
Android Studio -> Open this folder -> let it install NDK + CMake 3.22.1 when asked -> Build > Build APK(s).
Or push to GitHub: Actions builds app-debug.apk for you.

## Where things are
- app/src/main/cpp/ui.cpp        all UI (tabs, items, effects). Edit build_tabs() to change features.
- app/src/main/cpp/gl_backend.cpp  ImGui GLES3 renderer
- app/src/main/cpp/imgui/        ImGui 1.91.3 core (from your zip)
- app/src/main/assets/           Inter.ttf (text), Icons.ttf (fontello icons) from your zips
- Branding (NAME1/NAME2/LINK/LICENSE) is at the top of ui.cpp
- Config tab: UI Scale (text/UI size) and Menu Opacity sliders.
