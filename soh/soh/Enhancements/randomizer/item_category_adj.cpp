#include "item_category_adj.h"
#include "z64item.h"
#include "variables.h"
#include "macros.h"
#include "functions.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <spdlog/spdlog.h>

#include "soh/OTRGlobals.h"
#include "soh/ModApi/ModApi.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/ObjectExtension/ObjectExtension.h"
#include "soh/ShipInit.hpp"
#include "soh/Enhancements/randomizer/randomizer.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"

CheckIdentity ShuffleCows_IdentifyCow(const Actor* cow);

GetItemCategory Randomizer_AdjustItemCategory(GetItemEntry item) {
    GetItemCategory category = item.getItemCategory;

    // Downgrade bombchus to lesser if the player already has bombchus
    if (INV_CONTENT(ITEM_BOMBCHU) == ITEM_BOMBCHU &&
        ((item.modIndex == MOD_RANDOMIZER && item.getItemId == RG_PROGRESSIVE_BOMBCHU_BAG) ||
         (item.modIndex == MOD_NONE &&
          (item.getItemId == GI_BOMBCHUS_5 || item.getItemId == GI_BOMBCHUS_10 || item.getItemId == GI_BOMBCHUS_20)))) {
        category = ITEM_CATEGORY_LESSER;
    }

    // Downgrade bottles to lesser if the player already has a bottle
    if ((item.modIndex == MOD_RANDOMIZER && item.getItemId >= RG_BOTTLE_WITH_RED_POTION &&
         item.getItemId <= RG_BOTTLE_WITH_POE) ||
        (item.modIndex == MOD_NONE && (item.getItemId == GI_BOTTLE || item.getItemId == GI_MILK_BOTTLE))) {
        if (gSaveContext.inventory.items[SLOT_BOTTLE_1] != ITEM_NONE) {
            category = ITEM_CATEGORY_LESSER;
        }
    }

    // Downgrade keys to junk if the player already has skeleton key
    if (category == ITEM_CATEGORY_SMALL_KEY && Flags_GetRandomizerInf(RAND_INF_HAS_SKELETON_KEY)) {
        category = ITEM_CATEGORY_JUNK;
    }

    return category;
}

static ContainerStyle GetCategoryStyle(GetItemCategory category) {
    switch (category) {
        case ITEM_CATEGORY_JUNK:
            return CONTAINER_STYLE_JUNK;
        case ITEM_CATEGORY_LESSER:
            return CONTAINER_STYLE_LESSER;
        case ITEM_CATEGORY_HEALTH:
            return CONTAINER_STYLE_HEALTH;
        case ITEM_CATEGORY_BOSS_KEY:
            return CONTAINER_STYLE_BOSS_KEY;
        case ITEM_CATEGORY_SMALL_KEY:
            return CONTAINER_STYLE_SMALL_KEY;
        case ITEM_CATEGORY_SKULLTULA_TOKEN:
            return CONTAINER_STYLE_TOKEN;
        case ITEM_CATEGORY_MAJOR:
            return CONTAINER_STYLE_MAJOR;
        default:
            SPDLOG_WARN("[Randomizer] Item category {} has no container style", static_cast<int>(category));
            return CONTAINER_STYLE_JUNK;
    }
}

static bool IsRandoItemBetween(const GetItemEntry& item, RandomizerGet first, RandomizerGet last) {
    return item.modIndex == MOD_RANDOMIZER && item.getItemId >= first && item.getItemId <= last;
}

static bool IsMask(const GetItemEntry& item) {
    if (IsRandoItemBetween(item, RG_KEATON_MASK, RG_MASK_OF_TRUTH)) {
        return true;
    }
    if (item.modIndex != MOD_NONE) {
        return false;
    }
    switch (item.getItemId) {
        case GI_MASK_KEATON:
        case GI_MASK_SKULL:
        case GI_MASK_SPOOKY:
        case GI_MASK_BUNNY:
        case GI_MASK_GORON:
        case GI_MASK_ZORA:
        case GI_MASK_GERUDO:
        case GI_MASK_TRUTH:
            return true;
        default:
            return false;
    }
}

static bool IsSoul(const GetItemEntry& item) {
    return IsRandoItemBetween(item, RG_GOHMA_SOUL, RG_GANON_SOUL) ||
           IsRandoItemBetween(item, RG_SOUL_ENEMY_ANUBIS, RG_SOUL_ENEMY_WOLFOS);
}

static const SOHCustomItemRandomizer* FindCustomRandomizer(const GetItemEntry& item) {
    if (!CustomItemRegistry_IsCustomGetItem(&item)) {
        return nullptr;
    }
    const SOHCustomItemDefinition* definition = CustomItemRegistry_FindByRuntimeId(item.tableId);
    return definition != nullptr ? definition->randomizer : nullptr;
}

static ContainerStyle GetStyleOf(const GetItemEntry& item, GetItemCategory category) {
    const SOHCustomItemRandomizer* custom = FindCustomRandomizer(item);
    const bool declaresStyle = custom != nullptr && custom->containerStyle != CONTAINER_STYLE_NONE &&
                               custom->containerStyle <= CONTAINER_STYLE_SOUL;
    if (declaresStyle) {
        return static_cast<ContainerStyle>(custom->containerStyle);
    }
    if (IsMask(item)) {
        return CONTAINER_STYLE_MASK;
    }
    if (IsSoul(item)) {
        return CONTAINER_STYLE_SOUL;
    }
    return GetCategoryStyle(category);
}

