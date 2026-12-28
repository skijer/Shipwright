#ifndef TOOIE_FORM_TRAITS_H
#define TOOIE_FORM_TRAITS_H

#include "tooie_host.h"

// What a transformation brings to Hyrule besides its moves: the shoes it may wear, the harm it shrugs off, and its
// own gimmicks (the daddy T-Rex's stomp, the termite's wall climb, the snowball's ice). Banjo's step reaches them all
// through these calls.
typedef enum TooieHazard {
    // Burning floors and damaging walls: Banjo-Kazooie spares every transformation its ground hazards (hazards.c).
    TOOIE_HAZARD_FLOOR = 1 << 0,
    // Hits that freeze Link (Freezards, ice Keese, Ice Arrows' kind).
    TOOIE_HAZARD_FREEZE = 1 << 1,
} TooieHazard;

void TooieFormTraits_Register(const SOHModApi* api);
bool TooieFormTraits_IsImmuneTo(int32_t transformation, TooieHazard hazard);
// Before Banjo touches a shoe: the pair and the halves wear what libbt lets them, a transformation only its own.
bool TooieFormTraits_CanWearShoe(const BtPlayerState* state, BtPickup pickup);
void TooieFormTraits_ShapeInput(PlayState* play, BtBanjo* banjo, BtInput* input);
void TooieFormTraits_Follow(PlayState* play, const BtPlayerState* state);
// The form's own hit spheres this frame, written after the step's; returns how many.
uint32_t TooieFormTraits_AppendHitSpheres(const BtPlayerState* state, BtHitSphere* spheres, uint32_t capacity);
void TooieFormTraits_ShapeMesh(BtMesh* mesh);

#endif
