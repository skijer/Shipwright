#ifndef RAYMAN_MODEL_H
#define RAYMAN_MODEL_H

#include "rayman_anim.h"
#include "rayman_rom.h"

// Rayman's family in the fix tables, with his own objects table of body parts.
#define RAYMAN_FAMILY 0x8001
#define RAYMAN_ICON_SIZE 32

typedef struct RaymanGlow {
    Gfx* displayList;
    // Width of the glow quad in Rayman 2 units.
    float size;
} RaymanGlow;

typedef struct RaymanFigure RaymanFigure;

// One state of a family: its animation, the state the game chains to when it ends, and its playback rate.
typedef struct RaymanFigureState {
    uint16_t anim;
    // Index of the auto-next state in the family's state list, or RAYMAN_NO_INDEX when the state holds its last frame.
    uint16_t next;
    float framesPerSecond;
} RaymanFigureState;

// Builds every body part's display list from the ROM once; true when Rayman can be drawn.
bool RaymanModel_LoadOnce(void);
// How a Rayman is dressed this frame. Alpha below 1 draws him faded in the translucent pass.
typedef struct RaymanLook {
    float alpha;
    bool hasGoldenGloves;
    // The player's colour on his chest, or NULL for his own purple.
    const Color_RGB8* chestColor;
} RaymanLook;

// Draws the pose with its feet at `position`, facing `yaw`.
void RaymanModel_DrawPose(PlayState* play, const RaymanPose* pose, Vec3f position, int16_t yaw, const RaymanLook* look);
// Any character of any level, built once and shared; each call takes a reference that ReleaseFigure gives back.
// NULL when it is not in the ROM. Unreferenced figures are freed when the cache needs their slot.
const RaymanFigure* RaymanModel_LoadFigure(const char* levelName, uint16_t familyIndex);
// The same family drawn with another objects table of its level; RAYMAN_NO_INDEX keeps the family's own.
const RaymanFigure* RaymanModel_LoadDressedFigure(const char* levelName, uint16_t familyIndex, uint16_t objectsTable);
void RaymanModel_ReleaseFigure(const RaymanFigure* figure);
uint32_t RaymanModel_GetStateCount(const RaymanFigure* figure);
// NULL past the family's last state.
const RaymanFigureState* RaymanModel_GetState(const RaymanFigure* figure, uint32_t state);
// The animation the family plays in one of its states, or RAYMAN_NO_INDEX.
uint16_t RaymanModel_GetStateAnim(const RaymanFigure* figure, uint32_t state);
// Draws a figure's pose with its origin at `position`; size scales it from Rayman 2's own metres.
void RaymanModel_DrawFigure(PlayState* play, const RaymanFigure* figure, const RaymanPose* pose, Vec3f position,
                            int16_t yaw, float size, float alpha);
// Draws one entry of the figure's objects table unanimated, as a projectile or a lone sprite is drawn.
void RaymanModel_DrawPart(PlayState* play, const RaymanFigure* figure, uint32_t part, Vec3f position, int16_t yaw,
                          float size);
// A fix objects table's camera-facing sprite (the fist's looks 8005-8008), or NULL when the ROM lacks it.
const RaymanGlow* RaymanModel_GetSpriteLook(uint16_t objectsTable);
// A particle's visual material drawn as a camera-facing glow in its own colour, or NULL.
const RaymanGlow* RaymanModel_GetMaterialGlow(uint16_t visualMaterial);
// Paints a sprite look into a RAYMAN_ICON_SIZE square RGBA32 icon, zoomed onto its visible part.
bool RaymanModel_PaintLookIcon(uint16_t objectsTable, uint8_t* icon);
// Paints a frame of a visual material (a HUD icon, a lum) into the same icon; a quarter sprite is unfolded first.
bool RaymanModel_PaintMaterialIcon(uint16_t visualMaterial, uint16_t frame, bool isQuarter, uint8_t* icon);
// Where a channel of the pose sits in the game world, for the fist to leave from the hand.
Vec3f RaymanModel_GetChannelPosition(const RaymanPose* pose, uint32_t channel, Vec3f position, int16_t yaw);
// The same for a point given in the channel's own Rayman 2 metres.
Vec3f RaymanModel_GetChannelPoint(const RaymanPose* pose, uint32_t channel, Vec3f local, Vec3f position, int16_t yaw);
// The triangles one object of the figure's table is built into, and the scale its vertices are stored at; NULL when
// it has none (it may still be a sprite).
const Gfx* RaymanModel_GetPartDisplayList(const RaymanFigure* figure, int32_t object, float* scale);

#endif
