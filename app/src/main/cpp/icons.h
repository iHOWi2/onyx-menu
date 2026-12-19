#pragma once
#include "imgui.h"

enum Icon : int {
    Ic_Logo, Ic_Grid, Ic_Eye, Ic_Layers, Ic_Tune, Ic_Close, Ic_Power, Ic_Bolt,
    Ic_Shield, Ic_Lock, Ic_Gauge, Ic_Drop, Ic_Monitor, Ic_Pulse, Ic_Clock, Ic_Check,
    Ic_Save, Ic_Load, Ic_Reset, Ic_Contrast, Ic_Scale, Ic_Dock, Ic_Moon, Ic_Sun,
    Ic_Target, Ic_Crosshair, Ic_Box, Ic_Figure, Ic_Heart, Ic_Tag, Ic_Ruler, Ic_Tracer,
    Ic_Radar, Ic_EyeOff, Ic_Recoil, Ic_Jump, Ic_Zoom,
    Ic_COUNT
};

// SVG sources are rasterised once (nanosvg) into a single mipmapped atlas.
namespace icons {
void Init(float px);      // raster size of one icon, in pixels
void Shutdown();
void Draw(ImDrawList* dl, Icon ic, ImVec2 center, float size, ImU32 col);
}
