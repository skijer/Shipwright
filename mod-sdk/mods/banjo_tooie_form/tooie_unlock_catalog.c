#include "tooie_unlock_catalog.h"

#include <assert.h>
#include <stdio.h>

// The drops module's switches for Banjo's own health and swimming.
#define SEPARATE_HEALTH_CVAR "gMods.BanjoTooieForm.SeparateHealth"
#define SEPARATE_SWIM_CVAR "gMods.BanjoTooieForm.SeparateSwim"

// HUD portraits and icons in the Banjo-Tooie ROM's sprite assets.
#define SPRITE_PAIR 0xB50
#define SPRITE_BANJO 0xB89
#define SPRITE_KAZOOIE 0xB8B
#define SPRITE_DRAGON_KAZOOIE 0xB54
#define SPRITE_MUMBO 0xBD9
#define SPRITE_SNOWBALL 0xBFF
#define SPRITE_BEE 0xC05
#define SPRITE_WASHING_MACHINE 0xC00
#define SPRITE_STONY 0xC04
#define SPRITE_SUBMARINE 0xC03
#define SPRITE_GOLDEN_GOLIATH 0xB9E
#define SPRITE_DETONATOR 0xC02
#define SPRITE_MONEY_VAN 0xC01
#define SPRITE_TREX 0xC09
#define SPRITE_CHEATO_PAGE 0xBE7
#define SPRITE_HONEYCOMB 0xB4D
#define SPRITE_AIR_BUBBLE 0x9DA
#define SPRITE_RED_FEATHER 0xB4A
#define SPRITE_GOLD_FEATHER 0xB4B
#define SPRITE_BLUE_EGG 0xB81
#define SPRITE_FIRE_EGG 0xB83
#define SPRITE_GRENADE_EGG 0xB84
#define SPRITE_ICE_EGG 0xB82
#define SPRITE_CLOCKWORK_EGG 0xB85
// The Glowbo has no sprite of its own: its icon and get-item model come from its 3D model.
#define SPRITE_GLOWBO TOOIE_NO_SPRITE

#define FORM_TEXT(name, who) "You got %r" name "%w!&" who "^Pick it on the Equipment page."
#define MOVE_TEXT(name, what) "You learned %r" name "%w!&" what

