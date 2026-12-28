#include "tooie_transform.h"

#include <math.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "bk_rom.h"
#include "tooie_character.h"
#include "tooie_unlocks.h"

#define TOOIE_TRANSFORMATION_CVAR "gMods.BanjoTooieForm.Transformation"
// The baby T-Rex left the list at index 8 (layout 2): a choice saved before moves down one past it, and the baby's own
// lands on the daddy.
#define TOOIE_CHOICE_LAYOUT_CVAR "gMods.BanjoTooieForm.TransformationLayout"
#define CHOICE_LAYOUT 2
#define REMOVED_BABY_TREX_CHOICE 8
#define TRANSFORM_PAIR 0x1
#define TRANSFORM_SUBMARINE 0xC
// Banjo's move may not take Humba's message this frame (a jump, a knockback): the request waits this long.
#define REQUEST_PATIENCE_SECONDS 3.0f
// Banjo's own height in game units and Link's collider radius, which the pair keeps.
#define PAIR_HEIGHT 49.0f
#define PAIR_RADIUS 12.0f
// The split-up halves: Banjo alone stands as tall as the pair, Kazooie alone reaches to about his chest.
#define TRANSFORM_BANJO_ALONE 0xA
#define TRANSFORM_KAZOOIE_ALONE 0xB
#define KAZOOIE_ALONE_HEIGHT 36.0f
#define TRANSFORM_STONY 0x8
// Stony stands about Banjo's height in Banjo-Tooie, too tall and wide for the holes Link crawls through; at this
// size his body clears their 24-unit opening.
#define STONY_SIZE_SCALE 0.7f
#define TRANSFORM_DADDY_TREX 0x13
#define DADDY_TREX_SIZE_SCALE 0.4f

typedef struct TransformationChoice {
    const char* label;
    int32_t transformation;
    bool isDragonKazooie;
    TooieUnlockForm unlock;
} TransformationChoice;

// Mumbo's transformations from Banjo-Kazooie come after Humba's: the menu lists them once the player's Banjo-Kazooie
// ROM is in.

static const TransformationChoice kChoices[] = {
    { "None (Banjo-Kazooie)", TRANSFORM_PAIR, false, TOOIE_UNLOCK_FORM_PAIR },
    { "Stony", 0x8, false, TOOIE_UNLOCK_FORM_STONY },
    { "Detonator", 0xF, false, TOOIE_UNLOCK_FORM_DETONATOR },
    { "Money Van", 0x10, false, TOOIE_UNLOCK_FORM_MONEY_VAN },
    { "Snowball", 0x2, false, TOOIE_UNLOCK_FORM_SNOWBALL },
    { "Bee", 0x6, false, TOOIE_UNLOCK_FORM_BEE },
    { "Washing Machine", 0x7, false, TOOIE_UNLOCK_FORM_WASHING_MACHINE },
    { "Submarine", TRANSFORM_SUBMARINE, false, TOOIE_UNLOCK_FORM_SUBMARINE },
    { "Daddy T-Rex", TRANSFORM_DADDY_TREX, false, TOOIE_UNLOCK_FORM_DADDY_TREX },
    { "Dragon Kazooie", TRANSFORM_PAIR, true, TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE },
    { "Mumbo", 0xD, false, TOOIE_UNLOCK_FORM_MUMBO },
    { "Golden Goliath", 0xE, false, TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH },
    { "Termite (Banjo-Kazooie)", BT_TRANSFORM_BK_TERMITE, false, TOOIE_UNLOCK_FORM_BK_TERMITE },
    { "Pumpkin (Banjo-Kazooie)", BT_TRANSFORM_BK_PUMPKIN, false, TOOIE_UNLOCK_FORM_BK_PUMPKIN },
    { "Walrus (Banjo-Kazooie)", BT_TRANSFORM_BK_WALRUS, false, TOOIE_UNLOCK_FORM_BK_WALRUS },
    { "Crocodile (Banjo-Kazooie)", BT_TRANSFORM_BK_CROCODILE, false, TOOIE_UNLOCK_FORM_BK_CROCODILE },
};

#define CHOICE_COUNT ARRAY_COUNT(kChoices)
#define PAIR_CHOICE 0
#define NO_CHOICE (-1)

