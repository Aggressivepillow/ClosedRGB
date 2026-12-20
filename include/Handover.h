#pragma once

// Who drives the USB lighting controllers when both the GUI and the
// background (startup) instance run. While the GUI's "Send to hardware" is
// on, it holds a marker; the background sees it, pauses its lighting
// (HardwareOutput::SetLightingPaused) and resumes with the saved startup
// lighting once the marker is gone. RAM and the Ryujin screen always stay
// with the background (they need Administrator rights / one owner).
// Windows: a named mutex in the user's session. Elsewhere: this process only.
namespace Handover {
void SetGuiHasLighting(bool held);
bool GuiHasLighting();
}  // namespace Handover
