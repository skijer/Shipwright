#include "tooie_health.h"

#include <math.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "tooie_audio.h"
#include "tooie_character.h"
#include "tooie_gimmicks.h"
#include "tooie_status.h"
#include "tooie_unlocks.h"

// One honeycomb is one heart, as the HUD draws them.
#define HEALTH_PER_HONEYCOMB 16
#define BASE_HONEYCOMBS 5
#define HONEYCOMB_UPGRADES 5
// Hits without an attacker (burning floors, traps) push Banjo back from just ahead of him.
#define HIT_AHEAD_DISTANCE 40.0f
// bs/die.c and bs/kaz/die.c open with func_8009D820's cry, one of two at random, Kazooie's pitched up.
#define DEATH_CRY_A 0x585
#define DEATH_CRY_B 0x586
#define DEATH_CRY_VOLUME (0x55F0 / 32767.0f)
#define PAIR_DEATH_PITCH 1.0f
#define KAZOOIE_DEATH_PITCH 1.8f
#define KAZOOIE_CHOICE 2
// bsbansnooze's idle states, which restore a honeycomb a second.
#define BS_SNOOZE_IDLE 0x16F
#define BS_SNOOZE_IDLE_2 0x170

static const SOHModApi* sApi;
static bool sIsChargingTooieDamage;
static bool sHasPendingHurt;
static Vec3f sHurtSource;
static bool sWasDead;
// Separate health: Banjo's honeycombs in the game's units, and Link's hearts held while Banjo is out.
static int32_t sBanjoHealth;
static int32_t sBanjoMaxHoneycombs;
static bool sHasBanjoHealth;
static int16_t sHeldLinkHealth;
static bool sWasSeparate;
// libbt's honeycombs and maximum as the step began.
static int32_t sStepHealth;
static int32_t sStepMaxHealth;

static bool IsSeparateOptionOn(void) {
    return CVarGetInteger(TOOIE_HEALTH_SEPARATE_CVAR, 0) != 0;
}

static bool IsSeparateHealthActive(void) {
    return IsSeparateOptionOn() && gPlayState != NULL && sApi->IsFormActive(TOOIE_FORM_KEY);
}

// Honey B's n-th upgrade costs 2n - 1 Empty Honeycombs (ch/honeyb.c), so n upgrades take n * n of them.
int32_t TooieHealth_GetMaxHoneycombs(void) {
    const int32_t pieces = TooieUnlocks_GetHoneycombPieces();
    int32_t upgrades = 0;

    while (upgrades < HONEYCOMB_UPGRADES && (upgrades + 1) * (upgrades + 1) <= pieces) {
        upgrades++;
    }
    return BASE_HONEYCOMBS + upgrades;
}

static int32_t GetBanjoCapacity(void) {
    return sBanjoMaxHoneycombs * HEALTH_PER_HONEYCOMB;
}

// Hooked after Health_ChangeBy applied the change to Link: it goes to Banjo instead, and Link dies with him.
static void RouteHealthToBanjo(int16_t amount) {
    if (!sWasSeparate || !IsSeparateHealthActive() || sHeldLinkHealth <= 0) {
        return;
    }
    sBanjoHealth = CLAMP(sBanjoHealth + amount, 0, GetBanjoCapacity());
    if (sBanjoHealth == 0) {
        sHeldLinkHealth = 0;
    }
    gSaveContext.health = sHeldLinkHealth;
}

static void StartSeparateHealth(void) {
    sHeldLinkHealth = gSaveContext.health;
    sBanjoMaxHoneycombs = TooieHealth_GetMaxHoneycombs();
    if (!sHasBanjoHealth) {
        sBanjoHealth = GetBanjoCapacity();
        sHasBanjoHealth = true;
    }
}

