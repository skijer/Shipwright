#include "mario_ailments.h"

#include <stdarg.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "mario_body.h"
#include "mario_config.h"
#include "mario_form.h"
#include "mario_sounds.h"

#include "objects/gameplay_keep/gameplay_keep.h"

// SM64's knockbacks grow with the segments of damage.
#define SOFT_HIT 1
#define HARD_HIT 2
// Link slides back this fast from a heavy hit only.
#define HEAVY_SLIDE_SPEED 20.0f
// From Link's speeds to SM64's units per tick; he rises a little more there against its stronger gravity.
#define THROW_SPEED_SCALE 4.0f
#define THROW_RISE_SCALE 4.5f
// SM64 counts four per segment of damage: two segments for a long fall and four for a deadly one, less a few ticks.
#define DEADLY_FALL_COUNT 13
#define LONG_FALL_DAMAGE 8
#define DEADLY_FALL_DAMAGE 16
#define FALL_SAFE_FRAMES 40
#define THAWED_SAFE_FRAMES (-20)
#define FLOOR_HOT 2
#define FLOOR_SCALDING 3
#define ICE_GROWTH 22.0f

s32 Player_InflictDamage(PlayState* play, s32 damage);

#ifdef S2H_MOD
MARIO_GAME_FUNCTION void Player_Action_21(Player* player, PlayState* play);
MARIO_GAME_FUNCTION void Player_Action_72(Player* player, PlayState* play);
MARIO_GAME_FUNCTION void Player_Action_82(Player* player, PlayState* play);
MARIO_GAME_FUNCTION void Player_Action_83(Player* player, PlayState* play);

#define THROWN_ACTION Player_Action_21
#define SEIZED_ACTION Player_Action_72
#define FROZEN_ACTION Player_Action_82
#define SHOCKED_ACTION Player_Action_83
#define MULTIPLY_FALL_DAMAGE(damage) (damage)
#else
bool GameInteractor_Should(GIVanillaBehavior flag, u32 result, ...);
MARIO_GAME_FUNCTION void Player_Action_8084377C(Player* player, PlayState* play);
MARIO_GAME_FUNCTION void Player_Action_8084F308(Player* player, PlayState* play);
MARIO_GAME_FUNCTION void Player_Action_8084FB10(Player* player, PlayState* play);
MARIO_GAME_FUNCTION void Player_Action_8084FBF4(Player* player, PlayState* play);

#define THROWN_ACTION Player_Action_8084377C
#define SEIZED_ACTION Player_Action_8084F308
#define FROZEN_ACTION Player_Action_8084FB10
#define SHOCKED_ACTION Player_Action_8084FBF4
#define MULTIPLY_FALL_DAMAGE(damage) ((damage) << CVarGetInteger("gEnhancements.FallDamageMult", 0))
#endif

static const SOHModApi* sApi;
static bool sIsHeld;
static bool sIsBurning;
static bool sIsKnocked;

void MarioAilments_Reset(void) {
    sIsHeld = false;
    sIsBurning = false;
    sIsKnocked = false;
}

bool MarioAilments_IsInIce(const Player* player) {
    return player->actionFunc == FROZEN_ACTION && player->av1.actionVar1 >= 0;
}

bool MarioAilments_IsHeld(const Player* player) {
    return MarioAilments_IsInIce(player) || player->actionFunc == SHOCKED_ACTION || player->actionFunc == SEIZED_ACTION;
}

void MarioAilments_Hold(const Player* player) {
    if (!sIsHeld) {
        MARIO_PLAY_SM64(player->actionFunc == SHOCKED_ACTION ? MARIO_SOUND_SCREAM : MARIO_SOUND_ATTACKED);
    }
    sIsHeld = true;
}

static bool IsLocalMario(const Player* player) {
    return sApi->IsFormActive(MARIO_FORM_KEY) && gPlayState != NULL && player == GET_PLAYER(gPlayState);
}

