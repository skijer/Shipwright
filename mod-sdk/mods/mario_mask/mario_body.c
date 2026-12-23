#include "mario_body.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "libsm64/libsm64.h"
#include "mario_ailments.h"
#include "mario_attacks.h"
#include "mario_audio.h"
#include "mario_buttons.h"
#include "mario_cappy.h"
#include "mario_clouds.h"
#include "mario_config.h"
#include "mario_controls.h"
#include "mario_fireballs.h"
#include "mario_ice.h"
#include "mario_masks.h"
#include "mario_moves.h"
#include "mario_music.h"
#include "mario_native_items.h"
#include "mario_net.h"
#include "mario_nozzle.h"
#include "mario_particles.h"
#include "mario_poses.h"
#include "mario_powers.h"
#include "mario_puffs.h"
#include "mario_render.h"
#include "mario_rom.h"
#include "mario_shell.h"
#include "mario_surfaces.h"
#include "mario_timed.h"
#include "mario_wheel.h"
#include "mario_world.h"

#define NO_MARIO (-1)
// SM64's MARIO_NORMAL_CAP | MARIO_CAP_ON_HEAD: the figure wears its cap.
#define FIGURE_CAP_ON_HEAD 0x00000011
// Per game unit: the figure stands about as tall as a get-item model.
#define FIGURE_SCALE 0.75f
#define FIGURE_HALF_HEIGHT 20.0f
#define NO_SCENE (-1)
#define GAME_VIS_PER_SECOND 60.0f
#define MAX_TICKS_PER_FRAME 3
#define STICK_RANGE 64.0f
#define MIN_LOOK_LENGTH 0.001f
#define REBUILD_WHILE_STILL_FRAMES 300
#define SURFACE_JUMP_DEPTH 20.0f
#define HEALTH_SEGMENTS 8
// His torso joint as he stands: how high over his feet, and how far his spine leans ahead.
#define TORSO_HEIGHT 15.0f
#define TORSO_LEAN 0.22f
#define METAL_INVINCIBILITY (-4)
#define HEALTH_PER_SEGMENT 0x100
#define HEALTH_SEGMENT_HALF 0x80
#define HIT_SOURCE_DISTANCE 100.0f
#define MARIO_HEIGHT 40.0f
#define GIVEN_ITEM_GAP (-6.0f)
#define FOOT_SPREAD 5.0f
#define RADIANS_PER_BINANG (3.14159265f / 32768.0f)
#define PEER_MARIO_MAX 4
// A peer not drawn for this long left the scene; its puppet goes to the next peer.
#define PEER_STALE_FRAMES 30
// How far past a peer's last sent frame his clip keeps playing before the next pose arrives.
#define PEER_EXTRAPOLATE_FRAMES 8
#define SM64_FRAMES_PER_SECOND 30.0f
// Farther than Mario moves in one tick: he was placed, so the ticks are not blended.
#define TELEPORT_DISTANCE 400.0f

// Share of Mario's height at each of Link's body parts, in PlayerBodyPart order (the same in both games).
static const float kBodyPartHeights[] = {
    0.5f, 0.4f, 0.2f, 0.0f, 0.4f, 0.2f, 0.0f, 0.85f, 0.95f, 0.75f, 0.7f, 0.6f, 0.5f, 0.7f, 0.6f, 0.5f, 0.5f, 0.65f,
};
_Static_assert(ARRAY_COUNT(kBodyPartHeights) == PLAYER_BODYPART_MAX, "one height per body part");

typedef struct MarioBody {
    int32_t id;
    int16_t sceneId;
    float pendingTicks;
    int32_t framesSinceRebuild;
    uint32_t surfaceSignature;
    bool isFloorOnly;
    bool wasParked;
    struct SM64MarioState state;
    struct SM64MarioGeometryBuffers geometry;
    MarioPoseState pose;
    uint32_t frameParticles;
} MarioBody;

// The tick before the last: the shown Mario is blended between it and the last by the time left over.
typedef struct PreviousTick {
    float positions[SM64_GEO_MAX_TRIANGLES * 9];
    float root[3];
    uint16_t triangleCount;
} PreviousTick;

typedef struct ShownMario {
    float positions[SM64_GEO_MAX_TRIANGLES * 9];
    float root[3];
    float blend;
} ShownMario;

typedef struct PeerMario {
    bool isActive;
    const Player* player;
    int32_t id;
    uint32_t lastPoseFrame;
    MarioPoseState pose;
    struct SM64MarioGeometryBuffers geometry;
    uint32_t capFlags;
    int16_t animation;
    int16_t sentFrame;
    uint32_t sentGameFrame;
    bool hasNetPose;
    uint8_t particleSerial;
} PeerMario;

static float sPositions[SM64_GEO_MAX_TRIANGLES * 9];
static float sNormals[SM64_GEO_MAX_TRIANGLES * 9];
static float sColors[SM64_GEO_MAX_TRIANGLES * 9];
static float sUvs[SM64_GEO_MAX_TRIANGLES * 6];
static const SOHModApi* sApi;
static uint8_t* sAtlas;
static MarioBody sBody = { NO_MARIO, NO_SCENE };
static int32_t sFigureId = NO_MARIO;
static uint32_t sFigureFrame;
static float sFigurePositions[SM64_GEO_MAX_TRIANGLES * 9];
static float sFigureNormals[SM64_GEO_MAX_TRIANGLES * 9];
static float sFigureColors[SM64_GEO_MAX_TRIANGLES * 9];
static float sFigureUvs[SM64_GEO_MAX_TRIANGLES * 6];
static struct SM64MarioGeometryBuffers sFigureGeometry = { sFigurePositions, sFigureNormals, sFigureColors,
                                                           sFigureUvs };