static const TooieUnlockEntry kForms[TOOIE_UNLOCK_FORM_COUNT] = {
    [TOOIE_UNLOCK_FORM_PAIR] = { .name = "Banjo & Kazooie",
                                 .spriteId = SPRITE_PAIR,
                                 .category = TOOIE_CATEGORY_CHARACTERS,
                                 .storyItem = "Kokiri Sword" },
    [TOOIE_UNLOCK_FORM_BANJO] = { "banjo_tooie_form.character.banjo", "Banjo", SPRITE_BANJO, TOOIE_CATEGORY_CHARACTERS,
                                  TOOIE_UNLOCK_CURRENCY_NONE, 0, FORM_TEXT("Banjo", "Banjo can now play alone.") },
    [TOOIE_UNLOCK_FORM_KAZOOIE] = { "banjo_tooie_form.character.kazooie", "Kazooie", SPRITE_KAZOOIE,
                                    TOOIE_CATEGORY_CHARACTERS, TOOIE_UNLOCK_CURRENCY_NONE, 0,
                                    FORM_TEXT("Kazooie", "Kazooie can now play alone."), "Fairy Bow" },
    [TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE] = { "banjo_tooie_form.character.dragon_kazooie", "Dragon Kazooie",
                                           SPRITE_DRAGON_KAZOOIE, TOOIE_CATEGORY_CHARACTERS,
                                           TOOIE_UNLOCK_CURRENCY_GLOWBO, 2,
                                           FORM_TEXT("Dragon Kazooie", "Kazooie breathes fire now.") },
    [TOOIE_UNLOCK_FORM_MUMBO] = { "banjo_tooie_form.character.mumbo", "Mumbo", SPRITE_MUMBO, TOOIE_CATEGORY_CHARACTERS,
                                  TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN, 2,
                                  FORM_TEXT("Mumbo Jumbo", "Mumbo joins in, and his pads&cast Golden Goliath."),
                                  "Claim Check" },
    [TOOIE_UNLOCK_FORM_STONY] = { "banjo_tooie_form.form.stony", "Stony", SPRITE_STONY, TOOIE_CATEGORY_HUMBA_FORMS,
                                  TOOIE_UNLOCK_CURRENCY_GLOWBO, 1,
                                  FORM_TEXT("Stony", "Humba Wumba can turn you&into a Stony.") },
    [TOOIE_UNLOCK_FORM_DETONATOR] = { "banjo_tooie_form.form.detonator", "Detonator", SPRITE_DETONATOR,
                                      TOOIE_CATEGORY_HUMBA_FORMS, TOOIE_UNLOCK_CURRENCY_GLOWBO, 1,
                                      FORM_TEXT("Detonator", "Humba Wumba can turn you&into a Detonator.") },
    [TOOIE_UNLOCK_FORM_MONEY_VAN] = { "banjo_tooie_form.form.money_van", "Money Van", SPRITE_MONEY_VAN,
                                      TOOIE_CATEGORY_HUMBA_FORMS, TOOIE_UNLOCK_CURRENCY_GLOWBO, 1,
                                      FORM_TEXT("Money Van", "Humba Wumba can turn you&into a Money Van.") },
    [TOOIE_UNLOCK_FORM_SNOWBALL] = { "banjo_tooie_form.form.snowball", "Snowball", SPRITE_SNOWBALL,
                                     TOOIE_CATEGORY_HUMBA_FORMS, TOOIE_UNLOCK_CURRENCY_GLOWBO, 1,
                                     FORM_TEXT("Snowball", "Humba Wumba can turn you&into a Snowball.") },
    [TOOIE_UNLOCK_FORM_BEE] = { "banjo_tooie_form.form.bee", "Bee", SPRITE_BEE, TOOIE_CATEGORY_HUMBA_FORMS,
                                TOOIE_UNLOCK_CURRENCY_GLOWBO, 1,
                                FORM_TEXT("Bee", "Humba Wumba can turn you&into a Bee.") },
    [TOOIE_UNLOCK_FORM_WASHING_MACHINE] = { "banjo_tooie_form.form.washing_machine", "Washing Machine",
                                            SPRITE_WASHING_MACHINE, TOOIE_CATEGORY_HUMBA_FORMS,
                                            TOOIE_UNLOCK_CURRENCY_GLOWBO, 1,
                                            FORM_TEXT("Washing Machine",
                                                      "Humba Wumba can turn you&into a Washing Machine.") },
    [TOOIE_UNLOCK_FORM_SUBMARINE] = { "banjo_tooie_form.form.submarine", "Submarine", SPRITE_SUBMARINE,
                                      TOOIE_CATEGORY_HUMBA_FORMS, TOOIE_UNLOCK_CURRENCY_GLOWBO, 1,
                                      FORM_TEXT("Submarine", "Humba Wumba can turn you&into a Submarine.") },
    [TOOIE_UNLOCK_FORM_DADDY_TREX] = { "banjo_tooie_form.form.daddy_trex", "Daddy T-Rex", SPRITE_TREX,
                                       TOOIE_CATEGORY_HUMBA_FORMS, TOOIE_UNLOCK_CURRENCY_GLOWBO, 1,
                                       FORM_TEXT("Daddy T-Rex", "Humba Wumba can turn you&into a Daddy T-Rex.") },
    [TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH] = { NULL, "Golden Goliath", SPRITE_GOLDEN_GOLIATH, TOOIE_CATEGORY_CHARACTERS },
    [TOOIE_UNLOCK_FORM_BK_TERMITE] = { "banjo_tooie_form.form.bk_termite", "Termite", SPRITE_MUMBO,
                                       TOOIE_CATEGORY_MUMBO_FORMS, TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN, 1,
                                       FORM_TEXT("Termite", "Mumbo can turn you into&Banjo-Kazooie's Termite.") },
    [TOOIE_UNLOCK_FORM_BK_PUMPKIN] = { "banjo_tooie_form.form.bk_pumpkin", "Pumpkin", SPRITE_MUMBO,
                                       TOOIE_CATEGORY_MUMBO_FORMS, TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN, 4,
                                       FORM_TEXT("Pumpkin", "Mumbo can turn you into&Banjo-Kazooie's Pumpkin.") },
    [TOOIE_UNLOCK_FORM_BK_WALRUS] = { "banjo_tooie_form.form.bk_walrus", "Walrus", SPRITE_MUMBO,
                                      TOOIE_CATEGORY_MUMBO_FORMS, TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN, 3,
                                      FORM_TEXT("Walrus", "Mumbo can turn you into&Banjo-Kazooie's Walrus.") },
    [TOOIE_UNLOCK_FORM_BK_CROCODILE] = { "banjo_tooie_form.form.bk_crocodile", "Crocodile", SPRITE_MUMBO,
                                         TOOIE_CATEGORY_MUMBO_FORMS, TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN, 2,
                                         FORM_TEXT("Crocodile", "Mumbo can turn you into&Banjo-Kazooie's Crocodile.") },
};