static bool IsSwimming(void) {
    return (MarioBody_GetAction() & SM64_ACT_FLAG_SWIMMING) != 0;
}

static bool IsBurnAction(uint32_t action) {
    return action == SM64_ACT_BURNING_GROUND || action == SM64_ACT_BURNING_JUMP || action == SM64_ACT_BURNING_FALL;
}

static void LetGo(PlayState* play, Player* player) {
    if (player->actionFunc == FROZEN_ACTION) {
        MARIO_STAND_STILL(play, player);
        player->stateFlags1 &= ~MARIO_STATE1_HURT;
        player->invincibilityTimer = THAWED_SAFE_FRAMES;
    }
    if (sIsHeld && !IsSwimming()) {
        MarioBody_SetForwardSpeed(0.0f);
        MarioBody_SetAction(SM64_ACT_FREEFALL);
    }
    sIsHeld = false;
}

static void PutOutFlames(Player* player) {
    for (int32_t part = 0; part < PLAYER_BODYPART_MAX; part++) {
        player->bodyFlameTimers[part] = 0;
    }
    player->bodyIsBurning = false;
}

// SM64's burning run lasts about as long as Link's flames: whichever ends first ends the other.
static void FollowFire(Player* player) {
    const bool isRunning = IsBurnAction(MarioBody_GetAction());

    if (!player->bodyIsBurning) {
        if (sIsBurning && isRunning) {
            MarioBody_SetAction(MarioBody_IsAirborne() ? SM64_ACT_FREEFALL : SM64_ACT_WALKING);
        }
        sIsBurning = false;
        return;
    }
    if (sIsBurning ? !isRunning : IsSwimming()) {
        PutOutFlames(player);
        sIsBurning = false;
        return;
    }
    if (!sIsBurning) {
        MarioBody_CatchFire();
        MARIO_PLAY_SM64(MARIO_SOUND_ON_FIRE);
        sIsBurning = true;
    }
}

static bool IsBurntByFloor(PlayState* play, const Player* player) {
    if ((player->cylinder.base.acFlags & AC_HIT) || player->actionFunc == THROWN_ACTION ||
        player->actor.floorPoly == NULL) {
        return false;
    }

    const u32 floor = SurfaceType_GetFloorType(&play->colCtx, player->actor.floorPoly, player->actor.floorBgId);

    return floor == FLOOR_HOT || floor == FLOOR_SCALDING;
}

static void KnockLikeLink(const Player* player) {
    const float speed = MARIO_PLAYER_SPEED(player);

    if (player->actionFunc != THROWN_ACTION) {
        MarioBody_Knock(player->yaw, (speed > HEAVY_SLIDE_SPEED) ? HARD_HIT : SOFT_HIT);
        return;
    }
    MarioBody_Throw(player->yaw, speed * THROW_SPEED_SCALE, player->actor.velocity.y * THROW_RISE_SCALE);
    MARIO_PLAY_SM64(MARIO_SOUND_ATTACKED);
}

// Link's hurt action already holds which way and how hard he was hit; it is read and closed, never run.
static void AnswerHit(PlayState* play, Player* player) {
    if (!(player->stateFlags1 & MARIO_STATE1_HURT) || (player->stateFlags1 & PLAYER_STATE1_DEAD)) {
        return;
    }
    if (IsBurntByFloor(play, player)) {
        MarioBody_SetAction(SM64_ACT_LAVA_BOOST);
    } else if (!sIsBurning) {
        KnockLikeLink(player);
    }
    sIsKnocked = !sIsBurning;
    player->stateFlags1 &= ~MARIO_STATE1_HURT;
    MARIO_STAND_STILL(play, player);
}

// As Link's hurt action does, SM64's keeps other hits off until he is up again.
static void ShieldWhileKnocked(Player* player) {
    if (!sIsKnocked) {
        return;
    }
    sIsKnocked = (MarioBody_GetAction() & SM64_ACT_FLAG_INVULNERABLE) != 0;
    if (sIsKnocked && player->invincibilityTimer >= 0) {
        player->invincibilityTimer = MAX(player->invincibilityTimer, 2);
    }
}

