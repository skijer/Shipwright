#include "mario_powers.h"

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_gear.h"
#include "mario_item.h"
#include "mario_models.h"
#include "mario_rando.h"
#include "mario_render.h"
#include "mario_story.h"
#include "z64items.h"

#define GEAR_GET_ITEM_SCALE 1.0f
#define PUMP_GET_ITEM_DROP (-28.0f)

typedef struct MarioPower {
    const char* key;
    const char* shuffleOption;
    const char* iconTexture;
    const char* nameTexture;
    const char* textbox;
    void (*drawGetItem)(PlayState* play, MARIO_GET_ITEM_ENTRY* entry);
} MarioPower;

// SM64 animation ids of the get-item figures, as the decomp's mario_animation_ids.h names them.
#define FIGURE_ANIM_WING_CAP_FLY 0x2A
#define FIGURE_ANIM_FIRST_PUNCH 0x67
#define FIGURE_ANIM_CROUCHING 0x98
#define FIGURE_ANIM_IDLE_HEAD_LEFT 0xC3

// Each power's get-item is a small Mario showing it.
#define POWER_FIGURE(name, animation, capFlag)                             \
    static void Draw##name(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) { \
        MarioBody_DrawFigure(play, animation, capFlag);                    \
    }

// A cap's get-item is SM64's own box of it; a Mario wearing the cap stands in while the ROM is missing.
#define CAP_BOX(name, animation, capFlag, model)                           \
    static void Draw##name(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) { \
        if (!MarioModels_DrawGetItem(play, model)) {                       \
            MarioBody_DrawFigure(play, animation, capFlag);                \
        }                                                                  \
    }

CAP_BOX(WingCap, FIGURE_ANIM_WING_CAP_FLY, SM64_MARIO_WING_CAP, MARIO_MODEL_WING_CAP_BOX)
CAP_BOX(MetalCap, FIGURE_ANIM_IDLE_HEAD_LEFT, SM64_MARIO_METAL_CAP, MARIO_MODEL_METAL_CAP_BOX)
CAP_BOX(VanishCap, FIGURE_ANIM_IDLE_HEAD_LEFT, SM64_MARIO_VANISH_CAP, MARIO_MODEL_VANISH_CAP_BOX)
POWER_FIGURE(Punch, FIGURE_ANIM_FIRST_PUNCH, 0)
POWER_FIGURE(Crouch, FIGURE_ANIM_CROUCHING, 0)

static void DrawShell(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) {
    MarioModels_DrawGetItem(play, MARIO_MODEL_SHELL);
}

static void DrawGear(PlayState* play, MarioMesh* mesh, float height) {
    static const uint8_t kWhite[3] = { 255, 255, 255 };

    Matrix_Push();
    Matrix_Scale(GEAR_GET_ITEM_SCALE, GEAR_GET_ITEM_SCALE, GEAR_GET_ITEM_SCALE, MTXMODE_APPLY);
    Matrix_Translate(0.0f, height, 0.0f, MTXMODE_APPLY);
    MarioMesh_Draw(play, mesh, kWhite, 255);
    Matrix_Pop();
}

static void DrawPump(PlayState* play, MarioNozzle nozzle) {
    static const uint8_t kWhite[3] = { 255, 255, 255 };

    Matrix_Push();
    Matrix_Translate(0.0f, PUMP_GET_ITEM_DROP, 0.0f, MTXMODE_APPLY);
    MarioGear_DrawPump(play, &(MarioPumpLook){ nozzle, 1.0f }, kWhite);
    Matrix_Pop();
}

#define PUMP(name, nozzle)                                                 \
    static void Draw##name(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) { \
        DrawPump(play, nozzle);                                            \
    }

PUMP(Squirt, MARIO_NOZZLE_SQUIRT)
PUMP(Hover, MARIO_NOZZLE_HOVER)
PUMP(Rocket, MARIO_NOZZLE_ROCKET)
PUMP(Turbo, MARIO_NOZZLE_TURBO)