#define SHOE(key, name, story, what)                                                                                 \
    {                                                                                                                \
        "banjo_tooie_form.shoe." key, name, SPRITE_RED_FEATHER, TOOIE_CATEGORY_SHOES, TOOIE_UNLOCK_CURRENCY_NONE, 0, \
            "You got the %r" name "%w!&" what, story                                                                 \
    }

static const TooieUnlockEntry kShoes[TOOIE_UNLOCK_SHOE_COUNT] = {
    [TOOIE_UNLOCK_SHOE_TURBO_TRAINERS] =
        SHOE("turbo_trainers", "Turbo Trainers", "Din's Fire", "%yZ+D-Up%w puts them on: run&very fast for a while."),
    [TOOIE_UNLOCK_SHOE_WADING_BOOTS] =
        SHOE("wading_boots", "Wading Boots", "Nayru's Love", "%yZ+D-Down%w puts them on: wade&through harmful ground."),
    [TOOIE_UNLOCK_SHOE_SPRINGY_STEP_SHOES] = SHOE("springy_step_shoes", "Springy Step Shoes", "Farore's Wind",
                                                  "%yZ+D-Left%w puts them on: crouch&and jump very high."),
    [TOOIE_UNLOCK_SHOE_CLAW_CLAMBER_BOOTS] = SHOE("claw_clamber_boots", "Claw Clamber Boots", "Hookshot",
                                                  "%yZ+D-Right%w puts them on: walk&up walls on clamber trails."),
};

#define STORY_MOVE(story, key, name, sprite, what)                                                       \
    {                                                                                                    \
        "banjo_tooie_form.move." key, name, sprite, TOOIE_CATEGORY_MOVES, TOOIE_UNLOCK_CURRENCY_NONE, 0, \
            MOVE_TEXT(name, what), story                                                                 \
    }
#define MOVE(key, name, sprite, what) STORY_MOVE(NULL, key, name, sprite, what)

