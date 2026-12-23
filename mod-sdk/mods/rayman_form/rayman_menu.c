#include "rayman_menu.h"

#include "rayman_emblem.h"
#include "rayman_enemy_base.h"
#include "rayman_music.h"
#include "rayman_powerups.h"
#include "rayman_rocket_ride.h"
#include "rayman_rom.h"
#include "rayman_save_editor.h"
#include "rayman_super_helicopter.h"

static void DrawRandomizerHeading(void) {
    ModUI_SeparatorText("Randomizer");
}

static void DrawConfigHeading(void) {
    ModUI_SeparatorText("Config");
}

static void DrawHeightLimitsHeading(void) {
    ModUI_SeparatorText("Height Limits");
}

// The id finds the callback, so it must be unique among every mod's widgets.
static void AddHeading(const SOHModApi* api, RaymanMenuColumn column, const char* id, SOHModMenuCallback draw) {
    SOHModMenuWidget heading = RaymanMenu_MakeWidget(column, SOH_MOD_MENU_CUSTOM, id);

    heading.onChange = draw;
    api->RegisterMenuWidget(&heading);
}

void RaymanMenu_Register(const SOHModApi* api) {
    api->RegisterMenuSidebar(RAYMAN_MENU_SECTION, RAYMAN_MENU_SIDEBAR, RAYMAN_MENU_PAGE_CVAR, RAYMAN_MENU_COLUMN_COUNT);
    AddHeading(api, RAYMAN_MENU_RANDOMIZER, "rayman_form.heading.randomizer", DrawRandomizerHeading);
    RaymanEmblem_RegisterMenu(api);
    RaymanPowerups_RegisterMenu(api);
    RaymanSaveEditor_RegisterMenu(api);
    AddHeading(api, RAYMAN_MENU_CONFIG, "rayman_form.heading.config", DrawConfigHeading);
    RaymanRom_RegisterMenu(api);
    RaymanMusic_RegisterMenu(api);
    RaymanEnemyBase_RegisterMenu(api);
    AddHeading(api, RAYMAN_MENU_CONFIG, "rayman_form.heading.height_limits", DrawHeightLimitsHeading);
    RaymanSuperHelicopter_RegisterMenu(api);
    RaymanRocketRide_RegisterMenu(api);
}