static PeerMario sPeers[PEER_MARIO_MAX];
static PreviousTick sPreviousTick;
static ShownMario sShown;

static bool IsLibraryReady(void) {
    return sAtlas != NULL;
}

static bool InitLibraryOnce(void) {
    const uint8_t* rom = MarioRom_Get();

    if (IsLibraryReady()) {
        return true;
    }
    if (rom == NULL) {
        return false;
    }
    sAtlas = malloc(4 * SM64_TEXTURE_WIDTH * SM64_TEXTURE_HEIGHT);
    if (sAtlas == NULL) {
        return false;
    }
    sm64_global_init(rom, sAtlas);
    sm64_audio_init(rom);
    MarioRender_SetTextureAtlas(sAtlas);
    sBody.geometry.position = sPositions;
    sBody.geometry.normal = sNormals;
    sBody.geometry.color = sColors;
    sBody.geometry.uv = sUvs;
    return true;
}

static Vec3f ToGameUnits(const float* marioPosition) {
    Vec3f position = { marioPosition[0] / MARIO_WORLD_SCALE, marioPosition[1] / MARIO_WORLD_SCALE,
                       marioPosition[2] / MARIO_WORLD_SCALE };

    return position;
}

static void RememberPreviousTick(void) {
    sPreviousTick.triangleCount = sBody.geometry.numTrianglesUsed;
    memcpy(sPreviousTick.positions, sBody.geometry.position, sPreviousTick.triangleCount * 9 * sizeof(float));
    memcpy(sPreviousTick.root, sBody.state.position, sizeof(sPreviousTick.root));
}

static void TickMario(const struct SM64MarioInputs* inputs) {
    RememberPreviousTick();
    sBody.geometry.numTrianglesUsed = 0;
    sm64_mario_tick(sBody.id, inputs, &sBody.state, &sBody.geometry);
    sBody.frameParticles |= sBody.state.particleFlags;
}

// A zero camera vector would divide by zero inside libsm64.
static void TickWithoutInput(void) {
    struct SM64MarioInputs inputs = { 0 };

    inputs.camLookZ = 1.0f;
    TickMario(&inputs);
}

static bool CanBlendTicks(void) {
    const float* now = sBody.state.position;
    const float* before = sPreviousTick.root;
    const float dx = now[0] - before[0];
    const float dy = now[1] - before[1];
    const float dz = now[2] - before[2];

    return sPreviousTick.triangleCount == sBody.geometry.numTrianglesUsed &&
           dx * dx + dy * dy + dz * dz < TELEPORT_DISTANCE * TELEPORT_DISTANCE;
}

// 30 ticks a second in 20 game frames give one tick, then two: shown as they come, Mario and the camera lurch.
// Showing him a tick late, blended by the tick time left over, spreads the ticks evenly over the frames.
static void ShowBlendedTick(void) {
    sShown.blend = CanBlendTicks() ? sBody.pendingTicks : 1.0f;
    for (int32_t axis = 0; axis < 3; axis++) {
        const float before = sPreviousTick.root[axis];

        sShown.root[axis] = before + (sBody.state.position[axis] - before) * sShown.blend;
    }
}

static void ShowLastTick(void) {
    sShown.blend = 1.0f;
    memcpy(sShown.root, sBody.state.position, sizeof(sShown.root));
}

static void DeleteMario(void) {
    MarioCappy_Reset();
    MarioFireballs_Reset();
    MarioPuffs_Reset();
    MarioMusic_Stop();
    MarioAttacks_Reset();
    MarioNativeItems_Reset();
    MarioAilments_Reset();
    MarioNozzle_Reset();
    MarioClouds_Reset();
    MarioIce_Reset();
    MarioMoves_Reset();
    if (sBody.id != NO_MARIO) {
        sm64_mario_delete(sBody.id);
    }
    sBody.id = NO_MARIO;
    sBody.sceneId = NO_SCENE;
    sBody.geometry.numTrianglesUsed = 0;
    sPreviousTick.triangleCount = 0;
    sBody.wasParked = false;
    MarioSurfaces_ClearActorColliders();
    MarioPoses_Reset(&sBody.pose);
}

// Mario keeps SM64's eight segments; they show Link's share of his hearts, so a hit costs as much as it costs Link.
static int32_t GetHealthSegments(int32_t health) {
    const int32_t capacity = MAX(MARIO_PLAYER_HEALTH_CAPACITY, 1);

    return CLAMP((health * HEALTH_SEGMENTS + capacity - 1) / capacity, 0, HEALTH_SEGMENTS);
}

static void ShowHealth(void) {
    sm64_set_mario_health(
        sBody.id, (uint16_t)(GetHealthSegments(MARIO_PLAYER_HEALTH) * HEALTH_PER_SEGMENT + HEALTH_SEGMENT_HALF));
}

