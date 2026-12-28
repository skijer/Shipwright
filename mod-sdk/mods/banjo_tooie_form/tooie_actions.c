#include "tooie_actions.h"

#include "tooie_body.h"
#include "tooie_controls.h"
#include "tooie_input.h"
#include "tooie_moves.h"
#include "tooie_swim.h"
#include "tooie_unlocks.h"

#define A TOOIE_ACTION_BUTTON_A
#define B TOOIE_ACTION_BUTTON_B
#define Z TOOIE_ACTION_BUTTON_Z
#define R TOOIE_ACTION_BUTTON_R
#define C_UP TOOIE_ACTION_BUTTON_C_UP
#define NO_MOVE TOOIE_UNLOCK_MOVE_COUNT
// A landing or a turn passes through states of a frame or two: the icons wait for one that lasts.
#define SETTLE_FRAMES 3

typedef enum Character {
    CHARACTER_PAIR,
    CHARACTER_BANJO,
    CHARACTER_KAZOOIE,
    CHARACTER_OTHER,
} Character;

typedef enum Posture {
    // Moves of their own, where the buttons do nothing worth an icon.
    POSTURE_BUSY,
    POSTURE_STANDING,
    POSTURE_RUNNING,
    POSTURE_CROUCHING,
    POSTURE_AIRBORNE,
    POSTURE_FLOATING,
    POSTURE_UNDERWATER,
    POSTURE_HANGING,
    POSTURE_CLIMBING,
    POSTURE_TROTTING,
    POSTURE_HOPPING_PACK,
    POSTURE_TAXI_PACK,
    POSTURE_FIRST_PERSON,
    POSTURE_COUNT,
} Posture;

// Runs of BS_STATE_* ids (decomp/include/bs/state.h), Kazooie's alone included.
typedef struct PostureStates {
    int32_t first;
    int32_t last;
    Posture posture;
} PostureStates;

typedef struct TransformationActions {
    int32_t transformation;
    TooieAction onGround[TOOIE_ACTION_BUTTON_COUNT];
    TooieAction inAir[TOOIE_ACTION_BUTTON_COUNT];
} TransformationActions;

static const PostureStates kPostureStates[] = {
    { 0x04, 0x04, POSTURE_RUNNING },        { 0x07, 0x07, POSTURE_CROUCHING },  { 0x08, 0x08, POSTURE_TROTTING },
    { 0x14, 0x17, POSTURE_TROTTING },       { 0x1A, 0x1E, POSTURE_TROTTING },   { 0x19, 0x19, POSTURE_UNDERWATER },
    { 0x23, 0x24, POSTURE_BUSY },           { 0x2B, 0x2C, POSTURE_UNDERWATER }, { 0x2D, 0x2E, POSTURE_FLOATING },
    { 0x30, 0x30, POSTURE_UNDERWATER },     { 0x4C, 0x4C, POSTURE_FLOATING },   { 0x4F, 0x51, POSTURE_CLIMBING },
    { 0x6D, 0x6D, POSTURE_UNDERWATER },     { 0x81, 0x82, POSTURE_UNDERWATER }, { 0xA6, 0xA9, POSTURE_HANGING },
    { 0xAA, 0xAA, POSTURE_BUSY },           { 0xC7, 0xC7, POSTURE_RUNNING },    { 0xDD, 0xDD, POSTURE_CROUCHING },
    { 0x122, 0x128, POSTURE_TAXI_PACK },    { 0x154, 0x15C, POSTURE_BUSY },     { 0x15D, 0x15E, POSTURE_FLOATING },
    { 0x15F, 0x15F, POSTURE_UNDERWATER },   { 0x160, 0x160, POSTURE_FLOATING }, { 0x163, 0x169, POSTURE_HOPPING_PACK },
    { 0x16A, 0x16E, POSTURE_HOPPING_PACK }, { 0x16F, 0x172, POSTURE_BUSY },
};

