#include "mario_native_items.h"

#include <stdarg.h>

#include "mario_body.h"
#include "mario_buttons.h"
#include "mario_form.h"
#include "mario_masks.h"

// Long enough to take an item out; then how long an unknown action of Link's may go on once nothing is in use.
#define MIN_FRAMES 14
#define SPARE_FRAMES 30
#define EYES_REACH 26.0f
#define LEFT_HAND_LIMB 0x10
#define RIGHT_HAND_LIMB 0x13

void Player_Draw(Actor* actor, PlayState* play);

#ifdef S2H_MOD
void Player_InitItemActionWithAnim(PlayState* play, Player* player, PlayerItemAction itemAction);
void Player_SetUpperAction(PlayState* play, Player* player, PlayerUpperActionFunc upperActionFunc);
s32 Player_UpperAction_0(Player* player, PlayState* play);
void Player_Action_2(Player* player, PlayState* play);
void Player_Action_3(Player* player, PlayState* play);
void Player_Action_Idle(Player* player, PlayState* play);
void Player_Action_13(Player* player, PlayState* play);
void Player_Action_14(Player* player, PlayState* play);

#define NO_HELD_ITEM ITEM_FE
#define IN_USE_FLAGS                                                                                                \
    (PLAYER_STATE1_2 | PLAYER_STATE1_4 | PLAYER_STATE1_TALKING | PLAYER_STATE1_400 | PLAYER_STATE1_CARRYING_ACTOR | \
     PLAYER_STATE1_100000 | PLAYER_STATE1_USING_ZORA_BOOMERANG | PLAYER_STATE1_10000000 | PLAYER_STATE1_20000000)
#define FIRST_PERSON_FLAG PLAYER_STATE1_100000
#define READY_FLAG PLAYER_STATE1_200
#define RESET_UPPER_BODY(play, player) Player_SetUpperAction(play, player, Player_UpperAction_0)

static const PlayerActionFunc kRestingActions[] = { Player_Action_2, Player_Action_3, Player_Action_Idle,
                                                    Player_Action_13, Player_Action_14 };
#else
void Player_InitItemActionWithAnim(PlayState* play, Player* player, s8 itemAction);
void Player_SetUpperActionFunc(Player* player, UpperActionFunc upperActionFunc);
s32 func_8083485C(Player* player, PlayState* play);
void Player_Action_80840450(Player* player, PlayState* play);
void Player_Action_808407CC(Player* player, PlayState* play);
void Player_Action_Idle(Player* player, PlayState* play);
void Player_Action_80842180(Player* player, PlayState* play);
void Player_Action_8084227C(Player* player, PlayState* play);

#define NO_HELD_ITEM ITEM_NONE_FE
#define IN_USE_FLAGS                                                                          \
    (PLAYER_STATE1_SWINGING_BOTTLE | PLAYER_STATE1_HOOKSHOT_FALLING | PLAYER_STATE1_TALKING | \
     PLAYER_STATE1_GETTING_ITEM | PLAYER_STATE1_CARRYING_ACTOR | PLAYER_STATE1_FIRST_PERSON | \
     PLAYER_STATE1_USING_BOOMERANG | PLAYER_STATE1_IN_ITEM_CS | PLAYER_STATE1_IN_CUTSCENE)
#define FIRST_PERSON_FLAG PLAYER_STATE1_FIRST_PERSON
#define READY_FLAG PLAYER_STATE1_READY_TO_FIRE
#define RESET_UPPER_BODY(play, player) Player_SetUpperActionFunc(player, func_8083485C)

static const PlayerActionFunc kRestingActions[] = { Player_Action_80840450, Player_Action_808407CC, Player_Action_Idle,
                                                    Player_Action_80842180, Player_Action_8084227C };
#endif

static const SOHModApi* sApi;
static bool sIsBusy;
static bool sIsDrawingHeld;
static uint16_t sButton;
static int16_t sAge;
static int16_t sSpare;

bool MarioNativeItems_IsBusy(void) {
    return sIsBusy;
}

void MarioNativeItems_Reset(void) {
    sIsBusy = false;
}

static bool IsResting(const Player* player) {
    for (int32_t index = 0; index < ARRAY_COUNT(kRestingActions); index++) {
        if (player->actionFunc == kRestingActions[index]) {
            return true;
        }
    }
    return false;
}

