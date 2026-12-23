#include "mario_story.h"

#include <string.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "mario_counterparts.h"
#include "mario_item.h"
#include "mario_menu.h"
#include "mario_rando.h"

#define LINKS_ENABLED_CVAR "gMods.MarioMask.Links.Enabled"

static const SOHModApi* sApi;

static void RegisterSwitch(const char* label, const char* cvar, const char* tooltip, bool isOnByDefault) {
    SOHModMenuWidget widget = MarioMenu_MakeWidget(MARIO_COLUMN_CONFIGURATION, SOH_MOD_MENU_CHECKBOX, label);

    widget.cvar = cvar;
    widget.tooltip = tooltip;
    widget.defaultInt = isOnByDefault;
    sApi->RegisterMenuWidget(&widget);
}

void MarioStory_Register(const SOHModApi* api) {
    sApi = api;
    RegisterSwitch("Sync Mario with " MARIO_HOST_NAME, LINKS_ENABLED_CVAR,
                   "Once you own an item of the game, Mario owns the one linked to it. Off gives them all with the "
                   "mask. Whatever the randomizer shuffles is only found in the seed.",
                   false);
    for (int32_t index = 0; index < MarioCounterparts_GetCount(); index++) {
        const MarioCounterpart* counterpart = MarioCounterparts_Get(index);

        RegisterSwitch(counterpart->linkLabel, counterpart->linkCvar,
                       "Off gives this one with the mask; the mask itself is then not given.", true);
    }
}

static bool IsOn(const MarioCounterpart* counterpart) {
    return CVarGetInteger(LINKS_ENABLED_CVAR, 0) != 0 && CVarGetInteger(counterpart->linkCvar, 1) != 0;
}

bool MarioStory_IsLinked(const char* itemKey) {
    const MarioCounterpart* counterpart = MarioCounterparts_Find(itemKey);

    return counterpart != NULL && IsOn(counterpart);
}

static bool IsMask(const MarioCounterpart* counterpart) {
    return strcmp(counterpart->itemKey, MARIO_MASK_KEY) == 0;
}

static bool IsShuffled(const MarioCounterpart* counterpart) {
    return MarioRando_IsShuffled(IsMask(counterpart) ? MARIO_SHUFFLE_MASK : MARIO_SHUFFLE_ITEMS);
}

static bool CanReceiveItem(PlayState* play) {
    return play != NULL && gSaveContext.gameMode == GAMEMODE_NORMAL && play->pauseCtx.state == 0 &&
           play->msgCtx.msgMode == MSGMODE_NONE && play->transitionTrigger == TRANS_TRIGGER_OFF && !Play_InCsMode(play);
}

// Any item in the slot counts, so an upgrade such as the Longshot keeps what the Hookshot brought.
static bool IsEarned(const MarioCounterpart* counterpart) {
    return INV_CONTENT(counterpart->linkItem) != ITEM_NONE;
}

// One item per call: its textbox holds the next one back. Switching the links on takes back what came with the mask;
// the mask itself is never taken.
void MarioStory_Update(PlayState* play) {
    if (!CanReceiveItem(play)) {
        return;
    }
    for (int32_t index = 0; index < MarioCounterparts_GetCount(); index++) {
        const MarioCounterpart* counterpart = MarioCounterparts_Get(index);

        if (!IsOn(counterpart) || IsShuffled(counterpart)) {
            continue;
        }

        const bool isOwned = sApi->IsCustomItemOwned(counterpart->itemKey);
        const bool isEarned = IsEarned(counterpart);

        if (isOwned == isEarned) {
            continue;
        }
        if (isEarned) {
            sApi->GiveCustomItem(play, counterpart->itemKey);
            return;
        }
        if (!IsMask(counterpart)) {
            sApi->SetCustomItemOwned(counterpart->itemKey, false);
        }
    }
}
