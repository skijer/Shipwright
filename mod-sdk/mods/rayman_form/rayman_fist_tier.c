#include "rayman_fist_tier.h"

#include <assert.h>

#include <libultraship/bridge/consolevariablebridge.h>
#include <libultraship/bridge/resourcebridge.h>

#include "z64items.h"

#include "rayman_fist.h"
#include "rayman_model.h"
#include "rayman_powerups.h"

#define CHARGE_RECEIVED_FLAG "rayman_form.fist_charge"
#define GOLDEN_RECEIVED_FLAG "rayman_form.fist_golden"
// The menu's checkbox before the tiers; a tester or an old config may still set it.
#define LEGACY_CHARGED_FIST_CVAR "gMods.RaymanForm.ChargedFist"
#define PICKUP_SCALE 0.5f

const char* const kRaymanFistTierNames[RAYMAN_FIST_TIER_COUNT] = { "1. Normal", "2. Charge", "3. Golden" };

// A blank icon shipped with the mod; its texels are painted from the player's ROM before each textbox shows it.
#define UPGRADE_ICON_RESOURCE "textures/rayman_form/gProgressiveFistIconTex"
#define ICON_BYTES (RAYMAN_ICON_SIZE * RAYMAN_ICON_SIZE * 4)

static const ALIGN_ASSET(2) char sUpgradeIconTex[] = "__OTR__" UPGRADE_ICON_RESOURCE;

typedef enum IconState {
    ICON_PENDING,
    ICON_READY,
    ICON_FAILED,
} IconState;

static const SOHModApi* sApi;
static bool sHasRandoFlags;
static uint8_t sTierIcons[RAYMAN_FIST_TIER_COUNT][ICON_BYTES];
static IconState sTierIconStates[RAYMAN_FIST_TIER_COUNT];

static RaymanFistTier GetReceivedTier(void) {
    if (!sHasRandoFlags) {
        return RAYMAN_FIST_TIER_NORMAL;
    }
    return RAYMAN_FIST_TIER_NORMAL + sApi->GetRandoFlag(CHARGE_RECEIVED_FLAG) + sApi->GetRandoFlag(GOLDEN_RECEIVED_FLAG);
}

// The old menu's tier for every non-randomizer file; testers still set it, and the save editor clears it.
static RaymanFistTier GetLegacyTier(void) {
    const int32_t index = CVarGetInteger(RAYMAN_FIST_TIER_CVAR, 0);
    const RaymanFistTier chosen = (RaymanFistTier)CLAMP(index + 1, RAYMAN_FIST_TIER_NORMAL, RAYMAN_FIST_TIER_GOLDEN);
    const RaymanFistTier legacy =
        (CVarGetInteger(LEGACY_CHARGED_FIST_CVAR, 0) != 0) ? RAYMAN_FIST_TIER_CHARGE : RAYMAN_FIST_TIER_NORMAL;

    return MAX(chosen, legacy);
}

RaymanFistTier RaymanFistTier_Get(void) {
    const RaymanFistTier received = GetReceivedTier();

    if (IS_RANDO) {
        return received;
    }
    return MAX(GetLegacyTier(), received);
}

void RaymanFistTier_Set(RaymanFistTier tier) {
    assert(tier >= RAYMAN_FIST_TIER_NORMAL && tier <= RAYMAN_FIST_TIER_GOLDEN);
    if (!sHasRandoFlags) {
        return;
    }
    sApi->SetRandoFlag(CHARGE_RECEIVED_FLAG, tier >= RAYMAN_FIST_TIER_CHARGE);
    sApi->SetRandoFlag(GOLDEN_RECEIVED_FLAG, tier >= RAYMAN_FIST_TIER_GOLDEN);
    CVarClear(RAYMAN_FIST_TIER_CVAR);
    CVarClear(LEGACY_CHARGED_FIST_CVAR);
}

bool RaymanFistTier_CanCharge(void) {
    return RaymanFistTier_Get() >= RAYMAN_FIST_TIER_CHARGE;
}

uint8_t RaymanFistTier_GetPower(bool isCharged) {
    if (RaymanFistTier_Get() == RAYMAN_FIST_TIER_GOLDEN) {
        return isCharged ? RAYMAN_FIST_POWER_GOLDEN_CHARGED : RAYMAN_FIST_POWER_CHARGED;
    }
    return isCharged ? RAYMAN_FIST_POWER_CHARGED : RAYMAN_FIST_POWER_NORMAL;
}

static RaymanFistTier GetNextTier(void) {
    return (RaymanFistTier)MIN(GetReceivedTier() + 1, RAYMAN_FIST_TIER_GOLDEN);
}

// The golden tier shows Rayman 2's HUD golden fist; the others their fist's own look.
static bool PaintTierIcon(RaymanFistTier tier, uint8_t* icon) {
    if (tier == RAYMAN_FIST_TIER_GOLDEN) {
        const RaymanPowerupIcon* golden = &RaymanPowerups_Get(RAYMAN_POWERUP_FIST)->icon;

        return RaymanModel_PaintMaterialIcon(golden->material, golden->frame, golden->isQuarter, icon);
    }
    return RaymanFist_PaintTierIcon(tier, icon);
}

const uint8_t* RaymanFistTier_GetIcon(RaymanFistTier tier) {
    assert(tier >= RAYMAN_FIST_TIER_NORMAL && tier <= RAYMAN_FIST_TIER_GOLDEN);

    const int32_t index = tier - RAYMAN_FIST_TIER_NORMAL;

    if (sTierIconStates[index] == ICON_PENDING && RaymanRom_IsLoaded()) {
        sTierIconStates[index] = PaintTierIcon(tier, sTierIcons[index]) ? ICON_READY : ICON_FAILED;
    }
    return (sTierIconStates[index] == ICON_READY) ? sTierIcons[index] : NULL;
}

