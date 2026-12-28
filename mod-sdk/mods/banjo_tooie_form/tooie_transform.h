#ifndef TOOIE_TRANSFORM_H
#define TOOIE_TRANSFORM_H

#include "tooie_host.h"
#include "tooie_unlocks.h"

// Shared with mm_wearables and wolf_link: on, every form change skips its sequence (Humba's sparkles, Mumbo's spell).
#define TOOIE_INSTANT_TRANSFORM_CVAR "gEnhancements.Forms.InstantTransform"

// Humba Wumba's transformations from the menu: the request, her sparkles through libbt and the form's body size.
void TooieTransform_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar);
// Before Banjo steps: starts the requested transformation, or puts a fresh Banjo (new scene, respawn) back in his form.
void TooieTransform_Apply(PlayState* play, Player* player, BtBanjo* banjo, bool isFreshBanjo);
// After the step: follows libbt turning Banjo back (Golden Goliath's time ran out) and measures the body.
void TooieTransform_Follow(const BtBanjo* banjo, const BtPlayerState* state, const BtHitSphere* spheres,
                           uint32_t count);
// The form's height and widest body sphere in game units, for Link's collider, Navi and targeting.
float TooieTransform_GetBodyHeight(void);
float TooieTransform_GetBodyRadius(void);
// The form's height over Banjo's: Golden Goliath stands several times taller.
float TooieTransform_GetBodyScale(void);
bool TooieTransform_IsTransforming(void);
bool TooieTransform_IsInstant(void);
// How much smaller than in Banjo-Tooie a transformation is drawn and collides in Hyrule; 1 for most.
float TooieTransform_GetSizeScale(int32_t transformation);
// Index of the menu's choice Banjo wears now, the one asked for (an unavailable one reads as the pair), and a request
// for another as the menu makes it.
int32_t TooieTransform_GetChoice(void);
int32_t TooieTransform_GetRequestedChoice(void);
void TooieTransform_Request(int32_t choice);
// The choice that wears the form, or -1 when no transformation does (Banjo or Kazooie alone).
int32_t TooieTransform_FindChoice(TooieUnlockForm form);
// False for a Banjo-Kazooie transformation while the player's Banjo-Kazooie ROM is missing.
bool TooieTransform_IsBkFormReady(int32_t choice);
// Each frame a half plays alone: the pair's plain form, and any request in the menu refused, as Humba refuses it.
void TooieTransform_KeepPair(void);

#endif
