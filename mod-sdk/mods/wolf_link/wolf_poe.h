#ifndef WOLF_POE_H
#define WOLF_POE_H

// TP's e_po answers to the wolf on the game's Poes: held by the hang-bite, knocked down instead of killed, finished
// by the down-pull.
#include "wolf_internal.h"

bool IsWolfPoe(const Actor* actor);
u8* GetPoeAlpha(Actor* actor);

// Called every frame of the hang: a Poe no longer held this way goes back to its own AI.
void HoldWolfPoe(Actor* poe);

// TP's e_po_wolfbite bite: true once the Poe lets go of the wolf, knocked down or shaking it off. A killing bite
// knocks it down at once.
bool BiteWolfPoe(PlayState* play, Actor* poe, bool isKillingBite);

bool IsWolfPoeDown(const Actor* poe);
Actor* GetWolfFinishablePoe(void);
void PullWolfPoe(void);
void FinishWolfPoe(PlayState* play, Actor* attacker);

void UpdateWolfPoes(PlayState* play);
void ForgetWolfPoes(void);

#endif
