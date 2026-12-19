#include "menu.h"
#include "ui.h"

#include <algorithm>
#include <cstdio>
#include <string>

using namespace ui;

namespace {

// ---- state -----------------------------------------------------------------------------------
// Presentation only: these values drive the UI and are saved with a profile, nothing else reads
// them. Add a field here and one line in a page below.

struct Profile {
    // aim
    bool  aim = true, silent = false, trigger = false, recoil = true, visible = true;
    float fov = 60.0f, smooth = 35.0f;
    int   bone = 0;
    // visuals
    bool  box = true, skeleton = false, health = true, name = true;
    bool  distance = false, lines = false, chams = false, radar = true;
    float range = 300.0f;
    int   boxStyle = 0;
    // misc
    bool  crosshair = true, hitmarker = false, bhop = false, speed = false;
    bool  zoom = false, night = false, stream = true, fps = false;
    float boost = 1.5f, view = 90.0f;
    int   cross = 1;
};

struct State {
    unsigned magic = 0x32584E4F; // "ONX2"
    Profile  cur;
    Profile  slots[3];
    bool     used[3] = {false, false, false};
    int      slot = 0;
    int      accent = 0, size = 1;
    float    glass = 100.0f;
    bool     dim = true, snap = true;
    int      tab = 0;
    float    fabX = 1.0f, fabY = 0.62f; // launcher position, fraction of the screen
};

const ImU32 kAccent[5] = {
    IM_COL32(244, 244, 240, 255), // ivory
    IM_COL32(200, 247, 81, 255),  // lime
    IM_COL32(255, 122, 69, 255),  // ember
    IM_COL32(91, 140, 255, 255),  // azure
    IM_COL32(255, 92, 122, 255),  // rose
};
const int         kTabs = 5;
const Icon        kTabIcon[kTabs] = {Ic_Crosshair, Ic_Eye, Ic_Grid, Ic_Layers, Ic_Tune};
const char* const kTabName[kTabs] = {"Aim", "Visuals", "Misc", "Configs", "Settings"};
const float       kSize[3] = {0.88f, 1.0f, 1.12f};

// Design size of the panel, in units. FitScale maps units to pixels.
const float kWideW = 600.0f, kWideH = 272.0f; // landscape: side rail
const float kTallW = 420.0f, kTallH = 330.0f; // narrow window: bottom bar

State       st;
std::string gPath;
bool        gOpen = true, gResetScroll = false, gWide = false;
float       gPageTime = 0.0f;
ImVec2      gDrag(0.0f, 0.0f);

float Clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
int   Clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

void Sanitize(Profile& p) {
    p.bone = Clampi(p.bone, 0, 2);
    p.boxStyle = Clampi(p.boxStyle, 0, 2);
    p.cross = Clampi(p.cross, 0, 2);
}

// ---- pages -----------------------------------------------------------------------------------

void PageAim() {
    Profile& p = st.cur;
    static const char* const kBone[] = {"Head", "Neck", "Chest"};
    char summary[32];
    snprintf(summary, sizeof summary, "%s \xC2\xB7 %.0f\xC2\xB0", kBone[p.bone], p.fov);
    Hero(Ic_Power, "Aimbot", summary, "Off", &p.aim);
    Enabled(p.aim);
    Columns(gWide ? 4 : 2);
    Tile(Ic_EyeOff, "Silent", &p.silent);
    Tile(Ic_Bolt, "Trigger", &p.trigger);
    Tile(Ic_Recoil, "Recoil", &p.recoil);
    Tile(Ic_Eye, "Visible", &p.visible);
    Columns(2);
    Slider(Ic_Target, "FOV", &p.fov, 1.0f, 180.0f, "%.0f\xC2\xB0", false);
    Slider(Ic_Pulse, "Smooth", &p.smooth, 0.0f, 100.0f, "%.0f%%", false);
    Segment("##bone", kBone, 3, &p.bone);
}

void PageVisuals() {
    Profile& p = st.cur;
    Columns(gWide ? 4 : 2);
    Tile(Ic_Box, "Box", &p.box);
    Tile(Ic_Figure, "Skeleton", &p.skeleton);
    Tile(Ic_Heart, "Health", &p.health);
    Tile(Ic_Tag, "Name", &p.name);
    Tile(Ic_Ruler, "Distance", &p.distance);
    Tile(Ic_Tracer, "Lines", &p.lines);
    Tile(Ic_Contrast, "Chams", &p.chams);
    Tile(Ic_Radar, "Radar", &p.radar);
    Slider(Ic_Target, "Range", &p.range, 50.0f, 1000.0f, "%.0f m");
    static const char* const kBox[] = {"Corner", "Full", "3D"};
    Segment("##box", kBox, 3, &p.boxStyle);
}

void PageMisc() {
    Profile& p = st.cur;
    Columns(gWide ? 4 : 2);
    Tile(Ic_Crosshair, "Crosshair", &p.crosshair);
    Tile(Ic_Close, "Hitmarker", &p.hitmarker);
    Tile(Ic_Jump, "Bhop", &p.bhop);
    Tile(Ic_Gauge, "Speed", &p.speed);
    Tile(Ic_Zoom, "Zoom", &p.zoom);
    Tile(Ic_Moon, "Night", &p.night);
    Tile(Ic_Monitor, "Stream", &p.stream);
    Tile(Ic_Pulse, "FPS", &p.fps);
    Columns(2);
    Slider(Ic_Bolt, "Boost", &p.boost, 1.0f, 3.0f, "%.1fx", false);
    Slider(Ic_Scale, "View", &p.view, 60.0f, 120.0f, "%.0f\xC2\xB0", false);
    static const char* const kCross[] = {"Dot", "Cross", "Circle"};
    Segment("##cross", kCross, 3, &p.cross);
}

void PageConfigs() {
    static const char* const kSlot[3] = {"01", "02", "03"};
    Columns(3);
    for (int i = 0; i < 3; ++i)
        if (Slot(kSlot[i], st.slot == i, st.used[i])) st.slot = i;
    if (Action(Ic_Save, "Save")) {
        st.slots[st.slot] = st.cur;
        st.used[st.slot] = true;
        menu::Save();
        Toast(Ic_Check, "Saved");
    }
    if (Action(Ic_Load, "Load")) {
        if (st.used[st.slot]) {
            st.cur = st.slots[st.slot];
            Toast(Ic_Check, "Loaded");
        } else {
            Toast(Ic_Close, "Empty");
        }
    }
    if (Action(Ic_Reset, "Reset")) {
        st.cur = Profile();
        Toast(Ic_Reset, "Reset");
    }
}

void PageSettings() {
    Swatches(Ic_Contrast, "Accent", kAccent, 5, &st.accent);
    static const char* const kSizes[] = {"Compact", "Default", "Large"};
    Segment("##size", kSizes, 3, &st.size);
    Slider(Ic_Drop, "Glass", &st.glass, 60.0f, 100.0f, "%.0f%%");
    Columns(2);
    Tile(Ic_Moon, "Dim", &st.dim);
    Tile(Ic_Dock, "Snap", &st.snap);
}

// ---- chrome ----------------------------------------------------------------------------------

void Backdrop(ImDrawList* dl, ImVec2 ds) {
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), ds, pal.bg);
    const float step = S(28), d = std::max(1.0f, S(1));
    const ImU32 c = IM_COL32(255, 255, 255, 13);
    for (float y = fmodf(ds.y * 0.5f, step); y < ds.y; y += step)
        for (float x = fmodf(ds.x * 0.5f, step); x < ds.x; x += step)
            dl->AddRectFilled(ImVec2(x, y), ImVec2(x + d, y + d), c);
}

