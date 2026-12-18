cmake_minimum_required(VERSION 3.22.1)
project(onyx LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Pinned third-party sources, fetched at configure time.
include(FetchContent)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.9b
    GIT_SHALLOW TRUE)
FetchContent_Declare(nanosvg
    GIT_REPOSITORY https://github.com/memononen/nanosvg.git
    GIT_TAG 239e102ec2c691f2902e20ace2ed36ee4a35cfe6
    SOURCE_SUBDIR _headers_only)
FetchContent_MakeAvailable(imgui nanosvg)

set(GLUE ${ANDROID_NDK}/sources/android/native_app_glue)

add_library(onyx SHARED
    main.cpp
    menu.cpp
    ui.cpp
    icons.cpp
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_android.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    ${GLUE}/android_native_app_glue.c)

target_include_directories(onyx PRIVATE
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${nanosvg_SOURCE_DIR}/src
    ${GLUE})

target_compile_definitions(onyx PRIVATE IMGUI_IMPL_OPENGL_ES3)

# NativeActivity looks this symbol up by name: keep it through the static glue.
target_link_options(onyx PRIVATE -u ANativeActivity_onCreate)
target_link_libraries(onyx PRIVATE android EGL GLESv3 log)