// A new honeycomb comes full, as Honey B's does; a fairy's or potion's refill and a revival go to Banjo too.
static void FollowSeparateHealth(void) {
    const int32_t maxHoneycombs = TooieHealth_GetMaxHoneycombs();
    const bool isRevived = sHeldLinkHealth <= 0 && gSaveContext.health > 0;

    if (maxHoneycombs != sBanjoMaxHoneycombs) {
        sBanjoHealth += MAX(maxHoneycombs - sBanjoMaxHoneycombs, 0) * HEALTH_PER_HONEYCOMB;
        sBanjoMaxHoneycombs = maxHoneycombs;
    }
    if (isRevived) {
        sBanjoHealth = GetBanjoCapacity();
        sHeldLinkHealth = gSaveContext.health;
    }
    sBanjoHealth = CLAMP(sBanjoHealth + gSaveContext.healthAccumulator, 0, GetBanjoCapacity());
    gSaveContext.healthAccumulator = 0;
    if (gSaveContext.health > 0) {
        gSaveContext.health = sHeldLinkHealth;
    }
}

static void UpdateSeparateHealth(void) {
    const bool isSeparate = IsSeparateHealthActive();

    if (isSeparate && !sWasSeparate) {
        StartSeparateHealth();
    }
    sWasSeparate = isSeparate;
    if (isSeparate) {
        FollowSeparateHealth();
    }
}

static void ForgetBanjoHealth(int32_t fileNum) {
    sHasBanjoHealth = false;
    sWasSeparate = false;
}

void TooieHealth_ReadMeter(int32_t* outHoneycombs, int32_t* outMaxHoneycombs, int32_t* outUnits) {
    if (sWasSeparate) {
        *outUnits = sBanjoHealth;
        *outMaxHoneycombs = sBanjoMaxHoneycombs;
    } else {
        *outUnits = gSaveContext.health;
        *outMaxHoneycombs = gSaveContext.healthCapacity / HEALTH_PER_HONEYCOMB;
    }
    *outHoneycombs = (*outUnits + HEALTH_PER_HONEYCOMB - 1) / HEALTH_PER_HONEYCOMB;
}

void TooieHealth_ReadSaved(int32_t* outHoneycombs, int32_t* outMaxHoneycombs) {
    int32_t units = gSaveContext.health;

    *outMaxHoneycombs = gSaveContext.healthCapacity / HEALTH_PER_HONEYCOMB;
    if (IsSeparateOptionOn()) {
        *outMaxHoneycombs = TooieHealth_GetMaxHoneycombs();
        units = sHasBanjoHealth ? sBanjoHealth : *outMaxHoneycombs * HEALTH_PER_HONEYCOMB;
    }
    *outHoneycombs = (units + HEALTH_PER_HONEYCOMB - 1) / HEALTH_PER_HONEYCOMB;
}

// Never empties the meter: the editor does not kill anyone.
void TooieHealth_SetSaved(int32_t honeycombs) {
    int32_t current;
    int32_t max;

    TooieHealth_ReadSaved(&current, &max);

    const int32_t units = CLAMP(honeycombs, 1, max) * HEALTH_PER_HONEYCOMB;

    if (IsSeparateOptionOn()) {
        sBanjoHealth = units;
        sHasBanjoHealth = true;
        return;
    }
    gSaveContext.health = (int16_t)units;
}

static Vec3f GetPointTowards(const Player* player, int16_t yaw) {
    const Vec3f* feet = &player->actor.world.pos;

    return (Vec3f){ feet->x + Math_SinS(yaw) * HIT_AHEAD_DISTANCE, feet->y,
                    feet->z + Math_CosS(yaw) * HIT_AHEAD_DISTANCE };
}

static Vec3f FindHitSource(const Player* player) {
    const Collider* body = &player->cylinder.base;

    if ((body->acFlags & AC_HIT) && body->ac != NULL) {
        return body->ac->world.pos;
    }
    return GetPointTowards(player, player->actor.shape.rot.y);
}

static void QueueHurtFromGameHit(int16_t amount) {
    if (amount >= 0 || sIsChargingTooieDamage || gPlayState == NULL || !sApi->IsFormActive(TOOIE_FORM_KEY) ||
        sApi->IsFormSuspended()) {
        return;
    }
    sHurtSource = FindHitSource(GET_PLAYER(gPlayState));
    sHasPendingHurt = true;
}

void TooieHealth_CryOut(PlayState* play) {
    const bool isKazooie = TooieCharacter_GetChoice() >= KAZOOIE_CHOICE;

    TooieAudio_PlaySound(play, (Rand_ZeroOne() < 0.5f) ? DEATH_CRY_A : DEATH_CRY_B,
                         isKazooie ? KAZOOIE_DEATH_PITCH : PAIR_DEATH_PITCH, DEATH_CRY_VOLUME);
}