static void PaintUpgradeIcon(void) {
    uint8_t* icon = RaymanRom_LoadOnce() ? ResourceGetDataByName(UPGRADE_ICON_RESOURCE) : NULL;
    const uint8_t* tierIcon = RaymanFistTier_GetIcon(GetNextTier());

    if (icon == NULL || tierIcon == NULL || ResourceGetTexSizeByName(UPGRADE_ICON_RESOURCE) < ICON_BYTES) {
        return;
    }
    memcpy(icon, tierIcon, ICON_BYTES);
}

static void ReceiveUpgrade(const char* key) {
    sApi->SetRandoFlag(sApi->GetRandoFlag(CHARGE_RECEIVED_FLAG) ? GOLDEN_RECEIVED_FLAG : CHARGE_RECEIVED_FLAG, true);
    sApi->SetCustomItemOwned(RAYMAN_FIST_ITEM_KEY, false);
}

// The textbox opens before the item is received, so it names and shows the tier this copy is about to give.
static void ResolveUpgradeText(Actor* actor, PlayState* play, GetItemEntry* entry, const char** key) {
    if (*key == NULL || strcmp(*key, RAYMAN_FIST_ITEM_KEY) != 0) {
        return;
    }
    PaintUpgradeIcon();
    Z64Items_UpdateText(sApi, RAYMAN_FIST_ITEM_KEY, SOH_ITEM_TEXT_GET_ITEM,
                        (GetNextTier() == RAYMAN_FIST_TIER_GOLDEN)
                            ? "You got the %yGolden Fist%w!&Rayman's gloves turn gold, and&every fist hits three "
                              "times as&hard; a charged one, six times."
                            : "You got the %rCharged Fist%w!&As Rayman, hold \xA0 to charge&the fist: held two "
                              "seconds, it&hits three times as hard.");
}

static void DrawUpgrade(PlayState* play, GetItemEntry* getItemEntry) {
    const bool isGolden = GetNextTier() == RAYMAN_FIST_TIER_GOLDEN;

    RaymanFist_DrawPickup(play, isGolden ? RAYMAN_FIST_POWER_GOLDEN_CHARGED : RAYMAN_FIST_POWER_CHARGED, PICKUP_SCALE);
}

static void RegisterProgressiveItem(void) {
    static SOHCustomItemRandomizer sUpgradeRandomizer = {
        .structSize = sizeof(SOHCustomItemRandomizer),
        .flags = SOH_CUSTOM_ITEM_RANDO_PROGRESSIVE,
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
        .logicKey = RAYMAN_FIST_ITEM_KEY,
        .hintKey = RAYMAN_FIST_ITEM_KEY,
        .progressionGroup = "",
    };
    SOHCustomItemDefinition upgrade = Z64Items_Define(RAYMAN_FIST_ITEM_KEY, sUpgradeIconTex, NULL);

    upgrade.displayName = "Progressive Rayman Fist";
    upgrade.presentationFlags |= SOH_ITEM_HIDE_FROM_SAVE_EDITOR | SOH_ITEM_HIDE_FROM_KALEIDO;
    upgrade.getItemEntry.drawFunc = DrawUpgrade;
    upgrade.onReceive = ReceiveUpgrade;
    Z64Items_SetTextbox(&upgrade, "You got a %rProgressive Rayman Fist%w!");
    RaymanPowerups_SetPoolGate(RAYMAN_POWERUP_FIST, &sUpgradeRandomizer);
    Z64Items_SetLogic(&upgrade, &sUpgradeRandomizer);
    if (!Z64Items_Register(sApi, &upgrade)) {
        sApi->Log("Could not register " RAYMAN_FIST_ITEM_KEY);
        return;
    }
    SOH_REGISTER_HOOK(sApi, OnResolveCustomGetItem, ResolveUpgradeText);
}

// The old checkbox becomes tier 2 once, so the menu shows what Rayman really has.
static void MigrateChargedFistOption(void) {
    if (CVarGetInteger(LEGACY_CHARGED_FIST_CVAR, 0) == 0) {
        return;
    }
    if (CVarGetInteger(RAYMAN_FIST_TIER_CVAR, -1) < 0) {
        CVarSetInteger(RAYMAN_FIST_TIER_CVAR, RAYMAN_FIST_TIER_CHARGE - 1);
    }
    CVarClear(LEGACY_CHARGED_FIST_CVAR);
}

static void FollowGoldenGloves(void) {
    RaymanModel_SetGoldenGloves(RaymanFistTier_Get() == RAYMAN_FIST_TIER_GOLDEN);
}

void RaymanFistTier_Register(const SOHModApi* api) {
    sApi = api;
    MigrateChargedFistOption();
    sHasRandoFlags = SOH_MOD_API_HAS(api, SetRandoFlag);
    if (sHasRandoFlags) {
        api->RegisterRandoFlag(CHARGE_RECEIVED_FLAG);
        api->RegisterRandoFlag(GOLDEN_RECEIVED_FLAG);
    }
    if (sHasRandoFlags && SOH_MOD_API_HAS(api, SetCustomItemOwned)) {
        RegisterProgressiveItem();
    }
    SOH_REGISTER_HOOK(api, OnGameFrameUpdate, FollowGoldenGloves);
}