static bool IsInUse(const Player* player, const Input* input) {
    const bool isAimingLocked = (player->stateFlags1 & READY_FLAG) && MarioButtons_IsTargetHeld(input);

    return (input->cur.button & sButton) || (player->stateFlags1 & IN_USE_FLAGS) || isAimingLocked ||
           player->meleeWeaponState != 0 || (player->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT);
}

// Empty hands for Mario: a nocked arrow or the hookshot's hook would stay behind.
static void PutAway(PlayState* play, Player* player) {
    if (player->heldActor != NULL) {
        Actor_Kill(player->heldActor);
        player->heldActor = NULL;
        player->actor.child = NULL;
    }
    player->nextModelGroup = Player_ActionToModelGroup(player, PLAYER_IA_NONE);
    Player_InitItemActionWithAnim(play, player, PLAYER_IA_NONE);
    player->heldItemId = NO_HELD_ITEM;
    RESET_UPPER_BODY(play, player);
    MARIO_STAND_STILL(play, player);
}

static void FollowUse(PlayState* play, Player* player) {
    sAge++;
    if (IsInUse(player, &play->state.input[0])) {
        sSpare = SPARE_FRAMES;
        return;
    }
    sSpare--;
    if (sAge >= MIN_FRAMES && (IsResting(player) || sSpare <= 0)) {
        sIsBusy = false;
        PutAway(play, player);
    }
}

static void StartUse(PlayState* play, const Player* player) {
    sButton = MarioButtons_GetLinkItemPress(play);
    if (sButton == 0 || !MarioBody_IsDriven() || !(player->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
        return;
    }
    sIsBusy = true;
    sAge = 0;
    sSpare = SPARE_FRAMES;
}

// A takeover form pauses Link's actions, which are what use items: they run again for as long as one is in use.
static void RunLinkAction(bool* should, va_list args) {
    Player* player = va_arg(args, Player*);

    if (!sApi->IsFormActive(MARIO_FORM_KEY) || player != GET_PLAYER(gPlayState)) {
        return;
    }
    if (sIsBusy) {
        FollowUse(gPlayState, player);
    } else if (!sApi->IsFormSuspended()) {
        StartUse(gPlayState, player);
    }
    if (sIsBusy || MarioMasks_IsBusy(player)) {
        *should = true;
    }
}

// Of Link only the hands, which hold the item.
static void HideLinkLimb(Player* player, int32_t limb, Gfx** list, Gfx* limbList, Vec3f* position) {
    if (sIsDrawingHeld && limb != LEFT_HAND_LIMB && limb != RIGHT_HAND_LIMB) {
        *list = NULL;
    }
}

static void HideLinkWear(bool* should, va_list args) {
    if (sIsDrawingHeld) {
        *should = false;
    }
}

// The camera takes a moment to reach his eyes, and Mario is seen until it does.
static bool IsSeenFromHisEyes(PlayState* play, Player* player) {
    const Vec3f* eye = &GET_ACTIVE_CAM(play)->eye;

    return (player->stateFlags1 & FIRST_PERSON_FLAG) &&
           Math_Vec3f_DistXYZ((Vec3f*)eye, &player->actor.focus.pos) < EYES_REACH;
}

bool MarioNativeItems_DrawHeld(PlayState* play, Player* player) {
    const bool isFirstPerson = IsSeenFromHisEyes(play, player);

    sIsDrawingHeld = !isFirstPerson;
    Matrix_Push();
    if (!isFirstPerson) {
        Matrix_Scale(MARIO_LINK_HANDS_SCALE, MARIO_LINK_HANDS_SCALE, MARIO_LINK_HANDS_SCALE, MTXMODE_APPLY);
    }
    Player_Draw(&player->actor, play);
    Matrix_Pop();
    sIsDrawingHeld = false;
    return isFirstPerson;
}

void MarioNativeItems_Register(const SOHModApi* api) {
    sApi = api;
    api->RegisterVB(VB_EXECUTE_PLAYER_ACTION_FUNC, RunLinkAction);
    api->RegisterVB(VB_DRAW_PLAYER_MASK, HideLinkWear);
#ifndef S2H_MOD
    api->RegisterVB(VB_DRAW_PLAYER_GAUNTLETS_AND_BOOTS, HideLinkWear);
#endif
    SOH_REGISTER_HOOK(api, OnPlayerResolveLimbDraw, HideLinkLimb);
}
