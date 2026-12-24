#pragma once

// Menu state control (called from the overlay / WndProc).
void Menu_Toggle();
void Menu_SetOpen(bool open);
bool Menu_IsOpen();

// Draws the menu. Must be called between ImGui::NewFrame() and ImGui::Render().
void Menu_Render();

// Visual-only helpers (drawn on screen, no game data is read or written).
// Menu_HasOverlayVisuals() is true while something should be drawn even when
// the menu is closed (for example the FOV circle).
bool Menu_HasOverlayVisuals();
void Menu_RenderOverlay();