// Floating launcher: tap opens, drag moves, release snaps to the nearest edge.
ImVec2 Fab(ImDrawList* dl, ImVec2 ds, float show) {
    ImGuiIO&      io = ImGui::GetIO();
    const float   R = S(24), m = S(14) + R;
    const ImGuiID ix = ImGui::GetID("##fabx"), iy = ImGui::GetID("##faby");
    const ImVec2  target(Clampf(st.fabX * ds.x, m, ds.x - m), Clampf(st.fabY * ds.y, m, ds.y - m));
    ImVec2        pos(Spring(ix, target.x, 300.0f, 26.0f), Spring(iy, target.y, 300.0f, 26.0f));
    static bool   dragging = false;
    bool          held = false;

    if (show > 0.5f) {
        ImGui::SetCursorScreenPos(ImVec2(pos.x - R, pos.y - R));
        const bool released = ImGui::InvisibleButton("##fab", ImVec2(R * 2.0f, R * 2.0f));
        held = ImGui::IsItemActive();
        if (held && CurrentGesture() != G_None) {
            dragging = true;
            pos.x = Clampf(pos.x + io.MouseDelta.x, m, ds.x - m);
            pos.y = Clampf(pos.y + io.MouseDelta.y, m, ds.y - m);
            Snap(ix, pos.x);
            Snap(iy, pos.y);
            st.fabX = pos.x / ds.x;
            st.fabY = pos.y / ds.y;
        } else if (dragging && !held) {
            dragging = false;
            if (st.snap) st.fabX = pos.x < ds.x * 0.5f ? 0.0f : 1.0f;
        } else if (released && Tap()) {
            gOpen = true;
            gPageTime = 0.0f;
        }
    }

    const float press = Smooth(ImGui::GetID("##fabpress"), held ? 1.0f : 0.0f, 24.0f);
    if (show > 0.01f) {
        const Fx fx = FxBegin(dl);
        Shadow(dl, Rect{ImVec2(pos.x - R, pos.y - R), ImVec2(pos.x + R, pos.y + R)}, R, S(12), 0.55f);
        dl->AddCircleFilled(pos, R, IM_COL32(24, 24, 27, 255));
        dl->AddCircle(pos, R - 0.5f, pal.line, 0, std::max(1.0f, S(1)));
        icons::Draw(dl, Ic_Logo, pos, S(24), pal.text);
        if (st.cur.aim) { // live status at a glance
            const ImVec2 dot(pos.x + R * 0.66f, pos.y - R * 0.66f);
            dl->AddCircleFilled(dot, S(5.5f), pal.bg);
            dl->AddCircleFilled(dot, S(3.5f), pal.accent);
        }
        FxEnd(fx, pos, (0.7f + 0.3f * show) * (1.0f - 0.07f * press), ImVec2(0.0f, 0.0f), show);
    }
    return pos;
}

