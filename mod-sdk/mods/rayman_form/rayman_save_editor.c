#include "rayman_save_editor.h"

#include <stdio.h>

#include "rayman_emblem.h"
#include "rayman_fist_tier.h"
#include "rayman_life.h"
#include "rayman_menu.h"
#include "rayman_model.h"
#include "rayman_powerups.h"
#include "rayman_rom.h"

#define ICON_DRAW_SIZE 64.0f
#define TIER_ICON_DRAW_SIZE 48.0f
#define DIMMED_ALPHA_SHARE 0.3f
#define PLACEHOLDER_COLOR 0x80808080u
#define SELECTED_TIER_COLOR 0xFF40C0FFu
#define CONTROLS_SIZE 320
#define ROW_ID_SIZE 32

// Active power-ups read the button name first, then this.
static const char* const kControls[RAYMAN_POWERUP_COUNT] = {
    [RAYMAN_POWERUP_SUPER_HELICOPTER] = " in the air: super helicopter. Hold A to fly up, let go to sink; press it "
                                        "again for the normal helicopter.",
    [RAYMAN_POWERUP_SHELL] = " on the ground: calls up a walking shell. Touch it to ride: the stick steers, B speeds "
                             "up, A jumps off. Rammed into a wall, it blows up like a bomb.",
    [RAYMAN_POWERUP_POWDER_KEG] = ": lifts a powder keg. A throws it up, B ahead; thrown, it blows up like a bomb. "
                                  "Stand still with it and press again to ride it as a rocket.",
    [RAYMAN_POWERUP_PLUM] = ": lifts a plum. It floats on lava and water: stand on it and throw the fist backwards "
                            "to sail.",
    [RAYMAN_POWERUP_SLIDE] = "Always on: slides down steep slopes. Lean with the stick, A jumps.",
    [RAYMAN_POWERUP_PURPLE_LUM] = ": throws a purple lum the way the stick points and zips Rayman toward it, like a "
                                  "Wirebug. Hold it to swing from the lum, A lets go; again in the air zips on. Costs "
                                  "a little magic.",
    [RAYMAN_POWERUP_WALL_CLIMB] = "Always on: walk or jump into vines, fences and ladders to climb them. A jumps off.",
    [RAYMAN_POWERUP_CEILING_HANG] = "Always on: jump or fly up into a ceiling to hang from it. The stick moves, B "
                                    "throws the fist, A lets go.",
    [RAYMAN_POWERUP_LIFE_UPGRADE] = "A freed cage: one more heart for Rayman, and all his health back.",
};

static const char* const kFistTierControls[RAYMAN_FIST_TIER_COUNT] = {
    "B throws the fist; it strikes like the Kokiri Sword.",
    "Hold B two seconds to charge an amber fist three times as strong; it strikes like the Master Sword.",
    "Gold gloves: every fist is three times as strong and strikes like the Biggoron Sword.",
};

static uint32_t PackColor(const uint8_t* texel, float alphaShare) {
    const uint32_t alpha = (uint32_t)(texel[3] * alphaShare);

    return texel[0] | ((uint32_t)texel[1] << 8) | ((uint32_t)texel[2] << 16) | (alpha << 24);
}

static bool IsSameTexel(const uint8_t* first, const uint8_t* second) {
    return memcmp(first, second, 4) == 0;
}

// ModUI cannot show the mod's textures, so the icon's texels are drawn as rectangles, one per run of equal texels.
static void DrawIconAt(float left, float top, float size, const uint8_t* icon, bool isDimmed) {
    const float texelSize = size / RAYMAN_ICON_SIZE;
    const float alphaShare = isDimmed ? DIMMED_ALPHA_SHARE : 1.0f;

    if (icon == NULL) {
        ModUI_DrawRect(left, top, left + size, top + size, PLACEHOLDER_COLOR, 4.0f, 1.0f);
        return;
    }
    for (int32_t row = 0; row < RAYMAN_ICON_SIZE; row++) {
        const uint8_t* line = icon + row * RAYMAN_ICON_SIZE * 4;
        int32_t column = 0;

        while (column < RAYMAN_ICON_SIZE) {
            const uint8_t* texel = line + column * 4;
            int32_t end = column + 1;

            while (end < RAYMAN_ICON_SIZE && IsSameTexel(texel, line + end * 4)) {
                end++;
            }
            if (texel[3] != 0) {
                ModUI_DrawRectFilled(left + column * texelSize, top + row * texelSize, left + end * texelSize,
                                     top + (row + 1) * texelSize, PackColor(texel, alphaShare), 0.0f);
            }
            column = end;
        }
    }
}

