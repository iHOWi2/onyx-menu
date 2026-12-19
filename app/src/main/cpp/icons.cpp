#include "icons.h"
#include "platform.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"

namespace {

// 24x24 grid, 1.75 stroke, round caps and joins. Order matches enum Icon.
const char* const kBody[Ic_COUNT] = {
    /* Logo     */ R"(<path d="M12 3 L19.8 7.5 V16.5 L12 21 L4.2 16.5 V7.5 Z"/><path d="M4.2 7.5 L12 12 L19.8 7.5 M12 12 V21"/>)",
    /* Grid     */ R"(<rect x="3.5" y="3.5" width="7" height="7" rx="2"/><rect x="13.5" y="3.5" width="7" height="7" rx="2"/><rect x="3.5" y="13.5" width="7" height="7" rx="2"/><rect x="13.5" y="13.5" width="7" height="7" rx="2"/>)",
    /* Eye      */ R"(<path d="M2.5 12 C5 7.5 8.3 5.5 12 5.5 C15.7 5.5 19 7.5 21.5 12 C19 16.5 15.7 18.5 12 18.5 C8.3 18.5 5 16.5 2.5 12 Z"/><circle cx="12" cy="12" r="3"/>)",
    /* Layers   */ R"(<path d="M12 3 L21 7.5 L12 12 L3 7.5 Z"/><path d="M3 12 L12 16.5 L21 12"/><path d="M3 16.5 L12 21 L21 16.5"/>)",
    /* Tune     */ R"(<path d="M4 7.5 H12.5 M17.5 7.5 H20 M4 16.5 H6.5 M11.5 16.5 H20"/><circle cx="15" cy="7.5" r="2.5"/><circle cx="9" cy="16.5" r="2.5"/>)",
    /* Close    */ R"(<path d="M6.5 6.5 L17.5 17.5 M17.5 6.5 L6.5 17.5"/>)",
    /* Power    */ R"(<path d="M12 3.5 V11.5"/><path d="M6.7 7.2 A7.5 7.5 0 1 0 17.3 7.2"/>)",
    /* Bolt     */ R"(<path d="M13 2.5 L4.5 13.5 H11 L10 21.5 L19.5 10 H13 Z"/>)",
    /* Shield   */ R"(<path d="M12 3 L19 5.8 V11.5 C19 16 16 19.3 12 21 C8 19.3 5 16 5 11.5 V5.8 Z"/>)",
    /* Lock     */ R"(<rect x="5" y="10.5" width="14" height="10" rx="2.5"/><path d="M8.5 10.5 V8 A3.5 3.5 0 0 1 15.5 8 V10.5"/>)",
    /* Gauge    */ R"(<path d="M5 17.5 A8 8 0 1 1 19 17.5"/><path d="M12 13.6 L15.6 9"/>)",
    /* Drop     */ R"(<path d="M12 3.5 C12 3.5 18 9.5 18 14 A6 6 0 0 1 6 14 C6 9.5 12 3.5 12 3.5 Z"/>)",
    /* Monitor  */ R"(<rect x="3" y="4.5" width="18" height="12" rx="2.5"/><path d="M8.5 20 H15.5 M12 16.5 V20"/>)",
    /* Pulse    */ R"(<path d="M3 12 H7 L10 5 L14 19 L17 12 H21"/>)",
    /* Clock    */ R"(<circle cx="12" cy="12" r="8.5"/><path d="M12 7.5 V12 L15 14"/>)",
    /* Check    */ R"(<path d="M5.5 12.5 L10 17 L18.5 7.5"/>)",
    /* Save     */ R"(<path d="M12 4 V15 M7.5 10.5 L12 15 L16.5 10.5 M5 20 H19"/>)",
    /* Load     */ R"(<path d="M12 15 V4 M7.5 8.5 L12 4 L16.5 8.5 M5 20 H19"/>)",
    /* Reset    */ R"(<path d="M5 12 A7 7 0 1 0 7.05 7.05 L5 9"/><path d="M5 4.5 V9 H9.5"/>)",
    /* Contrast */ R"(<circle cx="12" cy="12" r="8.5"/><path d="M12 3.5 A8.5 8.5 0 0 1 12 20.5 Z" fill="#fff"/>)",
    /* Scale    */ R"(<path d="M4.5 9.5 V4.5 H9.5 M19.5 14.5 V19.5 H14.5 M4.5 4.5 L10.5 10.5 M19.5 19.5 L13.5 13.5"/>)",
    /* Dock     */ R"(<rect x="3.5" y="4.5" width="17" height="15" rx="2.5"/><path d="M15 4.5 V19.5"/>)",
    /* Moon     */ R"(<path d="M12 3.5 A6.2 6.2 0 0 0 20.5 12 A8.5 8.5 0 1 1 12 3.5 Z"/>)",
    /* Sun      */ R"(<circle cx="12" cy="12" r="3.8"/><path d="M12 2.8 V4.8 M12 19.2 V21.2 M2.8 12 H4.8 M19.2 12 H21.2 M5.5 5.5 L6.9 6.9 M17.1 17.1 L18.5 18.5 M5.5 18.5 L6.9 17.1 M17.1 6.9 L18.5 5.5"/>)",
    /* Target   */ R"(<circle cx="12" cy="12" r="8.5"/><circle cx="12" cy="12" r="4"/><circle cx="12" cy="12" r="0.5"/>)",
    /* Crosshair*/ R"(<circle cx="12" cy="12" r="6.5"/><path d="M12 2.5 V8 M12 16 V21.5 M2.5 12 H8 M16 12 H21.5"/>)",
    /* Box      */ R"(<path d="M4 8.5 V4 H8.5 M15.5 4 H20 V8.5 M20 15.5 V20 H15.5 M8.5 20 H4 V15.5"/>)",
    /* Figure   */ R"(<circle cx="12" cy="5" r="2.3"/><path d="M12 7.5 V14 M7 10.5 H17 M12 14 L8.5 20.5 M12 14 L15.5 20.5"/>)",
    /* Heart    */ R"(<path d="M12 20.5 L4.6 13 A5 5 0 0 1 12 6.4 A5 5 0 0 1 19.4 13 Z"/>)",
    /* Tag      */ R"(<rect x="3" y="6" width="18" height="12" rx="3"/><path d="M7.5 12 H12.5 M16 12 H16.5"/>)",
    /* Ruler    */ R"(<path d="M3 12 H21 M7 8 L3 12 L7 16 M17 8 L21 12 L17 16"/>)",
    /* Tracer   */ R"(<path d="M12 20.5 L4.5 5 M12 20.5 V4 M12 20.5 L19.5 5"/>)",
    /* Radar    */ R"(<circle cx="12" cy="12" r="8.5"/><path d="M12 12 L17.6 6.4"/><circle cx="8.5" cy="14.5" r="0.6"/>)",
    /* EyeOff   */ R"(<path d="M2.5 12 C5 7.5 8.3 5.5 12 5.5 C15.7 5.5 19 7.5 21.5 12 C19 16.5 15.7 18.5 12 18.5 C8.3 18.5 5 16.5 2.5 12 Z"/><path d="M5 3.5 L19 20.5"/>)",
    /* Recoil   */ R"(<path d="M12 4.5 V19 M6.5 13.5 L12 19 L17.5 13.5"/>)",
    /* Jump     */ R"(<path d="M6.5 12 L12 6.5 L17.5 12 M6.5 18.5 L12 13 L17.5 18.5"/>)",
    /* Zoom     */ R"(<circle cx="10.5" cy="10.5" r="6.5"/><path d="M15.5 15.5 L20.5 20.5"/>)",
};

const int   kCols = 8;
const int   kPad  = 4;
ImTextureID gTex  = 0;
int         gSize = 0, gCell = 0;
float       gW = 1.0f, gH = 1.0f;

} // namespace

