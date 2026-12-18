// The Mods > Rayman page: randomizer options, a save editor for Rayman's upgrades, and the settings, side by side.
#ifndef RAYMAN_MENU_H
#define RAYMAN_MENU_H

#include "rayman_host.h"

#define RAYMAN_MENU_SECTION "Mods"
#define RAYMAN_MENU_SIDEBAR "Rayman"
#define RAYMAN_MENU_PAGE_CVAR "gMods.Menu.Page"

typedef enum RaymanMenuColumn {
    RAYMAN_MENU_RANDOMIZER,
    RAYMAN_MENU_SAVE_EDITOR,
    RAYMAN_MENU_CONFIG,
    RAYMAN_MENU_COLUMN_COUNT,
} RaymanMenuColumn;

static inline SOHModMenuWidget RaymanMenu_MakeWidget(RaymanMenuColumn column, SOHModMenuWidgetType type,
                                                     const char* label) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    widget.section = RAYMAN_MENU_SECTION;
    widget.sidebar = RAYMAN_MENU_SIDEBAR;
    widget.column = (uint8_t)column;
    widget.type = type;
    widget.label = label;
    return widget;
}

void RaymanMenu_Register(const SOHModApi* api);

#endif
