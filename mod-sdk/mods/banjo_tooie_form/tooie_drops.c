#include "tooie_drops.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <math.h>

#include "tooie_drops_ammo.h"
#include "tooie_drops_note.h"
#include "tooie_drops_statue.h"
#include "tooie_fx.h"
#include "tooie_health.h"
#include "tooie_music.h"
#include "tooie_rom.h"
#include "tooie_swim.h"

// Banjo-Tooie's note, treble clef, honey and egg/feather nest models (ch/nests.c, ch/honey.c ActorData).
#define MODEL_NOTE 0x6EC
#define MODEL_TREBLE_CLEF 0x6ED
#define MODEL_HONEY 0x704
#define MODEL_NEST 0x85C
// Pickup tunes the same actors play through func_800FC660.
#define JINGLE_NOTE 0x1
#define JINGLE_TREBLE_CLEF 0x14
#define JINGLE_HONEY 0x8
// Every drop's foot floats this far over the ground, where a rupee's lower tip is.
#define HOVER_HEIGHT 3.0f
// ch/nests.c turns the note and the clef 540 to 630 degrees a second over a nest that stands still.
#define NOTE_SPIN_DEGREES_PER_SECOND 540.0f
#define HONEY_SPIN_DEGREES_PER_SECOND 120.0f
// The note and clef models start this high above their origin, which is the floor of the nest they sit in.
#define NOTE_FOOT 28.0f
#define TREBLE_CLEF_FOOT 24.0f
#define SPRITE_FRAMES_PER_SECOND 10.0f
#define FULL_TURN_DEGREES 360.0f
// What vanilla's pickup does to the item before it floats up over Link (func_8001DFC8).
#define PICKUP_RISE_FRAMES 15
#define PICKUP_FLOAT_FRAMES 35
#define NEST_ITEM_SCALE 0.2f
#define NEST_ITEM_DROP 4.0f
#define NEST_ITEM_GOLD_FEATHERS 2

typedef enum DropLook {
    DROP_LOOK_NOTE,
    DROP_LOOK_NOTE_NEST,
    DROP_LOOK_TREBLE_CLEF,
    DROP_LOOK_TREBLE_CLEF_NEST,
    DROP_LOOK_HONEY,
    DROP_LOOK_EGG_NEST,
    DROP_LOOK_FEATHER_NEST,
} DropLook;

// A vanilla drop and what Banjo sees, `scale` times Banjo-Tooie's own size (made for Banjo's worlds, where pickups are
// as big as he is). The feather nest shows its gold feathers first.
typedef struct TooieDrop {
    int16_t item00;
    uint8_t gameItem;
    DropLook look;
    float scale;
    int32_t goldFeathers;
} TooieDrop;

static const TooieDrop kTooieDrops[] = {
    { ITEM00_RUPEE_GREEN, ITEM_RUPEE_GREEN, DROP_LOOK_NOTE, 0.5f, 0 },
    { ITEM00_RUPEE_BLUE, ITEM_RUPEE_BLUE, DROP_LOOK_NOTE_NEST, 0.5f, 0 },
    { ITEM00_RUPEE_RED, ITEM_RUPEE_RED, DROP_LOOK_TREBLE_CLEF, 0.35f, 0 },
    { ITEM00_RUPEE_PURPLE, ITEM_RUPEE_PURPLE, DROP_LOOK_TREBLE_CLEF_NEST, 0.5f, 0 },
    { ITEM00_RUPEE_ORANGE, ITEM_RUPEE_GOLD, DROP_LOOK_TREBLE_CLEF_NEST, 0.6f, 0 },
    { ITEM00_HEART, ITEM_HEART, DROP_LOOK_HONEY, 0.3f, 0 },
    { ITEM00_SEEDS, ITEM_SEEDS, DROP_LOOK_EGG_NEST, 0.5f, 0 },
    { ITEM00_ARROWS_SINGLE, ITEM_BOW, DROP_LOOK_EGG_NEST, 0.5f, 0 },
    { ITEM00_ARROWS_SMALL, ITEM_ARROWS_SMALL, DROP_LOOK_EGG_NEST, 0.5f, 0 },
    { ITEM00_ARROWS_MEDIUM, ITEM_ARROWS_MEDIUM, DROP_LOOK_EGG_NEST, 0.5f, 0 },
    { ITEM00_ARROWS_LARGE, ITEM_ARROWS_LARGE, DROP_LOOK_EGG_NEST, 0.5f, 0 },
    { ITEM00_BOMBS_A, ITEM_BOMBS_5, DROP_LOOK_EGG_NEST, 0.5f, 0 },
    { ITEM00_BOMBS_B, ITEM_BOMBS_5, DROP_LOOK_EGG_NEST, 0.5f, 0 },
    { ITEM00_BOMBCHU, ITEM_BOMBCHUS_5, DROP_LOOK_EGG_NEST, 0.5f, 0 },
    { ITEM00_MAGIC_SMALL, ITEM_MAGIC_SMALL, DROP_LOOK_FEATHER_NEST, 0.5f, 0 },
    { ITEM00_MAGIC_LARGE, ITEM_MAGIC_LARGE, DROP_LOOK_FEATHER_NEST, 0.5f, 2 },
};

