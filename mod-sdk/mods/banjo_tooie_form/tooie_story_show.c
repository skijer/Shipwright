#include "tooie_story_show.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <libultraship/bridge/resourcebridge.h>

#include "message_data_textbox_types.h"
#include "z64itemdraw.h"

#include "tooie_fx.h"
#include "tooie_item_icons.h"
#include "tooie_move_icons.h"
#include "tooie_story_items.h"

#define PATH_SIZE 96
#define MESSAGE_SIZE 256
#define MAX_LOOKS 24
#define HELD_ITEM_REACH 40.0f
#define HELD_ITEM_LIFT 13.0f
#define ICON_BYTES (32 * 32 * 4)
#define RESOURCE_PREFIX "textures/banjo_tooie_form/gTooieStory"
#define OTR_PREFIX "__OTR__"
// CustomMessage's control byte that draws the item icon of the byte after it.
#define ITEM_ICON_CONTROL '\x13'

typedef struct LookResources {
    char iconPath[PATH_SIZE];
    char namePath[PATH_SIZE];
    char message[MESSAGE_SIZE];
    uint16_t messageId;
    // A model icon's texture ships blank and is filled once its render is in.
    bool isIconReady;
} LookResources;

static const SOHModApi* sApi;
static LookResources sResources[MAX_LOOKS];

static bool HasSprite(const TooieStoryLook* look) {
    return look->sprite != 0;
}

static int32_t FindLookOfItem(int32_t item) {
    if (!TooieStoryItems_AreShown()) {
        return -1;
    }
    for (uint32_t index = 0; index < TooieStoryItems_CountLooks(); index++) {
        const TooieStoryLook* look = TooieStoryItems_GetLook(index);

        if (look->items[0] == item || look->items[1] == item) {
            return (int32_t)index;
        }
    }
    return -1;
}

static void PaintModelIcon(uint32_t index) {
    LookResources* resources = &sResources[index];
    const uint8_t* rendered = TooieMoveIcons_FindRendered(TooieStoryItems_GetLook(index)->move);
    uint8_t* texels = ResourceGetDataByName(resources->iconPath + strlen(OTR_PREFIX));

    if (rendered == NULL || texels == NULL) {
        return;
    }
    memcpy(texels, rendered, ICON_BYTES);
    resources->isIconReady = true;
}

static void PaintModelIcons(void) {
    if (!TooieStoryItems_AreShown()) {
        return;
    }
    TooieItemIcons_PaintOnce();
    for (uint32_t index = 0; index < TooieStoryItems_CountLooks(); index++) {
        if (!sResources[index].isIconReady) {
            PaintModelIcon(index);
        }
    }
}

static void ShowIcon(int32_t item, const char** iconPath) {
    const int32_t index = FindLookOfItem(item);

    if (index >= 0 && sResources[index].isIconReady) {
        *iconPath = sResources[index].iconPath;
    }
}

static void ShowButtonIcon(PlayState* play, uint8_t button, uint16_t item, const char** iconPath) {
    if (!TooieMoveIcons_IsMoveShown(button)) {
        ShowIcon(item, iconPath);
    }
}

static void ShowPauseIcon(PlayState* play, uint16_t item, const char** iconPath) {
    ShowIcon(item, iconPath);
}

static void ShowMessageIcon(uint16_t item, const char** iconPath) {
    ShowIcon(item, iconPath);
}

static void ShowPauseName(PlayState* play, uint16_t item, const char** namePath) {
    const int32_t index = FindLookOfItem(item);

    if (index >= 0) {
        *namePath = sResources[index].namePath;
    }
}

static void ShowMessage(uint16_t* textId, bool* loadFromMessageTable) {
    if (!TooieStoryItems_AreShown()) {
        return;
    }
    for (uint32_t index = 0; index < TooieStoryItems_CountLooks(); index++) {
        const TooieStoryLook* look = TooieStoryItems_GetLook(index);

        if (look->textIds[0] == *textId || look->textIds[1] == *textId) {
            *textId = sResources[index].messageId;
            return;
        }
    }
}

static const TooieStoryLook* FindLookOfDrawing(const GetItemEntry* entry) {
    for (uint32_t index = 0; entry->drawFunc == NULL && index < TooieStoryItems_CountLooks(); index++) {
        const TooieStoryLook* look = TooieStoryItems_GetLook(index);

        if (look->drawIds[0] == entry->gid || look->drawIds[1] == entry->gid) {
            return look;
        }
    }
    return NULL;
}

static bool IsHeldByBanjo(PlayState* play, const MtxF* matrix) {
    const Player* player = GET_PLAYER(play);

    return (player->stateFlags1 & PLAYER_STATE1_GETTING_ITEM) &&
           fabsf(matrix->xw - player->actor.world.pos.x) < HELD_ITEM_REACH &&
           fabsf(matrix->zw - player->actor.world.pos.z) < HELD_ITEM_REACH;
}