static void DrawGoldFlower(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) {
    static const uint8_t kWhite[3] = { 255, 255, 255 };

    MarioRender_DrawGoldMesh(play, MarioGear_GetGoldFlower(), kWhite);
    DrawGear(play, MarioGear_GetFlowerEyes(), 0.0f);
}

static void DrawCloudFlower(PlayState* play, MARIO_GET_ITEM_ENTRY* entry) {
    DrawGear(play, MarioGear_GetCloudFlower(), 0.0f);
}

// The renderer takes an odd address for an N64 segment, so every path is aligned.
#define TEXTURE_PATHS(name, icon)                                                                                    \
    static const ALIGN_ASSET(2) char s##name##Icon[] = "__OTR__textures/icon_item_custom/gItemIconMario" icon "Tex"; \
    static const ALIGN_ASSET(2) char s##name##Name[] = "__OTR__textures/item_name_custom/gMario" #name "NameTex";

TEXTURE_PATHS(Shell, "Shell")
TEXTURE_PATHS(WingCap, "WingCap")
TEXTURE_PATHS(MetalCap, "MetalCap")
TEXTURE_PATHS(VanishCap, "VanishCap")
TEXTURE_PATHS(Squirt, "Squirt")
TEXTURE_PATHS(Hover, "Hover")
TEXTURE_PATHS(Rocket, "Rocket")
TEXTURE_PATHS(Turbo, "Turbo")
TEXTURE_PATHS(FireFlower, "FireFlower")
TEXTURE_PATHS(IceFlower, "IceFlower")
TEXTURE_PATHS(GoldFlower, "GoldFlower")
TEXTURE_PATHS(CloudFlower, "CloudFlower")
TEXTURE_PATHS(Punch, "Mask")
TEXTURE_PATHS(Crouch, "Mask")

static const MarioPower kPowers[] = {
    { MARIO_SHELL_KEY, MARIO_SHUFFLE_ITEMS, sShellIcon, sShellName,
      "You got the %rGreen Shell%w!^In SM64 Style, D-Pad Up rides it on&land and swims with it.", DrawShell },
    { MARIO_WING_CAP_KEY, MARIO_SHUFFLE_ITEMS, sWingCapIcon, sWingCapName,
      "You got the %rWing Cap%w!^In SM64 Style, D-Pad Left wears it.&Triple jump to soar.", DrawWingCap },
    { MARIO_METAL_CAP_KEY, MARIO_SHUFFLE_ITEMS, sMetalCapIcon, sMetalCapName,
      "You got the %rMetal Cap%w!^In SM64 Style, D-Pad Down turns you&to unbreakable metal.", DrawMetalCap },
    { MARIO_VANISH_CAP_KEY, MARIO_SHUFFLE_ITEMS, sVanishCapIcon, sVanishCapName,
      "You got the %rVanish Cap%w!^In SM64 Style, D-Pad Right fades you&through walls.", DrawVanishCap },
    { MARIO_SQUIRT_KEY, MARIO_SHUFFLE_ITEMS, sSquirtIcon, sSquirtName,
      "You got the %rSquirt Nozzle%w!^In Sunshine Style, D-Pad Up wears it.&Hold R to aim and spray.", DrawSquirt },
    { MARIO_HOVER_KEY, MARIO_SHUFFLE_ITEMS, sHoverIcon, sHoverName,
      "You got the %rHover Nozzle%w!^In Sunshine Style, D-Pad Left wears it.&Hold R to float.", DrawHover },
    { MARIO_ROCKET_KEY, MARIO_SHUFFLE_ITEMS, sRocketIcon, sRocketName,
      "You got the %rRocket Nozzle%w!^In Sunshine Style, D-Pad Right wears it.&Hold R to blast off.", DrawRocket },
    { MARIO_TURBO_KEY, MARIO_SHUFFLE_ITEMS, sTurboIcon, sTurboName,
      "You got the %rTurbo Nozzle%w!^In Sunshine Style, D-Pad Down wears it.&Hold R to dash.", DrawTurbo },
    { MARIO_FIRE_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, sFireFlowerIcon, sFireFlowerName,
      "You got the %rFire Flower%w!^In Galaxy Style, D-Pad Right wears it:&%y" MARIO_GLYPH_B
      "%w punches throw fireballs.",
      NULL },
    { MARIO_ICE_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, sIceFlowerIcon, sIceFlowerName,
      "You got the %rIce Flower%w!^In Galaxy Style, D-Pad Left wears it:&%y" MARIO_GLYPH_B
      "%w punches throw ice balls.",
      NULL },
    { MARIO_GOLD_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, sGoldFlowerIcon, sGoldFlowerName,
      "You got the %rGolden Flower%w!^In Galaxy Style, D-Pad Down wears it:&%y" MARIO_GLYPH_B
      "%w punches throw balls of light.",
      DrawGoldFlower },
    { MARIO_CLOUD_FLOWER_KEY, MARIO_SHUFFLE_ITEMS, sCloudFlowerIcon, sCloudFlowerName,
      "You got the %rWhite Flower%w!^In Galaxy Style, D-Pad Up wears it:&spin in the air to make clouds.",
      DrawCloudFlower },
    { MARIO_PUNCH_KEY, MARIO_SHUFFLE_PUNCH, sPunchIcon, sPunchName,
      "You learned to %rPunch%w!^As Mario, press %y" MARIO_GLYPH_B "%w to punch, kick&and dive at your foes.",
      DrawPunch },
    { MARIO_CROUCH_KEY, MARIO_SHUFFLE_CROUCH, sCrouchIcon, sCrouchName,
      "You learned to %rCrouch%w!^As Mario, hold %y" MARIO_GLYPH_Z "%w to crouch, long&jump and ground pound.",
      DrawCrouch },
};

