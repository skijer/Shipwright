#include "rayman_life.h"

#include <libultraship/bridge/consolevariablebridge.h>

#include "rayman_menu.h"

#define UNITS_PER_HEART 0x10
#define MAX_CAPACITY ((RAYMAN_LIFE_BASE_HEARTS + RAYMAN_LIFE_MAX_UPGRADES) * UNITS_PER_HEART)
#define UPGRADES_COUNTER "rayman_form.life_upgrades"
// Saved as the health he misses, so a file that never had it starts him full.
#define DAMAGE_COUNTER "rayman_form.life_damage"
#define OPTION_CVAR "gRandoSettings.Mods." RAYMAN_LIFE_OPTION
#define OPTION_LABEL "Rayman has his own life"
#define OPTION_TOOLTIP                                                                                            \
    "Rayman gets his own hearts, apart from Link's: he starts with 3, and each Life Upgrade adds one, up to 11. " \
    "What hurts or heals Rayman leaves Link's hearts alone, and Link's heart containers do not count for "        \
    "Rayman. If Rayman runs out of hearts it is game over.\n\nOff: Rayman uses Link's hearts, and there are no "  \
    "Life Upgrades. A randomizer file keeps the choice it was made with."

static const char* const kOffOn[] = { "Off", "On" };
static const SOHModApi* sApi;
static bool sIsRaymanOut;
static bool sIsDead;
static bool sIsMeterShown;
static int16_t sLinkHealth;
// What the meter stands in for, as the frame's update left it.
static int16_t sCoveredHealth;
static int16_t sCoveredCapacity;

bool RaymanLife_IsSeparate(void) {
    if (!SOH_MOD_API_HAS(sApi, SetModCounter)) {
        return false;
    }
    if (RAYMAN_IS_RANDO) {
        return SOH_MOD_API_HAS(sApi, GetRandoOption) && sApi->GetRandoOption(RAYMAN_LIFE_OPTION) != 0;
    }
    return CVarGetInteger(OPTION_CVAR, 0) != 0;
}

int32_t RaymanLife_GetUpgrades(void) {
    return sApi->GetModCounter(UPGRADES_COUNTER);
}

void RaymanLife_SetUpgrades(int32_t upgrades) {
    sApi->SetModCounter(UPGRADES_COUNTER, CLAMP(upgrades, 0, RAYMAN_LIFE_MAX_UPGRADES));
    sApi->SetModCounter(DAMAGE_COUNTER, 0);
}

static int32_t GetCapacity(void) {
    return (RAYMAN_LIFE_BASE_HEARTS + RaymanLife_GetUpgrades()) * UNITS_PER_HEART;
}

static int32_t GetHealth(void) {
    return GetCapacity() - sApi->GetModCounter(DAMAGE_COUNTER);
}

static void ChangeHealthBy(int32_t amount) {
    const int32_t capacity = GetCapacity();

    sApi->SetModCounter(DAMAGE_COUNTER, capacity - CLAMP(GetHealth() + amount, 0, capacity));
}

bool RaymanLife_IsHurt(void) {
    if (sIsRaymanOut) {
        return GetHealth() < GetCapacity();
    }
    return RAYMAN_LINK_HEALTH < RAYMAN_LINK_CAPACITY;
}

// Runs once the game has changed Link's health: Link gets it back, and dies only when Rayman does.
static void TakeHealthChange(int16_t amount) {
    if (!sIsRaymanOut || sIsDead) {
        return;
    }
    ChangeHealthBy(amount);
    sIsDead = GetHealth() <= 0;
    RAYMAN_LINK_HEALTH = sIsDead ? 0 : sLinkHealth;
}

// The game drops a refill as soon as Link is full, so it is taken before the interface update can see it.
static void TakeRefill(void) {
    if (!sIsRaymanOut || sIsDead || gSaveContext.healthAccumulator == 0) {
        return;
    }
    ChangeHealthBy(gSaveContext.healthAccumulator);
    gSaveContext.healthAccumulator = 0;
}

static void TakeRefillFromActor(void* actor) {
    TakeRefill();
}

static void StartOwnLife(void) {
    sLinkHealth = RAYMAN_LINK_HEALTH;
    sIsDead = false;
    if (GetHealth() <= 0) {
        sApi->SetModCounter(DAMAGE_COUNTER, 0);
    }
}

