#include "tooie_form_traits.h"

#include "tooie_ailments.h"
#include "tooie_body.h"
#include "tooie_floe.h"
#include "tooie_rock_smash.h"
#include "tooie_snowball_ice.h"
#include "tooie_termite_climb.h"
#include "tooie_trex_stomp.h"

#define TRANSFORM_PAIR 0x1
#define TRANSFORM_SNOWBALL 0x2
#define TRANSFORM_BANJO_ALONE 0xA
#define TRANSFORM_KAZOOIE_ALONE 0xB
#define TRANSFORM_MONEY_VAN 0x10
// func_808382DC skips floor and wall damage while the timer is negative, without a positive one's flicker.
#define FLOOR_PROOF_FRAMES (-3)

typedef struct FormTraits {
    int32_t transformation;
    uint32_t immunities;
    uint32_t shoes;
} FormTraits;

#define SHOE_BIT(pickup) (1u << (pickup))

// Banjo-Kazooie's forms shrug off its ground hazards and only the crocodile takes the Turbo Trainers (marker.c); the
// walrus wades Freezeezy Peak's icy water and the snowball is snow, so neither freezes; Witchyworld's lava never
// harms the van.
static const FormTraits kTraits[] = {
    { BT_TRANSFORM_BK_TERMITE, TOOIE_HAZARD_FLOOR, 0 },
    { BT_TRANSFORM_BK_PUMPKIN, TOOIE_HAZARD_FLOOR, 0 },
    { BT_TRANSFORM_BK_WALRUS, TOOIE_HAZARD_FLOOR | TOOIE_HAZARD_FREEZE, 0 },
    { BT_TRANSFORM_BK_CROCODILE, TOOIE_HAZARD_FLOOR, SHOE_BIT(BT_PICKUP_TURBO_TRAINERS) },
    { TRANSFORM_SNOWBALL, TOOIE_HAZARD_FREEZE, 0 },
    { TRANSFORM_MONEY_VAN, TOOIE_HAZARD_FLOOR, 0 },
};

static const SOHModApi* sApi;

static const FormTraits* FindTraits(int32_t transformation) {
    for (size_t index = 0; index < ARRAY_COUNT(kTraits); index++) {
        if (kTraits[index].transformation == transformation) {
            return &kTraits[index];
        }
    }
    return NULL;
}

bool TooieFormTraits_IsImmuneTo(int32_t transformation, TooieHazard hazard) {
    const FormTraits* traits = FindTraits(transformation);

    return traits != NULL && (traits->immunities & hazard) != 0;
}

static bool IsUntransformed(int32_t transformation) {
    return transformation == TRANSFORM_PAIR || transformation == TRANSFORM_BANJO_ALONE ||
           transformation == TRANSFORM_KAZOOIE_ALONE;
}

bool TooieFormTraits_CanWearShoe(const BtPlayerState* state, BtPickup pickup) {
    const FormTraits* traits = FindTraits(state->transformation);

    if (IsUntransformed(state->transformation)) {
        return true;
    }
    return traits != NULL && (traits->shoes & SHOE_BIT(pickup)) != 0;
}

void TooieFormTraits_ShapeInput(PlayState* play, BtBanjo* banjo, BtInput* input) {
    TooieTermiteClimb_ShapeInput(play, banjo, input);
}

void TooieFormTraits_Follow(PlayState* play, const BtPlayerState* state) {
    TooieSnowballIce_Follow(play, state);
    TooieTrexStomp_Follow(state);
    TooieRockSmash_Follow(play, state);
}

uint32_t TooieFormTraits_AppendHitSpheres(const BtPlayerState* state, BtHitSphere* spheres, uint32_t capacity) {
    return TooieTrexStomp_AppendHitSpheres(state, spheres, capacity);
}

void TooieFormTraits_ShapeMesh(BtMesh* mesh) {
    TooieTermiteClimb_ShapeMesh(mesh);
}

// Runs right before Player_UpdateCommon reads the hits the last collision check left on Link.
static void ShrugOffHazards(Player* player, Input* input) {
    BtPlayerState state;
    BtView view;

    if (!sApi->IsFormActive(TOOIE_FORM_KEY) || sApi->IsFormSuspended() || !TooieBody_ReadState(&state, &view)) {
        return;
    }
    if (TooieFormTraits_IsImmuneTo(state.transformation, TOOIE_HAZARD_FLOOR) && player->invincibilityTimer <= 0) {
        player->invincibilityTimer = MIN(player->invincibilityTimer, FLOOR_PROOF_FRAMES);
    }
    if (!TooieFormTraits_IsImmuneTo(state.transformation, TOOIE_HAZARD_FREEZE)) {
        return;
    }
    TooieAilments_Thaw(gPlayState, player);
    if ((player->cylinder.base.acFlags & AC_HIT) && player->actor.colChkInfo.acHitEffect == HIT_SPECIAL_EFFECT_ICE) {
        player->cylinder.base.acFlags &= ~AC_HIT;
        player->actor.colChkInfo.damage = 0;
    }
}

static void ForgetScene(int16_t sceneNum) {
    TooieTermiteClimb_ForgetScene();
}

void TooieFormTraits_Register(const SOHModApi* api) {
    sApi = api;
    TooieFloe_Register(api);
    SOH_REGISTER_HOOK(api, OnPlayerFilterInput, ShrugOffHazards);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetScene);
}
