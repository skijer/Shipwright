#include "rayman_powerups.h"

#include <assert.h>
#include <stdio.h>

#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/bridge/resourcebridge.h>

#include "z64items.h"

#include "rayman_body.h"
#include "rayman_enemy_trace.h"
#include "rayman_fist_tier.h"
#include "rayman_life.h"
#include "rayman_life_upgrade.h"
#include "rayman_menu.h"
#include "rayman_model.h"
#include "rayman_plum.h"
#include "rayman_powder_keg.h"
#include "rayman_shell_ride.h"
#include "rayman_slide.h"
#include "rayman_ceiling_hang.h"
#include "rayman_purple_lum.h"
#include "rayman_rocket_ride.h"
#include "rayman_wall_climb.h"

#define POOL_MASTER_OPTION "rayman_form.powerup_pool"
#define POOL_FIST_OPTION "rayman_form.pool.fist"
#define POOL_SUPER_HELICOPTER_OPTION "rayman_form.pool.super_helicopter"
#define POOL_SHELL_OPTION "rayman_form.pool.shell"
#define POOL_POWDER_KEG_OPTION "rayman_form.pool.powder_keg"
#define POOL_PLUM_OPTION "rayman_form.pool.plum"
#define POOL_SLIDE_OPTION "rayman_form.pool.slide"
#define POOL_PURPLE_LUM_OPTION "rayman_form.pool.purple_lum"
#define POOL_WALL_CLIMB_OPTION "rayman_form.pool.wall_climb"
#define POOL_CEILING_HANG_OPTION "rayman_form.pool.ceiling_hang"
#define POOL_LIFE_UPGRADE_OPTION "rayman_form.pool.life_upgrade"
#define RANDO_OPTION_CVAR_PREFIX "gRandoSettings.Mods."
#define REMOVED_FLAG_PREFIX "rayman_form.removed."
#define ICON_BYTES (RAYMAN_ICON_SIZE * RAYMAN_ICON_SIZE * 4)
#define DPAD_BUTTONS (BTN_DUP | BTN_DDOWN | BTN_DLEFT | BTN_DRIGHT)
#define LABEL_SIZE 64
#define TOOLTIP_SIZE 768
#define ITEM_TEXT_SIZE 512
#define BUTTON_PLACEHOLDER "{button}"
#define MASTER_TOOLTIP                                                                                              \
    "Lets the options below put Rayman 2's power-ups in the seed. In a randomizer file Rayman has only the "        \
    "power-ups he finds, so with this off he has none of them and keeps the normal fist. Outside the randomizer "   \
    "he has them all."

// Fix visual materials of catalog.md's icon table.
#define MATERIAL_SILVER_LUM_STAR 0x8001
#define MATERIAL_GLOVES 0x801A
#define MATERIAL_CAGE_HUD 0x80DE
#define MATERIAL_GOLDEN_FIST_HUD 0x80E0
#define MATERIAL_POWDER_KEG_HUD 0x80E6
#define GLOVE_FRAME_SILVER 0
#define GLOVE_FRAME_GOLD 1

typedef struct PowerupLabels {
    char pool[LABEL_SIZE];
    char poolCvar[LABEL_SIZE];
    char removedFlag[LABEL_SIZE];
    char poolTooltip[TOOLTIP_SIZE];
} PowerupLabels;