ContainerStyle Randomizer_GetContainerStyle(GetItemEntry item) {
    return GetStyleOf(item, Randomizer_AdjustItemCategory(item));
}

ContainerStyle Randomizer_GetBaseContainerStyle(GetItemEntry item) {
    return GetStyleOf(item, item.getItemCategory);
}

bool Randomizer_IsContainerStyleShown(void) {
    if (!CVarGetInteger(CVAR_ENHANCEMENT("ChestSizeAndTextureMatchContents"), 0)) {
        return false;
    }
    return !CVarGetInteger(CVAR_ENHANCEMENT("ChestSizeDependsStoneOfAgony"), 0) ||
           CHECK_QUEST_ITEM(QUEST_STONE_OF_AGONY);
}

Gfx* Randomizer_GetContainerPartDL(Actor* actor, ContainerPart part, GetItemEntry item, Gfx* hostDisplayList) {
    const SOHCustomItemRandomizer* custom = FindCustomRandomizer(item);
    ContainerStyleDraw draw = {};
    draw.structSize = sizeof(draw);
    draw.part = part;
    draw.style = Randomizer_GetContainerStyle(item);
    draw.set = custom != nullptr ? custom->containerSet : nullptr;
    draw.displayList = hostDisplayList;
    const bool keepsHostStyle = GameInteractor_Should(VB_DRAW_CONTAINER_STYLE, true, actor, &draw);
    return keepsHostStyle || draw.displayList == nullptr ? hostDisplayList : draw.displayList;
}

// Draws in the actor's model space, set up as Actor_Draw does before an actor's own draw.
bool Randomizer_DrawModContainerMarker(Actor* actor, ContainerPart part, GetItemEntry item) {
    Gfx* displayList = Randomizer_GetContainerPartDL(actor, part, item, nullptr);
    if (displayList == nullptr) {
        return false;
    }
    Matrix_Push();
    Matrix_SetTranslateRotateYXZ(actor->world.pos.x, actor->world.pos.y + (actor->shape.yOffset * actor->scale.y),
                                 actor->world.pos.z, &actor->shape.rot);
    Matrix_Scale(actor->scale.x, actor->scale.y, actor->scale.z, MTXMODE_APPLY);
    Gfx_DrawDListOpa(gPlayState, displayList);
    Matrix_Pop();
    return true;
}

static bool IsGoldSkulltula(const Actor* actor) {
    return actor->id == ACTOR_EN_SW && ((actor->params & 0xE000) >> 0xD) != 0;
}

// A gold Skulltula hands its params to the token it spawns, which is where the check lives.
static RandomizerCheck GetGoldSkulltulaCheck(const Actor* actor) {
    if (RAND_GET_OPTION(RSK_SHUFFLE_TOKENS).Is(RO_TOKENSANITY_OFF)) {
        return RC_UNKNOWN_CHECK;
    }
    return OTRGlobals::Instance->gRandomizer->GetCheckFromActor(ACTOR_EN_SI, gPlayState->sceneNum, actor->params);
}

static CheckIdentity IdentifyActorCheck(const Actor* actor) {
    if (actor->id == ACTOR_EN_COW && actor->params == 0 && RAND_GET_OPTION(RSK_SHUFFLE_COWS)) {
        return ShuffleCows_IdentifyCow(actor);
    }
    if (actor->id == ACTOR_OBJ_COMB) {
        const CheckIdentity* identity = ObjectExtension::GetInstance().Get<CheckIdentity>(actor);
        if (identity != nullptr) {
            return *identity;
        }
    }
    CheckIdentity identity;
    identity.randomizerInf = RAND_INF_MAX;
    identity.randomizerCheck = IsGoldSkulltula(actor) ? GetGoldSkulltulaCheck(actor) : RC_UNKNOWN_CHECK;
    return identity;
}

static bool IsCheckObtained(const CheckIdentity& identity) {
    return identity.randomizerInf != RAND_INF_MAX && Flags_GetRandomizerInf(identity.randomizerInf);
}

static uint8_t GetActorContainerStyle(Actor* actor) {
    if (!IS_RANDO || actor == nullptr || !CVarGetInteger(CVAR_ENHANCEMENT("ChestSizeAndTextureMatchContents"), 0)) {
        return CONTAINER_STYLE_NONE;
    }
    const CheckIdentity identity = IdentifyActorCheck(actor);
    if (identity.randomizerCheck == RC_UNKNOWN_CHECK || identity.randomizerCheck == RC_MAX ||
        IsCheckObtained(identity)) {
        return CONTAINER_STYLE_NONE;
    }
    if (!Randomizer_IsContainerStyleShown()) {
        return CONTAINER_STYLE_MAJOR;
    }
    const GetItemEntry item = Rando::Context::GetInstance()->GetFinalGIEntry(identity.randomizerCheck, true, GI_NONE);
    return Randomizer_GetContainerStyle(item);
}

static void PublishContainerStyleService() {
    ModApi_PublishHostService("rando.container_style", reinterpret_cast<void*>(GetActorContainerStyle));
}

static RegisterShipInitFunc registerContainerStyleService(PublishContainerStyleService);
