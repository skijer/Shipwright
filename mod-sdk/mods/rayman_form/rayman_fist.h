#ifndef RAYMAN_FIST_H
#define RAYMAN_FIST_H

#include "rayman_fist_tier.h"
#include "rayman_host.h"

// The hit points a fist takes off a Rayman 2 enemy (rayman2-spike/out/enemies/charged_fist.md, section 3).
#define RAYMAN_FIST_POWER_NORMAL 1
#define RAYMAN_FIST_POWER_CHARGED 3
// fist_upgrades.md, section 1: the golden fist taps at the charged power and charges to twice it.
#define RAYMAN_FIST_POWER_GOLDEN_CHARGED 6

typedef struct RaymanFistThrow {
    Vec3f origin;
    int16_t yaw;
    // Rayman's own velocity in m/s, which the fist carries on top of its throw.
    Vec3f throwerVelocity;
    // Homed on when not NULL.
    Actor* target;
    uint8_t power;
    // Held to full charge; with the power, it picks how vanilla actors take the hit.
    bool isCharged;
} RaymanFistThrow;

void RaymanFist_Register(const SOHModApi* api);
bool RaymanFist_Throw(PlayState* play, const RaymanFistThrow* fistThrow);
// The power of the fist `actor` is, or 0 when it is no fist.
uint8_t RaymanFist_GetPower(const Actor* actor);
// The look a fist of `power` flies with, drawn camera-facing at the current matrix for a get-item model.
void RaymanFist_DrawPickup(PlayState* play, uint8_t power, float scale);
// Paints a tier's fist into a RAYMAN_ICON_SIZE square RGBA32 icon; false when the ROM lacks it.
bool RaymanFist_PaintTierIcon(RaymanFistTier tier, uint8_t* icon);
// The charge's glow and full-charge streaks on Rayman's hand, `chargeMs` into the charge.
void RaymanFist_DrawChargeGlow(PlayState* play, Vec3f hand, float chargeMs);

#endif