static bool CreateMario(PlayState* play, Player* player) {
    const Vec3f* position = &player->actor.world.pos;

    if (!InitLibraryOnce() || MarioSurfaces_Load(play, false) == 0) {
        return false;
    }
    sBody.id = sm64_mario_create(position->x * MARIO_WORLD_SCALE, position->y * MARIO_WORLD_SCALE,
                                 position->z * MARIO_WORLD_SCALE);
    if (sBody.id == NO_MARIO) {
        return false;
    }
    sBody.sceneId = MARIO_SCENE_ID(play);
    sBody.pendingTicks = 0.0f;
    sBody.framesSinceRebuild = 0;
    sBody.surfaceSignature = MarioSurfaces_GetLiveSignature(play);
    sBody.isFloorOnly = false;
    sm64_set_mario_faceangle(sBody.id, player->actor.shape.rot.y / MARIO_BINANG_PER_RADIAN);
    ShowHealth();
    TickWithoutInput();
    ShowLastTick();
    return true;
}

// A new scene throws away Mario with the old scene's collision; he comes back once the new one is loaded.
static bool EnsureMarioInScene(PlayState* play, Player* player) {
    if (sBody.id != NO_MARIO && sBody.sceneId == MARIO_SCENE_ID(play)) {
        return true;
    }
    DeleteMario();
    return CreateMario(play, player);
}

// The vanish cap walks through walls, so its collision is floors only.
static void RefreshSurfaces(PlayState* play) {
    const bool isFloorOnly = (sBody.state.flags & SM64_MARIO_VANISH_CAP) != 0;
    const int32_t movingInterval = MarioConfig_GetCollisionUpdateFrames();

    sBody.framesSinceRebuild++;
    if (isFloorOnly == sBody.isFloorOnly) {
        const uint32_t signature = MarioSurfaces_GetLiveSignature(play);
        const bool hasMoved = signature != sBody.surfaceSignature;
        const int32_t interval = hasMoved ? movingInterval : REBUILD_WHILE_STILL_FRAMES;

        if (movingInterval == 0 || sBody.framesSinceRebuild < interval) {
            return;
        }
        sBody.surfaceSignature = signature;
    }
    if (MarioSurfaces_Load(play, isFloorOnly) > 0) {
        sBody.isFloorOnly = isFloorOnly;
        sBody.framesSinceRebuild = 0;
    }
}

static void ReadInputs(PlayState* play, struct SM64MarioInputs* inputs) {
    const Camera* camera = GET_ACTIVE_CAM(play);
    const Input* input = &play->state.input[0];
    const float lookX = camera->at.x - camera->eye.x;
    const float lookZ = camera->at.z - camera->eye.z;
    const float lookLength = fmaxf(sqrtf(lookX * lookX + lookZ * lookZ), MIN_LOOK_LENGTH);
    MarioBindings bindings;

    MarioControls_ReadBindings(&bindings);
    *inputs = (struct SM64MarioInputs){ 0 };
    inputs->camLookX = lookX / lookLength;
    inputs->camLookZ = lookZ / lookLength;
    if (MarioNozzle_IsAiming() || MarioWheel_IsOpen()) {
        return;
    }
    inputs->stickX = input->rel.stick_x / STICK_RANGE;
    inputs->stickY = -input->rel.stick_y / STICK_RANGE;
    inputs->buttonA = (input->cur.button & bindings.buttons[MARIO_ACTION_JUMP]) != 0;
    inputs->buttonB = MarioPowers_CanPunch() && !MarioMoves_IsPunchTaken() &&
                      (input->cur.button & bindings.buttons[MARIO_ACTION_PUNCH]) != 0;
    inputs->buttonZ = MarioPowers_CanCrouch() && (input->cur.button & bindings.buttons[MARIO_ACTION_CROUCH]) != 0;
}

// SM64 moves Mario a fixed distance per tick, so the ticks follow real time, not the game's frame rate.
static void TickAtConfiguredRate(const struct SM64MarioInputs* inputs) {
    const int32_t updateRate = (R_UPDATE_RATE > 0) ? R_UPDATE_RATE : 3;
    int32_t ticks = 0;

    sBody.pendingTicks += updateRate / GAME_VIS_PER_SECOND * MarioConfig_GetTickRate();
    while (sBody.pendingTicks >= 1.0f && ticks < MAX_TICKS_PER_FRAME) {
        TickMario(inputs);
        sBody.pendingTicks -= 1.0f;
        ticks++;
    }
    if (ticks == MAX_TICKS_PER_FRAME) {
        sBody.pendingTicks = 0.0f;
    }
}

// libsm64 can miss the jump out of the water at the surface of a game waterbox.
static void JumpOutOfWaterSurface(PlayState* play, Player* player) {
    const Input* input = &play->state.input[0];
    MarioBindings bindings;

    MarioControls_ReadBindings(&bindings);
    if (!(input->press.button & bindings.buttons[MARIO_ACTION_JUMP]) ||
        !(sBody.state.action & SM64_ACT_FLAG_SWIMMING)) {
        return;
    }

    const float water = MarioSurfaces_GetWaterLevel(play, player->actor.world.pos.x, player->actor.world.pos.z);

    if (water > MARIO_NO_WATER && player->actor.world.pos.y >= water - SURFACE_JUMP_DEPTH) {
        sm64_set_mario_action(sBody.id, SM64_ACT_WATER_JUMP);
    }
}

