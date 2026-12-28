#include "tooie_swim.h"

#include <stdarg.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "tooie_unlocks.h"

// Banjo-Tooie's ABILITY_0F_BK_DIVING and ABILITY_30_FAST_SWIMMING (decomp include/abilities.h).
#define ABILITY_DIVING 0x0F
#define ABILITY_FAST_SWIMMING 0x30

static const SOHModApi* sApi;

static bool IsSeparateSwimOn(void) {
    return CVarGetInteger(TOOIE_SWIM_SEPARATE_CVAR, 0) != 0;
}

// Banjo dives without a scale, as in his own games; the golden one swims fast.
static TooieSwimLevel GetLinkSwimLevel(void) {
    return MAX((TooieSwimLevel)(TOOIE_SWIM_LEVEL_PADDLE + CUR_UPG_VALUE(UPG_SCALE)), TOOIE_SWIM_LEVEL_DIVE);
}

TooieSwimLevel TooieSwim_GetLevel(void) {
    if (!IsSeparateSwimOn()) {
        return GetLinkSwimLevel();
    }
    return (TooieSwimLevel)CLAMP(TooieUnlocks_GetSwimLevel(), TOOIE_SWIM_LEVEL_PADDLE, TOOIE_SWIM_LEVEL_DEEP);
}

static void ApplySwimLevel(void) {
    const TooieSwimLevel level = TooieSwim_GetLevel();

    bt_set_ability(ABILITY_DIVING, level >= TOOIE_SWIM_LEVEL_DIVE);
    bt_set_ability(ABILITY_FAST_SWIMMING, level >= TOOIE_SWIM_LEVEL_DEEP);
    bt_set_double_air(level >= TOOIE_SWIM_LEVEL_DEEP);
}

// The randomizer's shuffled swim voids Link out of deep water until he finds the bronze scale.
static void KeepBanjoAfloat(bool* should, va_list args) {
    if (sApi->IsFormActive(TOOIE_FORM_KEY)) {
        *should = true;
    }
}

void TooieSwim_Register(const SOHModApi* api) {
    sApi = api;
    api->RegisterVB(VB_SWIM, KeepBanjoAfloat);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, ApplySwimLevel);
}
