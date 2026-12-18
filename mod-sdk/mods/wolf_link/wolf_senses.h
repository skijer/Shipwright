// TP's wolf senses: the dark sense view, what it reveals and the scent trail it shows.
#ifndef WOLF_SENSES_H
#define WOLF_SENSES_H

#include "wolf_internal.h"

bool AreWolfSensesOpen(void);
// TP's checkWolfUseAbility: the 20-tick toggle cooldown and no event running.
bool CanToggleWolfSenses(PlayState* play);
void ToggleWolfSenses(PlayState* play);
void CloseWolfSenses(void);
void InitWolfSenses(void);

#endif
