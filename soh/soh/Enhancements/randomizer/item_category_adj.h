#pragma once

#include "../item-tables/ItemTableTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

// Container Style Matches Contents classes, numbered as 2Ship's S2HContainerStyle so one mod palette fits both.
// Mods read them through the "rando.container_style" service.
typedef enum {
    CONTAINER_STYLE_NONE,
    CONTAINER_STYLE_JUNK,
    CONTAINER_STYLE_LESSER,
    CONTAINER_STYLE_MAJOR,
    CONTAINER_STYLE_HEALTH,
    CONTAINER_STYLE_SMALL_KEY,
    CONTAINER_STYLE_BOSS_KEY,
    CONTAINER_STYLE_TOKEN,
    CONTAINER_STYLE_MASK,
    CONTAINER_STYLE_STRAY_FAIRY,
    CONTAINER_STYLE_SOUL,
} ContainerStyle;

// The container part VB_DRAW_CONTAINER_STYLE asks about, numbered as in 2Ship so one mod set fits both games.
// A marker part is a vanilla model; a mod's display list for it replaces the host's halo or sparkles.
typedef enum {
    CONTAINER_PART_CHEST_BODY,
    CONTAINER_PART_CHEST_LID,
    CONTAINER_PART_LARGE_CRATE,
    CONTAINER_PART_SMALL_CRATE,
    CONTAINER_PART_POT,
    CONTAINER_PART_GRASS,
    CONTAINER_PART_BUSH,
    CONTAINER_PART_SMALL_ROCK,
    CONTAINER_PART_SILVER_BOULDER,
    CONTAINER_PART_BRONZE_BOULDER,
    CONTAINER_PART_BOMB_BOULDER,
    CONTAINER_PART_ICICLE_MARKER,
    CONTAINER_PART_RED_ICE_MARKER,
    CONTAINER_PART_SIGN_MARKER,
    CONTAINER_PART_TREE_MARKER,
    CONTAINER_PART_BARREL,
    CONTAINER_PART_SNOWBALL_MARKER,
    CONTAINER_PART_BEEHIVE_MARKER,
    CONTAINER_PART_BUSH_LEAVES,
} ContainerPart;

struct Actor;
union Gfx;

typedef struct {
    uint32_t structSize;
    uint8_t part;
    uint8_t style;
    // The contents' container set (SOHCustomItemRandomizer.containerSet), NULL when they declare none.
    const char* set;
    // The host's display list for the part, NULL for a marker part. A mod that turns the result false puts its own.
    union Gfx* displayList;
} ContainerStyleDraw;

GetItemCategory Randomizer_AdjustItemCategory(GetItemEntry item);
ContainerStyle Randomizer_GetContainerStyle(GetItemEntry item);
// The style the item has in any save, before the player's inventory downgrades it.
ContainerStyle Randomizer_GetBaseContainerStyle(GetItemEntry item);
bool Randomizer_IsContainerStyleShown(void);
// The display list to draw the part with: hostDisplayList, or the one a mod puts in its place.
union Gfx* Randomizer_GetContainerPartDL(struct Actor* actor, ContainerPart part, GetItemEntry item,
                                         union Gfx* hostDisplayList);
// For a marker part: true when a mod drew it in its own style, so the host skips its halo or sparkles.
bool Randomizer_DrawModContainerMarker(struct Actor* actor, ContainerPart part, GetItemEntry item);

#ifdef __cplusplus
}
#endif