// What a nest seats, in Banjo-Tooie units: how large a square each sprite fills and how high its middle is.
typedef struct NestFilling {
    float spriteSize;
    float spriteHeight;
} NestFilling;

// The egg model's (0x6EA) billboards and, shortened to stay in proportion, the feather model's (0x6EF) feathers.
static const NestFilling kEggFilling = { 49.0f, 38.0f };
static const NestFilling kFeatherFilling = { 80.0f, 60.0f };

// Where a drop's foot is and how large it is drawn now.
typedef struct DropPlace {
    Vec3f foot;
    float scale;
} DropPlace;

// Where (x, z) the egg model seats its three eggs in the nest, in Banjo-Tooie units.
static const float kNestSlots[][2] = { { 17.0f, 11.0f }, { -16.0f, 0.0f }, { 7.0f, -18.0f } };

static const SOHModApi* sApi;
static ActorFunc sVanillaDraw;

static bool IsDropsOptionOn(void) {
    return CVarGetInteger(TOOIE_DROPS_CVAR, 1) != 0;
}

bool TooieDrops_AreTooieDropsShown(void) {
    return IsDropsOptionOn() && sApi->IsFormActive(TOOIE_FORM_KEY);
}

bool TooieDrops_IsAmmoLimited(void) {
    return IsDropsOptionOn();
}

static const TooieDrop* FindTooieDrop(int16_t item00) {
    for (size_t index = 0; index < ARRAY_COUNT(kTooieDrops); index++) {
        if (kTooieDrops[index].item00 == item00) {
            return &kTooieDrops[index];
        }
    }
    return NULL;
}

static float GetSpinDegrees(PlayState* play, float degreesPerSecond) {
    return fmodf(play->gameplayFrames * Tooie_GetDeltaSeconds() * degreesPerSecond, FULL_TURN_DEGREES);
}

// `modelFoot`: how high above its origin the model starts, taken out so that it stands on the drop's foot.
static void DrawModel(PlayState* play, int32_t modelId, const DropPlace* place, float modelFoot, float yawDegrees) {
    const float rotation[3] = { 0.0f, yawDegrees, 0.0f };
    float position[3];

    Tooie_ToTooieUnits(place->foot, position);
    position[1] -= modelFoot * place->scale;
    TooieFx_DrawModel(play, modelId, position, rotation, place->scale, 1.0f);
}

// Banjo-Tooie has no note outside a nest: its bare model stands in without the Banjo-Kazooie ROM.
static void DrawNote(PlayState* play, const DropPlace* place) {
    if (!TooieDropsNote_Draw(play, place->foot, place->scale)) {
        DrawModel(play, MODEL_NOTE, place, NOTE_FOOT, GetSpinDegrees(play, NOTE_SPIN_DEGREES_PER_SECOND));
    }
}

