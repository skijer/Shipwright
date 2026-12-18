#include "rayman_wall_climb.h"

#include <math.h>

#include "z64itemdraw.h"

#include "rayman_audio.h"
#include "rayman_body.h"
#include "rayman_enemy_trace.h"
#include "rayman_powerup_item.h"

#define CLIMBABLE_WALL_FLAGS (WALL_FLAG_LADDER | WALL_FLAG_LADDER_TOP | WALL_FLAG_CLIMBABLE)
// PLAYER_ACTION_HANDLER_5 of z_player.c: ladders, vines, crawlspaces and block grabs.
#define OOT_ACTION_HANDLER_WALL 5
#define STICK_FULL 60.0f
#define STICK_DEAD_ZONE 0.12f
#define FACING_WALL_TOLERANCE 0x3000
#define UNITS(metres) ((metres) * RAYMAN_GAME_UNITS_PER_METRE)
// wall_climb.md: the origin holds 1.2 m off the wall; a ray from 0.9 m above it, cast 5 m in, keeps him on.
#define WALL_GAP UNITS(1.2f)
#define PROBE_HEIGHT UNITS(0.9f)
#define PROBE_LENGTH UNITS(5.0f)
#define SPEED_UP 6.0f
#define SPEED_DOWN 5.8f
#define SPEED_RIGHT 5.2f
#define SPEED_LEFT 5.8f
#define JUMP_OFF_PUSH METRES_PER_SECOND(-2.0f)
#define TOP_HOP_FORWARD METRES_PER_SECOND(2.0f)
#define PUSH_OFF_SPEED METRES_PER_SECOND(-8.0f)
#define PUSH_OFF_RISE 6.0f
#define PUSH_OFF_GRAVITY 34.7f
#define PUSH_OFF_SECONDS 0.3f
#define GRAB_SOUND_SECONDS 0.45f
#define SOUND_JUMP_OFF 160
#define SOUND_PUSH_OFF 76
#define SOUND_PUSH_OFF_JUMP 70

typedef enum ClimbAnim {
    CLIMB_ANIM_IDLE = 81,
    CLIMB_ANIM_UP = 86,
    CLIMB_ANIM_DOWN = 92,
    CLIMB_ANIM_RIGHT = 83,
    CLIMB_ANIM_LEFT = 89,
    CLIMB_ANIM_PUSH_OFF = 221,
} ClimbAnim;

typedef struct WallHold {
    Vec3f position;
    Vec3f normal;
} WallHold;

typedef struct Climb {
    WallHold hold;
    bool isPushingOff;
    float pushOffSeconds;
    float pushOffRise;
    float grabSoundSeconds;
    int32_t grabSoundIndex;
    bool isLadder;
} Climb;

static const uint16_t kGrabSounds[] = { 189, 183, 186, 190, 143 };
static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" RAYMAN_WALL_CLIMB_ICON_RESOURCE;

static Climb sClimb;

static void UpdateClimb(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw);

static const RaymanBodyMode kClimbMode = { "climb", UpdateClimb, NULL, false, RAYMAN_ACTION_JUMP };

static bool IsClimbable(PlayState* play, CollisionPoly* poly, int32_t bgId) {
    return poly != NULL && (SurfaceType_GetWallFlags(&play->colCtx, poly, bgId) & CLIMBABLE_WALL_FLAGS) != 0;
}

static Vec3f GetPolyNormal(const CollisionPoly* poly) {
    return (Vec3f){ COLPOLY_GET_NORMAL(poly->normal.x), COLPOLY_GET_NORMAL(poly->normal.y),
                    COLPOLY_GET_NORMAL(poly->normal.z) };
}

typedef enum ProbeResult {
    PROBE_OPEN,
    PROBE_BLOCKED,
    PROBE_CLIMBABLE,
} ProbeResult;

static ProbeResult CastProbe(PlayState* play, Vec3f origin, float height, Vec3f normal, WallHold* hold) {
    Vec3f from = { origin.x, origin.y + height, origin.z };
    Vec3f to = { from.x - normal.x * PROBE_LENGTH, from.y, from.z - normal.z * PROBE_LENGTH };
    CollisionPoly* poly = NULL;
    Vec3f hit;
    int32_t bgId;

    if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, true, false, false, true, &bgId)) {
        return PROBE_OPEN;
    }
    if (!IsClimbable(play, poly, bgId)) {
        return PROBE_BLOCKED;
    }
    hold->normal = GetPolyNormal(poly);
    hold->position = (Vec3f){ hit.x + hold->normal.x * WALL_GAP, origin.y, hit.z + hold->normal.z * WALL_GAP };
    return PROBE_CLIMBABLE;
}

// The R2 attach ray, from 0.9 m above the origin straight into the wall, must meet a climbable one.
static bool ProbeWall(PlayState* play, Vec3f origin, Vec3f normal, WallHold* hold) {
    return CastProbe(play, origin, PROBE_HEIGHT, normal, hold) == PROBE_CLIMBABLE;
}

