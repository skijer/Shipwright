#include "rayman_super_helicopter.h"

#include <libultraship/bridge/consolevariablebridge.h>

#include "z64items.h"

#include "rayman_menu.h"
#include "rayman_model.h"
#include "rayman_moves.h"
#include "rayman_powerups.h"

#define LIMIT_CVAR "gMods.RaymanForm.SuperHelicopterLimit"
#define ITEM_FIGURE_LEVEL "Learn_10"
#define ITEM_FIGURE_SIZE 0.3f
#define ITEM_SPIN_PER_FRAME 0x300
// The super helicopter plays A55 at 30 fps (24 frames every 0.8 s, bizhawk/runs/m7/m7_s3).
#define ITEM_ANIM_FRAMES_PER_TICK (30.0f / RAYMAN_GAME_FPS)

static const char* const kLimitLabels[] = { "12 m above the ground", "None, as in Rayman 2" };
static const ALIGN_ASSET(2) char sIconTex[] = "__OTR__" RAYMAN_SUPER_HELICOPTER_ICON_RESOURCE;

static const RaymanFigure* sItemFigure;

bool RaymanSuperHelicopter_IsHeightCapped(void) {
    return CVarGetInteger(LIMIT_CVAR, 0) == 0;
}

// Rayman himself, spinning his hair above Link's head; loaded once and kept for good.
static void DrawItem(PlayState* play, GetItemEntry* getItemEntry) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f position;
    RaymanPose pose;

    if (sItemFigure == NULL && RaymanRom_LoadOnce()) {
        sItemFigure = RaymanModel_LoadFigure(ITEM_FIGURE_LEVEL, RAYMAN_FAMILY);
    }
    if (sItemFigure == NULL ||
        !RaymanAnim_EvaluatePose(RAYMAN_ANIM_HELICOPTER, play->gameplayFrames * ITEM_ANIM_FRAMES_PER_TICK, &pose)) {
        return;
    }
    Matrix_MultVec3f(&origin, &position);
    RaymanModel_DrawFigure(play, sItemFigure, &pose, position, (int16_t)(play->gameplayFrames * ITEM_SPIN_PER_FRAME),
                           ITEM_FIGURE_SIZE, 1.0f);
}

static void RegisterItem(const SOHModApi* api) {
    static SOHCustomItemRandomizer sLogic = {
        .structSize = sizeof(SOHCustomItemRandomizer),
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
        .logicKey = RAYMAN_SUPER_HELICOPTER_ITEM_KEY,
        .hintKey = RAYMAN_SUPER_HELICOPTER_ITEM_KEY,
        .progressionGroup = "",
    };
    SOHCustomItemDefinition item = Z64Items_Define(RAYMAN_SUPER_HELICOPTER_ITEM_KEY, sIconTex, NULL);

    item.displayName = "Super Helicopter";
    item.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO;
    item.getItemEntry.drawFunc = DrawItem;
    Z64Items_SetTextbox(&item, RaymanPowerups_SetItemText(RAYMAN_POWERUP_SUPER_HELICOPTER,
                                                          "You got the %rSuper Helicopter%w!&In the air, {button} "
                                                          "turns&Rayman's hair into a stronger&helicopter.^Hold \x9F "
                                                          "to fly up, let go to sink.&Press {button} again for "
                                                          "the&normal helicopter."));
    RaymanPowerups_SetPoolGate(RAYMAN_POWERUP_SUPER_HELICOPTER, &sLogic);
    Z64Items_SetLogic(&item, &sLogic);
    if (!Z64Items_Register(api, &item)) {
        api->Log("Could not register " RAYMAN_SUPER_HELICOPTER_ITEM_KEY);
    }
}

void RaymanSuperHelicopter_Register(const SOHModApi* api) {
    if (SOH_MOD_API_HAS(api, SetCustomItemOwned)) {
        RegisterItem(api);
    }
}

void RaymanSuperHelicopter_RegisterMenu(const SOHModApi* api) {
    SOHModMenuWidget limit = RaymanMenu_MakeWidget(RAYMAN_MENU_CONFIG, SOH_MOD_MENU_COMBOBOX, "Super Helicopter Limit");

    limit.cvar = LIMIT_CVAR;
    limit.values = kLimitLabels;
    limit.valueCount = ARRAY_COUNT(kLimitLabels);
    limit.tooltip = "Rayman 2's super helicopter climbs without end, which would fly over most of Hyrule's walls. "
                    "Capped, it stops 12 m above the last ground Rayman stood on.";
    api->RegisterMenuWidget(&limit);
}
