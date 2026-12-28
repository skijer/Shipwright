#ifndef TOOIE_HEALTH_H
#define TOOIE_HEALTH_H

#include "tooie_host.h"

#define TOOIE_HEALTH_SEPARATE_CVAR "gMods.BanjoTooieForm.SeparateHealth"

// The game's hearts are Banjo's health, or with the separate-health option honeycombs of his own while Link's hearts
// wait: Banjo-Tooie's damage costs either, the game's hits knock Banjo back.
void TooieHealth_Register(const SOHModApi* api);
// Banjo's own maximum: 5 honeycombs and one more at 1, 4, 9, 16 and 25 Empty Honeycombs (Honey B's prices).
int32_t TooieHealth_GetMaxHoneycombs(void);
// What the honeycomb meter shows: Banjo's own honeycombs while they are separate, else Link's hearts. units is the
// health in the game's sixteenths of a heart, for spotting any change.
void TooieHealth_ReadMeter(int32_t* outHoneycombs, int32_t* outMaxHoneycombs, int32_t* outUnits);
// The save editor's: Banjo's own honeycombs with the separate-health option, whether or not he is out, else Link's
// hearts.
void TooieHealth_ReadSaved(int32_t* outHoneycombs, int32_t* outMaxHoneycombs);
void TooieHealth_SetSaved(int32_t honeycombs);
// Banjo-Tooie's own health stays full, so it never picks a death state of its own.
void TooieHealth_FillBanjo(BtBanjo* banjo);
// Banjo breathes by Banjo-Tooie's air meter; the game's underwater timer would drown Link as well.
void TooieHealth_StopLinkDrowning(Player* player);
void TooieHealth_PlayPendingHurt(BtBanjo* banjo);
void TooieHealth_DropPendingHurt(void);
// A hit that cost no health still sends Banjo the way it sent Link.
void TooieHealth_QueueKnockback(const Player* player);
void TooieHealth_CryOut(PlayState* play);
void TooieHealth_PrepareStep(BtBanjo* banjo);
void TooieHealth_TakeTooieDamage(PlayState* play, BtBanjo* banjo, const BtPlayerState* state);

#endif
