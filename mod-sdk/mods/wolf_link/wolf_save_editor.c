// The Wolf Link page's save editor: what this file owns of the wolf, with the skills' buttons, as rayman_form's.
#include "wolf_skills.h"

#include <libultraship/bridge/resourcebridge.h>

#define ICON_DRAW_SIZE 48.0f
#define DIMMED_ALPHA_SHARE 0.3f
#define PLACEHOLDER_COLOR 0x80808080u
#define CRYSTAL_ICON_PATH "textures/icon_item_custom/gItemIconShadowCrystalTex"

static u32 PackColor(const u8* texel, f32 alphaShare) {
    u32 alpha = (u32)(texel[3] * alphaShare);
    return texel[0] | ((u32)texel[1] << 8) | ((u32)texel[2] << 16) | (alpha << 24);
}

// ModUI cannot show the mod's textures, so the icon's RGBA32 texels are drawn as rectangles, one per run.
static void DrawIconAt(f32 left, f32 top, const char* path, bool isDimmed) {
    const u8* pixels = ResourceGetDataByName(path);
    u16 width = ResourceGetTexWidthByName(path);
    u16 height = ResourceGetTexHeightByName(path);
    if (pixels == NULL || width == 0 || height == 0 || ResourceGetTexSizeByName(path) < (size_t)width * height * 4) {
        ModUI_DrawRect(left, top, left + ICON_DRAW_SIZE, top + ICON_DRAW_SIZE, PLACEHOLDER_COLOR, 4.0f, 1.0f);
        return;
    }
    f32 texelWidth = ICON_DRAW_SIZE / width;
    f32 texelHeight = ICON_DRAW_SIZE / height;
    f32 alphaShare = isDimmed ? DIMMED_ALPHA_SHARE : 1.0f;
    for (s32 row = 0; row < height; row++) {
        const u8* line = pixels + row * width * 4;
        s32 column = 0;
        while (column < width) {
            const u8* texel = line + column * 4;
            s32 end = column + 1;
            while (end < width && memcmp(texel, line + end * 4, 4) == 0) {
                end++;
            }
            if (texel[3] != 0) {
                ModUI_DrawRectFilled(left + column * texelWidth, top + row * texelHeight, left + end * texelWidth,
                                     top + (row + 1) * texelHeight, PackColor(texel, alphaShare), 0.0f);
            }
            column = end;
        }
    }
}

static void BeginRow(const char* id, const char* iconPath, bool isDimmed) {
    f32 left;
    f32 top;
    ModUI_PushID(id);
    ModUI_Separator();
    ModUI_GetCursorScreenPosition(&left, &top);
    DrawIconAt(left, top, iconPath, isDimmed);
    ModUI_Dummy(ICON_DRAW_SIZE, ICON_DRAW_SIZE);
    ModUI_SameLine(0.0f, -1.0f);
    ModUI_BeginGroup();
}

static void EndRow(void) {
    ModUI_EndGroup();
    ModUI_PopID();
}

static void DrawCrystalRow(bool isSaveLoaded) {
    bool isOwned = isSaveLoaded && gApi->IsCustomItemOwned(WOLF_CRYSTAL_KEY);
    BeginRow("crystal", CRYSTAL_ICON_PATH, isSaveLoaded && !isOwned);
    if (ModUI_Checkbox("Shadow Crystal", &isOwned)) {
        gApi->SetCustomItemOwned(WOLF_CRYSTAL_KEY, isOwned);
    }
    ModUI_TextWrapped("Turns Link into the wolf, or calls the wolf as a partner (see Config). Outside the "
                      "randomizer it also brings every wolf skill.");
    EndRow();
}

static void DrawButtonPicker(WolfSkill skill) {
    int32_t choice = GetWolfSkillButton(skill);
    ModUI_SetNextItemWidth(-1.0f);
    if (ModUI_Combo("##button", &choice, kWolfButtonNames, WOLF_BUTTON_COUNT + 1)) {
        SetWolfSkillButton(skill, (WolfButton)choice);
    }
}

static void DrawSkillRow(WolfSkill skill, bool isSaveLoaded) {
    bool isOwned = isSaveLoaded && IsWolfSkillOwned(skill);
    BeginRow(GetWolfSkillName(skill), GetWolfSkillIconPath(skill), isSaveLoaded && !isOwned);
    if (ModUI_Checkbox(GetWolfSkillName(skill), &isOwned)) {
        SetWolfSkillOwned(skill, isOwned);
    }
    ModUI_TextWrapped(GetWolfSkillSummary(skill));
    if (HasWolfSkillButton(skill)) {
        DrawButtonPicker(skill);
    }
    EndRow();
}

static void DrawNotes(bool isSaveLoaded) {
    if (!isSaveLoaded) {
        ModUI_TextWrapped("No save loaded: load a file to edit the wolf.");
    } else if (WOLF_IS_RANDO) {
        ModUI_TextWrapped("Randomizer file: ticked means received. Changing them here is a cheat, as in SoH's save "
                          "editor.");
    }
}

static void DrawSaveEditor(void) {
    bool isSaveLoaded = gPlayState != NULL;
    ModUI_SeparatorText("Save Editor");
    DrawNotes(isSaveLoaded);
    ModUI_BeginDisabled(!isSaveLoaded);
    DrawCrystalRow(isSaveLoaded);
    for (s32 skill = 0; skill < WOLF_SKILL_COUNT; skill++) {
        DrawSkillRow((WolfSkill)skill, isSaveLoaded);
    }
    ModUI_EndDisabled();
}

void RegisterWolfSaveEditor(void) {
    SOHModMenuWidget editor = MakeWolfMenuWidget(WOLF_MENU_SAVE_EDITOR, SOH_MOD_MENU_CUSTOM, "wolf_link.save_editor");
    editor.onChange = DrawSaveEditor;
    gApi->RegisterMenuWidget(&editor);
}