static const char* sChoiceLabels[CHOICE_COUNT];
static const SOHModApi* sApi;
static int32_t sAppliedChoice = PAIR_CHOICE;
static float sRequestSeconds;
static bool sIsTransforming;
static float sBodyHeight = PAIR_HEIGHT;
static float sBodyRadius = PAIR_RADIUS;

// libbt reads Banjo-Kazooie's forms from the ROM the menu's "Select Banjo-Kazooie ROM" put in the mods folder.
static bool IsBkRomReady(void) {
    uint32_t size = 0;

    if (bt_is_bk_rom_loaded()) {
        return true;
    }
    if (!BkRom_LoadOnce()) {
        return false;
    }

    const uint8_t* rom = BkRom_Get(&size);

    return rom != NULL && bt_load_bk_rom(rom, size);
}

bool TooieTransform_IsBkFormReady(int32_t choice) {
    const int32_t transformation = kChoices[choice].transformation;

    return transformation < BT_TRANSFORM_BK_TERMITE ||
           (IsBkRomReady() && bt_is_transformation_available(transformation));
}

static bool IsChoiceAvailable(int32_t choice) {
    return TooieUnlocks_IsFormUnlocked(kChoices[choice].unlock) && TooieTransform_IsBkFormReady(choice);
}

int32_t TooieTransform_FindChoice(TooieUnlockForm form) {
    for (int32_t choice = 0; choice < (int32_t)CHOICE_COUNT; choice++) {
        if (kChoices[choice].unlock == form) {
            return choice;
        }
    }
    return NO_CHOICE;
}

static int32_t ReadRequestedChoice(void) {
    const int32_t choice = CVarGetInteger(TOOIE_TRANSFORMATION_CVAR, PAIR_CHOICE);

    return (choice >= 0 && choice < (int32_t)CHOICE_COUNT && IsChoiceAvailable(choice)) ? choice : PAIR_CHOICE;
}

static void ShowChoice(int32_t choice) {
    CVarSetInteger(TOOIE_TRANSFORMATION_CVAR, choice);
}

static bool IsLinkInWater(PlayState* play, const Player* player) {
    WaterBox* waterBox = NULL;
    float surface = 0.0f;

    return WaterBox_GetSurface1(play, &play->colCtx, player->actor.world.pos.x, player->actor.world.pos.z, &surface,
                                &waterBox) &&
           player->actor.world.pos.y < surface;
}

// Humba makes the submarine only in Jolly Roger's Lagoon, under water; in Hyrule it needs water to dive in too.
static bool CanTakeChoice(PlayState* play, const Player* player, int32_t choice) {
    return IsChoiceAvailable(choice) &&
           (kChoices[choice].transformation != TRANSFORM_SUBMARINE || IsLinkInWater(play, player));
}

static void RefuseRequest(const char* reason) {
    sApi->Log(reason);
    ShowChoice(sAppliedChoice);
    sRequestSeconds = 0.0f;
}

bool TooieTransform_IsInstant(void) {
    return CVarGetInteger(TOOIE_INSTANT_TRANSFORM_CVAR, 0) != 0;
}

// Instant: the form takes at once; otherwise libbt plays Humba's (or Mumbo's) sequence first.
static void StartChoice(BtBanjo* banjo, int32_t choice) {
    const bool isInstant = TooieTransform_IsInstant();
    const int32_t transformation = kChoices[choice].transformation;

    bt_set_dragon_kazooie(kChoices[choice].isDragonKazooie);
    const bool hasStarted =
        isInstant ? bt_banjo_set_transformation(banjo, transformation) : bt_banjo_transform(banjo, transformation);

    if (hasStarted) {
        sAppliedChoice = choice;
        sIsTransforming = !isInstant;
        sRequestSeconds = 0.0f;
        return;
    }
    bt_set_dragon_kazooie(kChoices[sAppliedChoice].isDragonKazooie);
    sRequestSeconds += Tooie_GetDeltaSeconds();
    if (sRequestSeconds > REQUEST_PATIENCE_SECONDS) {
        RefuseRequest("Banjo-Tooie: Humba's magic could not reach Banjo in the middle of that move");
    }
}