static const TooieAction kActions[CHARACTER_OTHER][POSTURE_COUNT][TOOIE_ACTION_BUTTON_COUNT] = {
    [CHARACTER_PAIR] = {
        [POSTURE_STANDING] = { [A] = TOOIE_ACTION_PAIR_JUMP, [B] = TOOIE_ACTION_PAIR_CLAW,
                               [Z] = TOOIE_ACTION_PAIR_CROUCH, [R] = TOOIE_ACTION_EGG_CHANGE,
                               [C_UP] = TOOIE_ACTION_PAIR_AIM },
        [POSTURE_RUNNING] = { [A] = TOOIE_ACTION_PAIR_JUMP, [B] = TOOIE_ACTION_PAIR_ROLL,
                              [Z] = TOOIE_ACTION_PAIR_CROUCH, [R] = TOOIE_ACTION_EGG_CHANGE,
                              [C_UP] = TOOIE_ACTION_PAIR_AIM },
        [POSTURE_CROUCHING] = { [A] = TOOIE_ACTION_PAIR_FLAP_FLIP, [B] = TOOIE_ACTION_PAIR_BEAK_BARGE,
                                [R] = TOOIE_ACTION_EGG_CHANGE, [C_UP] = TOOIE_ACTION_PAIR_EGG_FORWARD },
        [POSTURE_AIRBORNE] = { [A] = TOOIE_ACTION_PAIR_FLAP, [B] = TOOIE_ACTION_PAIR_RAT_A_TAT,
                               [Z] = TOOIE_ACTION_PAIR_BEAK_BUSTER, [R] = TOOIE_ACTION_EGG_CHANGE },
        [POSTURE_FLOATING] = { [A] = TOOIE_ACTION_PAIR_JUMP, [B] = TOOIE_ACTION_DIVE },
        [POSTURE_UNDERWATER] = { [A] = TOOIE_ACTION_SWIM, [B] = TOOIE_ACTION_PAIR_SWIM_FAST,
                                 [Z] = TOOIE_ACTION_PAIR_TORPEDO, [R] = TOOIE_ACTION_EGG_CHANGE },
        [POSTURE_HANGING] = { [A] = TOOIE_ACTION_LEDGE_CLIMB, [B] = TOOIE_ACTION_PAIR_CLAW,
                              [Z] = TOOIE_ACTION_LET_GO },
        [POSTURE_CLIMBING] = { [A] = TOOIE_ACTION_PAIR_JUMP },
        [POSTURE_TROTTING] = { [A] = TOOIE_ACTION_PAIR_JUMP },
        [POSTURE_FIRST_PERSON] = { [B] = TOOIE_ACTION_PAIR_BAYONET, [Z] = TOOIE_ACTION_EGG_FIRE,
                                   [R] = TOOIE_ACTION_EGG_CHANGE },
    },
    [CHARACTER_BANJO] = {
        [POSTURE_STANDING] = { [A] = TOOIE_ACTION_BANJO_JUMP, [B] = TOOIE_ACTION_BANJO_PACK_WHACK,
                               [Z] = TOOIE_ACTION_PAIR_CROUCH, [C_UP] = TOOIE_ACTION_BANJO_LOOK },
        [POSTURE_RUNNING] = { [A] = TOOIE_ACTION_BANJO_JUMP, [B] = TOOIE_ACTION_BANJO_PACK_WHACK,
                              [Z] = TOOIE_ACTION_PAIR_CROUCH, [C_UP] = TOOIE_ACTION_BANJO_LOOK },
        [POSTURE_CROUCHING] = { [A] = TOOIE_ACTION_BANJO_FLIP, [C_UP] = TOOIE_ACTION_BANJO_SACK_PACK },
        [POSTURE_AIRBORNE] = { [B] = TOOIE_ACTION_BANJO_PACK_WHACK },
        [POSTURE_FLOATING] = { [A] = TOOIE_ACTION_BANJO_JUMP, [B] = TOOIE_ACTION_DIVE },
        [POSTURE_UNDERWATER] = { [A] = TOOIE_ACTION_SWIM, [B] = TOOIE_ACTION_SWIM },
        [POSTURE_HANGING] = { [A] = TOOIE_ACTION_LEDGE_CLIMB, [Z] = TOOIE_ACTION_LET_GO },
        [POSTURE_CLIMBING] = { [A] = TOOIE_ACTION_BANJO_JUMP },
        [POSTURE_HOPPING_PACK] = { [A] = TOOIE_ACTION_BANJO_SACK_PACK },
        [POSTURE_TAXI_PACK] = { [A] = TOOIE_ACTION_BANJO_JUMP, [B] = TOOIE_ACTION_BANJO_TAXI_SCOOP },
    },
    [CHARACTER_KAZOOIE] = {
        [POSTURE_STANDING] = { [A] = TOOIE_ACTION_KAZOOIE_JUMP, [B] = TOOIE_ACTION_KAZOOIE_WING_WHACK,
                               [Z] = TOOIE_ACTION_KAZOOIE_CROUCH, [R] = TOOIE_ACTION_EGG_CHANGE,
                               [C_UP] = TOOIE_ACTION_KAZOOIE_LOOK },
        [POSTURE_RUNNING] = { [A] = TOOIE_ACTION_KAZOOIE_JUMP, [B] = TOOIE_ACTION_KAZOOIE_WING_SPIN,
                              [Z] = TOOIE_ACTION_KAZOOIE_CROUCH, [R] = TOOIE_ACTION_EGG_CHANGE,
                              [C_UP] = TOOIE_ACTION_KAZOOIE_LOOK },
        [POSTURE_CROUCHING] = { [A] = TOOIE_ACTION_KAZOOIE_LEG_SPRING, [B] = TOOIE_ACTION_KAZOOIE_HATCH,
                                [R] = TOOIE_ACTION_EGG_CHANGE },
        [POSTURE_AIRBORNE] = { [B] = TOOIE_ACTION_KAZOOIE_WING_SPIN, [Z] = TOOIE_ACTION_KAZOOIE_GLIDE,
                               [R] = TOOIE_ACTION_EGG_CHANGE },
        [POSTURE_FLOATING] = { [A] = TOOIE_ACTION_KAZOOIE_JUMP, [B] = TOOIE_ACTION_KAZOOIE_DIVE },
        [POSTURE_TROTTING] = { [A] = TOOIE_ACTION_KAZOOIE_JUMP },
        [POSTURE_FIRST_PERSON] = { [Z] = TOOIE_ACTION_EGG_FIRE, [R] = TOOIE_ACTION_EGG_CHANGE },
    },
};