// Link carries no speed of his own: the rest of the player update would move him again after Mario did.
static void MovePlayerToMario(Player* player) {
    player->actor.world.pos = ToGameUnits(sShown.root);
    player->actor.shape.rot.y = (s16)(sBody.state.faceAngle * MARIO_BINANG_PER_RADIAN);
    player->actor.world.rot.y = player->actor.shape.rot.y;
    player->actor.velocity.x = 0.0f;
    player->actor.velocity.y = 0.0f;
    player->actor.velocity.z = 0.0f;
    MARIO_PLAYER_SPEED(player) = 0.0f;
}

bool MarioBody_IsMetal(void) {
    return (sBody.state.flags & SM64_MARIO_METAL_CAP) != 0;
}

// Below zero the game skips the damage and does not make him flicker.
static void KeepMetalUnharmed(Player* player) {
    if (MarioBody_IsMetal()) {
        player->invincibilityTimer = METAL_INVINCIBILITY;
    }
}

static void DriveMario(PlayState* play, Player* player) {
    struct SM64MarioInputs inputs;
    const float water = MarioSurfaces_GetWaterLevel(play, player->actor.world.pos.x, player->actor.world.pos.z);

    if (sBody.wasParked) {
        MarioPoses_Reset(&sBody.pose);
        sBody.wasParked = false;
    }
    RefreshSurfaces(play);
    ReadInputs(play, &inputs);
    MarioAilments_React(play, player);
    ShowHealth();
    KeepMetalUnharmed(player);
    sm64_set_mario_water_level(sBody.id, (int32_t)(water * MARIO_WORLD_SCALE));
    TickAtConfiguredRate(&inputs);
    MarioAilments_ChargeFall(play, player);
    ShowBlendedTick();
    MovePlayerToMario(player);
    JumpOutOfWaterSurface(play, player);
}

// While the game drives Link, Mario stands where Link is, posed as Link is; the puppet tick never reads collision.
static void ParkOnPlayer(Player* player) {
    const Vec3f* position = &player->actor.world.pos;

    sm64_set_mario_position(sBody.id, position->x * MARIO_WORLD_SCALE, position->y * MARIO_WORLD_SCALE,
                            position->z * MARIO_WORLD_SCALE);
    sm64_set_mario_faceangle(sBody.id, player->actor.shape.rot.y / MARIO_BINANG_PER_RADIAN);
    sBody.pendingTicks = 0.0f;
    MarioPoses_Follow(&sBody.pose, player, sBody.id, &sBody.geometry);
    sBody.state.position[0] = position->x * MARIO_WORLD_SCALE;
    sBody.state.position[1] = position->y * MARIO_WORLD_SCALE;
    sBody.state.position[2] = position->z * MARIO_WORLD_SCALE;
    ShowLastTick();
    sBody.wasParked = true;
}

// He stays as he was, wherever the game takes Link: the last tick is shown again and its place moves along.
static void FreezeOnPlayer(const Player* player) {
    const Vec3f* position = &player->actor.world.pos;

    if (!sBody.wasParked) {
        sBody.pose.marioAnimation = (int16_t)sBody.state.animID;
        sBody.pose.shownFrame = sBody.state.animFrame;
    }
    sm64_set_mario_position(sBody.id, position->x * MARIO_WORLD_SCALE, position->y * MARIO_WORLD_SCALE,
                            position->z * MARIO_WORLD_SCALE);
    sBody.pendingTicks = 0.0f;
    sBody.wasParked = true;
}

void MarioBody_Knock(int16_t yaw, int32_t strength) {
    if (sBody.id == NO_MARIO) {
        return;
    }
    sm64_mario_take_damage(sBody.id, (uint32_t)strength, 0,
                           sBody.state.position[0] - Math_SinS(yaw) * HIT_SOURCE_DISTANCE, sBody.state.position[1],
                           sBody.state.position[2] - Math_CosS(yaw) * HIT_SOURCE_DISTANCE);
    // Link has already paid for it.
    sm64_mario_take_hurt_counter(sBody.id);
    sBody.state.action = sm64_get_mario_action(sBody.id);
}

void MarioBody_Throw(int16_t yaw, float speed, float rise) {
    const int16_t facing = (int16_t)(sBody.state.faceAngle * MARIO_BINANG_PER_RADIAN);
    const bool isFromBehind = ABS((int16_t)(yaw - facing)) < 0x4000;

    MarioBody_SetFacing(isFromBehind ? yaw : (int16_t)(yaw + 0x8000));
    MarioBody_SetAction(isFromBehind ? SM64_ACT_THROWN_FORWARD : SM64_ACT_THROWN_BACKWARD);
    MarioBody_SetForwardSpeed(isFromBehind ? speed : -speed);
    MarioBody_SetVelocity((Vec3f){ Math_SinS(yaw) * speed, rise, Math_CosS(yaw) * speed });
}

void MarioBody_CatchFire(void) {
    if (sBody.id == NO_MARIO) {
        return;
    }
    sm64_mario_catch_fire(sBody.id);
    sBody.state.action = SM64_ACT_BURNING_JUMP;
}

int32_t MarioBody_TakeOwnDamage(void) {
    return (sBody.id != NO_MARIO) ? sm64_mario_take_hurt_counter(sBody.id) : 0;
}

