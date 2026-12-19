#pragma once

namespace menu {
void  Init(const char* dataDir); // loads persisted state (dataDir may be null)
void  Save();
void  Frame();                   // call between ImGui::NewFrame() and ImGui::Render()
bool  IsOpen();
bool  Back();                    // true if the back press was consumed
float FitScale(float w, float h, float density); // pixels per design unit for this screen
}
