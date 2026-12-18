#include "rayman_ceiling_hang.h"

#include <math.h>

#include "z64itemdraw.h"

#include "rayman_audio.h"
#include "rayman_body.h"
#include "rayman_enemy_trace.h"
#include "rayman_powerup_item.h"

#define UNITS(metres) ((metres) * RAYMAN_GAME_UNITS_PER_METRE)
// ceiling_hang.md: the origin hangs 2.35 m under the ceiling and keeps that drop where it slopes.
#define HANG_DROP UNITS(2.35f)
#define ATTACH_REACH UNITS(0.15f)
#define FOLLOW_REACH UNITS(1.0f)
// Any ceiling holds him, so a low tunnel must leave him this much room over its floor, or he is let be.
#define FLOOR_CLEARANCE UNITS(0.3f)
#define CHEST_HEIGHT UNITS(1.2f)
// Floor properties 5 and 12 void the player out.
#define FLOOR_PROPERTY_VOID_OUT 5
#define FLOOR_PROPERTY_VOID_FALL 12
// Comport 8048: speed = 2.4 x clamp(stick, 0.5, 1.2); a third of the stick already reaches the 1.2 cap (m9_hslow).
#define MOVE_BASE_SPEED 2.4f
#define STRAFE_BASE_SPEED 3.25f
// A third of the raw stick is 0.24 of the body's stick past its 0.12 dead zone.
#define STICK_AT_CAP 0.24f
#define FACTOR_MIN 0.5f
#define FACTOR_MAX 1.2f
// m9_hturn: the velocity swings a quarter turn in 0.25 s; m9_hd: it stops within two 20 fps ticks.
#define TURN_PER_SECOND (0x4000 / 0.25f)
#define STOP_DECELERATION (MOVE_BASE_SPEED * FACTOR_MAX / 0.1f)
#define IDLE_FPS 22.0f
#define HURT_SECONDS 1.43f
#define HAND_SOUND_SECONDS 0.5f
#define SOUND_HAND_OVER_HAND 55
#define SOUND_HURT 73
#define SOUND_HURT_VOICE 153

typedef enum HangAnim {
    HANG_ANIM_MOVE = 161,
    HANG_ANIM_IDLE = 121,
    HANG_ANIM_STRAFE = 163,
    HANG_ANIM_STRAFE_LEFT = 170,
    HANG_ANIM_STRAFE_RIGHT = 169,
    HANG_ANIM_SHOOT = 236,
    HANG_ANIM_SHOOT_END = 155,
    HANG_ANIM_HURT = 227,
} HangAnim;

typedef enum ShootStage {
    SHOOT_NONE,
    SHOOT_THROW,
    SHOOT_RECOVER,
} ShootStage;

typedef struct Hang {
    Vec3f position;
    float speed;
    int16_t moveYaw;
    int16_t facing;
    bool hasReleasedA;
    float hurtSeconds;
    ShootStage shootStage;
    float handSoundSeconds;
} Hang;

static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" RAYMAN_CEILING_HANG_ICON_RESOURCE;

static Hang sHang;

static void UpdateHang(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw);
static bool TakeHit(PlayState* play, Player* player);

static const RaymanBodyMode kHangMode = { "ceiling_hang", UpdateHang, TakeHit, true, RAYMAN_ACTION_DROP };

// Voids, loading zones and hurting surfaces are no handhold.
static bool IsHangable(PlayState* play, CollisionPoly* poly, int32_t bgId) {
    const uint32_t property = func_80041EA4(&play->colCtx, poly, bgId);

    return property != FLOOR_PROPERTY_VOID_OUT && property != FLOOR_PROPERTY_VOID_FALL &&
           SurfaceType_GetSceneExitIndex(&play->colCtx, poly, bgId) == 0 &&
           !SurfaceType_IsWallDamage(&play->colCtx, poly, bgId);
}

// The floor is looked for from just under the ceiling, so one below the hang point is never skipped.
static bool HasRoomBelow(PlayState* play, Vec3f ceiling, float hangY) {
    CollisionPoly* floor;
    Vec3f probe = { ceiling.x, ceiling.y - 1.0f, ceiling.z };

    return BgCheck_EntityRaycastFloor1(&play->colCtx, &floor, &probe) < hangY - FLOOR_CLEARANCE;
}