const char* const kRaymanButtonNames[RAYMAN_BUTTON_COUNT + 1] = {
    "C-Down", "C-Left", "C-Right", "C-Up", "D-Pad Down", "L", "D-Pad Up", "D-Pad Left", "D-Pad Right", "None",
};
static const uint16_t kButtons[RAYMAN_BUTTON_COUNT + 1] = {
    BTN_CDOWN, BTN_CLEFT, BTN_CRIGHT, BTN_CUP, BTN_DDOWN, BTN_L, BTN_DUP, BTN_DLEFT, BTN_DRIGHT, 0,
};
// Get-item text spelling of each button, RAYMAN_BUTTON_NONE included.
static const char* const kButtonTextNames[RAYMAN_BUTTON_COUNT + 1] = {
    "%y\xA6%w", "%y\xA7%w", "%y\xA8%w", "%y\xA5%w", "%yD-Down%w", "%y\xA2%w", "%yD-Up%w", "%yD-Left%w", "%yD-Right%w",
    "%yits button%w",
};
static const char kNoButtonPage[] = "^Pick its button in the Rayman&menu's Save Editor first.";
static const char kPowerupPoolEffect[] =
    "On: the seed hides it, and in a randomizer file Rayman has it only once he finds it. Off: the seed has none, "
    "so Rayman never gets it in that file. Outside the randomizer he always has it. Needs \"Rayman power-ups in "
    "item pool\".";
static const char kFistPoolEffect[] =
    "How many copies the seed hides. In a randomizer file Rayman starts with the normal fist and gets stronger only "
    "with the copies he finds; Off keeps the normal fist all game. Needs \"Rayman power-ups in item pool\".";
static const char kExtraPoolEffect[] =
    "How many copies the seed hides as extra items. Randomizer only. Needs \"Rayman has his own life\".";
static const char* const kCopyLabels[] = { "Off",      "1 copy",   "2 copies", "3 copies", "4 copies",
                                           "5 copies", "6 copies", "7 copies", "8 copies" };
static const char* const kOffOn[] = { "Off", "On" };

static bool IsAirborne(const RaymanPowerupContext* context) {
    return context->isAirborne;
}

static bool IsOnGround(const RaymanPowerupContext* context) {
    return context->isOnGround;
}