// The game frames what Link holds over his head; Banjo's paws end below that view, or behind his snout.
static void LiftIntoView(PlayState* play) {
    MtxF matrix;

    Matrix_Get(&matrix);
    if (IsHeldByBanjo(play, &matrix)) {
        matrix.yw += HELD_ITEM_LIFT;
        Matrix_Put(&matrix);
    }
}

static void DrawAsMove(PlayState* play, GetItemEntry* entry, bool* handled) {
    const TooieStoryLook* look = TooieStoryItems_AreShown() ? FindLookOfDrawing(entry) : NULL;

    if (look == NULL || *handled) {
        return;
    }
    LiftIntoView(play);
    if (look->model != 0) {
        TooieFx_DrawGetItemModel(play, look->model, look->modelScale);
        *handled = true;
        return;
    }

    const LookResources* resources = &sResources[FindLookOfItem(look->items[0])];
    if (resources->isIconReady) {
        Z64Items_DrawIconBillboard(play, resources->iconPath);
        *handled = true;
    }
}

// Eggs, feathers and forms are not counted by OoT's ammo; Magic Beans and Deku Sticks still are.
static bool IsCountedElsewhere(int32_t item) {
    switch (item) {
        case ITEM_SLINGSHOT:
        case ITEM_BOW:
        case ITEM_BOW_ARROW_FIRE:
        case ITEM_BOW_ARROW_ICE:
        case ITEM_BOW_ARROW_LIGHT:
        case ITEM_BOMB:
        case ITEM_BOMBCHU:
            return TooieStoryItems_AreShown();
        default:
            return false;
    }
}

static void HideAmmo(bool* should, va_list args) {
    va_list reading;

    va_copy(reading, args);
    const int16_t item = *va_arg(reading, int16_t*);
    va_end(reading);
    if (IsCountedElsewhere(item)) {
        *should = false;
    }
}

static void WritePaths(uint32_t index) {
    const TooieStoryLook* look = TooieStoryItems_GetLook(index);
    LookResources* resources = &sResources[index];

    resources->isIconReady = HasSprite(look);
    if (HasSprite(look)) {
        const char* spritePath = TooieItemIcons_GetPath(look->sprite);

        assert(spritePath != NULL);
        snprintf(resources->iconPath, PATH_SIZE, "%s", spritePath);
    } else {
        snprintf(resources->iconPath, PATH_SIZE, OTR_PREFIX RESOURCE_PREFIX "Icon%sTex", look->key);
    }
    snprintf(resources->namePath, PATH_SIZE, OTR_PREFIX RESOURCE_PREFIX "Name%sTex", look->key);
}

static void RegisterMessage(uint32_t index) {
    const TooieStoryLook* look = TooieStoryItems_GetLook(index);
    LookResources* resources = &sResources[index];
    char key[PATH_SIZE];

    snprintf(key, sizeof(key), "banjo_tooie_form.story.%s", look->key);
    snprintf(resources->message, MESSAGE_SIZE, "%c%c%s", ITEM_ICON_CONTROL, look->items[0], look->text);

    const SOHModMessage message = {
        .structSize = sizeof(SOHModMessage),
        .key = key,
        .text = resources->message,
        .textboxType = TEXTBOX_TYPE_BLUE,
        .textboxPosition = TEXTBOX_POS_BOTTOM,
    };

    resources->messageId = sApi->RegisterMessage(&message);
}

void TooieStoryShow_Register(const SOHModApi* api) {
    sApi = api;
    if (!SOH_MOD_API_HAS(api, RegisterMessage)) {
        return;
    }
    assert(TooieStoryItems_CountLooks() <= MAX_LOOKS);
    for (uint32_t index = 0; index < TooieStoryItems_CountLooks(); index++) {
        WritePaths(index);
        RegisterMessage(index);
    }
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, PaintModelIcons);
    SOH_REGISTER_HOOK(api, OnInterfaceResolveButtonIcon, ShowButtonIcon);
    SOH_REGISTER_HOOK(api, OnKaleidoResolveItemIcon, ShowPauseIcon);
    SOH_REGISTER_HOOK(api, OnKaleidoResolveName, ShowPauseName);
    SOH_REGISTER_HOOK(api, OnMessageResolveItemIcon, ShowMessageIcon);
    SOH_REGISTER_HOOK(api, OnOpenText, ShowMessage);
    SOH_REGISTER_HOOK(api, OnGetItemDraw, DrawAsMove);
    api->RegisterVB(VB_DRAW_AMMO_COUNT, HideAmmo);
}
