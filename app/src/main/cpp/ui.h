#pragma once
#include "imgui.h"
#include "icons.h"

#include <cmath>

// Onyx UI kit: motion, colour, post-transforms and touch-first widgets on top of Dear ImGui.
namespace ui {

struct Rect {
    ImVec2 a, b;
    float  w() const { return b.x - a.x; }
    float  h() const { return b.y - a.y; }
    ImVec2 c() const { return ImVec2((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); }
    bool   has(ImVec2 p) const { return p.x >= a.x && p.y >= a.y && p.x < b.x && p.y < b.y; }
};

struct Palette {
    ImU32 bg, panel, rail, tile, tileHi, line, text, dim, mute;
    ImU32 accent, onAccent; // animated every frame
};

struct Fonts {
    ImFont* body  = nullptr;
    ImFont* small = nullptr;
    ImFont* title = nullptr;
};

enum Gesture { G_None, G_Horizontal, G_Vertical };

extern float   scale;   // pixels per dp
extern bool    compact; // short screens: tighter hero
extern Palette pal;
extern Fonts   fonts;

inline float S(float dp) { return floorf(dp * scale + 0.5f); }
inline float Sat(float t) { return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t); }
inline float EaseOut(float t) { t = 1.0f - Sat(t); return 1.0f - t * t * t; }

// ---- frame ---------------------------------------------------------------------------------
void    BuildFonts(const void* medium, int mediumBytes, const void* semi, int semiBytes);
void    NewFrame(ImU32 accentTarget);
float   Dt();
Gesture CurrentGesture();
bool    Tap(); // touch released without becoming a drag

// ---- motion (state is keyed by id, first call starts at the target) ------------------------
float Smooth(ImGuiID id, float target, float rate = 16.0f);
float Spring(ImGuiID id, float target, float stiffness = 420.0f, float damping = 30.0f);
void  Snap(ImGuiID id, float value);

// ---- colour --------------------------------------------------------------------------------
ImU32 Mix(ImU32 a, ImU32 b, float t);
ImU32 Alpha(ImU32 c, float a);

// ---- post-transform everything drawn between FxBegin / FxEnd -------------------------------
struct Fx { ImDrawList* dl; int vtx; };
Fx   FxBegin(ImDrawList* dl);
void FxEnd(const Fx& fx, ImVec2 pivot, float scale, ImVec2 offset, float alpha);
void FxClip(ImDrawList* dl, ImVec2 pivot, float scale, ImVec2 offset); // whole list, after EndChild

// ---- primitives ----------------------------------------------------------------------------
void   Text(ImDrawList* dl, ImFont* f, ImVec2 pos, ImU32 col, const char* s);
ImVec2 TextSize(ImFont* f, const char* s);
void   Shadow(ImDrawList* dl, Rect r, float rounding, float spread, float alpha);
bool   Hit(const char* id, Rect r, bool* held = nullptr);

// ---- page flow: call inside a child window -------------------------------------------------
void BeginPage(Rect area, float time); // time since the page appeared, drives the stagger
void EndPage();                        // kinetic scroll, edge fades, scroll hint
void Columns(int n);
void Enabled(bool on);
void Gap(float dp);

// ---- widgets -------------------------------------------------------------------------------
bool Hero(Icon ic, const char* on, const char* off, bool* v, float seconds);
bool Tile(Icon ic, const char* label, bool* v);
bool Slider(Icon ic, const char* label, float* v, float lo, float hi, const char* fmt);
bool Segment(const char* id, const char* const* labels, int n, int* v);
bool Swatches(Icon ic, const char* label, const ImU32* colors, int n, int* v);
bool Slot(const char* label, bool selected, bool filled);
bool Action(Icon ic, const char* label);
void Caption(const char* text);

void Toast(Icon ic, const char* text);
void DrawToast();

} // namespace ui
