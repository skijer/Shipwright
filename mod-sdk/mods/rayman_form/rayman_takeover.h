// Which of Link's own moves the takeover form lets run: a ladder climb goes on, a ledge climb never starts, and no
// talk starts while a textbox closes.
#ifndef RAYMAN_TAKEOVER_H
#define RAYMAN_TAKEOVER_H

#include "rayman_host.h"

// PLAYER_ACTION_HANDLER_1 of z_player.c, the first handler the takeover tries each frame.
#define RAYMAN_TAKEOVER_FIRST_HANDLER 1
// PLAYER_ACTION_HANDLER_TALK of z_player.c starts a conversation.
#define RAYMAN_TAKEOVER_TALK_HANDLER 4
// PLAYER_ACTION_HANDLER_12 of z_player.c starts Link's run-up, hop and climb onto a ledge.
#define RAYMAN_TAKEOVER_LEDGE_CLIMB_HANDLER 12

// Owns the form's one VB_EXECUTE_PLAYER_ACTION_FUNC hook, so what runs there keeps its order.
void RaymanTakeover_Register(const SOHModApi* api);
int32_t RaymanTakeover_KeepLadderGoing(PlayState* play, Player* player);
int32_t RaymanTakeover_RefuseLedgeClimb(PlayState* play, Player* player);
int32_t RaymanTakeover_WaitForTextboxToClose(PlayState* play, Player* player);

#endif