// A fairy or a continue brings Rayman back full and Link as he was. Some deaths zero the health without a change.
static void FollowDeath(void) {
    if (RAYMAN_LINK_HEALTH <= 0) {
        sIsDead = true;
        return;
    }
    if (!sIsDead) {
        return;
    }
    sIsDead = false;
    gSaveContext.healthAccumulator = 0;
    sApi->SetModCounter(DAMAGE_COUNTER, 0);
    RAYMAN_LINK_HEALTH = sLinkHealth;
}

// The game's own meter draws Rayman's hearts: they stand in for Link's only while the interface is drawn.
static void ShowRaymanMeter(void) {
    if (!sIsRaymanOut || sIsMeterShown) {
        return;
    }
    sIsMeterShown = true;
    sCoveredHealth = RAYMAN_LINK_HEALTH;
    sCoveredCapacity = RAYMAN_LINK_CAPACITY;
    RAYMAN_LINK_HEALTH = (int16_t)GetHealth();
    RAYMAN_LINK_CAPACITY = (int16_t)GetCapacity();
}

static void HideRaymanMeter(void) {
    if (!sIsMeterShown) {
        return;
    }
    sIsMeterShown = false;
    RAYMAN_LINK_HEALTH = sCoveredHealth;
    RAYMAN_LINK_CAPACITY = sCoveredCapacity;
}

static void EndMeterDraw(PlayState* play) {
    HideRaymanMeter();
}

// The game's own threshold: one heart, and a little more for each five of the maximum.
static bool IsRaymanCritical(void) {
    const int32_t capacity = GetCapacity();
    int32_t threshold = 0x20;

    if (capacity <= 5 * UNITS_PER_HEART) {
        threshold = 0x10;
    } else if (capacity <= 10 * UNITS_PER_HEART) {
        threshold = 0x18;
    }
    return GetHealth() > 0 && GetHealth() <= threshold;
}

static void DecideCritical(bool* should, va_list args) {
    if (sIsRaymanOut) {
        *should = IsRaymanCritical();
    }
}

static void UpdateOwnLife(void) {
    const bool isRaymanOut = gPlayState != NULL && sApi->IsFormActive(RAYMAN_FORM_KEY) && RaymanLife_IsSeparate();

    // The interface is not always drawn to its end.
    HideRaymanMeter();
    if (isRaymanOut && !sIsRaymanOut) {
        StartOwnLife();
    }
    sIsRaymanOut = isRaymanOut;
    if (!isRaymanOut) {
        return;
    }
    TakeRefill();
    FollowDeath();
}

static void ForgetLastFile(int32_t fileNum) {
    sIsMeterShown = false;
    sIsRaymanOut = false;
}

static void RegisterOption(const SOHModApi* api) {
    SOHModRandoOption option = { sizeof(SOHModRandoOption) };

    option.key = RAYMAN_LIFE_OPTION;
    option.label = OPTION_LABEL;
    option.tooltip = OPTION_TOOLTIP;
    option.values = kOffOn;
    option.valueCount = ARRAY_COUNT(kOffOn);
    option.widget = SOH_MOD_RANDO_WIDGET_COMBOBOX;
    option.flags = SOH_MOD_RANDO_OPTION_HIDDEN_FROM_RANDO_MENU;
    api->RegisterRandoOption(&option);
}

void RaymanLife_Register(const SOHModApi* api) {
    sApi = api;
    if (!SOH_MOD_API_HAS(api, SetModCounter)) {
        return;
    }
    api->RegisterModCounter(UPGRADES_COUNTER, RAYMAN_LIFE_MAX_UPGRADES);
    api->RegisterModCounter(DAMAGE_COUNTER, MAX_CAPACITY);
    if (SOH_MOD_API_HAS(api, RegisterRandoOption)) {
        RegisterOption(api);
    }
    SOH_REGISTER_HOOK(api, OnPlayerHealthChange, TakeHealthChange);
    SOH_REGISTER_HOOK(api, OnActorUpdate, TakeRefillFromActor);
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, UpdateOwnLife);
    SOH_REGISTER_HOOK(api, OnLoadGame, ForgetLastFile);
    SOH_REGISTER_HOOK(api, OnPlayDrawBegin, ShowRaymanMeter);
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, EndMeterDraw);
    api->RegisterVB(VB_HEALTH_METER_BE_CRITICAL, DecideCritical);
}

void RaymanLife_RegisterMenu(const SOHModApi* api) {
    SOHModMenuWidget widget = RaymanMenu_MakeWidget(RAYMAN_MENU_RANDOMIZER, SOH_MOD_MENU_CHECKBOX, OPTION_LABEL);

    widget.cvar = OPTION_CVAR;
    widget.tooltip = OPTION_TOOLTIP;
    api->RegisterMenuWidget(&widget);
}