void MarioBody_PutOnCap(uint32_t capFlag, uint16_t ticks) {
    if (sBody.id != NO_MARIO) {
        sm64_mario_interact_cap(sBody.id, capFlag, ticks, true);
    }
}

void MarioBody_TakeOffCap(void) {
    if (sBody.id != NO_MARIO) {
        sm64_mario_end_cap(sBody.id);
    }
}

void MarioBody_SetFacing(int16_t yaw) {
    if (sBody.id == NO_MARIO) {
        return;
    }
    sBody.state.faceAngle = yaw / MARIO_BINANG_PER_RADIAN;
    sm64_set_mario_faceangle(sBody.id, sBody.state.faceAngle);
}

void MarioBody_SetForwardSpeed(float speed) {
    if (sBody.id != NO_MARIO) {
        sm64_set_mario_forward_velocity(sBody.id, speed);
        sBody.state.forwardVelocity = speed;
    }
}

bool MarioBody_IsDriven(void) {
    return sBody.id != NO_MARIO && !sBody.wasParked;
}

bool MarioBody_IsAirborne(void) {
    return (sBody.state.action & SM64_ACT_FLAG_AIR) != 0;
}

uint32_t MarioBody_GetAction(void) {
    return sBody.state.action;
}

// The copy is kept current: the next tick may be frames away.
void MarioBody_SetAction(uint32_t action) {
    if (sBody.id == NO_MARIO) {
        return;
    }
    sm64_set_mario_action(sBody.id, action);
    sBody.state.action = action;
}

void MarioBody_WearCap(bool isWorn) {
    if (sBody.id == NO_MARIO) {
        return;
    }
    sBody.state.flags =
        isWorn ? (sBody.state.flags | SM64_MARIO_CAP_ON_HEAD) : (sBody.state.flags & ~SM64_MARIO_CAP_ON_HEAD);
    sm64_set_mario_state(sBody.id, sBody.state.flags);
}

const struct SM64MarioState* MarioBody_GetState(void) {
    return &sBody.state;
}

void MarioBody_SetVelocity(Vec3f velocity) {
    if (sBody.id == NO_MARIO) {
        return;
    }
    sm64_set_mario_velocity(sBody.id, velocity.x, velocity.y, velocity.z);
    sBody.state.velocity[0] = velocity.x;
    sBody.state.velocity[1] = velocity.y;
    sBody.state.velocity[2] = velocity.z;
}

// From the last tick to where he is shown, in game units.
static void MoveJointToShown(float transform[4][4], MtxF* outJoint) {
    for (int32_t axis = 0; axis < 3; axis++) {
        transform[3][axis] += sShown.root[axis] - sBody.state.position[axis];
    }
    for (int32_t row = 0; row < 4; row++) {
        for (int32_t axis = 0; axis < 3; axis++) {
            outJoint->mf[row][axis] = transform[row][axis] / MARIO_WORLD_SCALE;
        }
        outJoint->mf[row][3] = transform[row][3];
    }
}

bool MarioBody_GetHead(MtxF* outHead) {
    float transform[4][4] = { 0 };

    if (sBody.id == NO_MARIO) {
        return false;
    }
    sm64_mario_get_head_transform(sBody.id, transform);
    MoveJointToShown(transform, outHead);
    return true;
}

static Vec3f GetUnitRow(const MtxF* matrix, int32_t row) {
    const float* at = matrix->mf[row];
    const float length = fmaxf(sqrtf(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]), 0.0001f);

    return (Vec3f){ at[0] / length, at[1] / length, at[2] / length };
}

// `from` turned by a small angle towards `towards`, at right angles to it.
static Vec3f Lean(Vec3f from, Vec3f towards, float angle) {
    const float along = cosf(angle);
    const float across = sinf(angle);

    return (Vec3f){ from.x * along + towards.x * across, from.y * along + towards.y * across,
                    from.z * along + towards.z * across };
}

static void SetRow(MtxF* matrix, int32_t row, Vec3f value, float last) {
    matrix->mf[row][0] = value.x;
    matrix->mf[row][1] = value.y;
    matrix->mf[row][2] = value.z;
    matrix->mf[row][3] = last;
}

bool MarioBody_GetHeldBelow(Vec3f* outPosition, int16_t* outPitch, int16_t* outYaw) {
    float transform[4][4] = { 0 };
    int16_t angles[3] = { 0 };
    MtxF hand;

    if (sBody.id == NO_MARIO) {
        return false;
    }
    sm64_mario_get_hand_transform(sBody.id, transform);
    MoveJointToShown(transform, &hand);
    sm64_mario_get_shown_angles(sBody.id, angles);

    // One hand is to the side: what both hold is on the line he swims along.
    const float sideX = Math_CosS(angles[1]);
    const float sideZ = -Math_SinS(angles[1]);
    const float aside = (hand.mf[3][0] - sShown.root[0] / MARIO_WORLD_SCALE) * sideX +
                        (hand.mf[3][2] - sShown.root[2] / MARIO_WORLD_SCALE) * sideZ;

    *outPosition = (Vec3f){ hand.mf[3][0] - sideX * aside, hand.mf[3][1], hand.mf[3][2] - sideZ * aside };
    *outPitch = angles[0];
    *outYaw = angles[1];
    return true;
}