static void DrawNestWithModel(PlayState* play, const DropPlace* place, int32_t modelId) {
    DrawModel(play, MODEL_NEST, place, 0.0f, 0.0f);
    DrawModel(play, modelId, place, 0.0f, GetSpinDegrees(play, NOTE_SPIN_DEGREES_PER_SECOND));
}

// The nest model holds no eggs or feathers of its own: Banjo-Tooie seats item sprites in it.
static void DrawNestWithSprites(PlayState* play, const DropPlace* place, const NestFilling* filling,
                                const int32_t* sprites) {
    const uint32_t frame = (uint32_t)(play->gameplayFrames * Tooie_GetDeltaSeconds() * SPRITE_FRAMES_PER_SECOND);
    const float spriteScale = filling->spriteSize / BT_SPRITE_UNITS * place->scale;
    float foot[3];

    DrawModel(play, MODEL_NEST, place, 0.0f, 0.0f);
    Tooie_ToTooieUnits(place->foot, foot);
    for (size_t slot = 0; slot < ARRAY_COUNT(kNestSlots); slot++) {
        const float* seat = kNestSlots[slot];
        const float position[3] = { foot[0] + seat[0] * place->scale, foot[1] + filling->spriteHeight * place->scale,
                                    foot[2] + seat[1] * place->scale };

        TooieFx_DrawBillboard(play, sprites[slot], frame + (uint32_t)slot, position, spriteScale, 1.0f);
    }
}

static void DrawEggNest(PlayState* play, const DropPlace* place, int16_t item00) {
    const int32_t sprite = TooieDropsAmmo_GetSprite(TooieDropsAmmo_PickEggs(item00));
    const int32_t sprites[] = { sprite, sprite, sprite };

    DrawNestWithSprites(play, place, &kEggFilling, sprites);
}

static void DrawFeatherNest(PlayState* play, const DropPlace* place, int32_t goldFeathers) {
    int32_t sprites[ARRAY_COUNT(kNestSlots)];

    for (int32_t slot = 0; slot < ARRAY_COUNT(kNestSlots); slot++) {
        const BtItem feather = (slot < goldFeathers) ? BT_ITEM_GOLD_FEATHERS : BT_ITEM_RED_FEATHERS;

        sprites[slot] = TooieDropsAmmo_GetSprite(feather);
    }
    DrawNestWithSprites(play, place, &kFeatherFilling, sprites);
}

// Vanilla drops pop out of pots and grass from nothing up to their size.
static DropPlace FindPlace(const EnItem00* item, const TooieDrop* drop) {
    const Vec3f position = item->actor.world.pos;
    const DropPlace place = { { position.x, position.y + HOVER_HEIGHT, position.z },
                              drop->scale * item->actor.scale.x / item->scale };

    return place;
}

static void DrawTooieDrop(Actor* actor, PlayState* play) {
    const EnItem00* item = (const EnItem00*)actor;
    const TooieDrop* drop = FindTooieDrop(actor->params);

    if (drop == NULL || !TooieDrops_AreTooieDropsShown()) {
        sVanillaDraw(actor, play);
        return;
    }
    // Vanilla blinks a drop about to vanish by skipping frames.
    if (item->unk_156 & item->unk_158) {
        return;
    }

    const DropPlace place = FindPlace(item, drop);

    switch (drop->look) {
        case DROP_LOOK_NOTE:
            DrawNote(play, &place);
            break;
        case DROP_LOOK_NOTE_NEST:
            DrawNestWithModel(play, &place, MODEL_NOTE);
            break;
        case DROP_LOOK_TREBLE_CLEF:
            DrawModel(play, MODEL_TREBLE_CLEF, &place, TREBLE_CLEF_FOOT,
                      GetSpinDegrees(play, NOTE_SPIN_DEGREES_PER_SECOND));
            break;
        case DROP_LOOK_TREBLE_CLEF_NEST:
            DrawNestWithModel(play, &place, MODEL_TREBLE_CLEF);
            break;
        case DROP_LOOK_HONEY:
            DrawModel(play, MODEL_HONEY, &place, 0.0f, GetSpinDegrees(play, HONEY_SPIN_DEGREES_PER_SECOND));
            break;
        case DROP_LOOK_EGG_NEST:
            DrawEggNest(play, &place, actor->params);
            break;
        case DROP_LOOK_FEATHER_NEST:
            DrawFeatherNest(play, &place, drop->goldFeathers);
            break;
        default:
            sVanillaDraw(actor, play);
            break;
    }
}