// A fresh Banjo (a new scene, a respawn) takes the form at once; a submarine washed ashore turns back.
static void RestoreChoice(PlayState* play, Player* player, BtBanjo* banjo) {
    if (!CanTakeChoice(play, player, sAppliedChoice)) {
        sAppliedChoice = PAIR_CHOICE;
        ShowChoice(PAIR_CHOICE);
    }
    bt_set_dragon_kazooie(kChoices[sAppliedChoice].isDragonKazooie);
    if (kChoices[sAppliedChoice].transformation != TRANSFORM_PAIR) {
        bt_banjo_set_transformation(banjo, kChoices[sAppliedChoice].transformation);
    }
    sIsTransforming = false;
}

void TooieTransform_Apply(PlayState* play, Player* player, BtBanjo* banjo, bool isFreshBanjo) {
    if (isFreshBanjo) {
        RestoreChoice(play, player, banjo);
        return;
    }

    const int32_t requested = ReadRequestedChoice();

    if (sIsTransforming || requested == sAppliedChoice) {
        sRequestSeconds = 0.0f;
        return;
    }
    if (!CanTakeChoice(play, player, requested)) {
        RefuseRequest("Banjo-Tooie: the submarine needs water; dive into a lake or river first");
        return;
    }
    StartChoice(banjo, requested);
}

// -1 for forms the menu does not offer: the split-up halves, first person, Clockwork Kazooie.
static int32_t FindChoiceOf(int32_t transformation) {
    for (int32_t choice = 0; choice < (int32_t)CHOICE_COUNT; choice++) {
        if (kChoices[choice].transformation == transformation && !kChoices[choice].isDragonKazooie) {
            return choice;
        }
    }
    return NO_CHOICE;
}

// The harmless body spheres outline the form: its top over the feet and its widest sphere. While a move hurts with
// them the last outline stays.
static void MeasureBody(const BtPlayerState* state, const BtHitSphere* spheres, uint32_t count) {
    float top = 0.0f;
    float radius = 0.0f;

    for (uint32_t index = 0; index < count; index++) {
        if (spheres[index].hitType != BT_HIT_NONE) {
            continue;
        }
        top = fmaxf(top, spheres[index].position[1] + spheres[index].radius - state->position[1]);
        radius = fmaxf(radius, spheres[index].radius);
    }
    switch (state->transformation) {
        case TRANSFORM_PAIR:
        case TRANSFORM_BANJO_ALONE:
            sBodyHeight = PAIR_HEIGHT;
            sBodyRadius = PAIR_RADIUS;
            return;
        case TRANSFORM_KAZOOIE_ALONE:
            sBodyHeight = KAZOOIE_ALONE_HEIGHT;
            sBodyRadius = PAIR_RADIUS;
            return;
        default:
            break;
    }
    if (top <= 0.0f) {
        return;
    }
    sBodyHeight = top * TOOIE_GAME_UNITS_PER_BT_UNIT;
    sBodyRadius = radius * TOOIE_GAME_UNITS_PER_BT_UNIT;
}

void TooieTransform_Follow(const BtBanjo* banjo, const BtPlayerState* state, const BtHitSphere* spheres,
                           uint32_t count) {
    MeasureBody(state, spheres, count);
    if (sIsTransforming) {
        sIsTransforming = bt_banjo_is_transforming(banjo);
        return;
    }
    const int32_t worn = FindChoiceOf(state->transformation);

    if (worn != NO_CHOICE && state->transformation != kChoices[sAppliedChoice].transformation) {
        sAppliedChoice = worn;
        bt_set_dragon_kazooie(false);
        ShowChoice(sAppliedChoice);
    }
}

typedef struct FormSize {
    int32_t transformation;
    float scale;
} FormSize;

static const FormSize kFormSizes[] = {
    { TRANSFORM_STONY, STONY_SIZE_SCALE },
    // BK's termite stands 37 game units tall: at 0.6 it is 22, under the crawlspaces' 24-unit opening.
    { BT_TRANSFORM_BK_TERMITE, 0.6f },
    // BK's pumpkin stands 32 game units tall with its stem: at 0.7 it is 22, under the same opening.
    { BT_TRANSFORM_BK_PUMPKIN, 0.7f },
    { BT_TRANSFORM_BK_WALRUS, 1.0f },
    { BT_TRANSFORM_BK_CROCODILE, 1.0f },
    // Tooie's daddy stands 216 game units tall, more than four Banjos: at 0.4 it is 86, under twice his height.
    { TRANSFORM_DADDY_TREX, DADDY_TREX_SIZE_SCALE },
};