static const RaymanPowerup kPowerups[RAYMAN_POWERUP_COUNT] = {
    [RAYMAN_POWERUP_FIST] = {
        .key = "fist",
        .name = "Progressive Rayman Fist",
        .summary = "Progressive Rayman Fist: each copy makes Rayman's fist one step stronger. The first gives the "
                   "Charged Fist: hold B two seconds for a fist three times as strong. The second gives the Golden "
                   "Fist: gold gloves, and every fist three times as strong (six times charged).",
        .kind = RAYMAN_POWERUP_PROGRESSIVE,
        .slot = RAYMAN_BUTTON_NONE,
        .icon = { MATERIAL_GOLDEN_FIST_HUD, 0, false, NULL, NULL },
        .itemKey = RAYMAN_FIST_ITEM_KEY,
        .poolOption = POOL_FIST_OPTION,
        .maxPoolCopies = RAYMAN_FIST_TIER_GOLDEN - RAYMAN_FIST_TIER_NORMAL,
    },
    [RAYMAN_POWERUP_SUPER_HELICOPTER] = {
        .key = "super_helicopter",
        .name = "Super Helicopter",
        .summary = "Super Helicopter: in the air, its button (D-Up by default) turns Rayman's hair into a stronger "
                   "helicopter that flies up while A is held and sinks when A is let go; press it again for the "
                   "normal helicopter. \"Super Helicopter Limit\" caps how high it climbs.",
        .kind = RAYMAN_POWERUP_ACTIVE,
        .slot = RAYMAN_BUTTON_D_UP,
        .icon = { MATERIAL_SILVER_LUM_STAR, 0, false, NULL, RAYMAN_SUPER_HELICOPTER_ICON_RESOURCE },
        .itemKey = RAYMAN_SUPER_HELICOPTER_ITEM_KEY,
        .ownedCvar = "gMods.RaymanForm.Powerup.SuperHelicopter",
        .isOwnedByDefault = true,
        .poolOption = POOL_SUPER_HELICOPTER_OPTION,
        .maxPoolCopies = 1,
        .buttonCvar = "gMods.RaymanForm.SuperHelicopterButton",
        .activate = RaymanBody_ToggleSuperHelicopter,
        .canActivate = IsAirborne,
    },
    [RAYMAN_POWERUP_SHELL] = {
        .key = "shell",
        .name = "Rayman's Shell",
        .summary = "Rayman's Shell: on the ground, its button (D-Down by default) calls up a walking shell. Touch it "
                   "to ride: it runs by itself, the stick steers, B speeds up and A jumps off. Rammed into a wall, "
                   "it blows up like a bomb and opens bombable walls.",
        .kind = RAYMAN_POWERUP_ACTIVE,
        .slot = RAYMAN_BUTTON_D_DOWN,
        .icon = { RAYMAN_NO_INDEX, 0, false, RaymanShellRide_PaintIcon, RAYMAN_SHELL_ICON_RESOURCE },
        .itemKey = RAYMAN_SHELL_ITEM_KEY,
        .ownedCvar = RAYMAN_SHELL_OWNED_CVAR,
        .isOwnedByDefault = true,
        .poolOption = POOL_SHELL_OPTION,
        .maxPoolCopies = 1,
        .buttonCvar = "gMods.RaymanForm.ShellButton",
        .activate = RaymanShellRide_Summon,
        .canActivate = IsOnGround,
    },
    // One item for both: Rayman 2's rocket barrel is the ordinary powder keg, lit (rocket_barrel.md §1).
    [RAYMAN_POWERUP_POWDER_KEG] = {
        .key = "powder_keg",
        .name = "Powder Keg",
        .summary = "Powder Keg: its button (D-Left by default) puts a keg in Rayman's hands. A throws it up, B "
                   "ahead, and a thrown keg blows up like a bomb. Standing still with it, the button again lights "
                   "it and Rayman rides it as a flying rocket (the stick steers, A lets go).",
        .kind = RAYMAN_POWERUP_ACTIVE,
        .slot = RAYMAN_BUTTON_D_LEFT,
        .icon = { MATERIAL_POWDER_KEG_HUD, 0, false, NULL, RAYMAN_POWDER_KEG_ICON_RESOURCE },
        .itemKey = RAYMAN_POWDER_KEG_ITEM_KEY,
        .ownedCvar = "gMods.RaymanForm.Powerup.PowderKeg",
        .isOwnedByDefault = true,
        .poolOption = POOL_POWDER_KEG_OPTION,
        .maxPoolCopies = 1,
        .buttonCvar = "gMods.RaymanForm.PowderKegButton",
        .activate = RaymanPowderKeg_Use,
        .watch = RaymanPowderKeg_Watch,
        .canActivate = RaymanPowderKeg_CanUse,
    },
    // The user gave D-Right to the purple lum: the plum waits for a button chosen in the menu.
    [RAYMAN_POWERUP_PLUM] = {
        .key = "plum",
        .name = "Plum",
        .summary = "Plum: its button (none by default: pick one in the Save Editor) puts a plum in Rayman's hands. "
                   "A throws it up, B ahead. It floats on water and lava: stand on it and throw the fist backwards "
                   "to sail across.",
        .kind = RAYMAN_POWERUP_ACTIVE,
        .slot = RAYMAN_BUTTON_NONE,
        .icon = { RAYMAN_NO_INDEX, 0, false, RaymanPlum_PaintIcon, RAYMAN_PLUM_ICON_RESOURCE },
        .itemKey = RAYMAN_PLUM_ITEM_KEY,
        .ownedCvar = "gMods.RaymanForm.Powerup.Plum",
        .isOwnedByDefault = true,
        .poolOption = POOL_PLUM_OPTION,
        .maxPoolCopies = 1,
        .buttonCvar = "gMods.RaymanForm.PlumButton",
        .activate = RaymanPlum_Summon,
        .watch = RaymanPlum_Watch,
        .canActivate = RaymanPlum_CanSummon,
    },
    [RAYMAN_POWERUP_SLIDE] = {
        .key = "slide",
        .name = "Slide",
        .summary = "Slide: always on. On the steep slopes where Link would slip, Rayman slides down fast instead; "
                   "the stick leans him and A jumps.",
        .kind = RAYMAN_POWERUP_PASSIVE,
        .slot = RAYMAN_BUTTON_NONE,
        .icon = { RAYMAN_NO_INDEX, 0, false, RaymanSlide_PaintIcon, RAYMAN_SLIDE_ICON_RESOURCE },
        .itemKey = RAYMAN_SLIDE_ITEM_KEY,
        .ownedCvar = "gMods.RaymanForm.Powerup.Slide",
        .isOwnedByDefault = true,
        .poolOption = POOL_SLIDE_OPTION,
        .maxPoolCopies = 1,
        .watch = RaymanSlide_Watch,
    },
    [RAYMAN_POWERUP_PURPLE_LUM] = {
        .key = "purple_lum",
        .name = "Purple Lum Power",
        .summary = "Purple Lum Power: its button (D-Right by default) throws a purple lum the way the stick points "
                   "(ahead when it is left alone) and zips Rayman up toward it, like a Wirebug. Hold the button to "
                   "swing from the lum, A lets go; throw again in the air to zip on. Each lum costs a little magic.",
        .kind = RAYMAN_POWERUP_ACTIVE,
        .slot = RAYMAN_BUTTON_D_RIGHT,
        .icon = { RAYMAN_NO_INDEX, 0, false, RaymanPurpleLum_PaintIcon, RAYMAN_PURPLE_LUM_ICON_RESOURCE },
        .itemKey = RAYMAN_PURPLE_LUM_ITEM_KEY,
        .ownedCvar = "gMods.RaymanForm.Powerup.PurpleLum",
        .isOwnedByDefault = true,
        .poolOption = POOL_PURPLE_LUM_OPTION,
        .maxPoolCopies = 1,
        .buttonCvar = "gMods.RaymanForm.PurpleLumButton",
        .activate = RaymanPurpleLum_Throw,
        .watch = RaymanPurpleLum_Watch,
        .canActivate = RaymanPurpleLum_CanThrow,
    },
    [RAYMAN_POWERUP_WALL_CLIMB] = {
        .key = "wall_climb",
        .name = "Climbing Power",
        .summary = "Climbing Power: always on. Rayman grabs the vines, fences and ladders he walks or jumps into "
                   "and climbs them with the stick; A jumps off. Without it he climbs them only as Link does.",
        .kind = RAYMAN_POWERUP_CONTEXTUAL,
        .slot = RAYMAN_BUTTON_NONE,
        .icon = { MATERIAL_GLOVES, GLOVE_FRAME_SILVER, false, NULL, RAYMAN_WALL_CLIMB_ICON_RESOURCE },
        .itemKey = RAYMAN_WALL_CLIMB_ITEM_KEY,
        .ownedCvar = "gMods.RaymanForm.Powerup.WallClimb",
        .isOwnedByDefault = true,
        .poolOption = POOL_WALL_CLIMB_OPTION,
        .maxPoolCopies = 1,
        .watch = RaymanWallClimb_Watch,
    },
    [RAYMAN_POWERUP_CEILING_HANG] = {
        .key = "ceiling_hang",
        .name = "Ceiling Hang",
        .summary = "Ceiling Hang: always on. When Rayman's head meets a ceiling in a jump or a helicopter flight he "
                   "grabs it and hangs; the stick moves him hand over hand, B throws the fist and A drops.",
        .kind = RAYMAN_POWERUP_CONTEXTUAL,
        .slot = RAYMAN_BUTTON_NONE,
        .icon = { MATERIAL_GLOVES, GLOVE_FRAME_GOLD, false, NULL, RAYMAN_CEILING_HANG_ICON_RESOURCE },
        .itemKey = RAYMAN_CEILING_HANG_ITEM_KEY,
        .ownedCvar = "gMods.RaymanForm.Powerup.CeilingHang",
        .isOwnedByDefault = true,
        .poolOption = POOL_CEILING_HANG_OPTION,
        .maxPoolCopies = 1,
        .watch = RaymanCeilingHang_Watch,
    },
    [RAYMAN_POWERUP_LIFE_UPGRADE] = {
        .key = "life_upgrade",
        .name = "Life Upgrade",
        .summary = "Life Upgrade: a freed cage, as in Rayman 2. Rayman's own life grows by one heart and is "
                   "refilled; Link's hearts stay as they are.",
        .kind = RAYMAN_POWERUP_PASSIVE,
        .slot = RAYMAN_BUTTON_NONE,
        .icon = { MATERIAL_CAGE_HUD, 0, false, NULL, RAYMAN_LIFE_UPGRADE_ICON_RESOURCE },
        .itemKey = RAYMAN_LIFE_UPGRADE_ITEM_KEY,
        .poolOption = POOL_LIFE_UPGRADE_OPTION,
        .maxPoolCopies = RAYMAN_LIFE_MAX_UPGRADES,
        .poolGateOption = RAYMAN_LIFE_OPTION,
    },
};