void icons::Init(float px) {
    Shutdown();
    gSize = (int)ceilf(px);
    gCell = gSize + kPad * 2;
    const int rows = (Ic_COUNT + kCols - 1) / kCols;
    const int W = gCell * kCols, H = gCell * rows;

    // White everywhere, coverage lives in alpha: no dark fringes under linear filtering.
    std::vector<unsigned char> atlas((size_t)W * H * 4, 0);
    for (size_t i = 0; i < atlas.size(); i += 4) atlas[i] = atlas[i + 1] = atlas[i + 2] = 255;
    std::vector<unsigned char> tmp((size_t)gCell * gCell * 4);

    NSVGrasterizer* rast = nsvgCreateRasterizer();
    char svg[1024];
    for (int i = 0; i < Ic_COUNT; ++i) {
        snprintf(svg, sizeof svg,
                 "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\" viewBox=\"0 0 24 24\">"
                 "<g fill=\"none\" stroke=\"#fff\" stroke-width=\"1.75\" stroke-linecap=\"round\" stroke-linejoin=\"round\">"
                 "%s</g></svg>", kBody[i]);
        NSVGimage* img = nsvgParse(svg, "px", 96.0f);
        if (!img) continue;
        memset(tmp.data(), 0, tmp.size());
        nsvgRasterize(rast, img, (float)kPad, (float)kPad, gSize / 24.0f, tmp.data(), gCell, gCell, gCell * 4);
        nsvgDelete(img);
        const int ox = (i % kCols) * gCell, oy = (i / kCols) * gCell;
        for (int y = 0; y < gCell; ++y)
            for (int x = 0; x < gCell; ++x)
                atlas[((size_t)(oy + y) * W + ox + x) * 4 + 3] = tmp[((size_t)y * gCell + x) * 4 + 3];
    }
    nsvgDeleteRasterizer(rast);

    gW = (float)W;
    gH = (float)H;
    gTex = platform::CreateTexture(atlas.data(), W, H);
}

void icons::Shutdown() {
    if (gTex) platform::DestroyTexture(gTex);
    gTex = 0;
}

void icons::Draw(ImDrawList* dl, Icon ic, ImVec2 c, float size, ImU32 col) {
    if (!gTex || (col & IM_COL32_A_MASK) == 0) return;
    const float h = size * 0.5f;
    const float u = (float)((ic % kCols) * gCell + kPad), v = (float)((ic / kCols) * gCell + kPad);
    dl->AddImage(gTex, ImVec2(c.x - h, c.y - h), ImVec2(c.x + h, c.y + h),
                 ImVec2(u / gW, v / gH), ImVec2((u + gSize) / gW, (v + gSize) / gH), col);
}
