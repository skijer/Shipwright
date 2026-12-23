// The killing bite skips OoT's collision: hung on, these enemies flinch out of their hurtbox between bites. Each runs
// its own lethal-hit branch instead, whose death setup also reports the defeat.
#include "wolf_hang_kill.h"

#ifndef S2H_MOD
#include "overlays/actors/ovl_En_Test/z_en_test.h"
#include "overlays/actors/ovl_En_Zf/z_en_zf.h"

void EnZf_SetupDie(EnZf* lizalfos);
void func_808630F0(EnTest* stalfos, PlayState* play);

#define LIZALFOS_DROP 0x40
#define DINOLFOS_DROP 0xE0
#define HIT_FLASH_FRAMES 8

bool IsHangKillTarget(const Actor* enemy) {
    return enemy->id == ACTOR_EN_ZF || enemy->id == ACTOR_EN_TEST;
}

static void KillLizalfos(PlayState* play, EnZf* lizalfos) {
    Actor* actor = &lizalfos->actor;
    Audio_PlayActorSound2(actor, NA_SE_EN_RIZA_CRY);
    Actor_SetColorFilter(actor, 0x4000, 255, 0, HIT_FLASH_FRAMES);
    EnZf_SetupDie(lizalfos);
    s16 drop = actor->params == ENZF_TYPE_DINOLFOS ? DINOLFOS_DROP : LIZALFOS_DROP;
    Item_DropCollectibleRandom(play, actor, &actor->world.pos, drop);
    Enemy_StartFinishingBlow(play, actor);
}

// The wolf hangs behind its prey, so the Stalfos falls as from a blow at its back.
static void KillStalfos(PlayState* play, EnTest* stalfos) {
    func_808630F0(stalfos, play);
    Enemy_StartFinishingBlow(play, &stalfos->actor);
}

void KillHungEnemy(PlayState* play, Actor* enemy) {
    if (enemy->colChkInfo.health == 0) {
        return;
    }
    enemy->colChkInfo.health = 0;
    switch (enemy->id) {
        case ACTOR_EN_ZF:
            KillLizalfos(play, (EnZf*)enemy);
            break;
        case ACTOR_EN_TEST:
            KillStalfos(play, (EnTest*)enemy);
            break;
        default:
            Actor_Kill(enemy);
            break;
    }
}
#endif