static const TooieUnlockEntry kMoves[TOOIE_UNLOCK_MOVE_COUNT] = {
    [TOOIE_UNLOCK_MOVE_GRIP_GRAB] =
        MOVE("grip_grab", "Grip Grab", SPRITE_CHEATO_PAGE, "Hang on to ledges and&shuffle along them."),
    [TOOIE_UNLOCK_MOVE_BREEGULL_BLASTER] = STORY_MOVE("Fairy Slingshot", "breegull_blaster", "Breegull Blaster",
                                                      SPRITE_BLUE_EGG, "Kazooie fires eggs&in first person."),
    [TOOIE_UNLOCK_MOVE_EGG_AIM] =
        STORY_MOVE("Fairy Slingshot", "egg_aim", "Egg Aim", SPRITE_BLUE_EGG, "Aim Kazooie's eggs&in first person."),
    [TOOIE_UNLOCK_MOVE_FIRE_EGGS] =
        STORY_MOVE("Fire Arrows", "fire_eggs", "Fire Eggs", SPRITE_FIRE_EGG, "%yR%w picks them among&Kazooie's eggs."),
    [TOOIE_UNLOCK_MOVE_GRENADE_EGGS] = STORY_MOVE("Bomb Bag", "grenade_eggs", "Grenade Eggs", SPRITE_GRENADE_EGG,
                                                  "%yR%w picks them among&Kazooie's eggs."),
    [TOOIE_UNLOCK_MOVE_ICE_EGGS] =
        STORY_MOVE("Ice Arrows", "ice_eggs", "Ice Eggs", SPRITE_ICE_EGG, "%yR%w picks them among&Kazooie's eggs."),
    [TOOIE_UNLOCK_MOVE_CLOCKWORK_KAZOOIE_EGGS] =
        STORY_MOVE("Bombchus", "clockwork_eggs", "Clockwork Kazooie Eggs", SPRITE_CLOCKWORK_EGG,
                   "%yR%w picks them among&Kazooie's eggs."),
    [TOOIE_UNLOCK_MOVE_BILL_DRILL] =
        STORY_MOVE("Megaton Hammer", "bill_drill", "Bill Drill", SPRITE_CHEATO_PAGE, "Drill down through&hard ground."),
    [TOOIE_UNLOCK_MOVE_BEAK_BAYONET] =
        MOVE("beak_bayonet", "Beak Bayonet", SPRITE_CHEATO_PAGE, "Jab with Kazooie's beak&in first person."),
    [TOOIE_UNLOCK_MOVE_AIRBORNE_EGG_AIMING] =
        MOVE("airborne_egg_aiming", "Airborne Egg Aiming", SPRITE_BLUE_EGG, "Aim eggs while flying."),
    [TOOIE_UNLOCK_MOVE_WING_WHACK] =
        MOVE("wing_whack", "Wing Whack", SPRITE_RED_FEATHER, "Kazooie swats with&her wings."),
    [TOOIE_UNLOCK_MOVE_TALON_TORPEDO] = STORY_MOVE("Iron Boots", "talon_torpedo", "Talon Torpedo", SPRITE_CHEATO_PAGE,
                                                   "Shoot through the water&and break things."),
    [TOOIE_UNLOCK_MOVE_SUB_AQUA_EGG_AIMING] =
        MOVE("sub_aqua_egg_aiming", "Sub-Aqua Egg Aiming", SPRITE_BLUE_EGG, "Aim eggs under water."),
    [TOOIE_UNLOCK_MOVE_SHACK_PACK] =
        MOVE("shack_pack", "Shack Pack", SPRITE_CHEATO_PAGE, "Banjo hides in his&backpack, safe from harm."),
    [TOOIE_UNLOCK_MOVE_GLIDE] =
        STORY_MOVE("Longshot", "glide", "Glide", SPRITE_RED_FEATHER, "Kazooie glides on her&wings as she falls."),
    [TOOIE_UNLOCK_MOVE_SNOOZE_PACK] =
        MOVE("snooze_pack", "Snooze Pack", SPRITE_HONEYCOMB, "Banjo naps in his&backpack to heal."),
    [TOOIE_UNLOCK_MOVE_LEG_SPRING] =
        MOVE("leg_spring", "Leg Spring", SPRITE_CHEATO_PAGE, "Kazooie leaps high&on her own."),
    [TOOIE_UNLOCK_MOVE_TAXI_PACK] =
        MOVE("taxi_pack", "Taxi Pack", SPRITE_CHEATO_PAGE, "Banjo carries things&in his backpack."),
    [TOOIE_UNLOCK_MOVE_HATCH] = MOVE("hatch", "Hatch", SPRITE_BLUE_EGG, "Kazooie sits down&and hatches eggs."),
    [TOOIE_UNLOCK_MOVE_PACK_WHACK] =
        MOVE("pack_whack", "Pack Whack", SPRITE_CHEATO_PAGE, "Banjo swings his&backpack at enemies."),
    [TOOIE_UNLOCK_MOVE_SACK_PACK] =
        MOVE("sack_pack", "Sack Pack", SPRITE_CHEATO_PAGE, "Banjo hops inside his&backpack, over harm."),
    [TOOIE_UNLOCK_MOVE_AMAZE_O_GAZE_GOGGLES] = MOVE("amaze_o_gaze_goggles", "Amaze-O-Gaze Goggles", SPRITE_CHEATO_PAGE,
                                                    "Zoom in while you look&in first person."),
    [TOOIE_UNLOCK_MOVE_BREEGULL_BASH] =
        MOVE("breegull_bash", "Breegull Bash", SPRITE_CHEATO_PAGE, "Banjo swings Kazooie&like a club."),
    [TOOIE_UNLOCK_MOVE_BLUE_EGGS] =
        STORY_MOVE("Fairy Slingshot", "blue_eggs", "Blue Eggs", SPRITE_BLUE_EGG, "Kazooie spits and lays&blue eggs."),
    [TOOIE_UNLOCK_MOVE_WONDERWING] = STORY_MOVE("Boomerang", "wonderwing", "Wonderwing", SPRITE_GOLD_FEATHER,
                                                "Kazooie's wings wrap Banjo:&nothing hurts them."),
    [TOOIE_UNLOCK_MOVE_SHOCK_SPRING_JUMP] = STORY_MOVE("Magic Beans", "shock_spring_jump", "Shock Spring Jump",
                                                       SPRITE_CHEATO_PAGE, "Jump pads launch you&high up."),
};