bool MarioBody_GetBack(MtxF* outBack) {
    float transform[4][4] = { 0 };
    MtxF torso;

    if (sBody.id == NO_MARIO) {
        return false;
    }
    sm64_mario_get_torso_transform(sBody.id, transform);
    MoveJointToShown(transform, &torso);

    const Vec3f spine = GetUnitRow(&torso, 0);
    const Vec3f chest = GetUnitRow(&torso, 1);
    const Vec3f up = Lean(spine, chest, -TORSO_LEAN);
    const Vec3f ahead = Lean(chest, spine, TORSO_LEAN);
    const Vec3f left = { up.y * ahead.z - up.z * ahead.y, up.z * ahead.x - up.x * ahead.z,
                         up.x * ahead.y - up.y * ahead.x };
    const float* joint = torso.mf[3];

    SetRow(outBack, 0, left, 0.0f);
    SetRow(outBack, 1, up, 0.0f);
    SetRow(outBack, 2, ahead, 0.0f);
    SetRow(outBack, 3,
           (Vec3f){ joint[0] - up.x * TORSO_HEIGHT, joint[1] - up.y * TORSO_HEIGHT, joint[2] - up.z * TORSO_HEIGHT },
           1.0f);
    return true;
}

bool MarioBody_BounceOn(Vec3f position, float height) {
    return sBody.id != NO_MARIO &&
           sm64_mario_attack(sBody.id, position.x * MARIO_WORLD_SCALE, position.y * MARIO_WORLD_SCALE,
                             position.z * MARIO_WORLD_SCALE, height * MARIO_WORLD_SCALE);
}

void MarioBody_Register(const SOHModApi* api) {
    sApi = api;
    MarioAudio_Register(api);
}

void MarioBody_Enter(PlayState* play, Player* player) {
    DeleteMario();
    if (play != NULL) {
        CreateMario(play, player);
    }
}

void MarioBody_Exit(PlayState* play, Player* player) {
    DeleteMario();
    MarioNet_Withdraw();
}

// SM64's caps, and gold from head to toe under the golden flower.
static uint32_t GetLook(void) {
    return sBody.state.flags | ((MarioTimed_GetActive() == MARIO_TIMED_GOLD) ? MARIO_LOOK_GOLD : 0);
}

// What this frame shows goes to the peers, and the particles it spawned appear here.
static void ShareShownPose(PlayState* play, Player* player) {
    const bool isParked = sBody.wasParked;
    const int16_t animation = isParked ? sBody.pose.marioAnimation : (int16_t)sBody.state.animID;
    const int16_t frame = isParked ? sBody.pose.shownFrame : sBody.state.animFrame;

    MarioParticles_Follow(player, player->actor.world.pos, player->actor.shape.rot.y);
    MarioParticles_Emit(play, player, player->actor.world.pos, player->actor.shape.rot.y, sBody.frameParticles);
    MarioNet_Publish(animation, frame, GetLook(), sBody.frameParticles);
    sBody.frameParticles = 0;
}

void MarioBody_Update(PlayState* play, Player* player) {
    if (!EnsureMarioInScene(play, player)) {
        return;
    }
    if (sApi->IsFormSuspended() || MarioNativeItems_IsBusy() || MarioMasks_IsBusy(player)) {
        ParkOnPlayer(player);
    } else if (MarioAilments_IsHeld(player)) {
        MarioAilments_Hold(player);
        if (MarioAilments_IsInIce(player)) {
            FreezeOnPlayer(player);
        } else {
            ParkOnPlayer(player);
        }
    } else if (MarioButtons_Update(play, player)) {
        MarioMoves_Update(play, player);
        DriveMario(play, player);
    } else {
        ShowLastTick();
    }
    MarioMasks_Update(play, player);
    MarioNozzle_Update(play, player);
    MarioClouds_Update(play, player);
    MarioIce_Update();
    MarioCappy_Update(play, player);
    MarioFireballs_Update(play);
    MarioPuffs_Update();
    MarioMusic_Update();
    MarioShell_Update(play, player);
    MarioAttacks_Update(play, player);
    ShareShownPose(play, player);
    MarioAudio_Refill();
}

// Player_Draw sets these from Link's limbs and the takeover skips it, so Navi, the feet shadow and targeting
// would stay where Link transformed.
static void PlaceLinkBodyParts(Player* player) {
    const Vec3f base = player->actor.world.pos;
    const float yaw = player->actor.shape.rot.y * RADIANS_PER_BINANG;
    const float sideX = cosf(yaw) * FOOT_SPREAD;
    const float sideZ = -sinf(yaw) * FOOT_SPREAD;

    for (int32_t part = 0; part < PLAYER_BODYPART_MAX; part++) {
        player->bodyPartsPos[part] = (Vec3f){ base.x, base.y + MARIO_HEIGHT * kBodyPartHeights[part], base.z };
    }
    player->actor.shape.feetPos[FOOT_LEFT] = (Vec3f){ base.x + sideX, base.y, base.z + sideZ };
    player->actor.shape.feetPos[FOOT_RIGHT] = (Vec3f){ base.x - sideX, base.y, base.z - sideZ };
    player->actor.focus.pos = player->bodyPartsPos[PLAYER_BODYPART_HEAD];
}