// The ceiling above `origin` within `reach` of the hang drop, as a hang point under it.
static bool FindCeiling(PlayState* play, Vec3f origin, float reach, Vec3f* hangPoint) {
    Vec3f from = origin;
    Vec3f to = { origin.x, origin.y + HANG_DROP + reach, origin.z };
    CollisionPoly* poly = NULL;
    Vec3f hit;
    int32_t bgId;

    if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, false, false, true, true, &bgId) ||
        !IsHangable(play, poly, bgId)) {
        return false;
    }
    *hangPoint = (Vec3f){ origin.x, hit.y - HANG_DROP, origin.z };
    return HasRoomBelow(play, hit, hangPoint->y);
}

// Hand over hand along the ceiling, a wall between here and the next hold stops him.
static bool IsWallInTheWay(PlayState* play, Vec3f from, Vec3f to) {
    Vec3f chestFrom = { from.x, from.y + CHEST_HEIGHT, from.z };
    Vec3f chestTo = { to.x, to.y + CHEST_HEIGHT, to.z };
    CollisionPoly* poly;
    Vec3f hit;
    int32_t bgId;

    return BgCheck_EntityLineTest1(&play->colCtx, &chestFrom, &chestTo, &hit, &poly, true, false, false, true, &bgId);
}

// Macro_803A: the head meets the ceiling in a jump or the helicopter.
bool RaymanCeilingHang_Watch(const RaymanPowerupContext* context) {
    Player* player = context->player;
    Vec3f hangPoint;

    if (!context->isAirborne || player->actor.velocity.y < 0.0f ||
        !FindCeiling(context->play, player->actor.world.pos, ATTACH_REACH, &hangPoint)) {
        return false;
    }
    sHang = (Hang){ .position = hangPoint, .moveYaw = RaymanBody_GetFacing(), .facing = RaymanBody_GetFacing() };
    sHang.hasReleasedA = !(context->play->state.input[0].cur.button & BTN_A);
    RaymanBody_EnterMode(&kHangMode);
    RaymanBody_Place(player, hangPoint, sHang.facing);
    RaymanBody_PlayModeAnim(HANG_ANIM_IDLE, true, IDLE_FPS);
    RaymanEnemyTrace_Log(context->play, "HANG attach pos %.1f %.1f %.1f", hangPoint.x, hangPoint.y, hangPoint.z);
    return true;
}

// Hit while hanging Rayman flinches (S166, 1.4 s) and stays up.
static bool TakeHit(PlayState* play, Player* player) {
    sHang.hurtSeconds = HURT_SECONDS;
    sHang.speed = 0.0f;
    sHang.shootStage = SHOOT_NONE;
    RaymanAudio_PlayBankSound(SOUND_HURT, 1.0f);
    RaymanAudio_PlayBankSound(SOUND_HURT_VOICE, 1.0f);
    RaymanBody_PlayModeAnim(HANG_ANIM_HURT, false, 0.0f);
    RaymanEnemyTrace_Log(play, "HANG hurt");
    return true;
}

static float GetStickFactor(float stickMagnitude) {
    return CLAMP(FACTOR_MAX * stickMagnitude / STICK_AT_CAP, FACTOR_MIN, FACTOR_MAX);
}

static uint16_t ChooseStrafeAnim(int16_t relativeYaw) {
    if (ABS(relativeYaw) < 0x2000 || ABS(relativeYaw) > 0x6000) {
        return HANG_ANIM_STRAFE;
    }
    return (relativeYaw > 0) ? HANG_ANIM_STRAFE_LEFT : HANG_ANIM_STRAFE_RIGHT;
}

// Z holds the facing and slides any way at up to 3.9 m/s (comport 8047); otherwise he turns with the stick.
static uint16_t SteerHang(PlayState* play, float stickMagnitude, int16_t stickYaw) {
    const bool isStrafing = (play->state.input[0].cur.button & BTN_Z) != 0;
    const float deltaSeconds = Rayman_GetDeltaSeconds();

    if (stickMagnitude <= 0.0f) {
        Math_StepToF(&sHang.speed, 0.0f, STOP_DECELERATION * deltaSeconds);
        return isStrafing ? HANG_ANIM_STRAFE : HANG_ANIM_IDLE;
    }
    if (isStrafing) {
        sHang.moveYaw = stickYaw;
        sHang.speed = STRAFE_BASE_SPEED * GetStickFactor(stickMagnitude);
        return ChooseStrafeAnim((int16_t)(stickYaw - sHang.facing));
    }
    Math_ScaledStepToS(&sHang.moveYaw, stickYaw, (int16_t)(TURN_PER_SECOND * deltaSeconds));
    sHang.facing = sHang.moveYaw;
    sHang.speed = MOVE_BASE_SPEED * GetStickFactor(stickMagnitude);
    return HANG_ANIM_MOVE;
}

