#include "tooie_status.h"

#include <string.h>

#include "tooie_ailments.h"
#include "tooie_collision.h"
#include "tooie_lava.h"

// An exposure ends a second after its status or hazard did: leaving it and stepping back in costs nothing more.
#define GRACE_FRAMES 20
// The hit that freezes or shocks lands the frame before the status shows on Link.
#define HURT_WINDOW_FRAMES 2
// func_80837B18 deals no damage while the timer is nonzero; a negative one neither flickers nor stops knockbacks.
#define GUARD_FRAMES (-3)
// The fire hit's own 20 frames of intangibility outlast flames this short, so they burn out before their first tick.
#define BURN_FLAME_FRAMES 16

typedef enum StatusType {
    STATUS_BURN,
    STATUS_FREEZE,
    STATUS_SHOCK,
    STATUS_GRAB,
    STATUS_HOT_FLOOR,
    STATUS_ICY_WATER,
    STATUS_COUNT,
} StatusType;

typedef enum StatusGuard {
    // libbt's own damage, held back by TooieStatus_ShouldChargeBanjoDamage.
    GUARD_LIBBT_CHARGE,
    GUARD_WHILE_EXPOSED,
    // Stepping back onto a hot floor hurts in the same update that finds it, before this module sees the step.
    GUARD_THROUGH_GRACE,
} StatusGuard;

typedef struct StatusRule {
    bool (*IsExposed)(PlayState* play, const Player* player);
    StatusGuard guard;
} StatusRule;

typedef struct Exposure {
    int32_t graceFrames;
    uint32_t startFrame;
    bool hasHurt;
} Exposure;

static bool IsBurning(PlayState* play, const Player* player) {
    return player->bodyIsBurning;
}

static bool IsFrozen(PlayState* play, const Player* player) {
    return (player->stateFlags2 & PLAYER_STATE2_FROZEN) != 0;
}

static bool IsShocked(PlayState* play, const Player* player) {
    return player->bodyShockTimer != 0;
}

static bool IsGrabbed(PlayState* play, const Player* player) {
    return (player->stateFlags2 & PLAYER_STATE2_GRABBED_BY_ENEMY) != 0;
}

static bool IsInIcyWater(PlayState* play, const Player* player) {
    return TooieCollision_IsIcyWaterScene(play) && player->actor.yDistToWater > 0.0f;
}

static const StatusRule kRules[STATUS_COUNT] = {
    [STATUS_BURN] = { IsBurning, GUARD_WHILE_EXPOSED },
    [STATUS_FREEZE] = { IsFrozen, GUARD_WHILE_EXPOSED },
    [STATUS_SHOCK] = { IsShocked, GUARD_WHILE_EXPOSED },
    [STATUS_GRAB] = { IsGrabbed, GUARD_WHILE_EXPOSED },
    [STATUS_HOT_FLOOR] = { TooieLava_IsOnHotFloor, GUARD_THROUGH_GRACE },
    [STATUS_ICY_WATER] = { IsInIcyWater, GUARD_LIBBT_CHARGE },
};

static const SOHModApi* sApi;
static Exposure sExposures[STATUS_COUNT];
static uint32_t sLastLossFrame;
static bool sHasLoss;

static void ForgetExposures(void) {
    memset(sExposures, 0, sizeof(sExposures));
    sHasLoss = false;
}

static bool IsOngoing(const Exposure* exposure) {
    return exposure->graceFrames > 0;
}

static void FollowExposure(Exposure* exposure, bool isExposed, uint32_t frame) {
    if (isExposed) {
        if (!IsOngoing(exposure)) {
            exposure->startFrame = frame;
        }
        exposure->graceFrames = GRACE_FRAMES;
        return;
    }
    if (IsOngoing(exposure) && --exposure->graceFrames == 0) {
        exposure->hasHurt = false;
    }
}

static bool HasLostHealthSince(uint32_t frame) {
    return sHasLoss && sLastLossFrame + HURT_WINDOW_FRAMES >= frame;
}

