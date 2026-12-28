#include "tooie_ailments.h"

#include <stdarg.h>

#include "tooie_audio.h"
#include "tooie_character.h"
#include "tooie_health.h"

#include "objects/gameplay_keep/gameplay_keep.h"

// What Link's own action leaves behind when the ice breaks (Player_Action_8084FB10).
#define THAWED_SAFE_FRAMES (-20)
// Link's block grows by this much a step; Banjo with Kazooie on his back is wider.
#define ICE_GROWTH 26.0f
#define ICE_STEP_FRAMES 2

// The game function's own address, to compare with an actor's: a plain declaration gives the mod's jump to it.
#ifdef _WIN32
#define GAME_FUNCTION __declspec(dllimport)
#else
#define GAME_FUNCTION
#endif

GAME_FUNCTION void Player_Action_8084F308(Player* player, PlayState* play);
GAME_FUNCTION void Player_Action_8084FB10(Player* player, PlayState* play);
GAME_FUNCTION void Player_Action_8084FBF4(Player* player, PlayState* play);
void func_80839FFC(Player* player, PlayState* play);

#define SEIZED_ACTION Player_Action_8084F308
#define FROZEN_ACTION Player_Action_8084FB10
#define SHOCKED_ACTION Player_Action_8084FBF4

static const SOHModApi* sApi;
static bool sIsHeld;

void TooieAilments_Reset(void) {
    sIsHeld = false;
}

static bool IsInIce(const Player* player) {
    return player->actionFunc == FROZEN_ACTION && player->av1.actionVar1 >= 0;
}

bool TooieAilments_IsHeld(const Player* player) {
    return IsInIce(player) || player->actionFunc == SHOCKED_ACTION || player->actionFunc == SEIZED_ACTION;
}

static bool IsLocalBanjo(const Player* player) {
    return sApi->IsFormActive(TOOIE_FORM_KEY) && gPlayState != NULL && player == GET_PLAYER(gPlayState);
}

void TooieAilments_Hold(PlayState* play, const Player* player) {
    if (!sIsHeld) {
        TooieHealth_CryOut(play);
    }
    sIsHeld = true;
    TooieHealth_DropPendingHurt();
}

// Left on Link, a hurt action would play out by itself once the game drives him again.
static void EndLinkHurt(PlayState* play, Player* player) {
    func_80839FFC(player, play);
    player->stateFlags1 &= ~PLAYER_STATE1_DAMAGED;
}

void TooieAilments_React(PlayState* play, Player* player) {
    sIsHeld = false;
    if (player->actionFunc == FROZEN_ACTION) {
        EndLinkHurt(play, player);
        player->invincibilityTimer = THAWED_SAFE_FRAMES;
        return;
    }
    if ((player->stateFlags1 & (PLAYER_STATE1_DAMAGED | PLAYER_STATE1_DEAD)) == PLAYER_STATE1_DAMAGED) {
        TooieHealth_QueueKnockback(player);
        EndLinkHurt(play, player);
    }
}

// Ice traps and other mods freeze Link straight away, with no hit to shrug off first.
void TooieAilments_Thaw(PlayState* play, Player* player) {
    if (player->actionFunc != FROZEN_ACTION) {
        return;
    }
    EndLinkHurt(play, player);
    player->stateFlags2 &= ~PLAYER_STATE2_FROZEN;
}

// The engine draws this block from Link's own draw, which Banjo's replaces.
void TooieAilments_Draw(PlayState* play, const Player* player) {
    if (!IsInIce(player)) {
        return;
    }

    const Vec3f* at = &player->actor.world.pos;
    const float scale = (player->av1.actionVar1 / ICE_STEP_FRAMES) * ICE_GROWTH * player->actor.scale.x;

    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Translate(at->x, at->y, at->z, MTXMODE_NEW);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    gSPSegment(POLY_XLU_DISP++, 0x08,
               (uintptr_t)Gfx_TwoTexScrollEx(play->state.gfxCtx, 0, 0, (0 - play->gameplayFrames) % 128, 32, 32, 1, 0,
                                             (play->gameplayFrames * -2) % 128, 32, 32, 0, -1, 0, -2));
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetEnvColor(POLY_XLU_DISP++, 0, 50, 100, 255);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)gEffIceFragment3DL);
    Matrix_Pop();
    CLOSE_DISPS(play->state.gfxCtx);
}

// A takeover form pauses Link's actions; these ones run again until they let him go.
static void RunLinkAilment(bool* should, va_list args) {
    const Player* player = va_arg(args, const Player*);

    if (IsLocalBanjo(player) && TooieAilments_IsHeld(player)) {
        *should = true;
    }
}

// Struggling must not talk, open or lift.
static void IgnoreInteractions(PlayState* play, Player* player, int32_t action, bool* isConsumed, bool* isStarted) {
    if (IsLocalBanjo(player) && TooieAilments_IsHeld(player)) {
        *isConsumed = true;
        *isStarted = false;
    }
}

void TooieAilments_Register(const SOHModApi* api) {
    sApi = api;
    api->RegisterVB(VB_EXECUTE_PLAYER_ACTION_FUNC, RunLinkAilment);
    SOH_REGISTER_HOOK(api, OnPlayerActionHandler, IgnoreInteractions);
}