void Panel(ImDrawList* dl, ImVec2 ds, ImVec2 fab, float open) {
    ImGuiIO& io = ImGui::GetIO();

    // Layout: side rail when there is width for it, bottom bar otherwise.
    const bool  wide = gWide = ds.x > ds.y * 1.15f;
    const float W = std::min(S(wide ? kWideW : kTallW), ds.x - S(16));
    const float H = std::min(S(wide ? kWideH : kTallH), ds.y - S(16));
    const ImVec2 base((ds.x - W) * 0.5f, (ds.y - H) * 0.5f);
    const float  mx = std::max(0.0f, base.x - S(8)), my = std::max(0.0f, base.y - S(8));
    gDrag.x = Clampf(gDrag.x, -mx, mx);
    gDrag.y = Clampf(gDrag.y, -my, my);
    const ImVec2 p(floorf(base.x + gDrag.x), floorf(base.y + gDrag.y));
    const Rect   panel{p, ImVec2(p.x + W, p.y + H)};
    const float  railSize = wide ? S(64) : S(58), rad = S(22), headH = S(46);
    const Rect   rail = wide ? Rect{p, ImVec2(p.x + railSize, panel.b.y)} : Rect{ImVec2(p.x, panel.b.y - railSize), panel.b};
    const Rect   body = wide ? Rect{ImVec2(rail.b.x, p.y), panel.b} : Rect{p, ImVec2(panel.b.x, rail.a.y)};

    // Grows out of the launcher.
    const float sc = 0.55f + 0.45f * open, alpha = Sat(open * 2.2f);

    if (gOpen && Tap() && !panel.has(io.MouseClickedPos[0])) gOpen = false;

    const Fx fx = FxBegin(dl);
    Shadow(dl, panel, rad, S(32), 0.6f);
    dl->AddRectFilled(panel.a, panel.b, pal.panel, rad);
    dl->AddRectFilled(rail.a, rail.b, pal.rail, rad, wide ? ImDrawFlags_RoundCornersLeft : ImDrawFlags_RoundCornersBottom);
    dl->AddRect(panel.a, panel.b, pal.line, rad, 0, std::max(1.0f, S(1)));

    // Tabs: icons only, one sliding indicator.
    const float cell = S(38);
    ImVec2      c0, stepv, half;
    if (wide) {
        const float gap = S(4), total = cell * kTabs + gap * (kTabs - 1);
        const float top = rail.a.y + headH, bottom = rail.b.y - S(12);
        c0 = ImVec2(rail.c().x, floorf((top + bottom - total) * 0.5f + cell * 0.5f));
        stepv = ImVec2(0.0f, cell + gap);
        half = ImVec2(cell * 0.5f, cell * 0.5f);
        icons::Draw(dl, Ic_Logo, ImVec2(rail.c().x, rail.a.y + headH * 0.5f + S(2)), S(24), pal.text);
    } else {
        c0 = ImVec2(p.x + W / (kTabs * 2.0f), rail.c().y);
        stepv = ImVec2(W / kTabs, 0.0f);
        half = ImVec2(S(28), S(20));
    }
    const float  sel = Spring(ImGui::GetID("##tab"), (float)st.tab, 460.0f, 32.0f);
    const ImVec2 ind(c0.x + stepv.x * sel, c0.y + stepv.y * sel);
    dl->AddRectFilled(ImVec2(ind.x - half.x, ind.y - half.y), ImVec2(ind.x + half.x, ind.y + half.y), pal.tileHi, S(12));
    for (int i = 0; i < kTabs; ++i) {
        const ImVec2 c(c0.x + stepv.x * (float)i, c0.y + stepv.y * (float)i);
        const Rect   hit = wide ? Rect{ImVec2(rail.a.x, c.y - stepv.y * 0.5f), ImVec2(rail.b.x, c.y + stepv.y * 0.5f)}
                                : Rect{ImVec2(c.x - stepv.x * 0.5f, rail.a.y), ImVec2(c.x + stepv.x * 0.5f, rail.b.y)};
        bool held = false;
        ImGui::PushID(i);
        if (Hit("##tabhit", hit, &held) && st.tab != i) {
            st.tab = i;
            gPageTime = 0.0f;
            gResetScroll = true;
        }
        const float press = Smooth(ImGui::GetID("##tabhit"), held ? 1.0f : 0.0f, 24.0f);
        ImGui::PopID();
        icons::Draw(dl, kTabIcon[i], c, S(22) * (1.0f - 0.12f * press), Mix(pal.mute, pal.accent, 1.0f - fabsf(sel - (float)i)));
    }

    // Header: one word, one button.
    const float hy = body.a.y + headH * 0.5f;
    {
        const float enter = EaseOut(gPageTime / 0.3f);
        const Fx    tf = FxBegin(dl);
        Text(dl, fonts.title, ImVec2(body.a.x + S(18), hy + S(2) - fonts.title->FontSize * 0.5f), pal.text, kTabName[st.tab]);
        FxEnd(tf, ImVec2(0.0f, 0.0f), 1.0f, ImVec2((1.0f - enter) * S(12), 0.0f), enter);
    }
    const ImVec2 cc(body.b.x - S(16) - S(14), hy + S(2));
    bool         closeHeld = false;
    if (Hit("##close", Rect{ImVec2(cc.x - S(22), body.a.y), ImVec2(body.b.x, body.a.y + headH)}, &closeHeld)) gOpen = false;
    const float cp = Smooth(ImGui::GetID("##close"), closeHeld ? 1.0f : 0.0f, 24.0f);
    dl->AddCircleFilled(cc, S(14) * (1.0f - 0.08f * cp), Mix(pal.tile, pal.tileHi, cp));
    icons::Draw(dl, Ic_Close, cc, S(16), pal.dim);

    // The header doubles as a drag handle.
    ImGui::SetCursorScreenPos(body.a);
    ImGui::InvisibleButton("##grab", ImVec2(cc.x - S(22) - body.a.x, headH));
    if (ImGui::IsItemActive() && CurrentGesture() != G_None) {
        gDrag.x += io.MouseDelta.x;
        gDrag.y += io.MouseDelta.y;
    }

    // Page.
    const Rect area{ImVec2(body.a.x, body.a.y + headH), ImVec2(body.b.x, body.b.y - (wide ? S(10) : 0.0f))};
    ImGui::SetCursorScreenPos(area.a);
    if (gResetScroll) {
        ImGui::SetNextWindowScroll(ImVec2(0.0f, 0.0f));
        gResetScroll = false;
    }
    ImGui::BeginChild("##page", ImVec2(area.w(), area.h()), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
    ImDrawList* cdl = ImGui::GetWindowDrawList();
    const Fx    cfx = FxBegin(cdl);
    ImGui::PushID(st.tab);
    BeginPage(area, gPageTime);
    switch (st.tab) {
        case 0: PageAim(); break;
        case 1: PageVisuals(); break;
        case 2: PageMisc(); break;
        case 3: PageConfigs(); break;
        default: PageSettings(); break;
    }
    EndPage();
    ImGui::PopID();
    ImGui::EndChild();

    if (sc != 1.0f || alpha < 1.0f) {
        FxEnd(cfx, fab, sc, ImVec2(0.0f, 0.0f), alpha);
        FxClip(cdl, fab, sc, ImVec2(0.0f, 0.0f));
        FxEnd(fx, fab, sc, ImVec2(0.0f, 0.0f), alpha);
    }
}

} // namespace

