// TP's procCoMetamorphose: the Shadow Crystal turning Link into the wolf and back, on TP's frame timeline.
// Link's half runs as a Player action, the wolf's half as a wolf proc; the form switches between the two.
#ifndef WOLF_TRANSFORM_H
#define WOLF_TRANSFORM_H

#include "wolf_internal.h"

bool WolfTransform_IsActive(void);
// daMidna_searchNpc: a near NPC, or a far one facing Link, with a clear line to him forbids the change.
bool WolfTransform_IsWatched(PlayState* play, Player* player);
bool WolfTransform_StartToWolf(PlayState* play, Player* player);
bool WolfTransform_StartToLink(PlayState* play, Player* player);
bool WolfTransform_ToggleFormInstantly(void);
bool WolfTransform_IsArriving(void);
bool WolfTransform_IsLeaving(void);
void WolfTransform_BeginWolfHalf(PlayState* play, Player* player);
void WolfTransform_BeginLinkHalf(PlayState* play, Player* player);
void WolfTransform_Update(void);
u8 WolfTransform_GetDarkness(void);
void WolfTransform_Forget(void);

#endif
