#ifndef TOOIE_MUMBO_PADS_H
#define TOOIE_MUMBO_PADS_H

#include "tooie_host.h"
#include "tooie_unlocks.h"

// Banjo-Tooie's Mumbo pads in Hyrule: the form a pad asks for casts its spell there, turning Banjo into the spell's
// transformation.
typedef struct MumboPadPlacement {
    int16_t sceneId;
    // The pad takes the nearest safe floor around this point.
    Vec3f center;
    // Where that search looks first, in degrees (0 faces +z, 90 faces +x).
    float preferredYaw;
    int32_t casterTransformation;
    TooieUnlockForm casterUnlock;
    int32_t spellTransformation;
    // Banjo-Tooie assets: the pad's model and the sparkle sprite its glow uses (chmumbopad's per-pad table).
    int32_t padModel;
    int32_t sparkleSprite;
} MumboPadPlacement;

typedef struct MumboPadSpot {
    const MumboPadPlacement* placement;
    Vec3f center;
} MumboPadSpot;

typedef enum MumboSpellPhase {
    MUMBO_SPELL_IDLE,
    MUMBO_SPELL_CASTING,
    MUMBO_SPELL_ENDING,
    MUMBO_SPELL_TRANSFORMED,
} MumboSpellPhase;

// Read-only view for in-game test probes; players never see it.
#define TOOIE_MUMBO_PADS_DEBUG_SERVICE "banjo_tooie_form.mumbo_pads.debug"
typedef struct TooieMumboPadsDebugService {
    // The placed pad of the scene the player is in; false without one.
    bool (*ReadPad)(Vec3f* outCenter);
    MumboSpellPhase (*GetSpellPhase)(void);
} TooieMumboPadsDebugService;

void TooieMumboPads_Register(const SOHModApi* api);
// The placed pad under feet (game units), if any.
bool TooieMumboPads_FindPadUnder(PlayState* play, Vec3f feet, MumboPadSpot* outSpot);

// Before Banjo steps: the pad's button starts the spell, which then keeps the button from libbt.
void TooieMumboPads_ShapeInput(PlayState* play, BtBanjo* banjo, const BtPlayerState* state, BtInput* input);
// After the step: ends the spell, conjures its transformation and, when that wears off, puts the caster back on the
// pad.
void TooieMumboPads_Follow(PlayState* play, BtBanjo* banjo, const BtPlayerState* state);
void TooieMumboPads_ForgetSpell(void);
MumboSpellPhase TooieMumboPads_GetSpellPhase(void);
// From raising the wand to lowering it: nothing touches Mumbo, or no boss would ever let him finish.
bool TooieMumboPads_IsDancing(void);
// Seconds since the spell's phase began, for the pad's sparkles.
float TooieMumboPads_GetPhaseSeconds(void);

#endif