// The flower's clothes, or the player's color in the network room for his cap and shirt; NULL for his own.
static const MarioSuit* GetSuit(Player* player, MarioSuit* outSuit) {
    const MarioSuit* flowerSuit = (player == GET_PLAYER(gPlayState)) ? MarioTimed_GetSuit() : NULL;
    Color_RGB8 color;

    if (flowerSuit != NULL) {
        return flowerSuit;
    }
    if (!SOH_MOD_API_HAS(sApi, GetNetPlayerColor) || !sApi->GetNetPlayerColor(&player->actor, &color)) {
        return NULL;
    }
    *outSuit = (MarioSuit){ color, color, { 0, 0, 255 } };
    return outSuit;
}

static bool AllocatePeerGeometry(PeerMario* peer) {
    if (peer->geometry.position != NULL) {
        return true;
    }
    peer->geometry.position = malloc(sizeof(sPositions));
    peer->geometry.normal = malloc(sizeof(sNormals));
    peer->geometry.color = malloc(sizeof(sColors));
    peer->geometry.uv = malloc(sizeof(sUvs));
    if (peer->geometry.position == NULL || peer->geometry.normal == NULL || peer->geometry.color == NULL ||
        peer->geometry.uv == NULL) {
        free(peer->geometry.position);
        free(peer->geometry.normal);
        free(peer->geometry.color);
        free(peer->geometry.uv);
        peer->geometry = (struct SM64MarioGeometryBuffers){ 0 };
        return false;
    }
    return true;
}

static bool IsPeerStale(const PeerMario* peer, uint32_t frame) {
    return !peer->isActive || frame - peer->lastPoseFrame > PEER_STALE_FRAMES;
}

static PeerMario* ClaimPeerMario(PlayState* play, Player* player) {
    PeerMario* stale = NULL;

    for (int32_t index = 0; index < PEER_MARIO_MAX; index++) {
        PeerMario* peer = &sPeers[index];

        if (peer->isActive && peer->player == player) {
            return peer;
        }
        if (stale == NULL && IsPeerStale(peer, play->state.frames)) {
            stale = peer;
        }
    }
    if (stale == NULL || !AllocatePeerGeometry(stale)) {
        return NULL;
    }
    if (stale->isActive) {
        sm64_mario_delete(stale->id);
        stale->isActive = false;
    }

    const Vec3f* position = &player->actor.world.pos;

    stale->id = sm64_mario_create_puppet(position->x * MARIO_WORLD_SCALE, position->y * MARIO_WORLD_SCALE,
                                         position->z * MARIO_WORLD_SCALE);
    if (stale->id == NO_MARIO) {
        return NULL;
    }
    stale->isActive = true;
    stale->player = player;
    stale->lastPoseFrame = play->state.frames;
    stale->hasNetPose = false;
    stale->animation = -1;
    MarioPoses_Reset(&stale->pose);
    return stale;
}

static float GetSm64FramesPerGameFrame(void) {
    const int32_t updateRate = (R_UPDATE_RATE > 0) ? R_UPDATE_RATE : 3;

    return SM64_FRAMES_PER_SECOND * updateRate / GAME_VIS_PER_SECOND;
}

// The peer's clip and frame as he sent them, played on until his next pose arrives.
static void PoseFromNet(PlayState* play, PeerMario* peer, Player* player, const MarioNetPose* pose) {
    if (pose->animation != peer->animation || pose->frame != peer->sentFrame) {
        peer->animation = pose->animation;
        peer->sentFrame = pose->frame;
        peer->sentGameFrame = play->state.frames;
    }
    if (!peer->hasNetPose) {
        peer->hasNetPose = true;
        peer->particleSerial = pose->particleSerial;
    } else if (pose->particleSerial != peer->particleSerial) {
        peer->particleSerial = pose->particleSerial;
        MarioParticles_Emit(play, player, player->actor.world.pos, player->actor.shape.rot.y, pose->particleFlags);
    }
    peer->capFlags = pose->capFlags;

    const uint32_t elapsed = MIN(play->state.frames - peer->sentGameFrame, PEER_EXTRAPOLATE_FRAMES);
    const int16_t frameCount = sm64_get_animation_frame_count(pose->animation);
    int16_t frame = (int16_t)(pose->frame + elapsed * GetSm64FramesPerGameFrame());

    if (frameCount > 0) {
        frame %= frameCount;
    }
    sm64_set_mario_animation(peer->id, pose->animation);
    sm64_set_mario_anim_frame(peer->id, frame);
    sm64_set_mario_state(peer->id, pose->capFlags & ~MARIO_LOOK_GOLD);
    peer->geometry.numTrianglesUsed = 0;
    sm64_mario_tick_puppet(peer->id, &peer->geometry);
}

// Without the peer's pose (his mod is older, or the room has not delivered it yet) he idles, walks or runs.
static void PoseFromMotion(PeerMario* peer, Player* player) {
    peer->capFlags = FIGURE_CAP_ON_HEAD;
    sm64_set_mario_state(peer->id, FIGURE_CAP_ON_HEAD);
    MarioPoses_FollowMotion(&peer->pose, player, peer->id, &peer->geometry);
}