// OoT flags only the lower part of some ladders (the Kakariko watchtower); Link climbs on up whatever wall carries
// it until the ledge, and so does Rayman once he is on a ladder.
static bool FollowWall(PlayState* play, Vec3f origin, WallHold* hold) {
    const ProbeResult hand = CastProbe(play, origin, PROBE_HEIGHT, sClimb.hold.normal, hold);

    if (hand == PROBE_BLOCKED && sClimb.isLadder) {
        *hold = (WallHold){ origin, sClimb.hold.normal };
        return true;
    }
    return hand == PROBE_CLIMBABLE;
}

static int16_t GetYawIntoWall(Vec3f normal) {
    return Math_Atan2S(-normal.z, -normal.x);
}

static bool IsPushingIntoWall(PlayState* play, const Player* player) {
    const int16_t intoWall = (int16_t)(player->actor.wallYaw + 0x8000);
    float magnitude;
    int16_t angle;

    func_80077D10(&magnitude, &angle, &play->state.input[0]);
    if (magnitude / STICK_FULL < STICK_DEAD_ZONE) {
        return false;
    }

    const int16_t stickYaw = (int16_t)(Camera_GetInputDirYaw(GET_ACTIVE_CAM(play)) + angle);

    return ABS((int16_t)(stickYaw - intoWall)) < FACING_WALL_TOLERANCE &&
           ABS((int16_t)(player->actor.shape.rot.y - intoWall)) < FACING_WALL_TOLERANCE;
}

static void StartClimb(PlayState* play, Player* player, const WallHold* hold, bool isLadder) {
    sClimb = (Climb){ .hold = *hold, .isLadder = isLadder };
    RaymanBody_EnterMode(&kClimbMode);
    RaymanBody_Place(player, hold->position, GetYawIntoWall(hold->normal));
    RaymanBody_PlayModeAnim(CLIMB_ANIM_IDLE, true, 0.0f);
    RaymanEnemyTrace_Log(play, "CLIMB attach pos %.1f %.1f %.1f", hold->position.x, hold->position.y,
                         hold->position.z);
}

// Walking or jumping into a climbable wall catches it, as Macro_8061 does; falling past one does not.
bool RaymanWallClimb_Watch(const RaymanPowerupContext* context) {
    Player* player = context->player;
    WallHold hold;

    if (!(context->isOnGround || context->isAirborne) || !(player->actor.bgCheckFlags & BGCHECKFLAG_WALL) ||
        !IsClimbable(context->play, player->actor.wallPoly, player->actor.wallBgId) ||
        !IsPushingIntoWall(context->play, player)) {
        return false;
    }

    const Vec3f wallNormal = GetPolyNormal(player->actor.wallPoly);

    if (!ProbeWall(context->play, player->actor.world.pos, wallNormal, &hold)) {
        return false;
    }
    const bool isLadder = (SurfaceType_GetWallFlags(&context->play->colCtx, player->actor.wallPoly,
                                                    player->actor.wallBgId) &
                           (WALL_FLAG_LADDER | WALL_FLAG_LADDER_TOP)) != 0;

    StartClimb(context->play, player, &hold, isLadder);
    return true;
}

int32_t RaymanWallClimb_ClaimWall(PlayState* play, Player* player) {
    const bool isOwned = RaymanPowerups_IsOwned(RAYMAN_POWERUP_WALL_CLIMB);

    if (isOwned && IsClimbable(play, player->actor.wallPoly, player->actor.wallBgId)) {
        return SOH_FORM_ACTION_BLOCKED;
    }
    return SOH_FORM_ACTION_VANILLA;
}

typedef struct ClimbStep {
    float up;
    float right;
    uint16_t anim;
} ClimbStep;

// The AI picks one of four direction states from the stick against the wall; each has its measured speed, and a
// diagonal blends them (m9_wq: 3.9 m/s across and 4.2 m/s up).
static ClimbStep ReadClimbStep(Vec3f normal, float stickMagnitude, int16_t stickYaw) {
    const int16_t intoWall = GetYawIntoWall(normal);
    const float relative = (int16_t)(stickYaw - intoWall) * (RAYMAN_PI / 32768.0f);
    const float up = cosf(relative);
    const float right = -sinf(relative);

    if (stickMagnitude <= 0.0f) {
        return (ClimbStep){ 0.0f, 0.0f, CLIMB_ANIM_IDLE };
    }

    ClimbStep step = { up * ((up > 0.0f) ? SPEED_UP : SPEED_DOWN), right * ((right > 0.0f) ? SPEED_RIGHT : SPEED_LEFT),
                       CLIMB_ANIM_IDLE };

    if (fabsf(up) >= fabsf(right)) {
        step.anim = (up > 0.0f) ? CLIMB_ANIM_UP : CLIMB_ANIM_DOWN;
    } else {
        step.anim = (right > 0.0f) ? CLIMB_ANIM_RIGHT : CLIMB_ANIM_LEFT;
    }
    return step;
}

