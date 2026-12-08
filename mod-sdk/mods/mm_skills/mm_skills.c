
#include <stdarg.h>
#include <stdbool.h>
#include <string.h>

#include "z64items.h"

#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "overlays/actors/ovl_En_Ossan/z_en_ossan.h"

static const char* const sRequiredHooks[] = { "OnModVanillaBehavior" };
static const SOHModRequirements sRequirements = { sizeof(SOHModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };

static const SOHModApi* sApi;

typedef enum {
    SPOKEN_NONE,
    SPOKEN_DEKU,
    SPOKEN_KOKIRI,
    SPOKEN_GERUDO,
    SPOKEN_GORON,
    SPOKEN_ZORA,
    SPOKEN_HYLIAN,
} SpokenLanguage;

static bool IsFormActive(const char* key) {
    const char* form = sApi->GetActiveForm();
    return form != NULL && strcmp(form, key) == 0;
}

// Mirrors the host's Shuffle Speak table: whoever it gates and is not listed here speaks Hylian.
static SpokenLanguage GetLanguage(Actor* actor) {
    switch (actor->id) {
        case ACTOR_EN_DNS:
        case ACTOR_EN_DNT_JIJI:
        case ACTOR_EN_HINTNUTS:
        case ACTOR_EN_KAKASI:
        case ACTOR_EN_KAKASI2:
        case ACTOR_EN_KAKASI3:
        case ACTOR_OBJ_DEKUJR:
            return SPOKEN_DEKU;
        case ACTOR_EN_KO:
        case ACTOR_EN_SA:
        case ACTOR_EN_MD:
        case ACTOR_EN_SKJ:
            return SPOKEN_KOKIRI;
        case ACTOR_EN_GE1:
        case ACTOR_EN_GE3:
        case ACTOR_EN_NB:
            return SPOKEN_GERUDO;
        case ACTOR_EN_GO:
        case ACTOR_EN_GO2:
        case ACTOR_EN_GM:
        case ACTOR_EN_DU:
            return SPOKEN_GORON;
        case ACTOR_EN_DIVING_GAME:
        case ACTOR_EN_KZ:
        case ACTOR_EN_RU1:
        case ACTOR_EN_RU2:
        case ACTOR_EN_ZO:
            return SPOKEN_ZORA;
        case ACTOR_EN_OSSAN:
            switch (actor->params) {
                case OSSAN_TYPE_KOKIRI:
                    return SPOKEN_KOKIRI;
                case OSSAN_TYPE_GORON:
                    return SPOKEN_GORON;
                case OSSAN_TYPE_ZORA:
                    return SPOKEN_ZORA;
                default:
                    return SPOKEN_HYLIAN;
            }
        default:
            return SPOKEN_HYLIAN;
    }
}

static bool FormSpeaks(SpokenLanguage language) {
    switch (language) {
        case SPOKEN_DEKU:
        case SPOKEN_KOKIRI:
            return IsFormActive("nei.deku");
        case SPOKEN_GERUDO:
            return IsFormActive("nei.gerudo");
        case SPOKEN_GORON:
            return IsFormActive("nei.goron");
        case SPOKEN_ZORA:
            return IsFormActive("nei.zora");
        case SPOKEN_HYLIAN:
            return IsFormActive("nei.fierce_deity");
        default:
            return false;
    }
}

// The shadowy dealers deal with a Garo whatever their tongue.
static bool IsShadowyDealer(Actor* actor) {
    return actor->id == ACTOR_EN_GB || actor->id == ACTOR_EN_SSH || actor->id == ACTOR_EN_JS;
}

static void SpeakNatively(bool* should, va_list args) {
    if (*should || gPlayState == NULL) {
        return;
    }
    Actor* talkActor = GET_PLAYER(gPlayState)->talkActor;
    if (talkActor == NULL) {
        return;
    }
    if (FormSpeaks(GetLanguage(talkActor)) || (IsShadowyDealer(talkActor) && IsFormActive("nei.garo"))) {
        *should = true;
    }
}

static bool IsBusinessScrubNearby(void) {
    for (Actor* actor = gPlayState->actorCtx.actorLists[ACTORCAT_BG].head; actor != NULL; actor = actor->next) {
        if (actor->id == ACTOR_EN_DNS && actor->xzDistToPlayer < 130.0f) {
            return true;
        }
    }
    return false;
}

static void SpeakDekuNatively(bool* should, va_list args) {
    if (!*should && gPlayState != NULL && IsFormActive("nei.deku") && IsBusinessScrubNearby()) {
        *should = true;
    }
}

SOH_MOD_EXPORT void ModSetApi(const SOHModApi* api) {
    sApi = api;
}

SOH_MOD_EXPORT const SOHModRequirements* ModGetRequirements(void) {
    return &sRequirements;
}

SOH_MOD_EXPORT void ModInit(void) {
    if (!SOH_MOD_API_HAS(sApi, RegisterVB) || !SOH_MOD_API_HAS(sApi, GetActiveForm)) {
        return;
    }
    sApi->RegisterVB(VB_SPEAK, SpeakNatively);
    sApi->RegisterVB(VB_BUSINESS_SCRUB_SPEAK, SpeakDekuNatively);
}
