#pragma once

// Installs the DirectX 11 Present hook and prepares the overlay.
// Called once from a worker thread started in DllMain.
void Overlay_Start();
