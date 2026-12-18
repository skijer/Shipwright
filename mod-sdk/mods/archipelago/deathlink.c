#include <stdbool.h>
#include <stddef.h>

#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "deathlink.h"

// Fleet's "DeathLinkFrame" service (src/archipelago/ApSession.h); true asks this game to kill Link now.
typedef bool (*FleetDeathLinkFrameFn)(const char* game, int phase, bool canKill);

void* FleetGame_GetHostFunction(const char* name);

// Numbered as Fleet's DeathLinkState::Phase.
typedef enum {
    DEATH_LINK_ALIVE,
    DEATH_LINK_PENDING,
    DEATH_LINK_DEAD,
    DEATH_LINK_REVIVING,
} DeathLinkPhase;

static FleetDeathLinkFrameFn sDeathLinkFrame;

static bool IsInGameplay(void) {
    return gPlayState != NULL && gGameState == &gPlayState->state && gGameState->running &&
           gSaveContext.gameMode == GAMEMODE_NORMAL;
}

static DeathLinkPhase GetDeathLinkPhase(void) {
    const int gameOverState = gPlayState->gameOverCtx.state;
    if (gameOverState >= GAMEOVER_REVIVE_START) {
        return DEATH_LINK_REVIVING;
    }
    if (gameOverState >= GAMEOVER_DEATH_START) {
        return DEATH_LINK_DEAD;
    }
    if (gSaveContext.health <= 0) {
        return DEATH_LINK_PENDING;
    }
    return DEATH_LINK_ALIVE;
}

static bool CanKillLink(void) {
    return GET_PLAYER(gPlayState) != NULL && gPlayState->transitionTrigger == TRANS_TRIGGER_OFF &&
           gPlayState->pauseCtx.state == 0 && gPlayState->msgCtx.msgMode == MSGMODE_NONE &&
           !Player_InCsMode(gPlayState);
}

static void UpdateDeathLink(void) {
    if (!IsInGameplay()) {
        return;
    }
    const DeathLinkPhase phase = GetDeathLinkPhase();
    const bool canKill = phase == DEATH_LINK_ALIVE && CanKillLink();
    if (!sDeathLinkFrame("oot", phase, canKill)) {
        return;
    }
    // Empty health lets the game run its own death: game over, or a fairy's revival.
    gSaveContext.healthAccumulator = 0;
    gSaveContext.health = 0;
}

void DeathLink_Register(const SOHModApi* api) {
    sDeathLinkFrame = (FleetDeathLinkFrameFn)FleetGame_GetHostFunction("DeathLinkFrame");
    if (sDeathLinkFrame == NULL) {
        return;
    }
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, UpdateDeathLink);
}
