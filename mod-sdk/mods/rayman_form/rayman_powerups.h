// Rayman 2's power-ups (rayman2-spike/out/powerups/catalog.md): who owns each one, its randomizer item and pool
// options, its icon painted from the player's ROM, and the one place the active ones are called from their buttons.
#ifndef RAYMAN_POWERUPS_H
#define RAYMAN_POWERUPS_H

#include "rayman_host.h"

#define RAYMAN_FIST_ITEM_KEY "rayman_form.progressive_fist"
#define RAYMAN_SUPER_HELICOPTER_ITEM_KEY "rayman_form.item.super_helicopter"
#define RAYMAN_SHELL_ITEM_KEY "rayman_form.item.shell"
#define RAYMAN_SHELL_OWNED_CVAR "gMods.RaymanForm.Powerup.Shell"
// Blank icons shipped with the mod; their texels are painted from the player's ROM.
#define RAYMAN_SHELL_ICON_RESOURCE "textures/rayman_form/gRaymanShellIconTex"
#define RAYMAN_SUPER_HELICOPTER_ICON_RESOURCE "textures/rayman_form/gRaymanSuperHelicopterIconTex"
#define RAYMAN_PURPLE_LUM_ITEM_KEY "rayman_form.item.purple_lum"
#define RAYMAN_WALL_CLIMB_ITEM_KEY "rayman_form.item.wall_climb"
#define RAYMAN_CEILING_HANG_ITEM_KEY "rayman_form.item.ceiling_hang"
#define RAYMAN_PURPLE_LUM_ICON_RESOURCE "textures/rayman_form/gRaymanPurpleLumIconTex"
#define RAYMAN_WALL_CLIMB_ICON_RESOURCE "textures/rayman_form/gRaymanWallClimbIconTex"
#define RAYMAN_CEILING_HANG_ICON_RESOURCE "textures/rayman_form/gRaymanCeilingHangIconTex"
#define RAYMAN_LIFE_UPGRADE_ITEM_KEY "rayman_form.item.life_upgrade"
#define RAYMAN_LIFE_UPGRADE_ICON_RESOURCE "textures/rayman_form/gRaymanLifeUpgradeIconTex"

typedef enum RaymanPowerupId {
    RAYMAN_POWERUP_FIST,
    RAYMAN_POWERUP_SUPER_HELICOPTER,
    RAYMAN_POWERUP_SHELL,
    RAYMAN_POWERUP_POWDER_KEG,
    RAYMAN_POWERUP_PLUM,
    RAYMAN_POWERUP_SLIDE,
    RAYMAN_POWERUP_PURPLE_LUM,
    RAYMAN_POWERUP_WALL_CLIMB,
    RAYMAN_POWERUP_CEILING_HANG,
    RAYMAN_POWERUP_LIFE_UPGRADE,
    RAYMAN_POWERUP_COUNT,
} RaymanPowerupId;

typedef enum RaymanPowerupKind {
    RAYMAN_POWERUP_PASSIVE,
    RAYMAN_POWERUP_ACTIVE,
    RAYMAN_POWERUP_CONTEXTUAL,
    RAYMAN_POWERUP_PROGRESSIVE,
} RaymanPowerupKind;

// The buttons an active power-up can sit on; the first six keep the indices the old "Shell Button" option saved.
typedef enum RaymanPowerupButton {
    RAYMAN_BUTTON_C_DOWN,
    RAYMAN_BUTTON_C_LEFT,
    RAYMAN_BUTTON_C_RIGHT,
    RAYMAN_BUTTON_C_UP,
    RAYMAN_BUTTON_D_DOWN,
    RAYMAN_BUTTON_L,
    RAYMAN_BUTTON_D_UP,
    RAYMAN_BUTTON_D_LEFT,
    RAYMAN_BUTTON_D_RIGHT,
    RAYMAN_BUTTON_COUNT,
    RAYMAN_BUTTON_NONE = RAYMAN_BUTTON_COUNT,
} RaymanPowerupButton;

typedef struct RaymanPowerupContext {
    PlayState* play;
    Player* player;
    bool isOnGround;
    bool isAirborne;
} RaymanPowerupContext;

