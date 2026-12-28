#include "tooie_lava.h"

#include <stdarg.h>

#include "tooie_body.h"

// bs/ban/sack.c: from climbing into the sack to its jump.
#define BS_SACK_ENTER 0x163
#define BS_SACK_JUMP 0x169
// func_80838144: Link's floor types 2 and 3 burn him; type 9 voids him out, which is the lava's surface in some scenes.
#define FLOOR_TYPE_HOT 2
#define FLOOR_TYPE_SCALDING 3
#define FLOOR_TYPE_VOID 9
#define FLOOR_SOUND_LAVA 7
// func_808382DC skips floor damage while the timer is negative, without the flicker of a positive one; the game
// counts it up toward 0 each frame, so renewing it every frame keeps it.
#define FLOOR_PROOF_FRAMES (-3)

static const SOHModApi* sApi;

static bool IsInWadingBoots(void) {
    const BtBanjo* banjo = TooieBody_GetBanjo();
    BtPickup footwear;

    return banjo != NULL && bt_banjo_get_footwear(banjo, &footwear) && footwear == BT_PICKUP_WADING_BOOTS;
}

static bool IsBanjoInSack(void) {
    BtPlayerState state;
    BtView view;

    return TooieBody_ReadState(&state, &view) && !TooieBody_IsPartnerControlled() && state.stateId >= BS_SACK_ENTER &&
           state.stateId <= BS_SACK_JUMP;
}

static u32 GetFloorType(PlayState* play, const Player* player) {
    return SurfaceType_GetFloorType(&play->colCtx, player->actor.floorPoly, player->actor.floorBgId);
}

bool TooieLava_IsOnHotFloor(PlayState* play, const Player* player) {
    if (player->actor.floorPoly == NULL) {
        return false;
    }

    const u32 floorType = GetFloorType(play, player);

    return floorType == FLOOR_TYPE_HOT || floorType == FLOOR_TYPE_SCALDING;
}

bool TooieLava_IsLava(PlayState* play, CollisionPoly* poly, s32 bgId) {
    return SurfaceType_GetSfx(&play->colCtx, poly, bgId) == FLOOR_SOUND_LAVA;
}

// The Gerudo Training Ground's lava does not sound like it, and nothing else voids Link out there.
static bool IsOnLavaVoid(PlayState* play, const Player* player) {
    return player->actor.floorPoly != NULL && GetFloorType(play, player) == FLOOR_TYPE_VOID &&
           (play->sceneNum == SCENE_GERUDO_TRAINING_GROUND ||
            TooieLava_IsLava(play, player->actor.floorPoly, player->actor.floorBgId));
}

static bool IsOnBurningFloor(PlayState* play, const Player* player) {
    return TooieLava_IsOnHotFloor(play, player) || IsOnLavaVoid(play, player);
}

static bool IsCrossingBurningFloor(PlayState* play, const Player* player) {
    return sApi->IsFormActive(TOOIE_FORM_KEY) && !sApi->IsFormSuspended() && (IsBanjoInSack() || IsInWadingBoots()) &&
           IsOnBurningFloor(play, player);
}

// Player_ProcessSceneCollision takes the new floor's type before the damage and void checks of the same frame: a
// burning floor he crosses leaves the last one's type in place, so the step onto it neither hurts nor voids out.
static void KeepLastFloorType(bool* should, va_list args) {
    const Player* player = va_arg(args, Player*);

    if (gPlayState != NULL && IsCrossingBurningFloor(gPlayState, player)) {
        *should = false;
    }
}

// A positive timer already shields Link from everything (wonderwing); only a shorter negative one is renewed.
static void ShieldFromFloor(void) {
    PlayState* play = gPlayState;

    if (play == NULL) {
        return;
    }

    Player* player = GET_PLAYER(play);

    if (!IsCrossingBurningFloor(play, player)) {
        return;
    }
    if (player->invincibilityTimer <= 0 && player->invincibilityTimer > FLOOR_PROOF_FRAMES) {
        player->invincibilityTimer = FLOOR_PROOF_FRAMES;
    }
}

void TooieLava_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, ShieldFromFloor);
    api->RegisterVB(VB_SET_STATIC_FLOOR_TYPE, KeepLastFloorType);
}