static const SOHModApi* sApi;
static PowerupLabels sLabels[RAYMAN_POWERUP_COUNT];
static const char* sItemTextTemplates[RAYMAN_POWERUP_COUNT];
static char sItemTexts[RAYMAN_POWERUP_COUNT][ITEM_TEXT_SIZE];
static RaymanPowerupContext sLastContext;
static bool sHasRandoFlags;

const RaymanPowerup* RaymanPowerups_Get(RaymanPowerupId id) {
    assert(id >= 0 && id < RAYMAN_POWERUP_COUNT);
    return &kPowerups[id];
}

static bool IsPorted(const RaymanPowerup* powerup) {
    return powerup->itemKey != NULL;
}

// The save editor took it from this file, overriding the menu-wide grant of non-randomizer files.
static bool IsRemovedFromSave(RaymanPowerupId id) {
    return sHasRandoFlags && sApi->GetRandoFlag(sLabels[id].removedFlag);
}

bool RaymanPowerups_IsOwned(RaymanPowerupId id) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);

    if (!IsPorted(powerup)) {
        return false;
    }
    if (sApi->IsCustomItemOwned(powerup->itemKey)) {
        return true;
    }
    if (IS_RANDO || powerup->ownedCvar == NULL || IsRemovedFromSave(id)) {
        return false;
    }
    return CVarGetInteger(powerup->ownedCvar, powerup->isOwnedByDefault) != 0;
}

