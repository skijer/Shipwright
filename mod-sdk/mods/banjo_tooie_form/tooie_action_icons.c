#include "tooie_action_icons.h"

#include "tooie_icon_paint.h"
#include "tooie_move_icons.h"

// tooie_move_icons.c paints into the slots below.
#define FIRST_SLOT 32
#define FIRST_DRAGON_SLOT (FIRST_SLOT + TOOIE_ACTION_COUNT)
#define PAIR_MODEL 0x62A
#define PAIR_DRAGON_MODEL 0x838
#define KAZOOIE_MODEL 0x61C
#define DRAGON_KAZOOIE_MODEL 0x83A
// Banjo's backpack models draw at a tenth of the player's scale (ckpack's func_8080011C_babackpack).
#define PACK_SCALE 0.1f
#define SIDE 90.0f
#define TURNED 55.0f
#define FRONT 28.0f
#define HIGH_PITCH 45.0f
#define HEAD_LOW 0.5f

#define POSE(model, animation, at) \
    { { .modelId = model, .animationId = animation, .progress = at }, 1.0f }
#define WHOLE(model, animation, at, yaw) \
    { { POSE(model, animation, at) }, 1, 0.0f, 1.0f, yaw }
#define HEAD(model, animation, at, yaw) \
    { { POSE(model, animation, at) }, 1, HEAD_LOW, 1.0f, yaw }
#define FROM_ABOVE(model, animation, at, yaw) \
    { { POSE(model, animation, at) }, 1, 0.0f, 1.0f, yaw, HIGH_PITCH }
#define PAIR(animation, at, yaw)                                                                                    \
    {                                                                                                               \
        { { { .modelId = PAIR_MODEL, .animationId = animation, .progress = at, .isKazooieOut = true }, 1.0f } }, 1, \
            0.0f, 1.0f, yaw                                                                                         \
    }
#define BANJO_WITH_PACK(pack, animation, at, yaw)                                                                  \
    {                                                                                                              \
        { { { .modelId = PAIR_MODEL, .animationId = animation, .progress = at, .isBackpackHidden = true }, 1.0f }, \
          { { .modelId = pack, .animationId = animation, .progress = at }, PACK_SCALE } },                         \
            2, 0.0f, 1.0f, yaw                                                                                     \
    }
#define BK(model) (BT_BK_MODEL_BASE + model)