static void DrawIcon(const uint8_t* icon, bool isDimmed) {
    float left;
    float top;

    ModUI_GetCursorScreenPosition(&left, &top);
    DrawIconAt(left, top, ICON_DRAW_SIZE, icon, isDimmed);
    ModUI_Dummy(ICON_DRAW_SIZE, ICON_DRAW_SIZE);
}

static void BeginRow(const char* id, const uint8_t* icon, bool isDimmed) {
    ModUI_PushID(id);
    ModUI_Separator();
    DrawIcon(icon, isDimmed);
    ModUI_SameLine(0.0f, -1.0f);
    ModUI_BeginGroup();
}

static void EndRow(void) {
    ModUI_EndGroup();
    ModUI_PopID();
}

static void DrawEmblemRow(bool isSaveLoaded) {
    bool isOwned = isSaveLoaded && RaymanEmblem_IsOwned();

    BeginRow("emblem", RaymanEmblem_GetIcon(), isSaveLoaded && !isOwned);
    if (ModUI_Checkbox("Rayman's Emblem", &isOwned)) {
        RaymanEmblem_SetOwned(isOwned);
    }
    ModUI_TextWrapped("Masks page: set it to a C button and press it on firm ground to become Rayman, again to be "
                      "Link. As Rayman: A jumps, A in the air spins the helicopter, B throws the fist (and talks or "
                      "opens), Z strafes, R dives. His C buttons use every item Link could use at his age (hookshot, "
                      "hammer, spells, bottles, masks, beans, trade items and the rest); A or B puts an item away. "
                      "Swords and shields stay the fist.");
    EndRow();
}

static void DrawTierChoice(RaymanFistTier tier, RaymanFistTier current) {
    float left;
    float top;
    char id[ROW_ID_SIZE];

    snprintf(id, sizeof(id), "tier%d", tier);
    ModUI_GetCursorScreenPosition(&left, &top);
    if (ModUI_InvisibleButton(id, TIER_ICON_DRAW_SIZE, TIER_ICON_DRAW_SIZE, 0) && tier != current) {
        RaymanFistTier_Set(tier);
    }
    if (ModUI_IsItemHovered()) {
        ModUI_SetTooltip(kRaymanFistTierNames[tier - RAYMAN_FIST_TIER_NORMAL]);
    }
    DrawIconAt(left, top, TIER_ICON_DRAW_SIZE, RaymanFistTier_GetIcon(tier), tier != current);
    if (tier == current) {
        ModUI_DrawRect(left - 1.0f, top - 1.0f, left + TIER_ICON_DRAW_SIZE + 1.0f, top + TIER_ICON_DRAW_SIZE + 1.0f,
                       SELECTED_TIER_COLOR, 3.0f, 2.0f);
    }
}

static void DrawFistRow(bool isSaveLoaded) {
    const RaymanFistTier current = isSaveLoaded ? RaymanFistTier_Get() : RAYMAN_FIST_TIER_NORMAL;
    const int32_t index = current - RAYMAN_FIST_TIER_NORMAL;
    char title[ROW_ID_SIZE + 16];

    BeginRow("fist", RaymanFistTier_GetIcon(current), false);
    snprintf(title, sizeof(title), "Fist tier: %s", kRaymanFistTierNames[index]);
    ModUI_Text(title);
    for (RaymanFistTier tier = RAYMAN_FIST_TIER_NORMAL; tier <= RAYMAN_FIST_TIER_GOLDEN; tier++) {
        DrawTierChoice(tier, current);
        if (tier < RAYMAN_FIST_TIER_GOLDEN) {
            ModUI_SameLine(0.0f, -1.0f);
        }
    }
    ModUI_TextWrapped(kFistTierControls[index]);
    EndRow();
}

static void DrawButtonPicker(RaymanPowerupId id) {
    int32_t choice = RaymanPowerups_GetButtonChoice(id);

    ModUI_SetNextItemWidth(-1.0f);
    if (ModUI_Combo("##button", &choice, kRaymanButtonNames, ARRAY_COUNT(kRaymanButtonNames))) {
        RaymanPowerups_SetButtonChoice(id, (RaymanPowerupButton)choice);
    }
}