// Only the game's own drops: randomizer pickups and custom items keep their owner's draw. Each frame's draw asks
// whether Banjo is out, so the rupees a scene placed before the change turn too.
static void DressDrop(void* actorRef) {
    Actor* actor = (Actor*)actorRef;
    const EnItem00* item = (const EnItem00*)actor;

    if (FindTooieDrop(actor->params) == NULL || item->randoCheck != RC_UNKNOWN_CHECK || actor->draw == NULL) {
        return;
    }
    if (sVanillaDraw == NULL) {
        sVanillaDraw = actor->draw;
    }
    if (actor->draw == sVanillaDraw) {
        actor->draw = DrawTooieDrop;
    }
}

static int32_t GiveTooieExtras(const TooieDrop* drop, int16_t item00) {
    switch (drop->look) {
        case DROP_LOOK_NOTE:
        case DROP_LOOK_NOTE_NEST:
            return JINGLE_NOTE;
        case DROP_LOOK_TREBLE_CLEF:
        case DROP_LOOK_TREBLE_CLEF_NEST:
            return JINGLE_TREBLE_CLEF;
        case DROP_LOOK_HONEY:
            return JINGLE_HONEY;
        case DROP_LOOK_EGG_NEST: {
            const BtItem eggs = TooieDropsAmmo_PickEggs(item00);

            TooieDropsAmmo_GiveNest(eggs);
            return TooieDropsAmmo_GetNestJingle(eggs);
        }
        case DROP_LOOK_FEATHER_NEST:
            TooieDropsAmmo_GiveNest(BT_ITEM_RED_FEATHERS);
            if (drop->goldFeathers > 0) {
                TooieDropsAmmo_GiveNest(BT_ITEM_GOLD_FEATHERS);
                return TooieDropsAmmo_GetNestJingle(BT_ITEM_GOLD_FEATHERS);
            }
            return TooieDropsAmmo_GetNestJingle(BT_ITEM_RED_FEATHERS);
        default:
            return JINGLE_NOTE;
    }
}

// Vanilla's pickup (func_8001DFC8) with Banjo-Tooie's tune in place of the rupee and item sounds; the drop then
// floats up over Banjo as vanilla's does.
static void PickUpTooieDrop(EnItem00* item, const TooieDrop* drop) {
    PlayState* play = gPlayState;

    Item_Give(play, drop->gameItem);
    TooieMusic_PlayJingle(GiveTooieExtras(drop, item->actor.params));
    Flags_SetCollectible(play, item->collectibleFlag);
    item->unk_15A = PICKUP_RISE_FRAMES;
    item->unk_154 = PICKUP_FLOAT_FRAMES;
    item->actor.shape.rot.z = 0;
    item->actor.speedXZ = 0.0f;
    item->actor.velocity.y = 0.0f;
    item->actor.gravity = 0.0f;
    Actor_SetScale(&item->actor, item->scale);
    item->getItemId = GI_NONE;
    item->actionFunc = func_8001E5C8;
}

static void GiveAsTooieDrop(bool* should, va_list args) {
    EnItem00* item = va_arg(args, EnItem00*);
    const TooieDrop* drop = FindTooieDrop(item->actor.params);

    if (!*should || drop == NULL || item->actor.draw != DrawTooieDrop || !TooieDrops_AreTooieDropsShown() ||
        gPlayState == NULL) {
        return;
    }
    *should = false;
    PickUpTooieDrop(item, drop);
}

static DropPlace FindNestItemPlace(void) {
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    DropPlace place = { .scale = NEST_ITEM_SCALE };

    Matrix_MultVec3f(&origin, &place.foot);
    place.foot.y -= NEST_ITEM_DROP;
    return place;
}