typedef bool (*RaymanPowerupActivateFunc)(const RaymanPowerupContext* context);
typedef bool (*RaymanPowerupPaintFunc)(uint8_t* icon);

typedef struct RaymanPowerupIcon {
    // A fix visual material (catalogue icon table), or RAYMAN_NO_INDEX when `paint` draws the icon.
    uint16_t material;
    uint16_t frame;
    // Lum and fist sprites store one quarter, centred on its top-right corner; mirrored on X and Y it is whole.
    bool isQuarter;
    RaymanPowerupPaintFunc paint;
    const char* resource;
} RaymanPowerupIcon;

typedef struct RaymanPowerup {
    const char* key;
    const char* name;
    // What it is and does, opening its randomizer option's tooltip.
    const char* summary;
    RaymanPowerupKind kind;
    RaymanPowerupButton slot;
    RaymanPowerupIcon icon;
    // The randomizer item, whose owned flag the save keeps; NULL until the power-up is ported.
    const char* itemKey;
    // Grants the power-up in every non-randomizer file unless the save editor took it from one; NULL when another
    // option decides (the fist's tier).
    const char* ownedCvar;
    bool isOwnedByDefault;
    const char* poolOption;
    uint8_t maxPoolCopies;
    // The option that must be on for it to be in the pool; NULL for the power-ups' own switch.
    const char* poolGateOption;
    const char* buttonCvar;
    RaymanPowerupActivateFunc activate;
    // Called every frame Rayman controls himself while the power-up is owned: contextual ones look for their target.
    RaymanPowerupActivateFunc watch;
    // Whether its button would act now, without acting; the HUD grays the icon out otherwise. NULL: always.
    RaymanPowerupActivateFunc canActivate;
} RaymanPowerup;

// Indexed by RaymanPowerupButton, RAYMAN_BUTTON_NONE included.
extern const char* const kRaymanButtonNames[RAYMAN_BUTTON_COUNT + 1];

void RaymanPowerups_Register(const SOHModApi* api);
// The randomizer column's pool options.
void RaymanPowerups_RegisterMenu(const SOHModApi* api);
const RaymanPowerup* RaymanPowerups_Get(RaymanPowerupId id);
// For one-copy power-ups: the received item in a randomizer save; elsewhere the item, or the menu-wide grant unless
// the save editor took it from this file.
bool RaymanPowerups_IsOwned(RaymanPowerupId id);
// Whether the save editor can give and take it: not the progressive fist nor the consumable life upgrade.
bool RaymanPowerups_IsOwnable(RaymanPowerupId id);
// Gives or takes the power-up in the loaded save.
void RaymanPowerups_SetOwned(RaymanPowerupId id, bool isOwned);
// The RAYMAN_ICON_SIZE square RGBA32 icon painted from the ROM, or NULL until the ROM is in.
const uint8_t* RaymanPowerups_GetIcon(RaymanPowerupId id);
void RaymanPowerups_SetPoolGate(RaymanPowerupId id, SOHCustomItemRandomizer* logic);
// Every button the power-ups read, the whole D-pad included; Link must not use them while Rayman is out.
uint16_t RaymanPowerups_GetReservedButtons(void);
// Calls the owned active power-up on each button pressed this frame. Rayman calls it every frame he controls himself.
void RaymanPowerups_Update(const RaymanPowerupContext* context);
// The button the player chose for an active power-up, or RAYMAN_BUTTON_NONE for the others.
RaymanPowerupButton RaymanPowerups_GetButtonChoice(RaymanPowerupId id);
bool RaymanPowerups_HasButton(RaymanPowerupId id);
bool RaymanPowerups_IsButtonHeld(RaymanPowerupId id, const Input* input);
void RaymanPowerups_SetButtonChoice(RaymanPowerupId id, RaymanPowerupButton choice);
// Asks canActivate with Rayman's state from his last update.
bool RaymanPowerups_CanActivate(RaymanPowerupId id);
// Keeps an active power-up's get-item text, where "{button}" names the button the player bound when the textbox opens.
// Returns the text for the current binding.
const char* RaymanPowerups_SetItemText(RaymanPowerupId id, const char* textTemplate);

#endif