float TooieTransform_GetSizeScale(int32_t transformation) {
    for (size_t index = 0; index < ARRAY_COUNT(kFormSizes); index++) {
        if (kFormSizes[index].transformation == transformation) {
            return kFormSizes[index].scale;
        }
    }
    return 1.0f;
}

float TooieTransform_GetBodyHeight(void) {
    return sBodyHeight;
}

float TooieTransform_GetBodyScale(void) {
    return sBodyHeight / PAIR_HEIGHT;
}

float TooieTransform_GetBodyRadius(void) {
    return sBodyRadius;
}

bool TooieTransform_IsTransforming(void) {
    return sIsTransforming;
}

void TooieTransform_Request(int32_t choice) {
    ShowChoice(choice);
}

void TooieTransform_KeepPair(void) {
    sAppliedChoice = PAIR_CHOICE;
    sIsTransforming = false;
    if (ReadRequestedChoice() != PAIR_CHOICE) {
        RefuseRequest("Banjo-Tooie: Humba Wumba only transforms Banjo and Kazooie together");
    }
}

int32_t TooieTransform_GetChoice(void) {
    return sAppliedChoice;
}

int32_t TooieTransform_GetRequestedChoice(void) {
    return ReadRequestedChoice();
}

// The combo lists the choices available now; its rows map back to kChoices.
static int32_t ListAvailableChoices(int32_t* outChoices, const char** outLabels) {
    int32_t count = 0;

    for (int32_t choice = 0; choice < (int32_t)CHOICE_COUNT; choice++) {
        if (IsChoiceAvailable(choice)) {
            outChoices[count] = choice;
            outLabels[count] = sChoiceLabels[choice];
            count++;
        }
    }
    return count;
}

static void DrawTransformationMenu(void) {
    const bool isLocked = TooieCharacter_IsAlone();
    const int32_t requested = ReadRequestedChoice();
    int32_t choices[CHOICE_COUNT];
    const char* labels[CHOICE_COUNT];
    const int32_t count = ListAvailableChoices(choices, labels);
    int32_t row = 0;

    for (int32_t index = 0; index < count; index++) {
        row = (choices[index] == requested) ? index : row;
    }
    ModUI_BeginDisabled(isLocked);
    ModUI_Text("Transformation");
    if (ModUI_Combo("##Transformation", &row, labels, count)) {
        ShowChoice(choices[row]);
        CVarSave();
    }
    ModUI_EndDisabled();
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip(isLocked ? "Humba Wumba only transforms the pair: set Character to Banjo & Kazooie first."
                                  : "Humba Wumba turns Banjo into one of her transformations, sparkles and all, or "
                                    "back into the pair. The submarine needs water to dive in; Golden Goliath turns "
                                    "back when its time runs out. With your Banjo-Kazooie ROM, Mumbo's termite, "
                                    "pumpkin, walrus and crocodile join the list.");
    }
}

static void MigrateChoiceLayout(void) {
    const int32_t choice = CVarGetInteger(TOOIE_TRANSFORMATION_CVAR, PAIR_CHOICE);

    if (CVarGetInteger(TOOIE_CHOICE_LAYOUT_CVAR, 0) >= CHOICE_LAYOUT) {
        return;
    }
    if (choice > REMOVED_BABY_TREX_CHOICE) {
        CVarSetInteger(TOOIE_TRANSFORMATION_CVAR, choice - 1);
    }
    CVarSetInteger(TOOIE_CHOICE_LAYOUT_CVAR, CHOICE_LAYOUT);
}

void TooieTransform_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    sApi = api;
    MigrateChoiceLayout();
    for (uint32_t choice = 0; choice < CHOICE_COUNT; choice++) {
        sChoiceLabels[choice] = kChoices[choice].label;
    }
    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = 0;
    widget.type = SOH_MOD_MENU_CUSTOM;
    widget.label = "Transformation";
    widget.onChange = DrawTransformationMenu;
    api->RegisterMenuWidget(&widget);
}
