#include "ui.h"

#include <algorithm>
#include <cstdio>
#include <unordered_map>

namespace ui {

float   scale = 2.0f;
bool    compact = false;
Palette pal = {
    IM_COL32(8, 8, 10, 255),      // bg
    IM_COL32(18, 18, 20, 255),    // panel
    IM_COL32(13, 13, 15, 255),    // rail
    IM_COL32(29, 29, 33, 255),    // tile
    IM_COL32(46, 46, 52, 255),    // tileHi
    IM_COL32(255, 255, 255, 18),  // line
    IM_COL32(242, 242, 244, 255), // text
    IM_COL32(154, 154, 163, 255), // dim
    IM_COL32(96, 96, 106, 255),   // mute
    IM_COL32(244, 244, 240, 255), // accent
    IM_COL32(10, 10, 12, 255),    // onAccent
};
Fonts fonts;

namespace {

struct Motion { float x = 0.0f, v = 0.0f; };
std::unordered_map<ImGuiID, Motion> gMotion;

float   gDt = 1.0f / 60.0f;
Gesture gGesture = G_None;
ImVec4  gAccent(0.96f, 0.96f, 0.94f, 1.0f);

struct Page {
    ImDrawList* dl = nullptr;
    Rect   area;
    ImVec2 org;
    float  width = 0.0f, y = 0.0f, rowH = 0.0f, time = 0.0f, dim = 1.0f;
    int    cols = 2, col = 0, index = 0;
    bool   enabled = true;
} P;

struct { float vel = 0.0f; bool own = false; } gScroll;
struct { Icon ic = Ic_Check; char text[32] = ""; double t0 = -100.0; } gToast;

struct Item { Fx fx; Rect r; float enter; };

float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

Motion* Find(ImGuiID id, float target) {
    auto it = gMotion.find(id);
    if (it != gMotion.end()) return &it->second;
    gMotion[id].x = target;
    return nullptr;
}

void TextL(ImDrawList* dl, ImFont* f, float x, float cy, ImU32 col, const char* s) {
    Text(dl, f, ImVec2(x, cy - f->FontSize * 0.5f), col, s);
}
void TextC(ImDrawList* dl, ImFont* f, float cx, float cy, ImU32 col, const char* s) {
    Text(dl, f, ImVec2(cx - TextSize(f, s).x * 0.5f, cy - f->FontSize * 0.5f), col, s);
}
void TextR(ImDrawList* dl, ImFont* f, float right, float cy, ImU32 col, const char* s) {
    Text(dl, f, ImVec2(right - TextSize(f, s).x, cy - f->FontSize * 0.5f), col, s);
}

// Rounded rect clipped to x0..x1 as real geometry (no scissor), so it survives post-transforms.
void Span(ImDrawList* dl, Rect r, float rounding, float x0, float x1, ImU32 col) {
    if (x1 - x0 < 0.5f) return;
    static ImVector<ImVec2> in, out;
    dl->PathRect(r.a, r.b, rounding);
    in.resize(0);
    for (int i = 0; i < dl->_Path.Size; ++i) in.push_back(dl->_Path[i]);
    dl->PathClear();
    for (int pass = 0; pass < 2; ++pass) {
        const float x = pass == 0 ? x1 : x0;
        out.resize(0);
        for (int i = 0; i < in.Size; ++i) {
            const ImVec2 a = in[i], b = in[(i + 1) % in.Size];
            const bool ia = pass == 0 ? a.x <= x : a.x >= x;
            const bool ib = pass == 0 ? b.x <= x : b.x >= x;
            if (ia) out.push_back(a);
            if (ia != ib) out.push_back(ImVec2(x, a.y + (b.y - a.y) * (x - a.x) / (b.x - a.x)));
        }
        in.swap(out);
    }
    if (in.Size >= 3) dl->AddConvexPolyFilled(in.Data, in.Size, col);
}

void EndRow() {
    if (P.col != 0) { P.y += P.rowH + S(8); P.col = 0; }
}

Rect Place(float h, bool full) {
    const float gap = S(8);
    if (full) EndRow();
    const int   cols = full ? 1 : P.cols;
    const float cw = floorf((P.width - gap * (cols - 1)) / cols);
    const ImVec2 p(P.org.x + P.col * (cw + gap), P.org.y + P.y);
    P.rowH = h;
    if (++P.col >= cols) { P.col = 0; P.y += h + gap; }
    return Rect{p, ImVec2(p.x + cw, p.y + h)};
}

Item ItemBegin(Rect r) {
    Item it;
    it.fx = FxBegin(P.dl);
    it.r = r;
    it.enter = EaseOut((P.time - P.index * 0.028f) / 0.34f);
    ++P.index;
    return it;
}

void ItemEnd(const Item& it, float press, bool dimmable = true) {
    FxEnd(it.fx, it.r.c(), 1.0f - 0.035f * press, ImVec2(0.0f, (1.0f - it.enter) * S(16)),
          it.enter * (dimmable ? P.dim : 1.0f));
}

} // namespace

// ---- frame ---------------------------------------------------------------------------------

void BuildFonts(const void* medium, int mediumBytes, const void* semi, int semiBytes) {
    ImGuiIO& io = ImGui::GetIO();
    static const ImWchar ranges[] = {0x0020, 0x00FF, 0x0400, 0x045F, 0x2010, 0x2027, 0};
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.OversampleH = scale >= 2.0f ? 1 : 2;
    cfg.OversampleV = 1;
    cfg.PixelSnapH = true;
    cfg.GlyphRanges = ranges;
    auto add = [&](const void* data, int bytes, float dp) -> ImFont* {
        if (data && bytes > 0) return io.Fonts->AddFontFromMemoryTTF(const_cast<void*>(data), bytes, S(dp), &cfg);
        ImFontConfig fallback;
        fallback.SizePixels = S(dp);
        return io.Fonts->AddFontDefault(&fallback);
    };
    if (!semi || semiBytes <= 0) { semi = medium; semiBytes = mediumBytes; }
    // ImGui sizes are line heights: Inter at 17 reads like a 14px UI face.
    fonts.body  = add(medium, mediumBytes, 17.0f);
    fonts.small = add(medium, mediumBytes, 14.0f);
    fonts.title = add(semi, semiBytes, 24.0f);
    io.Fonts->Build();
}

void NewFrame(ImU32 accentTarget) {
    ImGuiIO& io = ImGui::GetIO();
    gDt = Clamp(io.DeltaTime, 0.0005f, 0.05f);

    // One gesture per touch: it stays a tap until it moves, then locks to an axis.
    if (ImGui::IsMouseClicked(0)) gGesture = G_None;
    if (ImGui::IsMouseDown(0) && gGesture == G_None) {
        const ImVec2 d = ImGui::GetMouseDragDelta(0, 0.0f);
        const float  th = S(7);
        if (fabsf(d.x) > th || fabsf(d.y) > th) gGesture = fabsf(d.y) > fabsf(d.x) ? G_Vertical : G_Horizontal;
    }

    const ImVec4 t = ImGui::ColorConvertU32ToFloat4(accentTarget);
    const float  k = 1.0f - expf(-10.0f * gDt);
    gAccent.x += (t.x - gAccent.x) * k;
    gAccent.y += (t.y - gAccent.y) * k;
    gAccent.z += (t.z - gAccent.z) * k;
    pal.accent = ImGui::ColorConvertFloat4ToU32(gAccent);
    const float lum = 0.2126f * powf(t.x, 2.2f) + 0.7152f * powf(t.y, 2.2f) + 0.0722f * powf(t.z, 2.2f);
    pal.onAccent = Mix(IM_COL32(255, 255, 255, 255), IM_COL32(10, 10, 12, 255),
                       Smooth(0x0A11CE01u, lum > 0.33f ? 1.0f : 0.0f, 10.0f));
}

float   Dt() { return gDt; }
Gesture CurrentGesture() { return gGesture; }
bool    Tap() { return ImGui::IsMouseReleased(0) && gGesture == G_None; }

// ---- motion --------------------------------------------------------------------------------

float Smooth(ImGuiID id, float target, float rate) {
    Motion* m = Find(id, target);
    if (!m) return target;
    m->x += (target - m->x) * (1.0f - expf(-rate * gDt));
    if (fabsf(target - m->x) < 0.0005f) m->x = target;
    return m->x;
}

float Spring(ImGuiID id, float target, float stiffness, float damping) {
    Motion* m = Find(id, target);
    if (!m) return target;
    const int   n = (int)ceilf(gDt * 240.0f);
    const float h = gDt / (float)n;
    for (int i = 0; i < n; ++i) {
        m->v += (-stiffness * (m->x - target) - damping * m->v) * h;
        m->x += m->v * h;
    }
    if (fabsf(m->x - target) < 0.0005f && fabsf(m->v) < 0.005f) { m->x = target; m->v = 0.0f; }
    return m->x;
}

void Snap(ImGuiID id, float value) {
    Motion& m = gMotion[id];
    m.x = value;
    m.v = 0.0f;
}

// ---- colour --------------------------------------------------------------------------------

ImU32 Mix(ImU32 a, ImU32 b, float t) {
    t = Sat(t);
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;
    ImU32 out = 0;
    for (int sh = 0; sh < 32; sh += 8) {
        const float ca = (float)((a >> sh) & 0xFF), cb = (float)((b >> sh) & 0xFF);
        out |= (ImU32)(ca + (cb - ca) * t + 0.5f) << sh;
    }
    return out;
}

ImU32 Alpha(ImU32 c, float a) {
    const ImU32 al = (ImU32)((float)((c >> IM_COL32_A_SHIFT) & 0xFF) * Sat(a) + 0.5f);
    return (c & ~IM_COL32_A_MASK) | (al << IM_COL32_A_SHIFT);
}

// ---- post-transform ------------------------------------------------------------------------

Fx FxBegin(ImDrawList* dl) { return Fx{dl, dl->VtxBuffer.Size}; }

void FxEnd(const Fx& fx, ImVec2 pivot, float sc, ImVec2 off, float alpha) {
    alpha = Sat(alpha);
    if (sc == 1.0f && off.x == 0.0f && off.y == 0.0f && alpha >= 1.0f) return;
    ImDrawVert* v = fx.dl->VtxBuffer.Data + fx.vtx;
    ImDrawVert* e = fx.dl->VtxBuffer.Data + fx.dl->VtxBuffer.Size;
    for (; v < e; ++v) {
        v->pos.x = pivot.x + (v->pos.x - pivot.x) * sc + off.x;
        v->pos.y = pivot.y + (v->pos.y - pivot.y) * sc + off.y;
        if (alpha < 1.0f) v->col = Alpha(v->col, alpha);
    }
}

void FxClip(ImDrawList* dl, ImVec2 pivot, float sc, ImVec2 off) {
    for (int i = 0; i < dl->CmdBuffer.Size; ++i) {
        ImVec4& c = dl->CmdBuffer[i].ClipRect;
        c.x = pivot.x + (c.x - pivot.x) * sc + off.x;
        c.z = pivot.x + (c.z - pivot.x) * sc + off.x;
        c.y = pivot.y + (c.y - pivot.y) * sc + off.y;
        c.w = pivot.y + (c.w - pivot.y) * sc + off.y;
    }
}

// ---- primitives ----------------------------------------------------------------------------

void Text(ImDrawList* dl, ImFont* f, ImVec2 pos, ImU32 col, const char* s) {
    if ((col & IM_COL32_A_MASK) == 0) return;
    dl->AddText(f, f->FontSize, ImVec2(floorf(pos.x), floorf(pos.y)), col, s);
}

ImVec2 TextSize(ImFont* f, const char* s) { return f->CalcTextSizeA(f->FontSize, FLT_MAX, 0.0f, s); }

void Shadow(ImDrawList* dl, Rect r, float rounding, float spread, float alpha) {
    const int n = 12;
    for (int i = 0; i < n; ++i) {
        const float t = (float)(i + 1) / (float)n, e = spread * t, dy = spread * 0.3f;
        const int   a = (int)(255.0f * alpha * 2.0f * (1.0f - t) / (float)n + 0.5f);
        if (a <= 0) continue;
        dl->AddRectFilled(ImVec2(r.a.x - e, r.a.y - e + dy), ImVec2(r.b.x + e, r.b.y + e + dy),
                          IM_COL32(0, 0, 0, a), rounding + e);
    }
}

bool Hit(const char* id, Rect r, bool* held) {
    ImGui::SetCursorScreenPos(r.a);
    const bool released = ImGui::InvisibleButton(id, ImVec2(r.w(), r.h()));
    if (held) *held = ImGui::IsItemActive() && gGesture != G_Vertical;
    return released && gGesture == G_None;
}

// ---- page flow -----------------------------------------------------------------------------

void BeginPage(Rect area, float time) {
    P = Page();
    P.dl = ImGui::GetWindowDrawList();
    P.area = area;
    const ImVec2 cur = ImGui::GetCursorScreenPos(); // already includes scroll
    P.org = ImVec2(cur.x + S(16), cur.y + S(2));
    P.width = area.w() - S(32);
    P.time = time;
}

void EndPage() {
    EndRow();
    ImGui::SetCursorScreenPos(ImVec2(P.org.x, P.org.y + P.y));
    ImGui::Dummy(ImVec2(P.width, S(8)));

    ImGuiIO&    io = ImGui::GetIO();
    const float maxY = ImGui::GetScrollMaxY(), y = ImGui::GetScrollY();
    if (ImGui::IsMouseClicked(0)) { gScroll.own = P.area.has(io.MousePos); gScroll.vel = 0.0f; }
    const bool dragging = gScroll.own && ImGui::IsMouseDown(0) && gGesture == G_Vertical;
    if (dragging) {
        ImGui::SetScrollY(Clamp(y - io.MouseDelta.y, 0.0f, maxY));
        gScroll.vel = gScroll.vel * 0.5f - io.MouseDelta.y / gDt * 0.5f;
    } else if (fabsf(gScroll.vel) > S(6)) {
        const float ny = y + gScroll.vel * gDt;
        if (ny <= 0.0f || ny >= maxY) gScroll.vel = 0.0f;
        ImGui::SetScrollY(Clamp(ny, 0.0f, maxY));
        gScroll.vel *= expf(-4.0f * gDt);
    } else {
        gScroll.vel = 0.0f;
    }
    if (!ImGui::IsMouseDown(0)) gScroll.own = false;

    // Soft edges where content continues, plus a hint bar while moving.
    ImDrawList* dl = P.dl;
    const Rect& r = P.area;
    const float fh = S(22);
    const ImU32 solid = pal.panel, clear = pal.panel & ~IM_COL32_A_MASK;
    const float top = Sat(y / fh), bot = Sat((maxY - y) / fh);
    if (top > 0.0f) {
        const ImU32 c = Mix(clear, solid, top);
        dl->AddRectFilledMultiColor(r.a, ImVec2(r.b.x, r.a.y + fh), c, c, clear, clear);
    }
    if (bot > 0.0f) {
        const ImU32 c = Mix(clear, solid, bot);
        dl->AddRectFilledMultiColor(ImVec2(r.a.x, r.b.y - fh), r.b, clear, clear, c, c);
    }
    const float hint = Smooth(ImGui::GetID("##scrollhint"), dragging || gScroll.vel != 0.0f ? 1.0f : 0.0f, 8.0f);
    if (maxY > 0.0f && hint > 0.01f) {
        const float h = r.h() - S(12), bh = std::max(S(28), h * h / (h + maxY));
        const float by = r.a.y + S(6) + (h - bh) * (y / maxY);
        dl->AddRectFilled(ImVec2(r.b.x - S(6), by), ImVec2(r.b.x - S(3), by + bh), Alpha(pal.text, 0.28f * hint), S(1.5f));
    }
}

void Columns(int n) { EndRow(); P.cols = n < 1 ? 1 : n; }
void Gap(float dp) { EndRow(); P.y += S(dp); }

void Enabled(bool on) {
    P.enabled = on;
    P.dim = 0.32f + 0.68f * Smooth(ImGui::GetID("##enabled"), on ? 1.0f : 0.0f, 12.0f);
}

// ---- widgets -------------------------------------------------------------------------------

bool Hero(Icon ic, const char* on, const char* off, bool* v, float seconds) {
    const Rect r = Place(S(compact ? 76 : 92), true);
    const Item it = ItemBegin(r);
    bool held = false, changed = false;
    if (Hit("##hero", r, &held)) { *v = !*v; changed = true; }
    const ImGuiID id = ImGui::GetID("##hero");
    const float   a = Smooth(id, *v ? 1.0f : 0.0f, 12.0f);
    const float   press = Smooth(id + 1, held ? 1.0f : 0.0f, 24.0f);
    const float   now = (float)ImGui::GetTime();
    ImDrawList*   dl = P.dl;

    dl->AddRectFilled(r.a, r.b, pal.tile, S(22));

    const float  R = S(compact ? 23 : 27), cy = r.c().y;
    const ImVec2 c(r.a.x + S(18) + R, cy);
    if (a > 0.01f) { // heartbeat ring while running
        const float ph = fmodf(now / 2.2f, 1.0f);
        dl->AddCircle(c, R + S(12) * EaseOut(ph), Alpha(pal.accent, a * (1.0f - ph) * 0.55f), 0, S(1.5f));
    }
    dl->AddCircleFilled(c, R, Mix(pal.tileHi, pal.accent, a));
    icons::Draw(dl, ic, c, S(26), Mix(pal.dim, pal.onAccent, a));

    const float tx = c.x + R + S(16);
    TextL(dl, fonts.title, tx, cy - S(10) + (1.0f - a) * S(6), Alpha(pal.text, a), on);
    TextL(dl, fonts.title, tx, cy - S(10) - a * S(6), Alpha(pal.text, 1.0f - a), off);
    char      buf[16];
    const int sec = (int)seconds;
    snprintf(buf, sizeof buf, "%02d:%02d:%02d", sec / 3600 % 100, sec / 60 % 60, sec % 60);
    TextL(dl, fonts.small, tx, cy + S(15), Mix(pal.mute, pal.dim, a), buf);

    const float bw = S(3), step = S(7), x1 = r.b.x - S(24);
    for (int i = 0; i < 5; ++i) { // level meter
        const float wave = 0.5f + 0.5f * sinf(now * 5.0f + (float)i * 1.7f);
        const float h = S(4) + S(18) * a * wave;
        const float x = x1 - (float)(4 - i) * step - bw;
        dl->AddRectFilled(ImVec2(x, cy - h * 0.5f), ImVec2(x + bw, cy + h * 0.5f), Mix(pal.mute, pal.accent, a), bw * 0.5f);
    }
    ItemEnd(it, press, false);
    return changed;
}

bool Tile(Icon ic, const char* label, bool* v) {
    const Rect r = Place(S(56), false);
    const Item it = ItemBegin(r);
    bool held = false, changed = false;
    if (Hit(label, r, &held) && P.enabled) { *v = !*v; changed = true; }
    const ImGuiID id = ImGui::GetID(label);
    const float   on = Smooth(id, *v ? 1.0f : 0.0f, 14.0f);
    const float   press = Smooth(id + 1, held && P.enabled ? 1.0f : 0.0f, 24.0f);
    const float   cy = r.c().y;
    P.dl->AddRectFilled(r.a, r.b, Mix(pal.tile, pal.accent, on), S(18));
    icons::Draw(P.dl, ic, ImVec2(r.a.x + S(24), cy), S(22), Mix(pal.dim, pal.onAccent, on));
    TextL(P.dl, fonts.body, r.a.x + S(46), cy, Mix(pal.text, pal.onAccent, on), label);
    ItemEnd(it, press);
    return changed;
}

bool Slider(Icon ic, const char* label, float* v, float lo, float hi, const char* fmt) {
    const Rect r = Place(S(56), true);
    const Item it = ItemBegin(r);
    ImGuiIO&   io = ImGui::GetIO();
    ImGui::SetCursorScreenPos(r.a);
    const bool released = ImGui::InvisibleButton(label, ImVec2(r.w(), r.h()));
    const bool drag = ImGui::IsItemActive() && gGesture == G_Horizontal && P.enabled;
    bool       changed = false;
    if (drag) { // relative: the value follows the finger from wherever it lands
        if (io.MouseDelta.x != 0.0f) {
            *v = Clamp(*v + io.MouseDelta.x / r.w() * (hi - lo), lo, hi);
            changed = true;
        }
    } else if (released && gGesture == G_None && P.enabled) { // tap: jump there
        *v = lo + Sat((io.MousePos.x - r.a.x) / r.w()) * (hi - lo);
        changed = true;
    }
    const ImGuiID id = ImGui::GetID(label);
    const float   t = Sat(Smooth(id, (*v - lo) / (hi - lo), drag ? 60.0f : 18.0f));
    const float   act = Smooth(id + 1, drag ? 1.0f : 0.0f, 18.0f);
    const float   rad = S(18), cy = r.c().y, edge = r.a.x + r.w() * t;
    ImDrawList*   dl = P.dl;

    dl->AddRectFilled(r.a, r.b, pal.tile, rad);
    Span(dl, r, rad, r.a.x, edge, Alpha(pal.accent, 0.15f + 0.09f * act));
    Span(dl, r, rad, edge - S(2), edge, Alpha(pal.accent, 0.55f + 0.45f * act));
    icons::Draw(dl, ic, ImVec2(r.a.x + S(24), cy), S(22), Mix(pal.dim, pal.text, act));
    TextL(dl, fonts.body, r.a.x + S(46), cy, pal.text, label);
    char buf[24];
    snprintf(buf, sizeof buf, fmt, *v);
    TextR(dl, fonts.body, r.b.x - S(18), cy, Mix(pal.dim, pal.text, act), buf);
    ItemEnd(it, 0.0f);
    return changed;
}

bool Segment(const char* id, const char* const* labels, int n, int* v) {
    const Rect  r = Place(S(48), true);
    const Item  it = ItemBegin(r);
    const float pad = S(4), sw = (r.w() - pad * 2.0f) / (float)n;
    bool        changed = false;
    if (Hit(id, r) && P.enabled) {
        int i = (int)((ImGui::GetIO().MousePos.x - r.a.x - pad) / sw);
        i = i < 0 ? 0 : (i >= n ? n - 1 : i);
        if (i != *v) { *v = i; changed = true; }
    }
    const float x = Spring(ImGui::GetID(id), (float)*v, 520.0f, 34.0f);
    ImDrawList* dl = P.dl;
    dl->AddRectFilled(r.a, r.b, pal.tile, S(18));
    const ImVec2 pa(r.a.x + pad + sw * x, r.a.y + pad);
    dl->AddRectFilled(pa, ImVec2(pa.x + sw, r.b.y - pad), pal.tileHi, S(14));
    for (int i = 0; i < n; ++i)
        TextC(dl, fonts.body, r.a.x + pad + sw * ((float)i + 0.5f), r.c().y,
              Mix(pal.mute, pal.text, 1.0f - fabsf(x - (float)i)), labels[i]);
    ItemEnd(it, 0.0f);
    return changed;
}

bool Swatches(Icon ic, const char* label, const ImU32* colors, int n, int* v) {
    const Rect  r = Place(S(56), true);
    const Item  it = ItemBegin(r);
    const float cy = r.c().y, step = S(34), x0 = r.b.x - S(10) - step * (float)n;
    bool        changed = false;
    ImDrawList* dl = P.dl;
    dl->AddRectFilled(r.a, r.b, pal.tile, S(18));
    icons::Draw(dl, ic, ImVec2(r.a.x + S(24), cy), S(22), pal.dim);
    TextL(dl, fonts.body, r.a.x + S(46), cy, pal.text, label);
    ImGui::PushID(label);
    for (int i = 0; i < n; ++i) {
        const Rect h{ImVec2(x0 + step * (float)i, r.a.y), ImVec2(x0 + step * (float)(i + 1), r.b.y)};
        ImGui::PushID(i);
        if (Hit("##swatch", h) && P.enabled && *v != i) { *v = i; changed = true; }
        const float s = std::max(0.0f, Spring(ImGui::GetID("##swatch"), *v == i ? 1.0f : 0.0f, 480.0f, 26.0f));
        ImGui::PopID();
        dl->AddCircleFilled(h.c(), S(8) + S(1) * s, colors[i]);
        if (s > 0.02f) dl->AddCircle(h.c(), S(8) + S(5.5f) * s, Alpha(colors[i], s), 0, S(1.5f));
    }
    ImGui::PopID();
    ItemEnd(it, 0.0f);
    return changed;
}

bool Slot(const char* label, bool selected, bool filled) {
    const Rect r = Place(S(76), false);
    const Item it = ItemBegin(r);
    bool       held = false;
    const bool clicked = Hit(label, r, &held) && P.enabled;
    const ImGuiID id = ImGui::GetID(label);
    const float   s = Smooth(id, selected ? 1.0f : 0.0f, 16.0f);
    const float   press = Smooth(id + 1, held ? 1.0f : 0.0f, 24.0f);
    const float   f = Smooth(id + 2, filled ? 1.0f : 0.0f, 12.0f);
    const float   rad = S(18), th = S(1.5f);
    ImDrawList*   dl = P.dl;
    dl->AddRectFilled(r.a, r.b, Mix(pal.tile, pal.tileHi, s * 0.6f), rad);
    if (s > 0.01f)
        dl->AddRect(ImVec2(r.a.x + th * 0.5f, r.a.y + th * 0.5f), ImVec2(r.b.x - th * 0.5f, r.b.y - th * 0.5f),
                    Alpha(pal.accent, s), rad, 0, th);
    TextC(dl, fonts.title, r.c().x, r.c().y - S(6), Mix(pal.dim, pal.text, s), label);
    const ImVec2 dot(r.c().x, r.b.y - S(16));
    dl->AddCircleFilled(dot, S(2.5f), Mix(pal.tileHi, pal.accent, f));
    ItemEnd(it, press);
    return clicked;
}

bool Action(Icon ic, const char* label) {
    const Rect r = Place(S(56), false);
    const Item it = ItemBegin(r);
    bool       held = false;
    const bool clicked = Hit(label, r, &held) && P.enabled;
    const float press = Smooth(ImGui::GetID(label), held ? 1.0f : 0.0f, 24.0f);
    const float tw = TextSize(fonts.body, label).x, iw = S(20), gap = S(8);
    const float x = r.c().x - (iw + gap + tw) * 0.5f, cy = r.c().y;
    P.dl->AddRectFilled(r.a, r.b, Mix(pal.tile, pal.tileHi, press), S(18));
    icons::Draw(P.dl, ic, ImVec2(x + iw * 0.5f, cy), iw, pal.dim);
    TextL(P.dl, fonts.body, x + iw + gap, cy, pal.text, label);
    ItemEnd(it, press);
    return clicked;
}

void Caption(const char* text) {
    const Rect r = Place(S(36), true);
    const Item it = ItemBegin(r);
    TextC(P.dl, fonts.small, r.c().x, r.c().y, pal.mute, text);
    ItemEnd(it, 0.0f);
}

// ---- toast ---------------------------------------------------------------------------------

void Toast(Icon ic, const char* text) {
    gToast.ic = ic;
    snprintf(gToast.text, sizeof gToast.text, "%s", text);
    gToast.t0 = ImGui::GetTime();
}

void DrawToast() {
    const float t = (float)(ImGui::GetTime() - gToast.t0), life = 1.5f;
    if (t < 0.0f || t > life) return;
    const float in = EaseOut(t / 0.28f), a = in * Sat((life - t) / 0.2f);
    ImDrawList* dl = ImGui::GetForegroundDrawList();
    const ImVec2 ds = ImGui::GetIO().DisplaySize;
    const float  tw = TextSize(fonts.body, gToast.text).x;
    const float  w = S(14) + S(20) + S(8) + tw + S(18), h = S(42);
    const Rect   r{ImVec2((ds.x - w) * 0.5f, ds.y - S(36) - h), ImVec2((ds.x + w) * 0.5f, ds.y - S(36))};
    const Fx     fx = FxBegin(dl);
    Shadow(dl, r, h * 0.5f, S(16), 0.5f);
    dl->AddRectFilled(r.a, r.b, pal.text, h * 0.5f);
    icons::Draw(dl, gToast.ic, ImVec2(r.a.x + S(14) + S(10), r.c().y), S(20), pal.bg);
    TextL(dl, fonts.body, r.a.x + S(14) + S(20) + S(8), r.c().y, pal.bg, gToast.text);
    FxEnd(fx, r.c(), 0.92f + 0.08f * in, ImVec2(0.0f, (1.0f - in) * S(14)), a);
}

} // namespace ui