static const TooieUnlockEntry kCounted[TOOIE_CATEGORY_COUNT] = {
    [TOOIE_CATEGORY_GLOWBOS] = { "banjo_tooie_form.glowbo", "Glowbo", SPRITE_GLOWBO, TOOIE_CATEGORY_GLOWBOS,
                                 TOOIE_UNLOCK_CURRENCY_NONE, 0,
                                 "You got a %rGlowbo%w!&Humba Wumba trades one for&a transformation.^Buy them on the "
                                 "Equipment&page." },
    [TOOIE_CATEGORY_MUMBO_TOKENS] = { "banjo_tooie_form.mumbo_token", "Mumbo Token", TOOIE_BK_MUMBO_TOKEN_SPRITE,
                                      TOOIE_CATEGORY_MUMBO_TOKENS, TOOIE_UNLOCK_CURRENCY_NONE, 0,
                                      "You got a %rMumbo Token%w!&Mumbo trades them for his&magic.^Buy it on the "
                                      "Equipment&page." },
    [TOOIE_CATEGORY_HONEYCOMBS] = { "banjo_tooie_form.empty_honeycomb", "Empty Honeycomb", SPRITE_HONEYCOMB,
                                    TOOIE_CATEGORY_HONEYCOMBS, TOOIE_UNLOCK_CURRENCY_NONE, 0,
                                    "You got an %rEmpty Honeycomb%w!&Enough of them give Banjo&another "
                                    "honeycomb of health." },
    [TOOIE_CATEGORY_SWIM] = { "banjo_tooie_form.swim", "Banjo Swim", SPRITE_AIR_BUBBLE, TOOIE_CATEGORY_SWIM,
                              TOOIE_UNLOCK_CURRENCY_NONE, 0,
                              "You got %rBanjo Swim%w!&Banjo swims better: each one&dives deeper and longer." },
    [TOOIE_CATEGORY_EGG_NESTS] = { "banjo_tooie_form.egg_nest", "Egg Nest", SPRITE_BLUE_EGG, TOOIE_CATEGORY_EGG_NESTS,
                                   TOOIE_UNLOCK_CURRENCY_NONE, 0,
                                   "You found an %rEgg Nest%w!&Eggs for Kazooie, arrows&and seeds for you." },
    [TOOIE_CATEGORY_FEATHER_NESTS] = { "banjo_tooie_form.feather_nest", "Feather Nest", SPRITE_RED_FEATHER,
                                       TOOIE_CATEGORY_FEATHER_NESTS, TOOIE_UNLOCK_CURRENCY_NONE, 0,
                                       "You found a %rFeather Nest%w!&Feathers for Kazooie, magic&for you." },
};

static const TooieCategoryInfo kCategories[TOOIE_CATEGORY_COUNT] = {
    [TOOIE_CATEGORY_CHARACTERS] = { TOOIE_RANDO_OPTION_PREFIX "characters", "Banjo-Tooie characters", NULL, 1, 1,
                                    NULL },
    [TOOIE_CATEGORY_HUMBA_FORMS] = { TOOIE_RANDO_OPTION_PREFIX "humba_forms", "Humba Wumba's transformations", NULL, 1,
                                     1, NULL },
    [TOOIE_CATEGORY_MUMBO_FORMS] = { TOOIE_RANDO_OPTION_PREFIX "mumbo_forms", "Mumbo's Banjo-Kazooie transformations",
                                     NULL, 1, 1, NULL },
    [TOOIE_CATEGORY_SHOES] = { TOOIE_RANDO_OPTION_PREFIX "shoes", "Banjo-Tooie shoes", NULL, 1, 1, NULL },
    [TOOIE_CATEGORY_MOVES] = { TOOIE_RANDO_OPTION_PREFIX "moves", "Banjo-Tooie moves", NULL, 1, 1, NULL },
    [TOOIE_CATEGORY_GLOWBOS] = { TOOIE_RANDO_OPTION_PREFIX "glowbos", "Glowbos",
                                 "Glowbos the seed hides while the Token Shop takes them. 10 buy all of Humba Wumba's "
                                 "transformations and Dragon Kazooie.",
                                 10, 30, NULL },
    [TOOIE_CATEGORY_MUMBO_TOKENS] = { TOOIE_RANDO_OPTION_PREFIX "mumbo_tokens", "Mumbo Tokens",
                                      "Mumbo Tokens the seed hides while the Token Shop takes them. 12 buy Mumbo and "
                                      "all "
                                      "of his transformations.",
                                      12, 30, NULL },
    [TOOIE_CATEGORY_HONEYCOMBS] = { TOOIE_RANDO_OPTION_PREFIX "honeycombs", "Empty Honeycombs",
                                    "Empty Honeycombs the seed hides: Banjo's health grows at 1, 4, 9, 16 and 25, as "
                                    "Honey B's upgrades. Needs \"Separate Banjo Health\".",
                                    25, 25, SEPARATE_HEALTH_CVAR },
    [TOOIE_CATEGORY_SWIM] = { TOOIE_RANDO_OPTION_PREFIX "swim", "Banjo swim levels",
                              "Progressive Banjo Swim items the seed hides: surface, then diving, then fast "
                              "swimming with double air, as OoT's scales. Needs \"Separate Banjo Swim\".",
                              3, 3, SEPARATE_SWIM_CVAR },
    [TOOIE_CATEGORY_EGG_NESTS] = { TOOIE_RANDO_OPTION_PREFIX "egg_nests", "Egg Nests",
                                   "Egg nests the seed hides in place of junk, whoever you play as. Each fills the "
                                   "eggs "
                                   "Banjo is shortest of, and Link's arrows and seeds.",
                                   10, 50, NULL },
    [TOOIE_CATEGORY_FEATHER_NESTS] = { TOOIE_RANDO_OPTION_PREFIX "feather_nests", "Feather Nests",
                                       "Feather nests the seed hides in place of junk, whoever you play as. Each gives "
                                       "red and gold feathers, and magic for Link.",
                                       10, 50, NULL },
};

