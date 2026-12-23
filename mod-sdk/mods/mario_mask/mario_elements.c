#include "mario_elements.h"

#include <math.h>

#ifdef S2H_MOD
#include "overlays/actors/ovl_Obj_Ice_Poly/z_obj_ice_poly.h"
#else
#include "overlays/actors/ovl_Bg_Ice_Shelter/z_bg_ice_shelter.h"
#endif

#define VICTIM_MAX 12
#define FREEZE_FRAMES 60
#define RED_ICE_REACH 30.0f

#ifdef S2H_MOD
#define ICE_ARROW_ENTRY 12
#define FROZEN_COLOR COLORFILTER_COLORFLAG_BLUE, 255, COLORFILTER_BUFFLAG_OPA
#define PLAY_FREEZE_SOUND(actor) Actor_PlaySfx(actor, NA_SE_PL_FREEZE_S)
#define RED_ICE_CATEGORY ACTORCAT_ITEMACTION
#else
#define FROZEN_COLOR 0, 255, 0
#define PLAY_FREEZE_SOUND(actor) Audio_PlayActorSound2(actor, NA_SE_PL_FREEZE_S)
#define RED_ICE_CATEGORY ACTORCAT_BG
#define FROZEN_OCTOROK_KEY "mm.frozen_octorok"
#endif

typedef struct Victim {
    Actor* actor;
    uint8_t damage;
    uint8_t damageEffect;
} Victim;

static const SOHModApi* sApi;
static Victim sVictims[VICTIM_MAX];

void MarioElements_Register(const SOHModApi* api) {
    sApi = api;
}

void MarioElements_Reset(void) {
    for (int32_t index = 0; index < VICTIM_MAX; index++) {
        sVictims[index].actor = NULL;
    }
}

#ifdef S2H_MOD
static bool HasOwnIceReaction(const Actor* actor) {
    const DamageTable* table = actor->colChkInfo.damageTable;

    return table != NULL && (table->attack[ICE_ARROW_ENTRY] >> 4) != 0;
}
#else
static int16_t FindModActorId(const char* key) {
    return SOH_MOD_API_HAS(sApi, GetActorId) ? sApi->GetActorId(key) : -1;
}

static bool HasOwnIceReaction(const Actor* actor) {
    return actor->id == ACTOR_EN_OKUTA && FindModActorId(FROZEN_OCTOROK_KEY) >= 0;
}
#endif

static bool IsListed(PlayState* play, const Actor* wanted, int32_t category) {
    for (Actor* actor = MARIO_FIRST_ACTOR(play, category); actor != NULL; actor = actor->next) {
        if (actor == wanted) {
            return true;
        }
    }
    return false;
}

static void Freeze(Actor* actor) {
    actor->freezeTimer = FREEZE_FRAMES;
    Actor_SetColorFilter(actor, FROZEN_COLOR, FREEZE_FRAMES);
    PLAY_FREEZE_SOUND(actor);
}

static Victim* FindVictim(const Actor* actor) {
    for (int32_t index = 0; index < VICTIM_MAX; index++) {
        if (sVictims[index].actor == actor) {
            return &sVictims[index];
        }
    }
    return NULL;
}

// The game drops the damage a frozen actor is owed, so it is kept for the frame it thaws.
void MarioElements_FreezeEnemy(PlayState* play, Actor* struck) {
    if (struck == NULL || struck->update == NULL || struck->colChkInfo.health == 0 ||
        (struck->category != ACTORCAT_ENEMY && struck->category != ACTORCAT_BOSS) || HasOwnIceReaction(struck) ||
        FindVictim(struck) != NULL) {
        return;
    }

    Victim* victim = FindVictim(NULL);

    if (victim != NULL) {
        *victim = (Victim){ struck, struck->colChkInfo.damage, struck->colChkInfo.damageEffect };
    }
    Freeze(struck);
}

static void ThawVictim(PlayState* play, Victim* victim) {
    Actor* actor = victim->actor;

    if (!IsListed(play, actor, ACTORCAT_ENEMY) && !IsListed(play, actor, ACTORCAT_BOSS)) {
        victim->actor = NULL;
        return;
    }
    if (actor->freezeTimer > 1) {
        return;
    }
    if (actor->freezeTimer == 1) {
        actor->colChkInfo.damage = victim->damage;
        actor->colChkInfo.damageEffect = victim->damageEffect;
    }
    victim->actor = NULL;
}

void MarioElements_Update(PlayState* play) {
    for (int32_t index = 0; index < VICTIM_MAX; index++) {
        if (sVictims[index].actor != NULL) {
            ThawVictim(play, &sVictims[index]);
        }
    }
}

static bool IsInReach(const Vec3f* position, const Actor* ice, const Cylinder16* shape) {
    const float height = position->y - ice->world.pos.y;

    return hypotf(position->x - ice->world.pos.x, position->z - ice->world.pos.z) < shape->radius + RED_ICE_REACH &&
           height > -RED_ICE_REACH && height < shape->height + RED_ICE_REACH;
}

// Ocarina of Time's red ice answers only to the blue fire actor, never to a damage flag.
static bool MeltIfReached(PlayState* play, Actor* actor, const Vec3f* position) {
#ifdef S2H_MOD
    const ObjIcePoly* ice = (const ObjIcePoly*)actor;

    if (actor->id != ACTOR_OBJ_ICE_POLY || ice->switchFlag == OBJICEPOLY_SWITCH_FLAG_NONE ||
        !IsInReach(position, actor, &ice->colliders1[0].dim)) {
        return false;
    }
    Flags_SetSwitch(play, ice->switchFlag);
#else
    if (actor->id != ACTOR_BG_ICE_SHELTER || !IsInReach(position, actor, &((BgIceShelter*)actor)->cylinder1.dim)) {
        return false;
    }
    Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ICE_HONO, actor->world.pos.x, actor->world.pos.y, actor->world.pos.z, 0,
                0, 0, 0);
#endif
    return true;
}

bool MarioElements_MeltRedIce(PlayState* play, const Vec3f* position) {
    for (Actor* actor = MARIO_FIRST_ACTOR(play, RED_ICE_CATEGORY); actor != NULL; actor = actor->next) {
        if (MeltIfReached(play, actor, position)) {
            return true;
        }
    }
    return false;
}
