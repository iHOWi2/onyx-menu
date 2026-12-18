#pragma once
#include "imgui.h"

// Thin seam between the UI and the GPU, so the UI code stays portable.
namespace platform {
ImTextureID CreateTexture(const unsigned char* rgba, int w, int h); // mipmapped, linear
void        DestroyTexture(ImTextureID tex);
}