const TooieUnlockEntry* TooieUnlockCatalog_GetForm(TooieUnlockForm form) {
    assert(form >= 0 && form < TOOIE_UNLOCK_FORM_COUNT);
    return &kForms[form];
}

const TooieUnlockEntry* TooieUnlockCatalog_GetShoe(TooieUnlockShoe shoe) {
    assert(shoe >= 0 && shoe < TOOIE_UNLOCK_SHOE_COUNT);
    return &kShoes[shoe];
}

const TooieUnlockEntry* TooieUnlockCatalog_GetMove(TooieUnlockMove move) {
    assert(move >= 0 && move < TOOIE_UNLOCK_MOVE_COUNT);
    return &kMoves[move];
}

const TooieUnlockEntry* TooieUnlockCatalog_GetCounted(TooieUnlockCategory category) {
    assert(category >= TOOIE_CATEGORY_GLOWBOS && category < TOOIE_CATEGORY_COUNT);
    return &kCounted[category];
}

const TooieCategoryInfo* TooieUnlockCatalog_GetCategory(TooieUnlockCategory category) {
    assert(category >= 0 && category < TOOIE_CATEGORY_COUNT);
    return &kCategories[category];
}

const char* TooieUnlockCatalog_GetCountOption(TooieUnlockCategory category) {
    static char sOptions[TOOIE_CATEGORY_COUNT][TOOIE_RANDO_CVAR_SIZE];

    if (sOptions[category][0] == '\0') {
        snprintf(sOptions[category], TOOIE_RANDO_CVAR_SIZE, "%s_count",
                 TooieUnlockCatalog_GetCategory(category)->optionKey);
    }
    return sOptions[category];
}

const char* TooieUnlockCatalog_GetCountCvar(TooieUnlockCategory category) {
    static char sCvars[TOOIE_CATEGORY_COUNT][TOOIE_RANDO_CVAR_SIZE];

    if (sCvars[category][0] == '\0') {
        snprintf(sCvars[category], TOOIE_RANDO_CVAR_SIZE, TOOIE_RANDO_CVAR_PREFIX "%s",
                 TooieUnlockCatalog_GetCountOption(category));
    }
    return sCvars[category];
}

const char* TooieUnlockCatalog_GetCategoryCvar(TooieUnlockCategory category) {
    static char sCvars[TOOIE_CATEGORY_COUNT][TOOIE_RANDO_CVAR_SIZE];
    const char* optionKey = TooieUnlockCatalog_GetCategory(category)->optionKey;

    if (sCvars[category][0] == '\0') {
        snprintf(sCvars[category], TOOIE_RANDO_CVAR_SIZE, TOOIE_RANDO_CVAR_PREFIX "%s", optionKey);
    }
    return sCvars[category];
}
