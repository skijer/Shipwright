#include "tooie_mumbo_pads.h"

// Mumbo's casting loop (bsmumcast) plays once the wand is up; the spell takes after this much of it.
#define CASTING_LOOP_ANIMATION 0x4A1
#define CASTING_LOOP_SECONDS 1.5f
#define TRANSFORM_PAIR 0x1

static MumboSpellPhase sPhase = MUMBO_SPELL_IDLE;
static float sPhaseSeconds;
static float sLoopSeconds;
static MumboPadSpot sCastSpot;
static bool sWasPadButtonHeld;

static void EnterPhase(MumboSpellPhase phase) {
    sPhase = phase;
    sPhaseSeconds = 0.0f;
    sLoopSeconds = 0.0f;
}

static bool CanCastOn(const MumboPadSpot* spot, const BtPlayerState* state) {
    return state->transformation == spot->placement->casterTransformation &&
           TooieUnlocks_IsFormUnlocked(spot->placement->casterUnlock);
}

// The player's instant transformations leave Mumbo's dance alone: it is the pad's own scene.
static bool StartSpell(BtBanjo* banjo) {
    if (!bt_banjo_cast_spell(banjo)) {
        return false;
    }
    EnterPhase(MUMBO_SPELL_CASTING);
    return true;
}

static void TryCast(PlayState* play, BtBanjo* banjo, const BtPlayerState* state, BtInput* input) {
    const bool isPadButtonHeld = (input->buttonsHeld & BT_BUTTON_B) != 0;
    const bool isPadButtonPressed = isPadButtonHeld && !sWasPadButtonHeld;
    MumboPadSpot spot;

    sWasPadButtonHeld = isPadButtonHeld;
    if (!isPadButtonPressed || !TooieMumboPads_FindPadUnder(play, Tooie_ToGameUnits(state->position), &spot)) {
        return;
    }
    if (CanCastOn(&spot, state) && StartSpell(banjo)) {
        sCastSpot = spot;
        input->buttonsHeld &= ~BT_BUTTON_B;
    }
}

void TooieMumboPads_ShapeInput(PlayState* play, BtBanjo* banjo, const BtPlayerState* state, BtInput* input) {
    if (sPhase == MUMBO_SPELL_IDLE) {
        TryCast(play, banjo, state, input);
        return;
    }
    if (TooieMumboPads_IsDancing()) {
        input->buttonsHeld &= ~BT_BUTTON_B;
    }
}

// The spell's time ran out (libbt turns the transformation back into the pair): the caster stands on the pad again.
static void ReturnCasterToPad(BtBanjo* banjo) {
    float padPosition[3];

    bt_banjo_set_transformation(banjo, sCastSpot.placement->casterTransformation);
    Tooie_ToTooieUnits(sCastSpot.center, padPosition);
    bt_banjo_set_position(banjo, padPosition);
}

static void FollowTransformation(BtBanjo* banjo, const BtPlayerState* state) {
    if (state->transformation == sCastSpot.placement->spellTransformation) {
        return;
    }
    if (state->transformation == TRANSFORM_PAIR) {
        ReturnCasterToPad(banjo);
    }
    EnterPhase(MUMBO_SPELL_IDLE);
}

void TooieMumboPads_Follow(PlayState* play, BtBanjo* banjo, const BtPlayerState* state) {
    sPhaseSeconds += Tooie_GetDeltaSeconds();
    switch (sPhase) {
        case MUMBO_SPELL_IDLE:
            return;
        case MUMBO_SPELL_CASTING:
            if (!bt_banjo_is_casting(banjo)) {
                EnterPhase(MUMBO_SPELL_IDLE);
                return;
            }
            sLoopSeconds += (state->animationId == CASTING_LOOP_ANIMATION) ? Tooie_GetDeltaSeconds() : 0.0f;
            if (sLoopSeconds >= CASTING_LOOP_SECONDS) {
                bt_banjo_end_spell(banjo);
                sPhase = MUMBO_SPELL_ENDING;
            }
            return;
        case MUMBO_SPELL_ENDING:
            if (bt_banjo_is_casting(banjo)) {
                return;
            }
            bt_banjo_set_transformation(banjo, sCastSpot.placement->spellTransformation);
            EnterPhase(MUMBO_SPELL_TRANSFORMED);
            return;
        case MUMBO_SPELL_TRANSFORMED:
            FollowTransformation(banjo, state);
            return;
        default:
            EnterPhase(MUMBO_SPELL_IDLE);
            return;
    }
}

// A new scene has no pad to return to: a transformation the spell made there simply runs out.
void TooieMumboPads_ForgetSpell(void) {
    EnterPhase(MUMBO_SPELL_IDLE);
}

MumboSpellPhase TooieMumboPads_GetSpellPhase(void) {
    return sPhase;
}

bool TooieMumboPads_IsDancing(void) {
    return sPhase == MUMBO_SPELL_CASTING || sPhase == MUMBO_SPELL_ENDING;
}

float TooieMumboPads_GetPhaseSeconds(void) {
    return sPhaseSeconds;
}