static void DrawControls(RaymanPowerupId id) {
    char controls[CONTROLS_SIZE];

    if (!RaymanPowerups_HasButton(id)) {
        ModUI_TextWrapped(kControls[id]);
        return;
    }

    const RaymanPowerupButton button = RaymanPowerups_GetButtonChoice(id);

    if (button == RAYMAN_BUTTON_NONE) {
        ModUI_TextWrapped("No button yet: pick one below.");
        return;
    }
    snprintf(controls, sizeof(controls), "%s%s", kRaymanButtonNames[button], kControls[id]);
    ModUI_TextWrapped(controls);
}

static void DrawPowerupRow(RaymanPowerupId id, bool isSaveLoaded) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);
    bool isOwned = isSaveLoaded && RaymanPowerups_IsOwned(id);

    BeginRow(powerup->key, RaymanPowerups_GetIcon(id), isSaveLoaded && !isOwned);
    if (ModUI_Checkbox(powerup->name, &isOwned)) {
        RaymanPowerups_SetOwned(id, isOwned);
    }
    DrawControls(id);
    if (RaymanPowerups_HasButton(id)) {
        DrawButtonPicker(id);
    }
    EndRow();
}

static void DrawLifeUpgradeRow(bool isSaveLoaded) {
    const RaymanPowerup* powerup = RaymanPowerups_Get(RAYMAN_POWERUP_LIFE_UPGRADE);
    const bool isSeparate = isSaveLoaded && RaymanLife_IsSeparate();
    int32_t upgrades = isSeparate ? RaymanLife_GetUpgrades() : 0;

    BeginRow(powerup->key, RaymanPowerups_GetIcon(RAYMAN_POWERUP_LIFE_UPGRADE), isSaveLoaded && upgrades == 0);
    ModUI_TextWrapped(powerup->name);
    ModUI_TextWrapped(isSeparate ? kControls[RAYMAN_POWERUP_LIFE_UPGRADE]
                                 : "Needs \"Rayman has his own life\"; without it Rayman uses Link's hearts.");
    ModUI_BeginDisabled(!isSeparate);
    ModUI_SetNextItemWidth(-1.0f);
    if (ModUI_SliderInt("##upgrades", &upgrades, 0, RAYMAN_LIFE_MAX_UPGRADES)) {
        RaymanLife_SetUpgrades(upgrades);
    }
    ModUI_EndDisabled();
    EndRow();
}

static void DrawNotes(bool isSaveLoaded, bool hasRom) {
    if (!isSaveLoaded) {
        ModUI_TextWrapped("No save loaded: load a file to edit Rayman's upgrades.");
    } else if (IS_RANDO) {
        ModUI_TextWrapped("Randomizer file: ticked means received. Changing them here is a cheat, as in SoH's save "
                          "editor.");
    }
    if (!hasRom) {
        ModUI_TextWrapped("The icons come from your Rayman 2 (USA) N64 ROM in the mods folder.");
    }
}

// The ROM is read on the first look at the page, like anything else that shows Rayman's art.
static void DrawSaveEditor(void) {
    const bool isSaveLoaded = gPlayState != NULL;
    const bool hasRom = RaymanRom_LoadOnce();

    ModUI_SeparatorText("Save Editor");
    DrawNotes(isSaveLoaded, hasRom);
    ModUI_BeginDisabled(!isSaveLoaded);
    DrawEmblemRow(isSaveLoaded);
    DrawFistRow(isSaveLoaded);
    for (RaymanPowerupId id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        if (RaymanPowerups_IsOwnable(id)) {
            DrawPowerupRow(id, isSaveLoaded);
        }
    }
    DrawLifeUpgradeRow(isSaveLoaded);
    ModUI_EndDisabled();
}

void RaymanSaveEditor_RegisterMenu(const SOHModApi* api) {
    SOHModMenuWidget editor =
        RaymanMenu_MakeWidget(RAYMAN_MENU_SAVE_EDITOR, SOH_MOD_MENU_CUSTOM, "rayman_form.save_editor");

    editor.onChange = DrawSaveEditor;
    api->RegisterMenuWidget(&editor);
}