static const TooieModelIcon kIcons[TOOIE_ACTION_COUNT] = {
    [TOOIE_ACTION_PAIR_JUMP] = WHOLE(PAIR_MODEL, 0x8, 0.3f, SIDE),
    [TOOIE_ACTION_PAIR_CLAW] = PAIR(0x5, 0.6f, SIDE),
    [TOOIE_ACTION_PAIR_ROLL] = WHOLE(PAIR_MODEL, 0x4F, 0.4f, SIDE),
    [TOOIE_ACTION_PAIR_CROUCH] = WHOLE(PAIR_MODEL, 0x1, 0.9f, TURNED),
    [TOOIE_ACTION_PAIR_AIM] = PAIR(0x272, 0.3f, SIDE),
    [TOOIE_ACTION_PAIR_FLAP] = PAIR(0x18, 0.5f, FRONT),
    [TOOIE_ACTION_PAIR_RAT_A_TAT] = PAIR(0x19, 0.3f, SIDE),
    [TOOIE_ACTION_PAIR_BEAK_BUSTER] = PAIR(0x1D, 0.5f, FRONT),
    [TOOIE_ACTION_PAIR_FLAP_FLIP] = PAIR(0x4B, 0.6f, FRONT),
    [TOOIE_ACTION_PAIR_BEAK_BARGE] = PAIR(0x1C, 0.5f, SIDE),
    [TOOIE_ACTION_PAIR_EGG_FORWARD] = PAIR(0x2A, 0.5f, SIDE),
    [TOOIE_ACTION_PAIR_SWIM_FAST] = PAIR(0x71, 0.3f, SIDE),
    [TOOIE_ACTION_PAIR_TORPEDO] = FROM_ABOVE(KAZOOIE_MODEL, 0x132, 0.0f, TURNED),
    [TOOIE_ACTION_PAIR_BAYONET] = PAIR(0x314, 0.4f, SIDE),
    [TOOIE_ACTION_SWIM] = WHOLE(PAIR_MODEL, 0x39, 0.3f, SIDE),
    [TOOIE_ACTION_DIVE] = WHOLE(PAIR_MODEL, 0x39, 0.3f, SIDE),
    [TOOIE_ACTION_LEDGE_CLIMB] = WHOLE(PAIR_MODEL, 0x13, 0.5f, FRONT),
    [TOOIE_ACTION_LET_GO] = WHOLE(PAIR_MODEL, 0xB0, 0.3f, FRONT),
    [TOOIE_ACTION_BANJO_JUMP] = WHOLE(PAIR_MODEL, 0x8, 0.3f, SIDE),
    [TOOIE_ACTION_BANJO_LOOK] = HEAD(PAIR_MODEL, 0x6F, 0.0f, FRONT),
    [TOOIE_ACTION_BANJO_PACK_WHACK] = WHOLE(PAIR_MODEL, 0xAF, 0.3f, 0.0f),
    [TOOIE_ACTION_BANJO_FLIP] = WHOLE(PAIR_MODEL, 0x27B, 0.5f, FRONT),
    [TOOIE_ACTION_BANJO_SACK_PACK] = BANJO_WITH_PACK(0x625, 0x289, 0.4f, FRONT),
    [TOOIE_ACTION_BANJO_TAXI_SCOOP] = BANJO_WITH_PACK(0x625, 0xF5, 0.4f, TURNED),
    [TOOIE_ACTION_KAZOOIE_JUMP] = WHOLE(KAZOOIE_MODEL, 0xA9, 0.3f, SIDE),
    [TOOIE_ACTION_KAZOOIE_LOOK] = HEAD(KAZOOIE_MODEL, 0xA4, 0.0f, FRONT),
    [TOOIE_ACTION_KAZOOIE_WING_WHACK] = WHOLE(KAZOOIE_MODEL, 0x137, 0.3f, SIDE),
    [TOOIE_ACTION_KAZOOIE_WING_SPIN] = WHOLE(KAZOOIE_MODEL, 0x138, 0.4f, SIDE),
    [TOOIE_ACTION_KAZOOIE_CROUCH] = WHOLE(KAZOOIE_MODEL, 0xA8, 0.9f, TURNED),
    [TOOIE_ACTION_KAZOOIE_LEG_SPRING] = WHOLE(KAZOOIE_MODEL, 0x288, 0.4f, FRONT),
    [TOOIE_ACTION_KAZOOIE_HATCH] = WHOLE(KAZOOIE_MODEL, 0x13F, 0.5f, TURNED),
    [TOOIE_ACTION_KAZOOIE_GLIDE] = FROM_ABOVE(KAZOOIE_MODEL, 0x13D, 0.0f, FRONT),
    [TOOIE_ACTION_KAZOOIE_DIVE] = WHOLE(KAZOOIE_MODEL, 0x13A, 0.3f, SIDE),
    [TOOIE_ACTION_KAZOOIE_FLAME] = WHOLE(KAZOOIE_MODEL, 0xE1, 0.5f, SIDE),
    [TOOIE_ACTION_MUMBO_JUMP] = WHOLE(0x665, 0xBD, 0.4f, TURNED),
    [TOOIE_ACTION_MUMBO_ZAP] = WHOLE(0x665, 0x9F, 0.4f, SIDE),
    [TOOIE_ACTION_GOLIATH_JUMP] = WHOLE(0x673, 0x1EF, 0.4f, TURNED),
    [TOOIE_ACTION_GOLIATH_KICK] = WHOLE(0x673, 0x1F0, 0.4f, SIDE),
    [TOOIE_ACTION_STONY_JUMP] = WHOLE(0x61D, 0x122, 0.5f, FRONT),
    [TOOIE_ACTION_STONY_KICK] = WHOLE(0x61D, 0x64, 0.4f, SIDE),
    [TOOIE_ACTION_DETONATOR_JUMP] = WHOLE(0x623, 0xE2, 0.4f, FRONT),
    [TOOIE_ACTION_DETONATOR_BLAST] = WHOLE(0x623, 0xE6, 0.6f, FRONT),
    [TOOIE_ACTION_VAN_JUMP] = WHOLE(0x624, 0xED, 0.4f, SIDE),
    [TOOIE_ACTION_SNOWBALL_JUMP] = WHOLE(0x60B, 0x5F, 0.3f, FRONT),
    [TOOIE_ACTION_BEE_FLY] = WHOLE(0x613, 0x1DD, 0.3f, TURNED),
    [TOOIE_ACTION_BEE_STING] = WHOLE(0x613, 0x1E2, 0.4f, SIDE),
    [TOOIE_ACTION_WASHER_JUMP] = WHOLE(0x60C, 0x355, 0.4f, SIDE),
    [TOOIE_ACTION_WASHER_THROW] = WHOLE(0x60C, 0x357, 0.4f, FRONT),
    [TOOIE_ACTION_SUBMARINE_SONAR] = WHOLE(0x626, 0x12E, 0.0f, FRONT),
    [TOOIE_ACTION_SUBMARINE_TORPEDO] = WHOLE(0x626, 0x12E, 0.0f, SIDE),
    [TOOIE_ACTION_TREX_JUMP] = WHOLE(0x60D, 0x1D1, 0.4f, SIDE),
    [TOOIE_ACTION_TREX_ROAR] = HEAD(0x60D, 0x1D0, 0.5f, FRONT),
    [TOOIE_ACTION_TERMITE_JUMP] = WHOLE(BK(0x34F), 0x60, 0.4f, TURNED),
    [TOOIE_ACTION_PUMPKIN_JUMP] = WHOLE(BK(0x36F), 0xA1, 0.4f, FRONT),
    [TOOIE_ACTION_WALRUS_JUMP] = WHOLE(BK(0x359), 0x121, 0.4f, TURNED),
    [TOOIE_ACTION_CROCODILE_JUMP] = WHOLE(BK(0x374), 0x11C, 0.4f, TURNED),
    [TOOIE_ACTION_CROCODILE_BITE] = WHOLE(BK(0x374), 0x122, 0.4f, SIDE),
};