static const SOHModApi* sApi;
static SOHCustomItemRandomizer sPowerLogic[ARRAY_COUNT(kPowers)];

// None goes on a button or a page: his modes hold them.
static void RegisterPower(const MarioPower* power, SOHCustomItemRandomizer* logic) {
    SOHCustomItemDefinition item = Z64Items_Define(power->key, power->iconTexture, power->nameTexture);

    logic->structSize = sizeof(*logic);
    logic->type = SOH_CUSTOM_ITEM_TYPE_ITEM;
    logic->poolCount = 1;
    logic->logicKey = power->key;
    logic->hintKey = power->key;
    logic->progressionGroup = "";
    logic->poolModeOption = power->shuffleOption;
    logic->poolModeValue = 1;
    item.presentationFlags = MARIO_ITEM_HIDE_FROM_PAUSE;
    Z64Items_SetTextbox(&item, power->textbox);
    item.getItemEntry.drawFunc = power->drawGetItem;
    Z64Items_SetLogic(&item, logic);
    Z64Items_Register(sApi, &item);
}

void MarioPowers_Register(const SOHModApi* api) {
    sApi = api;
    for (int32_t index = 0; index < ARRAY_COUNT(kPowers); index++) {
        RegisterPower(&kPowers[index], &sPowerLogic[index]);
    }
}

static bool ComesWithMask(const MarioPower* power) {
    return !MarioStory_IsLinked(power->key) && !MarioRando_IsShuffled(power->shuffleOption);
}

void MarioPowers_GrantWithMask(void) {
    if (!sApi->IsCustomItemOwned(MARIO_MASK_KEY)) {
        return;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kPowers); index++) {
        const MarioPower* power = &kPowers[index];

        if (ComesWithMask(power) && !sApi->IsCustomItemOwned(power->key)) {
            sApi->SetCustomItemOwned(power->key, true);
        }
    }
}

bool MarioPowers_CanPunch(void) {
    return sApi->IsCustomItemOwned(MARIO_PUNCH_KEY);
}

bool MarioPowers_CanCrouch(void) {
    return sApi->IsCustomItemOwned(MARIO_CROUCH_KEY);
}
