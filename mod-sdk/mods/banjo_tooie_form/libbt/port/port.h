#ifndef LIBBT_PORT_H
#define LIBBT_PORT_H

/* Internal interface between the libbt API and the engine services the decomp calls. */
#include "../include/libbt.h"
#include "../decomp/include/ba/playerstate.h"

#define LIBBT_MAX_CONTROLLERS 16

struct BtBanjo {
    PlayerState* player;
    u8 controllerIndex;
    struct BtBanjo* partner; // the other half while split up
    bool isOnSplitPad;
    bool isTouchingSpringPad; // bt_banjo_touch_shock_spring_pad's, until the end of the next step
    bool isRetired; // removed by the game; the owner's next step destroys it
    struct BoneTransformList* poseOverride; // bt_banjo_play_pose's bones, allocated on first use
    bool hasPoseOverride; // until the next step
    bool isPoseKazooieSet; // bt_banjo_set_pose_kazooie_out was called since the last step
    bool isPoseKazooieOut; // its choice
    float bodyScale; // bt_banjo_set_body_scale's; 0 until set, which reads as 1
    struct BkForm* bkForm; // a Banjo-Kazooie transformation the BK engine runs instead of the player; NULL otherwise
    float icyWaterHurtSeconds; // until icy water may cost the next honeycomb
};

bool IsTooieTransformation(int32_t transformation);
/* bt_banjo_set_transformation for Humba's transformations, leaving any Banjo-Kazooie one as it is. */
bool SetTooieTransformation(BtBanjo* banjo, int32_t transformation);

/* Assumes InitializeEngine has run. */
BtBanjo* CreateBanjo(const float position[3], float facingYaw);
BtBanjo* FindBanjo(const PlayerState* player);
/* 1 for players without a host body scale. */
float GetPlayerBodyScale(const PlayerState* player);
/* Ends the split-up when the last solo half goes. */
void ReleaseSplitHalf(BtBanjo* banjo);
void DestroyRetiredPartner(BtBanjo* banjo);
void ForbidCharacterSwap(BtBanjo* banjo);
void ApplyStandingSurfaceFlags(PlayerState* player);

PlayerState* AllocatePlayerState(void);
void FreePlayerState(PlayerState* player);

void SetControllerInput(u8 controllerIndex, const BtInput* input);

void InitializeEngine(void);
void LogMessage(BtLogLevel level, const char* format, ...);
const BtHostCallbacks* GetHostCallbacks(void);

bool RegisterCharacter(PlayerState* player);
void UnregisterCharacter(PlayerState* player);
void SetActiveCharacter(PlayerState* player);
bool IsControlledCharacter(const PlayerState* player);

void SetActivePlayer(PlayerState* player, float cameraYaw);
PlayerState* GetActivePlayer(void);
float GetCameraYaw(void);

/* The Breegull Blaster's view at the pair's eyes; false outside it. UpdateBlasterCamera stands in for the game's
 * camera, which tells the player when it reaches or leaves the eyes. */
bool GetBlasterView(PlayerState* player, BtViewMode* outMode, float position[3], float rotation[3]);
void UpdateBlasterCamera(PlayerState* player);

typedef struct CollisionHit {
    float position[3];
    float normal[3];
    const BtTriangle* triangle;
} CollisionHit;

bool CastCollisionRay(const float from[3], const float to[3], CollisionHit* outHit);
bool FindFloorBelow(const float position[3], float maxDrop, CollisionHit* outHit);
bool FindCeilingAbove(const float position[3], float maxRise, CollisionHit* outHit);
bool IsInsideWater(const float position[3], float* outSurfaceHeight);
bool IsInsideIcyWater(const float position[3]);
uint32_t GetStaticTriangleCount(void);
const BtTriangle* GetStaticTriangle(uint32_t index);
bool FindSphereContact(const float center[3], float radius, CollisionHit* outHit);
bool PushOutOfWalls(float position[3], float radius, float height, float stepTopHeight, CollisionHit* outWall);
void ForEachGrabbableFloorEdge(void (*visit)(const float start[3], const float end[3], void* context), void* context);

/* Once per game frame, after the controlled player stepped: ends, keeps alive and moves the sound channels. */
void UpdateSoundChannels(f32 deltaSeconds);
void UpdateMusic(f32 deltaSeconds);
/* Once per game frame, after the controlled player stepped: timed emitters spawn and lights fade. */
void UpdateEffects(f32 deltaSeconds);

/* Sends the footprint touch message while the booted player stands on a clamber path's start. */
void TouchClamberPaths(PlayerState* player);
bool IsClambering(PlayerState* player);

/* Once per game frame for the controlled player: the air meter drains, refills and drowns. */
void UpdateAirMeter(void);
void ResetAirMeter(void);
/* Once per step of every player: BT_SURFACE_ICY_WATER's cold costs a honeycomb now and then. */
void UpdateIcyWater(BtBanjo* banjo, float deltaSeconds);

void UpdatePlayerCamera(PlayerState* player);
void ReleasePlayerCamera(s32 playerId);
void RunQueuedSpawns(void);

#endif
