#include "tooie_takeover.h"

#include <string.h>

#include "tooie_poses.h"

// Suspended this long with nothing in the game driving Link (a door walk takes about a third of it), Banjo takes the
// controller back.
#define STALL_FRAMES 90
#define GAME_DRIVEN_FLAGS1                                                                                           \
    (PLAYER_STATE1_LOADING | PLAYER_STATE1_TALKING | PLAYER_STATE1_DEAD | PLAYER_STATE1_GETTING_ITEM |               \
     PLAYER_STATE1_CARRYING_ACTOR | PLAYER_STATE1_FIRST_PERSON | PLAYER_STATE1_ON_HORSE | PLAYER_STATE1_IN_ITEM_CS | \
     PLAYER_STATE1_IN_CUTSCENE)
#define GAME_DRIVEN_FLAGS2                                                                      \
    (PLAYER_STATE2_CRAWLING | PLAYER_STATE2_GRABBING_DYNAPOLY | PLAYER_STATE2_MOVING_DYNAPOLY | \
     PLAYER_STATE2_GRABBED_BY_ENEMY)
#define HELD_BY_GAME_FLAGS1 \
    (PLAYER_STATE1_HANGING_OFF_LEDGE | PLAYER_STATE1_CLIMBING_LEDGE | PLAYER_STATE1_CLIMBING_LADDER)
// The ladder walls, the rim at a ladder's top that Link climbs down from (func_8083EC18), and crawlspace holes.
#define OWN_WALL_FLAGS (WALL_FLAG_LADDER | WALL_FLAG_CLIMBABLE | WALL_FLAG_LADDER_TOP | WALL_FLAG_CRAWLSPACE)

// The throw, silver-rock throw and put-down clips: their action funcs let go of the actor mid-clip, clearing the carry
// flag the host's suspension reads, run no action handlers themselves, and swap the clip once they end.
static const char* const kReleaseAnimations[] = { "link_normal_throw", "link_normal_throw_free", "link_normal_put",
                                                  "link_normal_put_free", "link_silver_throw" };

static const SOHModApi* sApi;
static PlayerActionFunc sFreeActionFunc;
static int32_t sStallFrames;

void TooieTakeover_Register(const SOHModApi* api) {
    sApi = api;
}

int32_t TooieTakeover_BlockLedge(PlayState* play, Player* player) {
    return SOH_FORM_ACTION_BLOCKED;
}

static bool IsLinkFinishingRelease(const Player* player) {
    const char* name = TooiePoses_NameLinkAnimation(player->skelAnime.animation);

    if (name == NULL) {
        return false;
    }
    for (size_t index = 0; index < ARRAY_COUNT(kReleaseAnimations); index++) {
        if (strcmp(name, kReleaseAnimations[index]) == 0) {
            return true;
        }
    }
    return false;
}

// Banjo climbs ladders and vines and squeezes through crawlspaces himself (tooie_crawl.c); push blocks stay the
// game's. A crawl the game had started before the takeover, or a throw or put-down past its release, runs on, reported
// as started every frame so the takeover leaves the action func to the game until Link's clip ends.
int32_t TooieTakeover_RunWallAction(PlayState* play, Player* player) {
    if ((player->stateFlags2 & PLAYER_STATE2_CRAWLING) || IsLinkFinishingRelease(player)) {
        return SOH_FORM_ACTION_STARTED;
    }
    if (player->actor.wallPoly != NULL &&
        (SurfaceType_GetWallFlags(&play->colCtx, player->actor.wallPoly, player->actor.wallBgId) & OWN_WALL_FLAGS)) {
        return SOH_FORM_ACTION_BLOCKED;
    }
    return SOH_FORM_ACTION_VANILLA;
}

static bool IsGameDrivingLink(PlayState* play, const Player* player) {
    return play->msgCtx.msgMode != MSGMODE_NONE || play->csCtx.state != CS_STATE_IDLE || player->csAction != 0 ||
           play->transitionTrigger != TRANS_TRIGGER_OFF || play->transitionMode != TRANS_MODE_OFF ||
           player->actor.parent != NULL || (player->stateFlags1 & GAME_DRIVEN_FLAGS1) != 0 ||
           (player->stateFlags2 & GAME_DRIVEN_FLAGS2) != 0;
}

// The action func Link had while Banjo last moved him never runs during the takeover, so it is a safe one to return to.
static void RestoreFreeAction(Player* player) {
    player->stateFlags1 &= ~HELD_BY_GAME_FLAGS1;
    if (sFreeActionFunc != NULL) {
        player->actionFunc = sFreeActionFunc;
    }
}

static void HandBackToBanjo(Player* player) {
    RestoreFreeAction(player);
    sApi->Log("banjo_tooie_form: the game held Link with nothing driving him; Banjo takes the controller back");
}

static void WatchSuspension(PlayState* play, Player* player) {
    sStallFrames = IsGameDrivingLink(play, player) ? 0 : sStallFrames + 1;
    if (sStallFrames > STALL_FRAMES) {
        sStallFrames = 0;
        HandBackToBanjo(player);
    }
}

// A hang or climb the game started while Banjo kept moving Link never ran; left on Link it would resume by itself at
// the next suspension (a textbox), so it goes.
static void DropStaleHolds(Player* player) {
    if (player->stateFlags1 & HELD_BY_GAME_FLAGS1) {
        RestoreFreeAction(player);
        return;
    }
    sFreeActionFunc = player->actionFunc;
}

// Banjo leaves the ground with Link: the midair flag keeps the game's fall from hanging him off the edge he left.
void TooieTakeover_Update(PlayState* play, Player* player) {
    if (sApi->IsFormSuspended()) {
        WatchSuspension(play, player);
        return;
    }
    sStallFrames = 0;
    DropStaleHolds(player);
    player->stateFlags3 |= PLAYER_STATE3_MIDAIR;
}
