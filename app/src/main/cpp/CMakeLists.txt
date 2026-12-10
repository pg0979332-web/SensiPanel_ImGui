cmake_minimum_required(VERSION 3.18)
project(sensipanel LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/imgui)
add_library(sensipanel SHARED
    native.cpp ui.cpp gl_backend.cpp
    ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp)
target_include_directories(sensipanel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${IMGUI_DIR})
target_compile_options(sensipanel PRIVATE -O2 -fvisibility=hidden)
find_library(log-lib log)
target_link_libraries(sensipanel ${log-lib} GLESv3 android EGL)
