#include "tooie_gimmicks.h"

#include "tooie_transform.h"

#define TRANSFORM_SNOWBALL 0x2
#define SMALLEST_SNOWBALL 1
// basnowball_entrypoint_12: a warm map takes one size off the snowball every 7.5 seconds.
#define MELT_SECONDS 7.5f
#define PAIR_CHOICE 0
// BS_7D_WALRUS_SLED and BS_7E_WALRUS_SLED_JUMP of Banjo-Kazooie's decomp.
#define WALRUS_SLED_STATE (BT_BK_STATE_BASE + 0x7D)
#define WALRUS_SLED_JUMP_STATE (BT_BK_STATE_BASE + 0x7E)

static const SOHModApi* sApi;
static int32_t sLastTransformation;
static int32_t sSnowballSize = SMALLEST_SNOWBALL;
static float sMeltSeconds;

bool TooieGimmicks_IsSnowyScene(PlayState* play) {
    switch (play->sceneNum) {
        case SCENE_ICE_CAVERN:
            return true;
        case SCENE_ZORAS_DOMAIN:
        case SCENE_ZORAS_FOUNTAIN:
            return LINK_IS_ADULT;
        default:
            return false;
    }
}

bool TooieGimmicks_IsWarmScene(PlayState* play) {
    switch (play->sceneNum) {
        case SCENE_DEATH_MOUNTAIN_CRATER:
        case SCENE_FIRE_TEMPLE:
        case SCENE_FIRE_TEMPLE_BOSS:
            return true;
        default:
            return false;
    }
}

bool TooieGimmicks_IsHealthSize(const BtPlayerState* state) {
    return state->transformation == TRANSFORM_SNOWBALL;
}

static void ShrinkSnowball(void) {
    sSnowballSize = MAX(sSnowballSize - 1, SMALLEST_SNOWBALL);
}

// A hit from the game knocks a size off the snowball, as an enemy's does in Banjo-Tooie.
static void ShrinkSnowballOnHit(int16_t amount) {
    if (amount < 0 && sLastTransformation == TRANSFORM_SNOWBALL && sApi->IsFormActive(TOOIE_FORM_KEY)) {
        ShrinkSnowball();
    }
}

// Melting past the smallest size ends Humba's magic, as the snowball turns to water in Banjo-Tooie.
static void MeltSnowball(PlayState* play) {
    if (!TooieGimmicks_IsWarmScene(play)) {
        sMeltSeconds = 0.0f;
        return;
    }
    sMeltSeconds += Tooie_GetDeltaSeconds();
    if (sMeltSeconds < MELT_SECONDS) {
        return;
    }
    sMeltSeconds = 0.0f;
    if (sSnowballSize == SMALLEST_SNOWBALL) {
        TooieTransform_Request(PAIR_CHOICE);
        return;
    }
    ShrinkSnowball();
}

void TooieGimmicks_PrepareStep(PlayState* play, BtBanjo* banjo) {
    BtPlayerState state;

    bt_banjo_get_state(banjo, &state);
    if (state.transformation != TRANSFORM_SNOWBALL || TooieTransform_IsTransforming()) {
        return;
    }
    MeltSnowball(play);
    if (state.health != sSnowballSize) {
        bt_banjo_set_health(banjo, sSnowballSize);
    }
}

static bool IsOnSled(const BtPlayerState* state) {
    return state->stateId == WALRUS_SLED_STATE || state->stateId == WALRUS_SLED_JUMP_STATE;
}

static void SeatWalrus(PlayState* play, BtBanjo* banjo, const BtPlayerState* state) {
    const bool isSnowy = TooieGimmicks_IsSnowyScene(play);

    if (state->transformation != BT_TRANSFORM_BK_WALRUS || !state->isGrounded || isSnowy == IsOnSled(state)) {
        return;
    }
    bt_banjo_set_walrus_sled(banjo, isSnowy);
}

// Humba's snowball starts small; libbt then grows it rolling on snow, and its size is what the next step keeps.
void TooieGimmicks_Follow(PlayState* play, BtBanjo* banjo, const BtPlayerState* state) {
    const bool isSnowball = state->transformation == TRANSFORM_SNOWBALL;
    const bool wasSnowball = sLastTransformation == TRANSFORM_SNOWBALL;

    sLastTransformation = state->transformation;
    SeatWalrus(play, banjo, state);
    if (!isSnowball) {
        return;
    }
    if (!wasSnowball) {
        sSnowballSize = SMALLEST_SNOWBALL;
        sMeltSeconds = 0.0f;
        bt_banjo_set_health(banjo, sSnowballSize);
        return;
    }
    if (!TooieTransform_IsTransforming()) {
        sSnowballSize = MAX(state->health, SMALLEST_SNOWBALL);
    }
}

void TooieGimmicks_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerHealthChange, ShrinkSnowballOnHit);
}