static TooieModelIcon sDragonIcons[TOOIE_ACTION_COUNT];

static int32_t FindDragonModel(int32_t modelId) {
    switch (modelId) {
        case PAIR_MODEL:
            return PAIR_DRAGON_MODEL;
        case KAZOOIE_MODEL:
            return DRAGON_KAZOOIE_MODEL;
        default:
            return modelId;
    }
}

static const void* FindDragonIcon(TooieAction action) {
    TooieModelIcon* icon = &sDragonIcons[action];

    if (icon->partCount == 0) {
        *icon = kIcons[action];
        icon->parts[0].pose.modelId = FindDragonModel(icon->parts[0].pose.modelId);
    }
    return TooieIconPaint_Find(FIRST_DRAGON_SLOT + action, icon);
}

const void* TooieActionIcons_Find(TooieAction action) {
    if (action == TOOIE_ACTION_NONE) {
        return NULL;
    }
    if (action == TOOIE_ACTION_EGG_CHANGE || action == TOOIE_ACTION_EGG_FIRE) {
        return TooieMoveIcons_FindSelectedEgg();
    }
    if (bt_is_dragon_kazooie()) {
        return FindDragonIcon(action);
    }
    return TooieIconPaint_Find(FIRST_SLOT + action, &kIcons[action]);
}
