#ifndef MARIO_GEAR_H
#define MARIO_GEAR_H

#include "mario_mesh.h"

typedef enum MarioNozzle {
    MARIO_NOZZLE_NONE,
    MARIO_NOZZLE_SQUIRT,
    MARIO_NOZZLE_HOVER,
    MARIO_NOZZLE_ROCKET,
    MARIO_NOZZLE_TURBO,
    MARIO_NOZZLE_COUNT
} MarioNozzle;

#define MARIO_PROPELLER_BACK (-21.0f)
#define MARIO_SQUIRT_HEAD_HEIGHT 40.0f
#define MARIO_PUMP_BACK (-12.0f)
#define MARIO_PROPELLER_HEIGHT 39.0f

// FLUDD's head with that nozzle, where he wears it: Mario stands at the origin facing +z, in game units.
MarioMesh* MarioGear_GetNozzle(MarioNozzle nozzle);
MarioMesh* MarioGear_GetPropeller(void);
// What Squirt's head turns on; the other nozzles bring their own neck.
MarioMesh* MarioGear_GetSquirtNeck(void);
// The rest of him in the same place: his solid parts, the glass tank and the water in it, NULL without any.
MarioMesh* MarioGear_GetPumpBody(void);
MarioMesh* MarioGear_GetTankGlass(void);
MarioMesh* MarioGear_GetTankWater(float water);
typedef struct MarioPumpLook {
    MarioNozzle nozzle;
    // 0 to 1.
    float water;
    int16_t propellerSpin;
    // Squirt's head nods down by this about its ball.
    int16_t headPitch;
} MarioPumpLook;

// All of FLUDD at the current matrix, lit by the room when `tint` is NULL.
void MarioGear_DrawPump(PlayState* play, const MarioPumpLook* look, const uint8_t* tint);
// A flat-topped cloud, its top at the origin.
MarioMesh* MarioGear_GetCloud(void);
// White balls of radius 1, tinted where they are drawn: one shows its few faces, the other is for the gold.
MarioMesh* MarioGear_GetBall(void);
MarioMesh* MarioGear_GetSmoothBall(void);
// Of radius 1, standing on its rim; drawn in gold.
MarioMesh* MarioGear_GetCoin(void);
// Drawn in gold; its eyes are not.
MarioMesh* MarioGear_GetGoldFlower(void);
MarioMesh* MarioGear_GetFlowerEyes(void);
// Four petals around a smiling heart, for the white flower.
MarioMesh* MarioGear_GetCloudFlower(void);
MarioMesh* MarioGear_GetStar(void);
// Link's face under his green cap, for the wheel.
MarioMesh* MarioGear_GetLinkFace(void);
// Two round eyes in the space of SM64's loose cap.
MarioMesh* MarioGear_GetCapEyes(void);

#endif