static void PlayHandSounds(void) {
    if (sHang.speed <= 0.0f) {
        sHang.handSoundSeconds = 0.0f;
        return;
    }
    sHang.handSoundSeconds -= Rayman_GetDeltaSeconds();
    if (sHang.handSoundSeconds <= 0.0f) {
        sHang.handSoundSeconds = HAND_SOUND_SECONDS;
        RaymanAudio_PlayBankSound(SOUND_HAND_OVER_HAND, 1.0f);
    }
}

// B throws the fist from the ceiling: S195 (A236) then S197 (A155), back to the hang.
static void AdvanceShoot(PlayState* play) {
    if (play->state.input[0].press.button & BTN_B) {
        sHang.shootStage = SHOOT_THROW;
        RaymanBody_PlayModeAnim(HANG_ANIM_SHOOT, false, 0.0f);
        return;
    }
    if (sHang.shootStage == SHOOT_NONE || !RaymanBody_HasAnimEnded()) {
        return;
    }
    if (sHang.shootStage == SHOOT_THROW) {
        sHang.shootStage = SHOOT_RECOVER;
        RaymanBody_PlayModeAnim(HANG_ANIM_SHOOT_END, false, 0.0f);
        return;
    }
    sHang.shootStage = SHOOT_NONE;
}

static bool IsBusyAnimating(PlayState* play) {
    if (sHang.hurtSeconds > 0.0f) {
        sHang.hurtSeconds -= Rayman_GetDeltaSeconds();
        return true;
    }
    AdvanceShoot(play);
    return sHang.shootStage != SHOOT_NONE;
}

static void UpdateHang(PlayState* play, Player* player, float stickMagnitude, int16_t stickYaw) {
    const float deltaUnits = UNITS(Rayman_GetDeltaSeconds());
    const bool isAHeld = (play->state.input[0].cur.button & BTN_A) != 0;
    Vec3f next;

    sHang.hasReleasedA |= !isAHeld;
    if (sHang.hasReleasedA && (play->state.input[0].press.button & BTN_A)) {
        RaymanBody_Fall();
        RaymanEnemyTrace_Log(play, "HANG drop");
        return;
    }

    const bool isBusy = IsBusyAnimating(play);
    const uint16_t moveAnim = SteerHang(play, isBusy ? 0.0f : stickMagnitude, stickYaw);
    Vec3f step = { sHang.position.x + Math_SinS(sHang.moveYaw) * sHang.speed * deltaUnits, sHang.position.y,
                   sHang.position.z + Math_CosS(sHang.moveYaw) * sHang.speed * deltaUnits };

    if (IsWallInTheWay(play, sHang.position, step)) {
        step = sHang.position;
        sHang.speed = 0.0f;
    }
    if (!FindCeiling(play, step, FOLLOW_REACH, &next)) {
        RaymanBody_Fall();
        RaymanEnemyTrace_Log(play, "HANG edge");
        return;
    }
    sHang.position = next;
    RaymanBody_Place(player, next, sHang.facing);
    if (!isBusy) {
        RaymanBody_PlayModeAnim(moveAnim, true, (moveAnim == HANG_ANIM_IDLE) ? IDLE_FPS : 0.0f);
    }
    PlayHandSounds();
    RaymanEnemyTrace_Log(play, "HANG pos %.1f %.1f %.1f speed %.2f anim %u", next.x, next.y, next.z, sHang.speed,
                         moveAnim);
}

static void DrawItem(PlayState* play, GetItemEntry* entry) {
    Z64Items_DrawIconBillboard(play, sIconTex);
}

void RaymanCeilingHang_Register(const SOHModApi* api) {
    const RaymanPowerupItem item = {
        RAYMAN_POWERUP_CEILING_HANG,
        sIconTex,
        "You got the %rCeiling Hang%w!&As Rayman, jump or fly up&into a ceiling to hang there.^\xAA moves hand "
        "over hand,&\xA0 throws the fist, \x9F drops.",
        DrawItem,
    };

    RaymanPowerupItem_Register(api, &item);
}
