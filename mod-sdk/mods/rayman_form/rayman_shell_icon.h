#ifndef RAYMAN_SHELL_ICON_H
#define RAYMAN_SHELL_ICON_H

#include "rayman_model.h"

// Renders the figure in this pose on the CPU into a RAYMAN_ICON_SIZE square RGBA32 icon, seen from the front left
// and above; false when it has no triangles.
bool RaymanShellIcon_PaintFigure(const RaymanFigure* figure, const RaymanPose* pose, uint8_t* icon);
// Turns a camera-facing object's matrix (flat in its Y-Z plane) to face this renderer's viewer, keeping its scale.
void RaymanShellIcon_FaceViewer(RaymanMatrix* world);

#endif
