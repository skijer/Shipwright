#include "rayman_blast.h"

#include "overlays/actors/ovl_En_Bom/z_en_bom.h"

// A bomb's blast grows by (rot.z + 8) units a frame for 10 frames and reaches boulders within rot.z * 10 + 80: 2
// gives RAYMAN_BLAST_METRES in both.
#define BLAST_GROWTH 2
// Marks Rayman 2's bombs, so their OoT sounds stay quiet under sound 297.
#define BLAST_MARK 0x5245
#define BLAST_HEIGHT 10.0f
#define ANY_DAMAGE 0xFFCFFFFF

static ColliderCylinderInit sStrikeInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0, { ANY_DAMAGE, 0x00, 0x00 }, { 0, 0x00, 0 }, TOUCH_ON | TOUCH_SFX_NORMAL, BUMP_NONE,
      OCELEM_NONE },
    { 0, 0, 0, { 0, 0, 0 } },
};

ColliderCylinderInit* RaymanBlast_GetStrikeInit(void) {
    return &sStrikeInit;
}

void RaymanBlast_Spawn(PlayState* play, Vec3f at) {
    EnBom* bomb = (EnBom*)Actor_Spawn(&play->actorCtx, play, ACTOR_EN_BOM, at.x, at.y + BLAST_HEIGHT, at.z,
                                      BLAST_MARK, 0, BLAST_GROWTH, BOMB_BODY);

    if (bomb == NULL) {
        return;
    }
    // The bomb builds its blast sphere's centre in its draw, which never runs once it blasts on its first update.
    bomb->timer = 1;
    bomb->explosionCollider.elements[0].dim.worldSphere.center.x = (s16)at.x;
    bomb->explosionCollider.elements[0].dim.worldSphere.center.y = (s16)(at.y + BLAST_HEIGHT);
    bomb->explosionCollider.elements[0].dim.worldSphere.center.z = (s16)at.z;
    bomb->explosionCollider.base.atFlags &= ~AT_TYPE_ENEMY;
}

void RaymanBlast_Strike(PlayState* play, ColliderCylinder* strike, Vec3f at, float radiusMetres, uint8_t damage) {
    Cylinder16* dim = &strike->dim;

    dim->radius = (int16_t)(radiusMetres * RAYMAN_GAME_UNITS_PER_METRE);
    dim->height = (int16_t)(dim->radius * 2);
    dim->pos.x = (int16_t)at.x;
    dim->pos.y = (int16_t)(at.y - dim->radius);
    dim->pos.z = (int16_t)at.z;
    strike->info.toucher.damage = damage;
    CollisionCheck_SetAT(play, &play->colChkCtx, &strike->base);
}

static void MuteBlastSounds(Actor* actor, int32_t kind, uint16_t* sfxId, bool* handled) {
    if (actor->home.rot.x == BLAST_MARK) {
        *handled = true;
    }
}

void RaymanBlast_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorPlaySfx, ACTOR_EN_BOM, MuteBlastSounds);
}