// A peer's Mario is a puppet standing on his Link, posed by what the peer's own Mario shows.
static void DrawPeerMario(PlayState* play, Player* player) {
    PeerMario* peer = InitLibraryOnce() ? ClaimPeerMario(play, player) : NULL;

    if (peer == NULL) {
        return;
    }
    MarioParticles_Follow(player, player->actor.world.pos, player->actor.shape.rot.y);
    if (peer->lastPoseFrame != play->state.frames || peer->geometry.numTrianglesUsed == 0) {
        const Vec3f* position = &player->actor.world.pos;
        MarioNetPose pose;

        sm64_set_mario_position(peer->id, position->x * MARIO_WORLD_SCALE, position->y * MARIO_WORLD_SCALE,
                                position->z * MARIO_WORLD_SCALE);
        sm64_set_mario_faceangle(peer->id, player->actor.shape.rot.y / MARIO_BINANG_PER_RADIAN);
        if (MarioNet_ReadPeer(player, &pose)) {
            PoseFromNet(play, peer, player, &pose);
        } else {
            PoseFromMotion(peer, player);
        }
        peer->lastPoseFrame = play->state.frames;
    }

    const Vec3f* position = &player->actor.world.pos;
    const float root[3] = { position->x * MARIO_WORLD_SCALE, position->y * MARIO_WORLD_SCALE,
                            position->z * MARIO_WORLD_SCALE };
    MarioSuit suit;

    MarioRender_DrawMeshAt(play, &peer->geometry, root, *position, peer->capFlags, GetSuit(player, &suit));
}

static const struct SM64MarioGeometryBuffers* GetShownGeometry(void) {
    static struct SM64MarioGeometryBuffers sShownGeometry;
    const uint32_t count = sBody.geometry.numTrianglesUsed * 9;

    if (sShown.blend >= 1.0f) {
        return &sBody.geometry;
    }
    for (uint32_t index = 0; index < count; index++) {
        const float before = sPreviousTick.positions[index];

        sShown.positions[index] = before + (sBody.geometry.position[index] - before) * sShown.blend;
    }
    sShownGeometry = sBody.geometry;
    sShownGeometry.position = sShown.positions;
    return &sShownGeometry;
}

void Player_DrawGetItemImpl(PlayState* play, Player* player, Vec3f* refPos, s32 drawIdPlusOne);

// The engine draws a received item from Link's own draw, which Mario's replaces.
static void DrawGivenItem(PlayState* play, Player* player) {
    if (MARIO_GIVEN_MODEL(player) <= 0) {
        return;
    }

    Vec3f overHead = player->actor.world.pos;

    overHead.y += MARIO_HEIGHT + GIVEN_ITEM_GAP;
    player->giObjectLoading = false;
    Player_DrawGetItemImpl(play, player, &overHead, MARIO_GIVEN_MODEL(player));
}

// The mesh follows Link: when the tick was skipped it still sits where Mario last stood.
void MarioBody_Draw(PlayState* play, Player* player) {
    if (player != GET_PLAYER(play)) {
        PlaceLinkBodyParts(player);
        DrawPeerMario(play, player);
        return;
    }
    if (!MarioNativeItems_IsBusy()) {
        PlaceLinkBodyParts(player);
    } else if (MarioNativeItems_DrawHeld(play, player)) {
        return;
    }
    if (sBody.id == NO_MARIO) {
        return;
    }

    MarioSuit suit;

    MarioRender_DrawMeshAt(play, GetShownGeometry(), sShown.root, player->actor.world.pos, GetLook(),
                           GetSuit(player, &suit));
    if (!MarioNativeItems_IsBusy()) {
        DrawGivenItem(play, player);
    }
    MarioAilments_Draw(play, player);
    MarioMasks_Draw(play, player);
    MarioCappy_Draw(play);
    MarioFireballs_Draw(play);
    MarioPuffs_Draw(play);
    MarioShell_Draw(play, player);
    MarioNozzle_Draw(play, player);
    MarioIce_Draw(play);
    MarioClouds_Draw(play, player);
    MarioSurfaces_CaptureActorColliders(play);
}

// A puppet Mario, apart from the player's: posed by `animation` and dressed by `capFlags`, with no physics.
void MarioBody_DrawFigure(PlayState* play, int32_t animation, uint32_t capFlags) {
    if (!InitLibraryOnce()) {
        return;
    }
    if (sFigureId == NO_MARIO) {
        sFigureId = sm64_mario_create_puppet(0.0f, 0.0f, 0.0f);
    }
    if (sFigureId == NO_MARIO) {
        return;
    }
    if (sFigureFrame != play->state.frames) {
        const int16_t frameCount = sm64_get_animation_frame_count(animation);

        sFigureFrame = play->state.frames;
        sm64_set_mario_animation(sFigureId, animation);
        sm64_set_mario_anim_frame(sFigureId, frameCount > 0 ? (int16_t)(play->state.frames % frameCount) : 0);
        sm64_set_mario_state(sFigureId, FIGURE_CAP_ON_HEAD | capFlags);
        sFigureGeometry.numTrianglesUsed = 0;
        sm64_mario_tick_puppet(sFigureId, &sFigureGeometry);
    }
    Matrix_Push();
    Matrix_Translate(0.0f, -FIGURE_HALF_HEIGHT * FIGURE_SCALE, 0.0f, MTXMODE_APPLY);
    MarioRender_DrawMeshHere(play, &sFigureGeometry, capFlags, FIGURE_SCALE);
    Matrix_Pop();
}
