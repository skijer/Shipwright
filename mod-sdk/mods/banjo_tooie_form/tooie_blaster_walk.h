// Breegull Blaster walking: first-person mode takes Kazooie out like a gun and the pair walks; A puts her away.
#ifndef TOOIE_BLASTER_WALK_H
#define TOOIE_BLASTER_WALK_H

#include "tooie_host.h"

#define TOOIE_BLASTER_MOVEMENT_CVAR "gMods.BanjoTooieForm.BlasterMovement"

typedef enum TooieBlasterMovement {
    TOOIE_BLASTER_MOVEMENT_AUTO,
    TOOIE_BLASTER_MOVEMENT_STICK,
    TOOIE_BLASTER_MOVEMENT_C_BUTTONS,
    TOOIE_BLASTER_MOVEMENT_COUNT,
} TooieBlasterMovement;

void TooieBlasterWalk_Register(const SOHModApi* api);
void TooieBlasterWalk_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar);
// Before Banjo's step: enters, leaves and maps the controller onto Banjo-Tooie's blaster controls.
void TooieBlasterWalk_ShapeInput(PlayState* play, BtBanjo* banjo, BtInput* input);
// After Banjo's step: off a ledge or into deep water the blaster ends at once.
void TooieBlasterWalk_Follow(PlayState* play, BtBanjo* banjo, const BtPlayerState* state);
// The scheme in use: Auto resolves to the stick while SoH's free camera or right-stick aiming is on.
BtBlasterControls TooieBlasterWalk_GetControls(void);

#endif
