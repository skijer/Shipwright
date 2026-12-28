#include "tooie_story_wind.h"

#include "tooie_story_items.h"

#define TEXT_RETURN_TO_WIND 0x3B
#define CHOICE_RETURN 0
#define CHOICE_DISPEL 1
#define RESPAWN_FLAG_WIND 3
// Link's start as the wind carries him in (Player_Action_808507F4).
#define WIND_START_PARAMS 0x6FF
// Link's cutscene actions that stand waiting and that give the controller back.
#define CS_ACTION_WAIT 8
#define CS_ACTION_END 7

static bool sIsAsking;

static bool IsWindOwned(void) {
    return TooieStoryItems_AreShown() && INV_CONTENT(ITEM_FARORES_WIND) == ITEM_FARORES_WIND;
}

static bool IsWindStanding(void) {
    return gSaveContext.respawn[RESPAWN_MODE_TOP].data > 0;
}

// The saved copy is the room's entrance, where the game's wind drifts to.
static void LeaveWind(PlayState* play) {
    const RespawnData* entrance = &gSaveContext.respawn[RESPAWN_MODE_DOWN];
    FaroresWindData* wind = &gSaveContext.fw;

    gSaveContext.respawn[RESPAWN_MODE_TOP].data = 1;
    Play_SetupRespawnPoint(play, RESPAWN_MODE_TOP, WIND_START_PARAMS);
    wind->set = 1;
    wind->pos.x = entrance->pos.x;
    wind->pos.y = entrance->pos.y;
    wind->pos.z = entrance->pos.z;
    wind->yaw = entrance->yaw;
    wind->playerParams = WIND_START_PARAMS;
    wind->entranceIndex = entrance->entranceIndex;
    wind->roomIndex = entrance->roomIndex;
    wind->tempSwchFlags = entrance->tempSwchFlags;
    wind->tempCollectFlags = entrance->tempCollectFlags;
    Sfx_PlaySfxAtPos(&GET_PLAYER(play)->actor.projectedPos, NA_SE_PL_MAGIC_WIND_NORMAL);
}

static void DispelWind(void) {
    RespawnData* wind = &gSaveContext.respawn[RESPAWN_MODE_TOP];

    wind->data = -wind->data;
    gSaveContext.fw.set = 0;
    Sfx_PlaySfxAtPos(&wind->pos, NA_SE_PL_MAGIC_WIND_VANISH);
}

static void ReturnToWind(PlayState* play) {
    gSaveContext.respawnFlag = RESPAWN_FLAG_WIND;
    play->transitionTrigger = TRANS_TRIGGER_START;
    play->nextEntranceIndex = gSaveContext.respawn[RESPAWN_MODE_TOP].entranceIndex;
    play->transitionType = TRANS_TYPE_FADE_WHITE_FAST;
    Interface_SetSubTimerToFinalSecond(play);
}

void TooieStoryWind_Call(PlayState* play) {
    if (!IsWindOwned() || play->interfaceCtx.restrictions.farores != 0) {
        return;
    }
    if (!IsWindStanding()) {
        LeaveWind(play);
        return;
    }
    Player_SetCsActionWithHaltedActors(play, NULL, CS_ACTION_WAIT);
    Message_StartTextbox(play, TEXT_RETURN_TO_WIND, &GET_PLAYER(play)->actor);
    sIsAsking = true;
}

static void FinishQuestion(PlayState* play) {
    sIsAsking = false;
    Player_SetCsActionWithHaltedActors(play, NULL, CS_ACTION_END);
}

static void FollowAnswer(void) {
    if (!sIsAsking || gPlayState == NULL) {
        return;
    }

    const u8 textState = Message_GetState(&gPlayState->msgCtx);

    if (textState == TEXT_STATE_NONE) {
        FinishQuestion(gPlayState);
        return;
    }
    if (textState != TEXT_STATE_CLOSING) {
        return;
    }
    if (gPlayState->msgCtx.choiceIndex == CHOICE_RETURN) {
        sIsAsking = false;
        ReturnToWind(gPlayState);
        return;
    }
    if (gPlayState->msgCtx.choiceIndex == CHOICE_DISPEL) {
        DispelWind();
    }
    FinishQuestion(gPlayState);
}

static void ForgetQuestion(int16_t sceneNum) {
    sIsAsking = false;
}

void TooieStoryWind_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, FollowAnswer);
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetQuestion);
}