// The transformation ids are TRANSFORM_* of decomp/include/transformations.h.
static const TransformationActions kTransformations[] = {
    { 0x2, { [A] = TOOIE_ACTION_SNOWBALL_JUMP }, { 0 } },
    { 0x6,
      { [A] = TOOIE_ACTION_BEE_FLY, [Z] = TOOIE_ACTION_BEE_STING },
      { [A] = TOOIE_ACTION_BEE_FLY, [Z] = TOOIE_ACTION_BEE_STING } },
    { 0x7, { [A] = TOOIE_ACTION_WASHER_JUMP, [Z] = TOOIE_ACTION_WASHER_THROW }, { [Z] = TOOIE_ACTION_WASHER_THROW } },
    { 0x8, { [A] = TOOIE_ACTION_STONY_JUMP, [B] = TOOIE_ACTION_STONY_KICK }, { 0 } },
    { 0xC,
      { [B] = TOOIE_ACTION_SUBMARINE_SONAR, [Z] = TOOIE_ACTION_SUBMARINE_TORPEDO },
      { [B] = TOOIE_ACTION_SUBMARINE_SONAR, [Z] = TOOIE_ACTION_SUBMARINE_TORPEDO } },
    { 0xD, { [A] = TOOIE_ACTION_MUMBO_JUMP, [B] = TOOIE_ACTION_MUMBO_ZAP }, { [B] = TOOIE_ACTION_MUMBO_ZAP } },
    { 0xE, { [A] = TOOIE_ACTION_GOLIATH_JUMP, [B] = TOOIE_ACTION_GOLIATH_KICK }, { 0 } },
    { 0xF,
      { [A] = TOOIE_ACTION_DETONATOR_JUMP, [B] = TOOIE_ACTION_DETONATOR_BLAST },
      { [B] = TOOIE_ACTION_DETONATOR_BLAST } },
    { 0x10, { [A] = TOOIE_ACTION_VAN_JUMP }, { 0 } },
    { 0x13, { [A] = TOOIE_ACTION_TREX_JUMP, [B] = TOOIE_ACTION_TREX_ROAR }, { 0 } },
    { BT_TRANSFORM_BK_TERMITE, { [A] = TOOIE_ACTION_TERMITE_JUMP }, { 0 } },
    { BT_TRANSFORM_BK_PUMPKIN, { [A] = TOOIE_ACTION_PUMPKIN_JUMP }, { 0 } },
    { BT_TRANSFORM_BK_WALRUS, { [A] = TOOIE_ACTION_WALRUS_JUMP }, { 0 } },
    { BT_TRANSFORM_BK_CROCODILE, { [A] = TOOIE_ACTION_CROCODILE_JUMP, [B] = TOOIE_ACTION_CROCODILE_BITE }, { 0 } },
};

static Posture sPosture;
static Posture sNextPosture;
static int32_t sNextPostureFrames;

static TooieUnlockMove FindLesson(TooieAction action) {
    switch (action) {
        case TOOIE_ACTION_PAIR_TORPEDO:
            return TOOIE_UNLOCK_MOVE_TALON_TORPEDO;
        case TOOIE_ACTION_PAIR_BAYONET:
            return TOOIE_UNLOCK_MOVE_BEAK_BAYONET;
        case TOOIE_ACTION_BANJO_PACK_WHACK:
            return TOOIE_UNLOCK_MOVE_PACK_WHACK;
        case TOOIE_ACTION_BANJO_SACK_PACK:
            return TOOIE_UNLOCK_MOVE_SACK_PACK;
        case TOOIE_ACTION_KAZOOIE_WING_WHACK:
        case TOOIE_ACTION_KAZOOIE_WING_SPIN:
            return TOOIE_UNLOCK_MOVE_WING_WHACK;
        case TOOIE_ACTION_KAZOOIE_LEG_SPRING:
            return TOOIE_UNLOCK_MOVE_LEG_SPRING;
        case TOOIE_ACTION_KAZOOIE_HATCH:
            return TOOIE_UNLOCK_MOVE_HATCH;
        case TOOIE_ACTION_KAZOOIE_GLIDE:
            return TOOIE_UNLOCK_MOVE_GLIDE;
        default:
            return NO_MOVE;
    }
}