// ---- public ------------------------------------------------------------------------------------

void menu::Init(const char* dataDir) {
    if (!dataDir) return;
    gPath = std::string(dataDir) + "/onyx.bin";
    if (FILE* f = fopen(gPath.c_str(), "rb")) {
        State tmp;
        if (fread(&tmp, sizeof tmp, 1, f) == 1 && tmp.magic == State().magic) st = tmp;
        fclose(f);
    }
    st.tab = Clampi(st.tab, 0, kTabs - 1);
    st.slot = Clampi(st.slot, 0, 2);
    st.accent = Clampi(st.accent, 0, 4);
    st.size = Clampi(st.size, 0, 2);
    st.glass = Clampf(st.glass, 60.0f, 100.0f);
    Sanitize(st.cur);
    for (Profile& p : st.slots) Sanitize(p);
}

void menu::Save() {
    if (gPath.empty()) return;
    if (FILE* f = fopen(gPath.c_str(), "wb")) {
        fwrite(&st, sizeof st, 1, f);
        fclose(f);
    }
}

bool  menu::IsOpen() { return gOpen; }

// The panel takes a share of the screen (about 70% of its height in landscape) instead of a
// fixed physical size, capped so it never grows oversized on tablets.
float menu::FitScale(float w, float h, float density) {
    const float user = kSize[st.size];
    float       s = density * 1.15f * user;
    if (w > h * 1.15f) s = std::min(s, std::min(0.70f * user * h / kWideH, 0.90f * w / kWideW));
    else               s = std::min(s, std::min(0.94f * w / kTallW, 0.80f * h / kTallH));
    return std::max(1.0f, s);
}

