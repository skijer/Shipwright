// Which characters, transformations, moves and shoes the loaded file has, kept per save. How each is won follows the
// modes in tooie_unlock_modes.h.
#ifndef TOOIE_UNLOCKS_H
#define TOOIE_UNLOCKS_H

#include "tooie_host.h"

typedef enum TooieUnlockForm {
    TOOIE_UNLOCK_FORM_PAIR,
    TOOIE_UNLOCK_FORM_BANJO,
    TOOIE_UNLOCK_FORM_KAZOOIE,
    TOOIE_UNLOCK_FORM_DRAGON_KAZOOIE,
    TOOIE_UNLOCK_FORM_MUMBO,
    TOOIE_UNLOCK_FORM_STONY,
    TOOIE_UNLOCK_FORM_DETONATOR,
    TOOIE_UNLOCK_FORM_MONEY_VAN,
    TOOIE_UNLOCK_FORM_SNOWBALL,
    TOOIE_UNLOCK_FORM_BEE,
    TOOIE_UNLOCK_FORM_WASHING_MACHINE,
    TOOIE_UNLOCK_FORM_SUBMARINE,
    TOOIE_UNLOCK_FORM_DADDY_TREX,
    TOOIE_UNLOCK_FORM_GOLDEN_GOLIATH,
    TOOIE_UNLOCK_FORM_BK_TERMITE,
    TOOIE_UNLOCK_FORM_BK_PUMPKIN,
    TOOIE_UNLOCK_FORM_BK_WALRUS,
    TOOIE_UNLOCK_FORM_BK_CROCODILE,
    TOOIE_UNLOCK_FORM_COUNT,
} TooieUnlockForm;

typedef enum TooieUnlockShoe {
    TOOIE_UNLOCK_SHOE_TURBO_TRAINERS,
    TOOIE_UNLOCK_SHOE_WADING_BOOTS,
    TOOIE_UNLOCK_SHOE_SPRINGY_STEP_SHOES,
    TOOIE_UNLOCK_SHOE_CLAW_CLAMBER_BOOTS,
    TOOIE_UNLOCK_SHOE_COUNT,
} TooieUnlockShoe;

// Jamjars' and Roysten's lessons in Banjo-Tooie; the split-up is the Character choice, swimming the swim levels.
typedef enum TooieUnlockMove {
    TOOIE_UNLOCK_MOVE_GRIP_GRAB,
    TOOIE_UNLOCK_MOVE_BREEGULL_BLASTER,
    TOOIE_UNLOCK_MOVE_EGG_AIM,
    TOOIE_UNLOCK_MOVE_FIRE_EGGS,
    TOOIE_UNLOCK_MOVE_GRENADE_EGGS,
    TOOIE_UNLOCK_MOVE_ICE_EGGS,
    TOOIE_UNLOCK_MOVE_CLOCKWORK_KAZOOIE_EGGS,
    TOOIE_UNLOCK_MOVE_BILL_DRILL,
    TOOIE_UNLOCK_MOVE_BEAK_BAYONET,
    TOOIE_UNLOCK_MOVE_AIRBORNE_EGG_AIMING,
    TOOIE_UNLOCK_MOVE_WING_WHACK,
    TOOIE_UNLOCK_MOVE_TALON_TORPEDO,
    TOOIE_UNLOCK_MOVE_SUB_AQUA_EGG_AIMING,
    TOOIE_UNLOCK_MOVE_SHACK_PACK,
    TOOIE_UNLOCK_MOVE_GLIDE,
    TOOIE_UNLOCK_MOVE_SNOOZE_PACK,
    TOOIE_UNLOCK_MOVE_LEG_SPRING,
    TOOIE_UNLOCK_MOVE_TAXI_PACK,
    TOOIE_UNLOCK_MOVE_HATCH,
    TOOIE_UNLOCK_MOVE_PACK_WHACK,
    TOOIE_UNLOCK_MOVE_SACK_PACK,
    TOOIE_UNLOCK_MOVE_AMAZE_O_GAZE_GOGGLES,
    TOOIE_UNLOCK_MOVE_BREEGULL_BASH,
    TOOIE_UNLOCK_MOVE_BLUE_EGGS,
    TOOIE_UNLOCK_MOVE_WONDERWING,
    TOOIE_UNLOCK_MOVE_SHOCK_SPRING_JUMP,
    TOOIE_UNLOCK_MOVE_COUNT,
} TooieUnlockMove;