static bool IsLearned(TooieAction action, TooieActionButton button) {
    if (action == TOOIE_ACTION_EGG_CHANGE) {
        return TooieMoves_CountEggKinds() > 1;
    }
    if (action == TOOIE_ACTION_EGG_FIRE || action == TOOIE_ACTION_PAIR_EGG_FORWARD) {
        return TooieMoves_CountEggKinds() > 0;
    }
    if (sPosture == POSTURE_FLOATING && button == B) {
        return TooieSwim_GetLevel() >= TOOIE_SWIM_LEVEL_DIVE;
    }

    const TooieUnlockMove lesson = FindLesson(action);

    return lesson == NO_MOVE || TooieUnlocks_IsMoveUnlocked(lesson);
}

static bool IsUnderwater(void) {
    BtAirMeter air;

    bt_get_air(&air);
    return air.isUnderwater;
}

static Posture FindPosture(const BtPlayerState* state, const BtView* view) {
    if (view->mode != BT_VIEW_THIRD_PERSON) {
        return POSTURE_FIRST_PERSON;
    }
    for (size_t index = 0; index < ARRAY_COUNT(kPostureStates); index++) {
        const PostureStates* states = &kPostureStates[index];

        if (state->stateId >= states->first && state->stateId <= states->last) {
            return states->posture;
        }
    }
    if (!state->isGrounded) {
        return IsUnderwater() ? POSTURE_UNDERWATER : POSTURE_AIRBORNE;
    }
    return TooieControls_IsCrouching(TooieInput_Read()) ? POSTURE_CROUCHING : POSTURE_STANDING;
}

void TooieActions_Update(void) {
    BtPlayerState state;
    BtView view;

    if (!TooieBody_ReadState(&state, &view)) {
        sPosture = POSTURE_BUSY;
        return;
    }

    const Posture posture = FindPosture(&state, &view);

    sNextPostureFrames = (posture == sNextPosture) ? sNextPostureFrames + 1 : 0;
    sNextPosture = posture;
    if (sNextPostureFrames >= SETTLE_FRAMES) {
        sPosture = posture;
    }
}

static Character FindCharacter(int32_t transformation) {
    switch (transformation) {
        case 0x1:
        // The Breegull Blaster, the pair's first person.
        case 0x9:
            return CHARACTER_PAIR;
        case 0xA:
            return CHARACTER_BANJO;
        case 0xB:
            return CHARACTER_KAZOOIE;
        default:
            return CHARACTER_OTHER;
    }
}

static TooieAction FindTransformationAction(int32_t transformation, TooieActionButton button) {
    for (size_t index = 0; index < ARRAY_COUNT(kTransformations); index++) {
        const TransformationActions* actions = &kTransformations[index];

        if (actions->transformation != transformation) {
            continue;
        }
        if (sPosture == POSTURE_FIRST_PERSON) {
            return TOOIE_ACTION_NONE;
        }
        return (sPosture == POSTURE_AIRBORNE) ? actions->inAir[button] : actions->onGround[button];
    }
    return TOOIE_ACTION_NONE;
}

// Dragon Kazooie breathes fire where Kazooie whacks standing still.
static TooieAction TurnIntoDragon(TooieAction action) {
    return (action == TOOIE_ACTION_KAZOOIE_WING_WHACK && bt_is_dragon_kazooie()) ? TOOIE_ACTION_KAZOOIE_FLAME : action;
}

TooieAction TooieActions_Find(TooieActionButton button) {
    BtPlayerState state;
    BtView view;

    if (!TooieBody_ReadState(&state, &view)) {
        return TOOIE_ACTION_NONE;
    }

    const Character character = FindCharacter(state.transformation);

    if (character == CHARACTER_OTHER) {
        return FindTransformationAction(state.transformation, button);
    }

    // The bayonet is the blaster's: aiming eggs, B only stops.
    if (state.transformation == 0x1 && sPosture == POSTURE_FIRST_PERSON && button == TOOIE_ACTION_BUTTON_B) {
        return TOOIE_ACTION_NONE;
    }

    const TooieAction action = TurnIntoDragon(kActions[character][sPosture][button]);

    return IsLearned(action, button) ? action : TOOIE_ACTION_NONE;
}
