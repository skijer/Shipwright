// The wolf's skills as randomizer items, each on a button the player picks and read straight from the pad, as the
// rayman_form mod reads its power-ups; Link never sees those buttons while he is the wolf.
#ifndef WOLF_SKILLS_H
#define WOLF_SKILLS_H

#include "wolf_internal.h"

#define WOLF_MENU_SECTION "Mods"
#define WOLF_MENU_SIDEBAR "Wolf Link"
#define WOLF_MENU_PAGE_CVAR "gMods.Menu.Page"

#ifdef S2H_MOD
#define WOLF_DPAD_ITEMS_CVAR "gEnhancements.Dpad.DpadEquips"
#define WOLF_FIRST_DPAD_SLOT 5
#else
#define WOLF_DPAD_ITEMS_CVAR "gEnhancements.DpadEquips"
#define WOLF_FIRST_DPAD_SLOT 4
#endif

typedef enum {
    WOLF_MENU_RANDOMIZER,
    WOLF_MENU_CONFIG,
    WOLF_MENU_SAVE_EDITOR,
    WOLF_MENU_COLUMN_COUNT,
} WolfMenuColumn;

typedef enum {
    WOLF_SKILL_SENSES,
    WOLF_SKILL_DIG,
    WOLF_SKILL_HOWL,
    WOLF_SKILL_HANG_BITE,
    WOLF_SKILL_MIDNA_CHARGE,
    WOLF_SKILL_COUNT,
} WolfSkill;

typedef enum {
    WOLF_BUTTON_C_DOWN,
    WOLF_BUTTON_C_LEFT,
    WOLF_BUTTON_C_RIGHT,
    WOLF_BUTTON_C_UP,
    WOLF_BUTTON_D_DOWN,
    WOLF_BUTTON_L,
    WOLF_BUTTON_D_UP,
    WOLF_BUTTON_D_LEFT,
    WOLF_BUTTON_D_RIGHT,
    WOLF_BUTTON_COUNT,
    WOLF_BUTTON_NONE = WOLF_BUTTON_COUNT,
} WolfButton;

// The ModApi item button a skill or the detransform sits on (B, the C buttons, then the D-pad from
// WOLF_FIRST_DPAD_SLOT), -1 for C-Up and L, and the icon the HUD draws there.
typedef struct {
    s8 slot;
    const char* icon;
    bool isUsable;
} WolfButtonBinding;

SOHModMenuWidget MakeWolfMenuWidget(WolfMenuColumn column, SOHModMenuWidgetType type, const char* label);
void InitWolfSkills(void);
void RegisterWolfSkillPoolMenu(void);
void RegisterWolfSkillButtonMenu(void);
bool IsWolfSkillOwned(WolfSkill skill);
// The save editor's switch: owned sets the skill's item, not owned also overrides the Shadow Crystal's grant.
void SetWolfSkillOwned(WolfSkill skill, bool isOwned);
const char* GetWolfSkillName(WolfSkill skill);
const char* GetWolfSkillSummary(WolfSkill skill);
// The icon's resource path, without the __OTR__ prefix.
const char* GetWolfSkillIconPath(WolfSkill skill);
bool HasWolfSkillButton(WolfSkill skill);
WolfButton GetWolfSkillButton(WolfSkill skill);
void SetWolfSkillButton(WolfSkill skill, WolfButton button);
extern const char* const kWolfButtonNames[WOLF_BUTTON_COUNT + 1];
void RegisterWolfSaveEditor(void);
// Owned, on a button the Shadow Crystal does not sit on, and that button pressed this frame.
bool WasWolfSkillPressed(PlayState* play, WolfSkill skill);
// Every button the HUD draws an icon on, at most one per skill plus the detransform; returns how many.
s32 GetWolfButtonBindings(PlayState* play, WolfButtonBinding* bindings, s32 capacity);
void InitWolfSkillsHud(void);

// wolf_link.c: the Shadow Crystal's own checks, shared with the detransform button.
bool CanUseShadowCrystal(Player* player, PlayState* play);
void UseShadowCrystal(PlayState* play, Player* player);

#endif