bool RaymanPowerups_IsOwnable(RaymanPowerupId id) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);

    return IsPorted(powerup) && powerup->kind != RAYMAN_POWERUP_PROGRESSIVE && id != RAYMAN_POWERUP_LIFE_UPGRADE;
}

void RaymanPowerups_SetOwned(RaymanPowerupId id, bool isOwned) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);

    assert(RaymanPowerups_IsOwnable(id));
    if (powerup->ownedCvar != NULL && sHasRandoFlags) {
        sApi->SetRandoFlag(sLabels[id].removedFlag, !isOwned);
    }
    if (!isOwned) {
        sApi->SetCustomItemOwned(powerup->itemKey, false);
        return;
    }
    if (!RaymanPowerups_IsOwned(id)) {
        sApi->SetCustomItemOwned(powerup->itemKey, true);
    }
}

void RaymanPowerups_SetPoolGate(RaymanPowerupId id, SOHCustomItemRandomizer* logic) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);

    logic->poolCount = 0;
    logic->poolCountOption = powerup->poolOption;
    logic->poolModeOption = (powerup->poolGateOption != NULL) ? powerup->poolGateOption : POOL_MASTER_OPTION;
    logic->poolModeValue = 1;
}

static bool IsDispatched(const RaymanPowerup* powerup) {
    return IsPorted(powerup) && powerup->activate != NULL;
}

static RaymanPowerupButton GetButtonChoice(const RaymanPowerup* powerup) {
    const int32_t choice = CVarGetInteger(powerup->buttonCvar, powerup->slot);

    return (choice >= 0 && choice <= RAYMAN_BUTTON_NONE) ? (RaymanPowerupButton)choice : powerup->slot;
}

static uint16_t GetButton(const RaymanPowerup* powerup) {
    return kButtons[GetButtonChoice(powerup)];
}