void TooieDrops_DrawEggNestItem(PlayState* play) {
    const DropPlace place = FindNestItemPlace();

    DrawEggNest(play, &place, ITEM00_SEEDS);
}

void TooieDrops_DrawFeatherNestItem(PlayState* play) {
    const DropPlace place = FindNestItemPlace();

    DrawFeatherNest(play, &place, NEST_ITEM_GOLD_FEATHERS);
}

static void GiveIfOwned(ItemID owned, uint8_t given) {
    if (INV_CONTENT(owned) == owned) {
        Item_Give(gPlayState, given);
    }
}

// Each copy found counts as new again, so the seed can hide many.
void TooieDrops_ReceiveEggNest(const char* key) {
    sApi->SetCustomItemOwned(key, false);
    GiveIfOwned(ITEM_BOW, ITEM_ARROWS_MEDIUM);
    GiveIfOwned(ITEM_SLINGSHOT, ITEM_SEEDS_30);
    if (TooieRom_LoadOnce()) {
        TooieDropsAmmo_GiveNest(TooieDropsAmmo_PickEggs(ITEM00_ARROWS_MEDIUM));
    }
}

void TooieDrops_ReceiveFeatherNest(const char* key) {
    sApi->SetCustomItemOwned(key, false);
    if (gSaveContext.isMagicAcquired) {
        Item_Give(gPlayState, ITEM_MAGIC_LARGE);
    }
    if (TooieRom_LoadOnce()) {
        TooieDropsAmmo_GiveNest(BT_ITEM_RED_FEATHERS);
        TooieDropsAmmo_GiveNest(BT_ITEM_GOLD_FEATHERS);
    }
}

static void FollowAmmoOption(void) {
    TooieDropsAmmo_Follow(TooieDrops_IsAmmoLimited());
}

void TooieDrops_Register(const SOHModApi* api) {
    sApi = api;
    TooieDropsAmmo_Register(api);
    TooieDropsStatue_Register(api);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorInit, ACTOR_EN_ITEM00, DressDrop);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, FollowAmmoOption);
    api->RegisterVB(VB_GIVE_ITEM_FROM_ITEM_00, GiveAsTooieDrop);
}

static void RegisterCheckbox(const SOHModApi* api, const char* section, const char* sidebar, const char* label,
                             const char* cvar, int32_t defaultValue, const char* tooltip) {
    SOHModMenuWidget widget = { sizeof(SOHModMenuWidget) };

    widget.section = section;
    widget.sidebar = sidebar;
    widget.column = 0;
    widget.type = SOH_MOD_MENU_CHECKBOX;
    widget.label = label;
    widget.cvar = cvar;
    widget.defaultInt = defaultValue;
    widget.tooltip = tooltip;
    api->RegisterMenuWidget(&widget);
}

void TooieDrops_RegisterMenu(const SOHModApi* api, const char* section, const char* sidebar) {
    RegisterCheckbox(api, section, sidebar, "Banjo-Tooie Drops", TOOIE_DROPS_CVAR, 1,
                     "While Banjo is out, a rupee of 1 becomes a small music note, 5 a note nest, 20 a treble clef "
                     "and 50 or more a treble clef in a nest. Hearts turn into honey, ammo into egg nests, magic "
                     "into feather nests and fairies into a golden Banjo statue. Each still gives what it gave "
                     "Link; nests also fill Banjo's eggs and feathers, which then run out. The small note is "
                     "Banjo-Kazooie's own if you have its ROM.");
    RegisterCheckbox(api, section, sidebar, "Separate Banjo Health", TOOIE_HEALTH_SEPARATE_CVAR, 0,
                     "Banjo keeps honeycombs of his own, 5 to start and one more for 1, 4, 9, 16 and 25 Empty "
                     "Honeycombs; Link's hearts wait for him. Off: Banjo and Link share the hearts.");
    RegisterCheckbox(api, section, sidebar, "Separate Banjo Swim", TOOIE_SWIM_SEPARATE_CVAR, 0,
                     "Banjo's swimming grows by its own three levels: paddling, diving, then fast swimming with double "
                     "air. Off: Banjo always dives, and Link's golden scale swims fast.");
}
