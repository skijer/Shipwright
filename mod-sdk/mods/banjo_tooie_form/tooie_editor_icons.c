#include "tooie_editor_icons.h"

#include <string.h>

#include "tooie_action_icons.h"
#include "tooie_item_icons.h"
#include "tooie_move_icons.h"
#include "tooie_unlock_catalog.h"

#define ICON_CACHE_SIZE 48

typedef struct CachedIcon {
    int32_t spriteId;
    bool isPainted;
    uint8_t rgba[TOOIE_ITEM_ICON_SIZE * TOOIE_ITEM_ICON_SIZE * 4];
} CachedIcon;

static const TooieMove kShoeMoves[TOOIE_UNLOCK_SHOE_COUNT] = {
    [TOOIE_UNLOCK_SHOE_TURBO_TRAINERS] = TOOIE_MOVE_TURBO_TRAINERS,
    [TOOIE_UNLOCK_SHOE_WADING_BOOTS] = TOOIE_MOVE_WADING_BOOTS,
    [TOOIE_UNLOCK_SHOE_SPRINGY_STEP_SHOES] = TOOIE_MOVE_SPRINGY_STEP_SHOES,
    [TOOIE_UNLOCK_SHOE_CLAW_CLAMBER_BOOTS] = TOOIE_MOVE_CLAW_CLAMBER_BOOTS,
};

static const TooieMove kUnlockMoves[TOOIE_UNLOCK_MOVE_COUNT] = {
    [TOOIE_UNLOCK_MOVE_BILL_DRILL] = TOOIE_MOVE_BILL_DRILL,
    [TOOIE_UNLOCK_MOVE_TALON_TORPEDO] = TOOIE_MOVE_TALON_TORPEDO,
    [TOOIE_UNLOCK_MOVE_SHACK_PACK] = TOOIE_MOVE_SHACK_PACK,
    [TOOIE_UNLOCK_MOVE_GLIDE] = TOOIE_MOVE_GLIDE,
    [TOOIE_UNLOCK_MOVE_SNOOZE_PACK] = TOOIE_MOVE_SNOOZE_PACK,
    [TOOIE_UNLOCK_MOVE_TAXI_PACK] = TOOIE_MOVE_TAXI_PACK,
    [TOOIE_UNLOCK_MOVE_SHOCK_SPRING_JUMP] = TOOIE_MOVE_SHOCK_SPRING_JUMP,
};

static const TooieAction kUnlockActions[TOOIE_UNLOCK_MOVE_COUNT] = {
    [TOOIE_UNLOCK_MOVE_GRIP_GRAB] = TOOIE_ACTION_LET_GO,
    [TOOIE_UNLOCK_MOVE_BREEGULL_BLASTER] = TOOIE_ACTION_PAIR_EGG_FORWARD,
    [TOOIE_UNLOCK_MOVE_EGG_AIM] = TOOIE_ACTION_PAIR_AIM,
    [TOOIE_UNLOCK_MOVE_BEAK_BAYONET] = TOOIE_ACTION_PAIR_BAYONET,
    [TOOIE_UNLOCK_MOVE_WING_WHACK] = TOOIE_ACTION_KAZOOIE_WING_WHACK,
    [TOOIE_UNLOCK_MOVE_LEG_SPRING] = TOOIE_ACTION_KAZOOIE_LEG_SPRING,
    [TOOIE_UNLOCK_MOVE_HATCH] = TOOIE_ACTION_KAZOOIE_HATCH,
    [TOOIE_UNLOCK_MOVE_PACK_WHACK] = TOOIE_ACTION_BANJO_PACK_WHACK,
    [TOOIE_UNLOCK_MOVE_SACK_PACK] = TOOIE_ACTION_BANJO_SACK_PACK,
    [TOOIE_UNLOCK_MOVE_AMAZE_O_GAZE_GOGGLES] = TOOIE_ACTION_BANJO_LOOK,
};