RaymanPowerupButton RaymanPowerups_GetButtonChoice(RaymanPowerupId id) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);

    return IsDispatched(powerup) ? GetButtonChoice(powerup) : RAYMAN_BUTTON_NONE;
}

bool RaymanPowerups_IsButtonHeld(RaymanPowerupId id, const Input* input) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);

    return IsDispatched(powerup) && (input->cur.button & GetButton(powerup)) != 0;
}

bool RaymanPowerups_HasButton(RaymanPowerupId id) {
    return IsDispatched(RaymanPowerups_Get(id));
}

void RaymanPowerups_SetButtonChoice(RaymanPowerupId id, RaymanPowerupButton choice) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);

    assert(IsDispatched(powerup) && choice >= 0 && choice <= RAYMAN_BUTTON_NONE);
    CVarSetInteger(powerup->buttonCvar, choice);
    CVarSave();
}

// The play and player are fresh; only Rayman's state is the last update's.
bool RaymanPowerups_CanActivate(RaymanPowerupId id) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);
    RaymanPowerupContext context = sLastContext;

    if (powerup->canActivate == NULL) {
        return true;
    }
    if (gPlayState == NULL) {
        return false;
    }
    context.play = gPlayState;
    context.player = GET_PLAYER(gPlayState);
    return powerup->canActivate(&context);
}

uint16_t RaymanPowerups_GetReservedButtons(void) {
    uint16_t buttons = DPAD_BUTTONS;

    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        if (IsDispatched(&kPowerups[id])) {
            buttons |= GetButton(&kPowerups[id]);
        }
    }
    return buttons;
}

void RaymanPowerups_Update(const RaymanPowerupContext* context) {
    Input* input = &context->play->state.input[0];
    uint16_t usedButtons = 0;

    sLastContext = *context;
    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        const RaymanPowerup* powerup = &kPowerups[id];
        const uint16_t button = IsDispatched(powerup) ? GetButton(powerup) : 0;

        if (!(input->press.button & button) || (usedButtons & button)) {
            continue;
        }

        const bool isOwned = RaymanPowerups_IsOwned(id);
        const bool hasActed = isOwned && powerup->activate(context);

        RaymanEnemyTrace_Log(context->play, "POWERUP %s button %04X owned %d acted %d", powerup->key, button, isOwned,
                             hasActed);
        if (hasActed) {
            usedButtons |= button;
        }
    }
    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        if (kPowerups[id].watch != NULL && RaymanPowerups_IsOwned(id)) {
            kPowerups[id].watch(context);
        }
    }
    // The minimap reads L from the raw input after Rayman, so a power-up on L must not also toggle it.
    if (RaymanPowerups_GetReservedButtons() & BTN_L) {
        input->press.button &= ~BTN_L;
    }
}

static void FormatItemText(RaymanPowerupId id) {
    const char* rest = sItemTextTemplates[id];
    const RaymanPowerupButton button = GetButtonChoice(&kPowerups[id]);
    char* text = sItemTexts[id];
    size_t length = 0;
    const char* placeholder;

    while ((placeholder = strstr(rest, BUTTON_PLACEHOLDER)) != NULL) {
        length += snprintf(text + length, ITEM_TEXT_SIZE - length, "%.*s%s", (int)(placeholder - rest), rest,
                           kButtonTextNames[button]);
        assert(length < ITEM_TEXT_SIZE);
        rest = placeholder + strlen(BUTTON_PLACEHOLDER);
    }
    length += snprintf(text + length, ITEM_TEXT_SIZE - length, "%s%s", rest,
                       (button == RAYMAN_BUTTON_NONE) ? kNoButtonPage : "");
    assert(length < ITEM_TEXT_SIZE);
}

const char* RaymanPowerups_SetItemText(RaymanPowerupId id, const char* textTemplate) {
    assert(IsDispatched(RaymanPowerups_Get(id)));
    sItemTextTemplates[id] = textTemplate;
    FormatItemText(id);
    return sItemTexts[id];
}