static void PlayGrabSounds(bool isMoving) {
    if (!isMoving) {
        sClimb.grabSoundSeconds = 0.0f;
        return;
    }
    sClimb.grabSoundSeconds -= Rayman_GetDeltaSeconds();
    if (sClimb.grabSoundSeconds > 0.0f) {
        return;
    }
    sClimb.grabSoundSeconds = GRAB_SOUND_SECONDS;
    RaymanAudio_PlayBankSound(kGrabSounds[sClimb.grabSoundIndex], 1.0f);
    sClimb.grabSoundIndex = (sClimb.grabSoundIndex + 1) % ARRAY_COUNT(kGrabSounds);
}

static void StartPushOff(PlayState* play) {
    sClimb.isPushingOff = true;
    sClimb.pushOffSeconds = 0.0f;
    sClimb.pushOffRise = PUSH_OFF_RISE;
    RaymanAudio_PlayBankSound(SOUND_PUSH_OFF_JUMP, 1.0f);
    RaymanAudio_PlayBankSound(SOUND_PUSH_OFF, 1.0f);
    RaymanBody_PlayModeAnim(CLIMB_ANIM_PUSH_OFF, false, 0.0f);
    RaymanEnemyTrace_Log(play, "CLIMB bottom push-off");
}

// S149: a 6 m/s hop 8 m/s back from the wall, then the plain fall.
static void UpdatePushOff(void) {
    const float deltaSeconds = Rayman_GetDeltaSeconds();
    const int16_t facing = RaymanBody_GetFacing();

    sClimb.pushOffSeconds += deltaSeconds;
    sClimb.pushOffRise -= PUSH_OFF_GRAVITY * deltaSeconds;
    if (sClimb.pushOffSeconds >= PUSH_OFF_SECONDS) {
        RaymanBody_Fall();
        return;
    }
    RaymanBody_SetModeMotion(PUSH_OFF_SPEED, facing, facing, METRES_PER_SECOND(sClimb.pushOffRise));
}

// Past the top of the wall Rayman hops onto the floor above with his normal jump (S4 and jump macro 8046).
static void LeaveWall(PlayState* play, const ClimbStep* step) {
    if (step->up > 0.0f && fabsf(step->up) >= fabsf(step->right)) {
        RaymanBody_StartJump(TOP_HOP_FORWARD);
        RaymanEnemyTrace_Log(play, "CLIMB top hop");
        return;
    }
    RaymanBody_Fall();
    RaymanEnemyTrace_Log(play, "CLIMB let go");
}

static Vec3f StepAlongWall(Vec3f position, Vec3f normal, const ClimbStep* step) {
    const float deltaUnits = UNITS(Rayman_GetDeltaSeconds());
    const Vec3f right = { normal.z, 0.0f, -normal.x };

    return (Vec3f){ position.x + right.x * step->right * deltaUnits, position.y + step->up * deltaUnits,
                    position.z + right.z * step->right * deltaUnits };
}

static void UpdateClimb(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    const ClimbStep step = ReadClimbStep(sClimb.hold.normal, stickMagnitude, stickYaw);
    const bool isMoving = step.up != 0.0f || step.right != 0.0f;
    const bool isGoingDown = step.up < 0.0f && fabsf(step.up) >= fabsf(step.right);
    WallHold next;

    if (sClimb.isPushingOff) {
        UpdatePushOff();
        return;
    }
    if (play->state.input[0].press.button & BTN_A) {
        RaymanAudio_PlayBankSound(SOUND_JUMP_OFF, 1.0f);
        RaymanBody_StartJump(JUMP_OFF_PUSH);
        RaymanEnemyTrace_Log(play, "CLIMB jump off");
        return;
    }
    if (isGoingDown && (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
        StartPushOff(play);
        return;
    }
    const Vec3f stepped = StepAlongWall(sClimb.hold.position, sClimb.hold.normal, &step);

    if (!FollowWall(play, stepped, &next)) {
        LeaveWall(play, &step);
        return;
    }
    sClimb.hold = next;
    RaymanBody_Place(player, next.position, GetYawIntoWall(next.normal));
    RaymanBody_PlayModeAnim(step.anim, true, 0.0f);
    PlayGrabSounds(isMoving);
    RaymanEnemyTrace_Log(play, "CLIMB pos %.1f %.1f %.1f anim %u", next.position.x, next.position.y, next.position.z,
                         step.anim);
}

static void DrawItem(PlayState* play, GetItemEntry* entry) {
    Z64Items_DrawIconBillboard(play, sIconTex);
}

void RaymanWallClimb_Register(const SOHModApi* api) {
    const RaymanPowerupItem item = {
        RAYMAN_POWERUP_WALL_CLIMB,
        sIconTex,
        "You got the %rClimbing Power%w!&As Rayman, walk or jump into&vines, fences and ladders to&climb "
        "them. \x9F jumps off.",
        DrawItem,
    };

    RaymanPowerupItem_Register(api, &item);
}