bool menu::Back() {
    if (!gOpen) return false;
    gOpen = false;
    return true;
}

void menu::Frame() {
    ui::NewFrame(kAccent[st.accent]);
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    gPageTime += ui::Dt();
    pal.panel = Alpha(IM_COL32(18, 18, 20, 255), st.glass / 100.0f);
    pal.rail = Alpha(IM_COL32(13, 13, 15, 255), st.glass / 100.0f);

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ds);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::Begin("##onyx", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    Backdrop(dl, ds);
    static bool first = true;
    if (first) { // play the entrance on launch
        Snap(ImGui::GetID("##open"), 0.0f);
        first = false;
    }
    const float open = Spring(ImGui::GetID("##open"), gOpen ? 1.0f : 0.0f, gOpen ? 260.0f : 520.0f, gOpen ? 24.0f : 46.0f);
    const float vis = Sat(open);
    if (st.dim && vis > 0.0f) dl->AddRectFilled(ImVec2(0.0f, 0.0f), ds, IM_COL32(0, 0, 0, (int)(130.0f * vis)));

    const ImVec2 fab = Fab(dl, ds, 1.0f - vis);
    if (open > 0.003f) Panel(dl, ds, fab, open);
    DrawToast();

    ImGui::End();
    ImGui::PopStyleVar(3);
}