static bool PaintIcon(const RaymanPowerup* powerup) {
    const RaymanPowerupIcon* source = &powerup->icon;
    uint8_t* icon = (source->resource != NULL) ? ResourceGetDataByName(source->resource) : NULL;

    if (icon == NULL || !RaymanRom_IsLoaded() || ResourceGetTexSizeByName(source->resource) < ICON_BYTES) {
        return false;
    }
    if (source->paint != NULL) {
        return source->paint(icon);
    }
    return RaymanModel_PaintMaterialIcon(source->material, source->frame, source->isQuarter, icon);
}

// The player may have moved the power-up to another button since the text was registered.
static void UpdateItemText(RaymanPowerupId id) {
    if (sItemTextTemplates[id] == NULL) {
        return;
    }
    FormatItemText(id);
    Z64Items_UpdateText(sApi, kPowerups[id].itemKey, SOH_ITEM_TEXT_GET_ITEM, sItemTexts[id]);
}

static void PrepareTextbox(Actor* actor, PlayState* play, GetItemEntry* entry, const char** key) {
    if (*key == NULL) {
        return;
    }
    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        if (!IsPorted(&kPowerups[id]) || strcmp(*key, kPowerups[id].itemKey) != 0) {
            continue;
        }
        UpdateItemText(id);
        if (RaymanRom_LoadOnce()) {
            PaintIcon(&kPowerups[id]);
        }
    }
}

// Trackers, the pause screen and the menu show the icons too, so they are painted as soon as the ROM is in.
static void PaintIconsOnce(void) {
    static bool sArePainted = false;

    if (sArePainted || !RaymanRom_IsLoaded()) {
        return;
    }
    sArePainted = true;
    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        PaintIcon(&kPowerups[id]);
    }
}

const uint8_t* RaymanPowerups_GetIcon(RaymanPowerupId id) {
    const char* resource = RaymanPowerups_Get(id)->icon.resource;

    PaintIconsOnce();
    if (resource == NULL || !RaymanRom_IsLoaded()) {
        return NULL;
    }
    return ResourceGetDataByName(resource);
}

static void RegisterPoolOption(const char* key, const char* label, const char* tooltip, uint8_t maxCopies) {
    SOHModRandoOption option = { sizeof(SOHModRandoOption) };

    option.key = key;
    option.label = label;
    option.tooltip = tooltip;
    option.values = (maxCopies > 1) ? kCopyLabels : kOffOn;
    option.valueCount = maxCopies + 1;
    option.defaultValue = maxCopies;
    option.widget = SOH_MOD_RANDO_WIDGET_COMBOBOX;
    option.flags = SOH_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU;
    sApi->RegisterRandoOption(&option);
}

_Static_assert(ARRAY_COUNT(kCopyLabels) > RAYMAN_LIFE_MAX_UPGRADES, "a label for every count of copies");

static void RegisterPoolOptions(void) {
    RegisterPoolOption(POOL_MASTER_OPTION, "Rayman power-ups in item pool", MASTER_TOOLTIP, 1);
    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        if (IsPorted(&kPowerups[id])) {
            RegisterPoolOption(kPowerups[id].poolOption, sLabels[id].pool, sLabels[id].poolTooltip,
                               kPowerups[id].maxPoolCopies);
        }
    }
}

static const char* GetPoolEffect(const RaymanPowerup* powerup) {
    if (powerup->kind == RAYMAN_POWERUP_PROGRESSIVE) {
        return kFistPoolEffect;
    }
    return (powerup->ownedCvar != NULL) ? kPowerupPoolEffect : kExtraPoolEffect;
}

static void WriteLabels(void) {
    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        const RaymanPowerup* powerup = &kPowerups[id];
        PowerupLabels* labels = &sLabels[id];

        snprintf(labels->pool, LABEL_SIZE, "%s in pool", powerup->name);
        snprintf(labels->poolCvar, LABEL_SIZE, RANDO_OPTION_CVAR_PREFIX "%s",
                 (powerup->poolOption != NULL) ? powerup->poolOption : powerup->key);
        snprintf(labels->removedFlag, LABEL_SIZE, REMOVED_FLAG_PREFIX "%s", powerup->key);
        snprintf(labels->poolTooltip, TOOLTIP_SIZE, "%s\n\n%s", powerup->summary, GetPoolEffect(powerup));
    }
}

