#include "wolf_internal.h"

static f32 EmergeScale(void);

static const s32 kPawBones[4] = { 19, 24, 31, 36 };

static f32 EmergeScale(void) {
    return EMERGE_MIN_SCALE + (1.0f - EMERGE_MIN_SCALE) * gEmerge;
}

void SetActorModelMatrix(Actor* actor) {
    f32 scale = RenderScale() * EmergeScale();
    // TP bobs the swimming wolf in the draw only; the actor stays on the water surface.
    f32 drawY = actor->world.pos.y + GetWolfSwimSway();
    Matrix_SetTranslateRotateYXZ(actor->world.pos.x, drawY, actor->world.pos.z, &actor->shape.rot);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
}

void DrawWolfMesh(PlayState* play, Actor* actor) {
    if (gWolf.clip == NULL) {
        return;
    }
    SkinnedModel_Pose(&gWolfModel, SampleAnimatedJoint, NULL);
    SetActorModelMatrix(actor);
    SkinnedModel_Draw(&gWolfModel, play, MATRIX_NEWMTX(play->state.gfxCtx));
    DrawMidna(play, actor);
}

// TP scales s_ball_yami by a hundredth of the dome radius.
void DrawDome(PlayState* play, Actor* actor) {
    if (!gWolf.hasDome || !WolfDome_Load(gApi)) {
        return;
    }
    WolfDome_Draw(play, &actor->world.pos, TpLength(gWolf.domeRadius * 0.01f), gWolf.domeFrame);
}

bool GetJointWorldPos(Actor* actor, s32 joint, Vec3f* out) {
    if (!gWolfModel.hasPose) {
        return false;
    }
    const MtxF* bone = &gWolfModel.boneWorld[joint];
    f32 scale = RenderScale() * EmergeScale();
    f32 sin = Math_SinS(actor->shape.rot.y);
    f32 cos = Math_CosS(actor->shape.rot.y);
    f32 x = bone->xw * scale;
    f32 z = bone->zw * scale;

    out->x = actor->world.pos.x + x * cos + z * sin;
    out->y = actor->world.pos.y + bone->yw * scale;
    out->z = actor->world.pos.z - x * sin + z * cos;
    return true;
}

bool GetPawWorldPos(Actor* actor, s32 paw, Vec3f* out) {
    return GetJointWorldPos(actor, kPawBones[paw], out);
}

// DrawFeet only knows two feet: it runs twice, front paws then hind paws, swapping feetPos underneath it.
void DrawWolfShadow(Actor* actor, Lights* lights, PlayState* play) {
    Vec3f paws[4];
    for (s32 i = 0; i < 4; i++) {
        if (!GetPawWorldPos(actor, i, &paws[i])) {
            ActorShadow_DrawFeet(actor, lights, play);
            return;
        }
    }
    f32 shadowScale = actor->shape.shadowScale;
    actor->shape.shadowScale = shadowScale * PAW_SHADOW_SCALE;
    actor->shape.feetPos[0] = paws[2];
    actor->shape.feetPos[1] = paws[3];
    if (actor->world.pos.y - actor->floorHeight <= HIND_SHADOW_MAX_HEIGHT) {
        ActorShadow_DrawFeet(actor, lights, play);
    }
    actor->shape.feetPos[0] = paws[0];
    actor->shape.feetPos[1] = paws[1];
    ActorShadow_DrawFeet(actor, lights, play);
    actor->shape.shadowScale = shadowScale;
}

void PlaceFeet(Actor* actor) {
    if (!GetPawWorldPos(actor, 0, &actor->shape.feetPos[0]) || !GetPawWorldPos(actor, 1, &actor->shape.feetPos[1])) {
        actor->shape.feetPos[0] = actor->world.pos;
        actor->shape.feetPos[1] = actor->world.pos;
    }
    actor->shape.shadowDraw = DrawWolfShadow;
}
