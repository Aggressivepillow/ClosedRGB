#pragma once

#include <string>

// How the GUI and the background (startup) copy work together.
//
// Who drives the USB lighting controllers when both run: while the GUI's
// "Show changes on my PC live" is on, it holds a marker; the background sees
// it, pauses its lighting (HardwareOutput::SetLightingPaused) and resumes with
// the saved startup lighting once the marker is gone. RAM and the Ryujin
// screen always stay with the background (they need Administrator rights /
// one owner).
// Windows: named mutexes in the user's session. Elsewhere: this process only.
namespace Handover {
void SetGuiHasLighting(bool held);
bool GuiHasLighting();

// Marks this process as the background copy until it exits. False if another
// one is already running.
bool ClaimBackground();
bool BackgroundRunning();

// Asks the background copy to reopen every device: writes a small file in the
// settings folder, which the background checks twice a second.
bool RequestReconnect();
// Changes whenever a reconnect has been requested ("" = never).
std::string ReconnectToken();
}  // namespace Handover