// What the Token Shop takes for a form. Glowbos and Mumbo Tokens pay for their own forms; Gold Skulltula tokens, or a
// wallet merging the three, pay for all of them.
typedef enum TooieUnlockCurrency {
    TOOIE_UNLOCK_CURRENCY_NONE,
    TOOIE_UNLOCK_CURRENCY_GLOWBO,
    TOOIE_UNLOCK_CURRENCY_MUMBO_TOKEN,
    TOOIE_UNLOCK_CURRENCY_SKULLTULA,
    TOOIE_UNLOCK_CURRENCY_MERGED,
} TooieUnlockCurrency;

// How the loaded file unlocks one entry.
typedef enum TooieUnlockRule {
    TOOIE_UNLOCK_RULE_ALWAYS,
    // An item of the seed.
    TOOIE_UNLOCK_RULE_ITEM,
    // Bought on the pause menu's Equipment page.
    TOOIE_UNLOCK_RULE_PURCHASE,
    // Comes with an OoT item.
    TOOIE_UNLOCK_RULE_STORY,
} TooieUnlockRule;

// The items counted per file rather than owned.
typedef enum TooieUnlockCounter {
    TOOIE_UNLOCK_COUNTER_GLOWBOS,
    TOOIE_UNLOCK_COUNTER_MUMBO_TOKENS,
    TOOIE_UNLOCK_COUNTER_HONEYCOMBS,
    TOOIE_UNLOCK_COUNTER_SWIM,
    TOOIE_UNLOCK_COUNTER_COUNT,
} TooieUnlockCounter;

// Who decides the moves and shoes: nobody, the items a seed hides, or the OoT items owned (tooie_story.h).
typedef enum TooieMovesetMode {
    TOOIE_MOVESET_FREE,
    TOOIE_MOVESET_RANDOMIZED,
    TOOIE_MOVESET_STORY,
    TOOIE_MOVESET_COUNT,
} TooieMovesetMode;

void TooieUnlocks_Register(const SOHModApi* api);

TooieMovesetMode TooieUnlocks_GetMovesetMode(void);
bool TooieUnlocks_IsFormUnlocked(TooieUnlockForm form);
bool TooieUnlocks_IsShoeUnlocked(TooieUnlockShoe shoe);
bool TooieUnlocks_IsMoveUnlocked(TooieUnlockMove move);

// Read by the separate-health and separate-swim options: Empty Honeycombs received (0..25) and the swim level (0..3).
int32_t TooieUnlocks_GetHoneycombPieces(void);
int32_t TooieUnlocks_GetSwimLevel(void);

TooieUnlockRule TooieUnlocks_GetFormRule(TooieUnlockForm form);
TooieUnlockRule TooieUnlocks_GetShoeRule(TooieUnlockShoe shoe);
TooieUnlockRule TooieUnlocks_GetMoveRule(TooieUnlockMove move);

// What the pause screen asks for a form it sells; NONE for the others.
TooieUnlockCurrency TooieUnlocks_GetFormCurrency(TooieUnlockForm form);
int32_t TooieUnlocks_GetFormPrice(TooieUnlockForm form);
int32_t TooieUnlocks_GetCurrencyLeft(TooieUnlockCurrency currency);
bool TooieUnlocks_IsCurrencyUsed(TooieUnlockCurrency currency);
bool TooieUnlocks_BuyForm(TooieUnlockForm form);

// The save editor's changes to the loaded file. Over a mode that always gives an entry, or an OoT item that brings it,
// the editor's word is kept beside it until TooieUnlocks_ClearOverrides. The pair stays wherever a mode gives it.
bool TooieUnlocks_CanSetForm(TooieUnlockForm form);
void TooieUnlocks_SetForm(TooieUnlockForm form, bool isUnlocked);
void TooieUnlocks_SetShoe(TooieUnlockShoe shoe, bool isUnlocked);
void TooieUnlocks_SetMove(TooieUnlockMove move, bool isUnlocked);
bool TooieUnlocks_HasOverrides(void);
void TooieUnlocks_ClearOverrides(void);
int32_t TooieUnlocks_GetCounter(TooieUnlockCounter counter);
int32_t TooieUnlocks_GetCounterMax(TooieUnlockCounter counter);
void TooieUnlocks_SetCounter(TooieUnlockCounter counter, int32_t value);

#endif
