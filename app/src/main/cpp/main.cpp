// Android host: NativeActivity + EGL + GLES3. No Java, the UI lives in menu.cpp / ui.cpp.
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/asset_manager.h>
#include <android/configuration.h>
#include <android_native_app_glue.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "imgui.h"
#include "imgui_impl_android.h"
#include "imgui_impl_opengl3.h"

#include "icons.h"
#include "menu.h"
#include "platform.h"
#include "ui.h"

namespace {

android_app* gApp = nullptr;
EGLDisplay   gDisplay = EGL_NO_DISPLAY;
EGLSurface   gSurface = EGL_NO_SURFACE;
EGLContext   gContext = EGL_NO_CONTEXT;
bool         gReady = false, gResumed = false, gBackConsumed = false;
float        gDensity = 2.75f;
std::vector<unsigned char> gMedium, gSemi;

std::vector<unsigned char> ReadAsset(const char* name) {
    std::vector<unsigned char> out;
    AAsset* a = AAssetManager_open(gApp->activity->assetManager, name, AASSET_MODE_BUFFER);
    if (!a) return out;
    out.resize((size_t)AAsset_getLength(a));
    if (AAsset_read(a, out.data(), out.size()) != (int)out.size()) out.clear();
    AAsset_close(a);
    return out;
}

std::vector<unsigned char> ReadFile(const char* path) {
    std::vector<unsigned char> out;
    FILE* f = fopen(path, "rb");
    if (!f) return out;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n > 0) {
        out.resize((size_t)n);
        if (fread(out.data(), 1, out.size(), f) != out.size()) out.clear();
    }
    fclose(f);
    return out;
}

void LoadFonts() {
    if (!gMedium.empty()) return;
    gMedium = ReadAsset("fonts/Inter-Medium.ttf");
    gSemi = ReadAsset("fonts/Inter-SemiBold.ttf");
    if (gMedium.empty()) gMedium = ReadFile("/system/fonts/Roboto-Medium.ttf"); // fallback: system face
    if (gMedium.empty()) gMedium = ReadFile("/system/fonts/Roboto-Regular.ttf");
    if (gSemi.empty()) gSemi = ReadFile("/system/fonts/Roboto-Bold.ttf");
}

float TargetScale() {
    return menu::FitScale((float)ANativeWindow_getWidth(gApp->window), (float)ANativeWindow_getHeight(gApp->window), gDensity);
}

// Fonts are baked at the exact pixel size, so text stays sharp at every UI size.
void ApplyScale(float s) {
    ui::scale = s;
    ImGui::GetIO().Fonts->Clear();
    ui::BuildFonts(gMedium.data(), (int)gMedium.size(), gSemi.data(), (int)gSemi.size());
    ImGui_ImplOpenGL3_DestroyFontsTexture(); // the next NewFrame() uploads the new atlas
}

void Init() {
    if (gReady || !gApp->window) return;
    ANativeWindow_acquire(gApp->window);

    gDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(gDisplay, nullptr, nullptr);
    const EGLint attrs[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, 0x0040 /* ES3 */,
                            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    EGLint    count = 0, format = 0;
    EGLConfig config = nullptr;
    eglChooseConfig(gDisplay, attrs, &config, 1, &count);
    eglGetConfigAttrib(gDisplay, config, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(gApp->window, 0, 0, format);
    const EGLint ctx[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    gContext = eglCreateContext(gDisplay, config, EGL_NO_CONTEXT, ctx);
    gSurface = eglCreateWindowSurface(gDisplay, config, gApp->window, nullptr);
    eglMakeCurrent(gDisplay, gSurface, gSurface, gContext);
    eglSwapInterval(gDisplay, 1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    ImGui::GetStyle().CircleTessellationMaxError = 0.15f; // smoother curves
    ImGui_ImplAndroid_Init(gApp->window);
    ImGui_ImplOpenGL3_Init("#version 300 es");

    const int dpi = AConfiguration_getDensity(gApp->config);
    gDensity = (dpi >= 120 && dpi <= 960) ? (float)dpi / 160.0f : 2.75f;
    LoadFonts();
    ApplyScale(TargetScale());
    icons::Init(24.0f * gDensity * 2.0f); // 2x supersampled, mipmapped
    gReady = true;
}

void Shutdown() {
    if (!gReady) return;
    gReady = false;
    menu::Save();
    icons::Shutdown();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplAndroid_Shutdown();
    ImGui::DestroyContext();
    if (gDisplay != EGL_NO_DISPLAY) {
        eglMakeCurrent(gDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (gContext != EGL_NO_CONTEXT) eglDestroyContext(gDisplay, gContext);
        if (gSurface != EGL_NO_SURFACE) eglDestroySurface(gDisplay, gSurface);
        eglTerminate(gDisplay);
    }
    gDisplay = EGL_NO_DISPLAY;
    gContext = EGL_NO_CONTEXT;
    gSurface = EGL_NO_SURFACE;
    ANativeWindow_release(gApp->window);
}

void Frame() {
    if (!gReady || !gResumed) return;
    ImGuiIO& io = ImGui::GetIO();
    const float want = TargetScale(); // follows the Size setting and window resizes
    if (fabsf(want - ui::scale) > 0.01f && !io.MouseDown[0]) ApplyScale(want);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplAndroid_NewFrame();
    ImGui::NewFrame();
    menu::Frame();
    ImGui::Render();

    glViewport(0, 0, (int)io.DisplaySize.x, (int)io.DisplaySize.y);
    glClearColor(0.031f, 0.031f, 0.039f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    eglSwapBuffers(gDisplay, gSurface);
}

void OnCmd(android_app*, int32_t cmd) {
    switch (cmd) {
        case APP_CMD_INIT_WINDOW: Init(); break;
        case APP_CMD_TERM_WINDOW: Shutdown(); break;
        case APP_CMD_RESUME: gResumed = true; break;
        case APP_CMD_PAUSE: gResumed = false; menu::Save(); break;
        default: break;
    }
}

int32_t OnInput(android_app*, AInputEvent* ev) {
    if (!gReady) return 0;
    // Back closes the menu first; a second press leaves the app.
    if (AInputEvent_getType(ev) == AINPUT_EVENT_TYPE_KEY && AKeyEvent_getKeyCode(ev) == AKEYCODE_BACK) {
        if (AKeyEvent_getAction(ev) == AKEY_EVENT_ACTION_DOWN) {
            gBackConsumed = menu::IsOpen();
        } else if (AKeyEvent_getAction(ev) == AKEY_EVENT_ACTION_UP && gBackConsumed) {
            menu::Back();
        }
        return gBackConsumed ? 1 : 0;
    }
    return ImGui_ImplAndroid_HandleInputEvent(ev);
}

} // namespace

ImTextureID platform::CreateTexture(const unsigned char* rgba, int w, int h) {
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    return (ImTextureID)(intptr_t)tex;
}

void platform::DestroyTexture(ImTextureID tex) {
    GLuint id = (GLuint)(intptr_t)tex;
    glDeleteTextures(1, &id);
}

void android_main(android_app* app) {
    gApp = app;
    app->onAppCmd = OnCmd;
    app->onInputEvent = OnInput;
    menu::Init(app->activity->internalDataPath);

    for (;;) {
        int                  events = 0;
        android_poll_source* source = nullptr;
        // Block while there is nothing to draw, spin while visible.
        while (ALooper_pollOnce(gReady && gResumed ? 0 : -1, nullptr, &events, (void**)&source) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) {
                Shutdown();
                return;
            }
        }
        Frame();
    }
}
