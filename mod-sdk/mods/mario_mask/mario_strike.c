#include "mario_strike.h"

static ColliderCylinderInit sStrikeInit = MARIO_ATTACK_CYLINDER_INIT(0, 0, 0, 0, 0);

void MarioStrike_Set(PlayState* play, Player* player, MarioStrike* strike, const MarioBlow* blow, Vec3f position) {
    ColliderCylinder* collider = &strike->collider;

    Collider_InitCylinder(play, collider);
    Collider_SetCylinder(play, collider, &player->actor, &sStrikeInit);
    MARIO_AT_DAMAGE(collider).dmgFlags = blow->damageFlags;
    MARIO_AT_DAMAGE(collider).damage = blow->damage;
    collider->dim.radius = blow->radius;
    collider->dim.height = blow->height;
    collider->dim.pos.x = (s16)position.x;
    collider->dim.pos.y = (s16)position.y;
    collider->dim.pos.z = (s16)position.z;
    CollisionCheck_SetAT(play, &play->colChkCtx, &collider->base);
}

bool MarioStrike_HasConnected(const MarioStrike* strike) {
    return (strike->collider.base.atFlags & AT_HIT) != 0;
}

void MarioStrike_Clear(MarioStrike* strike) {
    strike->collider.base.atFlags &= ~AT_HIT;
}
