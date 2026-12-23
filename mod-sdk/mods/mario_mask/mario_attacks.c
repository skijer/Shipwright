#include "mario_attacks.h"

#include <math.h>

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_strike.h"

#define REACH 24.0f
#define METAL_TOUCH_SPEED 8.0f
#define STOMP_MARGIN 16.0f
#define STOMP_REACH 12.0f
#define STOMP_HEIGHT_MIN 20
#define STOMP_SAFE_FRAMES (-10)

static const MarioBlow kPunch = { MARIO_DMG_PUNCH, 1, 24, 40 };
static const MarioBlow kPound = { MARIO_DMG_POUND, 2, 45, 30 };
static const MarioBlow kMetalTouch = { MARIO_DMG_PUNCH, 1, 22, 44 };
static const MarioBlow kStomp = { MARIO_DMG_STOMP, 1, 20, 20 };

static MarioStrike sStrike;
static MarioStrike sStompStrike;
static MarioStrike sMetalStrike;
static uint32_t sAttackAction;
static int32_t sAttackAnimation;
static bool sHasConnected;

static bool IsPounding(uint32_t action) {
    return action == SM64_ACT_GROUND_POUND || action == SM64_ACT_GROUND_POUND_LAND;
}

// The shell strikes on its own.
static bool IsAttacking(uint32_t action) {
    return ((action & SM64_ACT_FLAG_ATTACKING) && !(action & SM64_ACT_FLAG_RIDING_SHELL)) ||
           action == SM64_ACT_WATER_PUNCH;
}

// Each punch of the combo is the same action with another animation.
static void NoticeNewAttack(const struct SM64MarioState* state) {
    if (state->action == sAttackAction && state->animID == sAttackAnimation) {
        return;
    }
    sAttackAction = state->action;
    sAttackAnimation = state->animID;
    sHasConnected = false;
    MarioStrike_Clear(&sStrike);
}

static void StrikeWithMove(PlayState* play, Player* player, const struct SM64MarioState* state) {
    const int16_t yaw = player->actor.shape.rot.y;
    const bool isPound = IsPounding(state->action);
    Vec3f position = player->actor.world.pos;

    NoticeNewAttack(state);
    sHasConnected = sHasConnected || MarioStrike_HasConnected(&sStrike);
    if (!IsAttacking(state->action) || sHasConnected) {
        return;
    }
    if (!isPound) {
        position.x += Math_SinS(yaw) * REACH;
        position.z += Math_CosS(yaw) * REACH;
    }

    const MarioBlow* blow = isPound ? &kPound : &kPunch;

    MarioStrike_Set(play, player, &sStrike, blow, position);
}

static bool IsUnderMario(const Actor* enemy, const Vec3f* mario) {
    const float top = enemy->world.pos.y + MAX(enemy->colChkInfo.cylHeight, STOMP_HEIGHT_MIN);
    const float distance = hypotf(enemy->world.pos.x - mario->x, enemy->world.pos.z - mario->z);

    return distance < enemy->colChkInfo.cylRadius + STOMP_REACH && fabsf(mario->y - top) < STOMP_MARGIN;
}

static void StompEnemies(PlayState* play, Player* player, const struct SM64MarioState* state) {
    const Vec3f* mario = &player->actor.world.pos;

    if (!MarioBody_IsAirborne() || state->velocity[1] >= 0.0f || IsPounding(state->action)) {
        return;
    }
    for (Actor* enemy = MARIO_FIRST_ACTOR(play, ACTORCAT_ENEMY); enemy != NULL; enemy = enemy->next) {
        if (enemy->update == NULL || !IsUnderMario(enemy, mario) ||
            !MarioBody_BounceOn(enemy->world.pos, MAX(enemy->colChkInfo.cylHeight, STOMP_HEIGHT_MIN))) {
            continue;
        }
        MarioStrike_Set(play, player, &sStompStrike, &kStomp, (Vec3f){ mario->x, mario->y - STOMP_MARGIN, mario->z });
        player->invincibilityTimer = MIN(player->invincibilityTimer, STOMP_SAFE_FRAMES);
        return;
    }
}

void MarioAttacks_Update(PlayState* play, Player* player) {
    if (!MarioBody_IsDriven()) {
        MarioAttacks_Reset();
        return;
    }
    StrikeWithMove(play, player, MarioBody_GetState());
    StompEnemies(play, player, MarioBody_GetState());
    if (MarioBody_IsMetal() && fabsf(MarioBody_GetState()->forwardVelocity) > METAL_TOUCH_SPEED) {
        MarioStrike_Set(play, player, &sMetalStrike, &kMetalTouch, player->actor.world.pos);
    }
}

void MarioAttacks_Reset(void) {
    sAttackAction = 0;
    sHasConnected = false;
}