void MarioAilments_React(PlayState* play, Player* player) {
    LetGo(play, player);
    FollowFire(player);
    AnswerHit(play, player);
    ShieldWhileKnocked(player);
}

static bool CanFallHurt(Player* player) {
#ifdef S2H_MOD
    return true;
#else
    return GameInteractor_Should(VB_RECIEVE_FALL_DAMAGE, true, player);
#endif
}

void MarioAilments_ChargeFall(PlayState* play, Player* player) {
    const int32_t count = MarioBody_TakeOwnDamage();

    if (count <= 0 || !CanFallHurt(player)) {
        return;
    }
    Player_InflictDamage(play,
                         -MULTIPLY_FALL_DAMAGE(count >= DEADLY_FALL_COUNT ? DEADLY_FALL_DAMAGE : LONG_FALL_DAMAGE));
    if (player->invincibilityTimer >= 0) {
        player->invincibilityTimer = MAX(player->invincibilityTimer, FALL_SAFE_FRAMES);
    }
}

// The engine draws this block from Link's own draw, which Mario's replaces.
void MarioAilments_Draw(PlayState* play, Player* player) {
    if (!MarioAilments_IsInIce(player)) {
        return;
    }

    const Vec3f* at = &player->actor.world.pos;
    const float scale = (player->av1.actionVar1 >> 1) * ICE_GROWTH * player->actor.scale.x;

    OPEN_DISPS(play->state.gfxCtx);
    MARIO_SETUP_XLU(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Translate(at->x, at->y, at->z, MTXMODE_NEW);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    gSPSegment(POLY_XLU_DISP++, 0x08,
               (uintptr_t)Gfx_TwoTexScrollEx(play->state.gfxCtx, 0, 0, (0 - play->gameplayFrames) % 128, 32, 32, 1, 0,
                                             (play->gameplayFrames * -2) % 128, 32, 32, 0, -1, 0, -2));
    gSPMatrix(POLY_XLU_DISP++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetEnvColor(POLY_XLU_DISP++, 0, 50, 100, 255);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)gEffIceFragment3DL);
    Matrix_Pop();
    CLOSE_DISPS(play->state.gfxCtx);
}

// A takeover form pauses Link's actions; these ones run again until they let him go.
static void RunLinkAilment(bool* should, va_list args) {
    const Player* player = va_arg(args, const Player*);

    if (IsLocalMario(player) && MarioAilments_IsHeld(player)) {
        *should = true;
    }
}

// Struggling with A must not talk, open or lift.
static void IgnoreInteractions(PlayState* play, Player* player, int32_t action, bool* isConsumed, bool* isStarted) {
    if (IsLocalMario(player) && MarioAilments_IsHeld(player)) {
        *isConsumed = true;
        *isStarted = false;
    }
}

// The game has already taken Link's share, halved by double defense; charging the rest halves it again.
static void ChargeMarioExtra(int16_t amount) {
    static bool sIsCharging;

    if (sIsCharging || amount >= 0 || MARIO_PLAYER_HEALTH <= 0 || gPlayState == NULL ||
        !sApi->IsFormActive(MARIO_FORM_KEY)) {
        return;
    }

    const int32_t extra = amount * (MarioConfig_GetDamageMultiplier() - 1);

    if (extra == 0) {
        return;
    }
    sIsCharging = true;
    Health_ChangeBy(gPlayState, (s16)(MARIO_HAS_DOUBLE_DEFENSE ? extra * 2 : extra));
    sIsCharging = false;
}

void MarioAilments_Register(const SOHModApi* api) {
    sApi = api;
    api->RegisterVB(VB_EXECUTE_PLAYER_ACTION_FUNC, RunLinkAilment);
    SOH_REGISTER_HOOK(api, OnPlayerActionHandler, IgnoreInteractions);
    SOH_REGISTER_HOOK(api, OnPlayerHealthChange, ChargeMarioExtra);
}