void RaymanPowerups_Register(const SOHModApi* api) {
    sApi = api;
    WriteLabels();
    if (SOH_MOD_API_HAS(api, RegisterRandoOption)) {
        RegisterPoolOptions();
    }
    sHasRandoFlags = SOH_MOD_API_HAS(api, SetRandoFlag);
    for (int32_t id = 0; sHasRandoFlags && id < RAYMAN_POWERUP_COUNT; id++) {
        api->RegisterRandoFlag(sLabels[id].removedFlag);
    }
    SOH_REGISTER_HOOK(api, OnResolveCustomGetItem, PrepareTextbox);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, PaintIconsOnce);
    RaymanLifeUpgrade_Register(api);
}

// The host's widgets cannot be greyed out, so the one that hangs on Rayman's own life draws itself.
static void DrawLifeUpgradePool(void) {
    const PowerupLabels* labels = &sLabels[RAYMAN_POWERUP_LIFE_UPGRADE];
    const RaymanPowerup* powerup = &kPowerups[RAYMAN_POWERUP_LIFE_UPGRADE];
    int32_t copies = CVarGetInteger(labels->poolCvar, powerup->maxPoolCopies);

    ModUI_BeginDisabled(CVarGetInteger(RANDO_OPTION_CVAR_PREFIX RAYMAN_LIFE_OPTION, 0) == 0);
    ModUI_TextWrapped(labels->pool);
    ModUI_SetNextItemWidth(-1.0f);
    if (ModUI_Combo("##life_upgrades", &copies, kCopyLabels, powerup->maxPoolCopies + 1)) {
        CVarSetInteger(labels->poolCvar, copies);
        CVarSave();
    }
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip(labels->poolTooltip);
    }
    ModUI_EndDisabled();
}

static void RegisterLifeUpgradeWidget(const SOHModApi* api) {
    SOHModMenuWidget widget =
        RaymanMenu_MakeWidget(RAYMAN_MENU_RANDOMIZER, SOH_MOD_MENU_CUSTOM, "rayman_form.life_upgrade_pool");

    widget.onChange = DrawLifeUpgradePool;
    api->RegisterMenuWidget(&widget);
}

static void RegisterPoolWidget(const SOHModApi* api, RaymanPowerupId id) {
    const RaymanPowerup* powerup = &kPowerups[id];
    const uint8_t maxCopies = powerup->maxPoolCopies;
    SOHModMenuWidget widget = RaymanMenu_MakeWidget(RAYMAN_MENU_RANDOMIZER, SOH_MOD_MENU_CHECKBOX, sLabels[id].pool);

    widget.cvar = sLabels[id].poolCvar;
    widget.defaultInt = powerup->maxPoolCopies;
    widget.tooltip = sLabels[id].poolTooltip;
    if (maxCopies > 1) {
        widget.type = SOH_MOD_MENU_COMBOBOX;
        widget.values = kCopyLabels;
        widget.valueCount = maxCopies + 1;
    }
    api->RegisterMenuWidget(&widget);
}

void RaymanPowerups_RegisterMenu(const SOHModApi* api) {
    SOHModMenuWidget master =
        RaymanMenu_MakeWidget(RAYMAN_MENU_RANDOMIZER, SOH_MOD_MENU_CHECKBOX, "Rayman power-ups in item pool");

    master.cvar = RANDO_OPTION_CVAR_PREFIX POOL_MASTER_OPTION;
    master.defaultInt = 1;
    master.tooltip = MASTER_TOOLTIP;
    api->RegisterMenuWidget(&master);
    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        if (IsPorted(&kPowerups[id]) && id != RAYMAN_POWERUP_LIFE_UPGRADE) {
            RegisterPoolWidget(api, id);
        }
    }
    RaymanLife_RegisterMenu(api);
    RegisterLifeUpgradeWidget(api);
}