static bool ShouldGuard(const StatusRule* rule, const Exposure* exposure, bool isExposed) {
    if (!exposure->hasHurt || rule->guard == GUARD_LIBBT_CHARGE) {
        return false;
    }
    return isExposed || (rule->guard == GUARD_THROUGH_GRACE && IsOngoing(exposure));
}

static void ShortenFlames(Player* player) {
    for (int32_t part = 0; part < PLAYER_BODYPART_MAX; part++) {
        player->bodyFlameTimers[part] = MIN(player->bodyFlameTimers[part], BURN_FLAME_FRAMES);
    }
}

// Player_UpdateCommon steps the timer before its damage check, so a hit's last intangible frame is handed over too.
static void GuardFromRepeats(Player* player) {
    if (player->invincibilityTimer <= 1 && player->invincibilityTimer > GUARD_FRAMES) {
        player->invincibilityTimer = GUARD_FRAMES;
    }
}

static void UpdateExposures(void) {
    PlayState* play = gPlayState;

    if (play == NULL || !sApi->IsFormActive(TOOIE_FORM_KEY)) {
        ForgetExposures();
        return;
    }

    Player* player = GET_PLAYER(play);
    bool shouldGuard = false;

    for (int32_t type = 0; type < STATUS_COUNT; type++) {
        const StatusRule* rule = &kRules[type];
        Exposure* exposure = &sExposures[type];
        const bool isExposed = rule->IsExposed(play, player);

        FollowExposure(exposure, isExposed, play->gameplayFrames);
        if (isExposed && rule->guard != GUARD_LIBBT_CHARGE && HasLostHealthSince(exposure->startFrame)) {
            exposure->hasHurt = true;
        }
        shouldGuard = shouldGuard || ShouldGuard(rule, exposure, isExposed);
    }
    if (player->bodyIsBurning) {
        ShortenFlames(player);
    }
    if (shouldGuard) {
        GuardFromRepeats(player);
    }
}

// The takeover never runs Link's knockback action, whose end (Player_SetupAction) clears DAMAGED; while it stays set
// Link registers no AC collider and skips the damage checks, so Banjo ends the hit once its intangibility ran out.
static void EndSettledHit(void) {
    PlayState* play = gPlayState;

    if (play == NULL || !sApi->IsFormActive(TOOIE_FORM_KEY) || sApi->IsFormSuspended()) {
        return;
    }

    Player* player = GET_PLAYER(play);

    if ((player->stateFlags1 & (PLAYER_STATE1_DAMAGED | PLAYER_STATE1_DEAD)) == PLAYER_STATE1_DAMAGED &&
        player->invincibilityTimer <= 0 && !TooieAilments_IsHeld(player)) {
        player->stateFlags1 &= ~PLAYER_STATE1_DAMAGED;
    }
}

static void NoteHealthLoss(int16_t amount) {
    if (amount >= 0 || gPlayState == NULL) {
        return;
    }
    sLastLossFrame = gPlayState->gameplayFrames;
    sHasLoss = true;
}

static void ForgetExposuresOnSceneInit(int16_t sceneNum) {
    ForgetExposures();
}

bool TooieStatus_ShouldChargeBanjoDamage(PlayState* play, const Player* player) {
    bool shouldCharge = true;

    for (int32_t type = 0; type < STATUS_COUNT; type++) {
        Exposure* exposure = &sExposures[type];

        if (kRules[type].guard != GUARD_LIBBT_CHARGE || !kRules[type].IsExposed(play, player)) {
            continue;
        }
        shouldCharge = shouldCharge && !(exposure->hasHurt && IsOngoing(exposure));
        FollowExposure(exposure, true, play->gameplayFrames);
        exposure->hasHurt = true;
    }
    return shouldCharge;
}

bool TooieStatus_IsIcyWaterSpent(void) {
    const Exposure* exposure = &sExposures[STATUS_ICY_WATER];

    return exposure->hasHurt && IsOngoing(exposure);
}

void TooieStatus_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerHealthChange, NoteHealthLoss);
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, UpdateExposures);
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, EndSettledHit);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetExposuresOnSceneInit);
}