// Link's death suspends the form, which poses Banjo with Tooie's fall: the cry Tooie's death state opens with goes
// with it.
static void CryOnDeath(void) {
    PlayState* play = gPlayState;

    if (play == NULL || !sApi->IsFormActive(TOOIE_FORM_KEY)) {
        sWasDead = false;
        return;
    }

    const bool isDead = (GET_PLAYER(play)->stateFlags1 & PLAYER_STATE1_DEAD) != 0;

    if (isDead && !sWasDead) {
        TooieHealth_CryOut(play);
    }
    sWasDead = isDead;
}

void TooieHealth_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerHealthChange, QueueHurtFromGameHit);
    SOH_REGISTER_HOOK(api, OnPlayerHealthChange, RouteHealthToBanjo);
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, CryOnDeath);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, UpdateSeparateHealth);
    SOH_REGISTER_HOOK(api, OnLoadGame, ForgetBanjoHealth);
}

void TooieHealth_FillBanjo(BtBanjo* banjo) {
    BtPlayerState state;

    bt_banjo_get_state(banjo, &state);
    bt_banjo_set_health(banjo, state.maxHealth);
    sHasPendingHurt = false;
}

void TooieHealth_StopLinkDrowning(Player* player) {
    player->underwaterTimer = 0;
}

void TooieHealth_PlayPendingHurt(BtBanjo* banjo) {
    if (!sHasPendingHurt) {
        return;
    }

    const float source[3] = { sHurtSource.x * TOOIE_BT_UNITS_PER_GAME_UNIT,
                              sHurtSource.y * TOOIE_BT_UNITS_PER_GAME_UNIT,
                              sHurtSource.z * TOOIE_BT_UNITS_PER_GAME_UNIT };

    sHasPendingHurt = false;
    bt_banjo_hurt(banjo, source);
}

void TooieHealth_DropPendingHurt(void) {
    sHasPendingHurt = false;
}

void TooieHealth_QueueKnockback(const Player* player) {
    if (sHasPendingHurt) {
        return;
    }
    sHurtSource = GetPointTowards(player, (int16_t)(player->yaw + 0x8000));
    sHasPendingHurt = true;
}

static bool IsSnoozing(int32_t stateId) {
    return stateId == BS_SNOOZE_IDLE || stateId == BS_SNOOZE_IDLE_2;
}

static bool CanHeal(void) {
    if (sWasSeparate) {
        return sBanjoHealth < GetBanjoCapacity();
    }
    return gSaveContext.health < gSaveContext.healthCapacity;
}

// Banjo dozes one honeycomb short while there is health to restore, so the Snooze Pack's refill shows in the step.
void TooieHealth_PrepareStep(BtBanjo* banjo) {
    BtPlayerState state;

    bt_banjo_get_state(banjo, &state);
    sStepHealth = state.health;
    sStepMaxHealth = state.maxHealth;
    if (TooieGimmicks_IsHealthSize(&state) || !IsSnoozing(state.stateId) || !CanHeal() || state.maxHealth <= 1) {
        return;
    }
    sStepHealth = state.maxHealth - 1;
    bt_banjo_set_health(banjo, sStepHealth);
}

// A new transformation brings its own maximum, against which the step's honeycombs count.
void TooieHealth_TakeTooieDamage(PlayState* play, BtBanjo* banjo, const BtPlayerState* state) {
    if (TooieGimmicks_IsHealthSize(state)) {
        return;
    }

    const int32_t before = (state->maxHealth == sStepMaxHealth) ? sStepHealth : state->maxHealth;
    const int32_t change = state->health - before;
    const bool isRepeatedHazard = change < 0 && !TooieStatus_ShouldChargeBanjoDamage(play, GET_PLAYER(play));

    if (change != 0 && !isRepeatedHazard) {
        sIsChargingTooieDamage = change < 0;
        Health_ChangeBy(play, (s16)(HEALTH_PER_HONEYCOMB * change));
        sIsChargingTooieDamage = false;
    }
    // Setting libbt's health brings its honeycomb meter out (func_800A1294), so a full Banjo is left alone.
    if (state->health != state->maxHealth) {
        bt_banjo_set_health(banjo, state->maxHealth);
    }
}