// Banjo-Tooie has a head for each of its own forms, but none for Banjo-Kazooie's.
static const TooieAction kFormActions[TOOIE_UNLOCK_FORM_COUNT] = {
    [TOOIE_UNLOCK_FORM_BK_TERMITE] = TOOIE_ACTION_TERMITE_JUMP,
    [TOOIE_UNLOCK_FORM_BK_PUMPKIN] = TOOIE_ACTION_PUMPKIN_JUMP,
    [TOOIE_UNLOCK_FORM_BK_WALRUS] = TOOIE_ACTION_WALRUS_JUMP,
    [TOOIE_UNLOCK_FORM_BK_CROCODILE] = TOOIE_ACTION_CROCODILE_JUMP,
};

static CachedIcon sIcons[ICON_CACHE_SIZE];
static int32_t sIconCount;

const uint8_t* TooieEditorIcons_FindSprite(int32_t spriteId) {
    for (int32_t index = 0; index < sIconCount; index++) {
        if (sIcons[index].spriteId == spriteId) {
            return sIcons[index].isPainted ? sIcons[index].rgba : NULL;
        }
    }
    if (sIconCount == ICON_CACHE_SIZE || !bt_is_rom_loaded()) {
        return NULL;
    }

    CachedIcon* icon = &sIcons[sIconCount++];

    icon->spriteId = spriteId;
    icon->isPainted = TooieItemIcons_Paint(spriteId, icon->rgba);
    return icon->isPainted ? icon->rgba : NULL;
}

const uint8_t* TooieEditorIcons_FindForm(TooieUnlockForm form) {
    const uint8_t* picture = TooieActionIcons_Find(kFormActions[form]);

    return (picture != NULL) ? picture : TooieEditorIcons_FindSprite(TooieUnlockCatalog_GetForm(form)->spriteId);
}

const uint8_t* TooieEditorIcons_FindShoe(TooieUnlockShoe shoe) {
    const uint8_t* rendered = TooieMoveIcons_FindRendered(kShoeMoves[shoe]);

    return (rendered != NULL) ? rendered : TooieEditorIcons_FindSprite(TooieUnlockCatalog_GetShoe(shoe)->spriteId);
}

static const uint8_t* FindMovePicture(TooieUnlockMove move) {
    if (kUnlockMoves[move] != TOOIE_MOVE_NONE) {
        return TooieMoveIcons_FindRendered(kUnlockMoves[move]);
    }
    return TooieActionIcons_Find(kUnlockActions[move]);
}

const uint8_t* TooieEditorIcons_FindMove(TooieUnlockMove move) {
    const uint8_t* picture = FindMovePicture(move);

    return (picture != NULL) ? picture : TooieEditorIcons_FindSprite(TooieUnlockCatalog_GetMove(move)->spriteId);
}

static uint32_t PackColor(const uint8_t* texel, float alphaShare) {
    const uint32_t alpha = (uint32_t)(texel[3] * alphaShare);

    return texel[0] | ((uint32_t)texel[1] << 8) | ((uint32_t)texel[2] << 16) | (alpha << 24);
}

static void DrawRow(const uint8_t* line, const TooieEditorSpot* spot, float top) {
    const float texelSize = spot->size / TOOIE_ITEM_ICON_SIZE;
    int32_t column = 0;

    while (column < TOOIE_ITEM_ICON_SIZE) {
        const uint8_t* texel = line + column * 4;
        int32_t end = column + 1;

        while (end < TOOIE_ITEM_ICON_SIZE && memcmp(texel, line + end * 4, 4) == 0) {
            end++;
        }
        if (texel[3] != 0) {
            ModUI_DrawRectFilled(spot->left + column * texelSize, top, spot->left + end * texelSize, top + texelSize,
                                 PackColor(texel, spot->alpha), 0.0f);
        }
        column = end;
    }
}

// ModUI cannot show the mod's textures, so the icon's texels are drawn as rectangles, one per run of equal texels.
void TooieEditorIcons_Draw(const uint8_t* icon, const TooieEditorSpot* spot) {
    if (icon == NULL) {
        return;
    }
    for (int32_t row = 0; row < TOOIE_ITEM_ICON_SIZE; row++) {
        DrawRow(icon + row * TOOIE_ITEM_ICON_SIZE * 4, spot, spot->top + row * spot->size / TOOIE_ITEM_ICON_SIZE);
    }
}
