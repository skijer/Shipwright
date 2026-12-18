#include "wolf_internal.h"

static WolfJointPose sMorphPose[MAX_BONES];

static void StartMorph(f32 tpFrames);

void SampleAnimatedJoint(void* context, u32 bone, WolfJointPose* out) {
    SkinnedModel_SampleJoint(&gWolfModel, gWolf.clip, gWolf.frame, bone, out);
    if (gWolf.blendClip != NULL && gWolf.blendWeight > 0.0f) {
        WolfJointPose blend;
        f32 blendFrame = gWolf.frame / SkinnedModel_LoopLength(gWolf.clip) * SkinnedModel_LoopLength(gWolf.blendClip);
        SkinnedModel_SampleJoint(&gWolfModel, gWolf.blendClip, blendFrame, bone, &blend);
        SkinnedModel_BlendJointPose(out, &blend, gWolf.blendWeight, out);
    }
    if (gWolf.morphWeight > 0.0f) {
        SkinnedModel_BlendJointPose(out, &sMorphPose[bone], gWolf.morphWeight, out);
    }
    if (gWolf.rootOverride && gWolfModel.boneParent[bone] < 0) {
        out->translation[0] = gWolf.rootX;
        out->translation[2] = gWolf.rootZ;
    }
    AdjustWolfJoint(bone, out);
}

static const char* sNamedAnims[MAX_NAMED_ANIMS];
static s32 sNamedAnimCount;

const WolfClip* GetClip(WolfAnim anim) {
    if (anim >= WANM_COUNT) {
        return &gWolfModel.clips[SkinnedModel_FindClip(&gWolfModel, sNamedAnims[anim - WANM_COUNT])];
    }
    return &gWolfModel.clips[gWolf.clipIndex[anim]];
}

// Behaviour modules name their TP clips (wl_*); an id is handed out once and stays valid for the session.
WolfAnim FindWolfAnim(const char* name) {
    if (!gAssetsLoaded || SkinnedModel_FindClip(&gWolfModel, name) < 0) {
        return WANM_NONE;
    }
    for (s32 i = 0; i < sNamedAnimCount; i++) {
        if (strcmp(sNamedAnims[i], name) == 0) {
            return (WolfAnim)(WANM_COUNT + i);
        }
    }
    if (sNamedAnimCount >= MAX_NAMED_ANIMS) {
        return WANM_NONE;
    }
    sNamedAnims[sNamedAnimCount] = name;
    return (WolfAnim)(WANM_COUNT + sNamedAnimCount++);
}

// TP's initOldFrameMorf: the last drawn pose fades into the new animation; a negative length keeps the running fade.
static void StartMorph(f32 tpFrames) {
    if (tpFrames < 0.0f) {
        return;
    }
    if (tpFrames == 0.0f || !gWolfModel.hasPose) {
        gWolf.morphWeight = 0.0f;
        return;
    }
    memcpy(sMorphPose, gWolfModel.bonePose, sizeof(sMorphPose));
    gWolf.morphWeight = 1.0f;
    gWolf.morphStep = 1.0f / tpFrames;
}

void SetAnim(WolfAnim anim, f32 tpRate, f32 startFrame, f32 endFrame, f32 morph) {
    const WolfClip* clip = GetClip(anim);
    f32 last = clip->frameCount - 1.0f;

    StartMorph(morph);
    gWolf.anim = anim;
    gWolf.clip = clip;
    gWolf.blendClip = NULL;
    gWolf.blendWeight = 0.0f;
    gWolf.isDouble = false;
    gWolf.frame = MIN(startFrame, last);
    gWolf.prevFrame = gWolf.frame;
    gWolf.rate = tpRate;
    gWolf.end = (endFrame < 0.0f || endFrame > last) ? last : endFrame;
    gWolf.loop = false;
}

void SetAnimTp(WolfAnim anim, const TpAnm* params) {
    SetAnim(anim, params->speed, params->start, params->end, params->interp);
}

// TP's setDoubleAnimeWolf: two loops share one phase and blend by weight, the rate eased between theirs.
void SetDoubleAnim(f32 weight, f32 rateA, f32 rateB, WolfAnim animA, WolfAnim animB, f32 morph) {
    const WolfClip* clipA = GetClip(animA);
    const WolfClip* clipB = GetClip(animB);
    bool isNewPair = !gWolf.isDouble || gWolf.anim != animA || gWolf.blendAnim != animB;
    f32 phase = gWolf.isDouble ? gWolf.frame / SkinnedModel_LoopLength(gWolf.clip) : 0.0f;
    f32 lengthA = SkinnedModel_LoopLength(clipA);

    StartMorph(isNewPair && morph < 0.0f ? NORMAL_INTERP : morph);
    gWolf.anim = animA;
    gWolf.clip = clipA;
    gWolf.blendAnim = animB;
    gWolf.blendClip = clipB;
    gWolf.blendWeight = weight;
    gWolf.isDouble = true;
    gWolf.rate = rateA + weight * (rateB * lengthA / SkinnedModel_LoopLength(clipB) - rateA);
    gWolf.frame = phase * lengthA;
    if (isNewPair) {
        gWolf.prevFrame = gWolf.frame;
    }
    gWolf.end = lengthA;
    gWolf.loop = true;
}

void SetRootOverride(f32 side) {
    gWolf.rootOverride = true;
    gWolf.rootX = BASE_ROOT_X * side;
    gWolf.rootZ = BASE_ROOT_Z * side;
}

bool IsAnimDone(void) {
    return !gWolf.loop && gWolf.frame >= gWolf.end;
}

bool DidFramePass(f32 frame) {
    bool hasWrapped = gWolf.loop && gWolf.rate > 0.0f && gWolf.frame < gWolf.prevFrame;
    if (hasWrapped) {
        return gWolf.prevFrame < frame || gWolf.frame >= frame;
    }
    return gWolf.prevFrame < frame && gWolf.frame >= frame;
}

bool DidBlendFramePass(f32 blendFrame) {
    if (gWolf.blendClip == NULL) {
        return false;
    }
    f32 toBlend = SkinnedModel_LoopLength(gWolf.blendClip) / SkinnedModel_LoopLength(gWolf.clip);
    return gWolf.prevFrame * toBlend < blendFrame && gWolf.frame * toBlend >= blendFrame;
}

void AdvanceAnim(void) {
    f32 ticks = TpTicks();
    f32 next = gWolf.frame + gWolf.rate * ticks;

    gWolf.prevFrame = gWolf.frame;
    if (gWolf.loop) {
        next = fmodf(next, SkinnedModel_LoopLength(gWolf.clip));
        if (next < 0.0f) {
            next += SkinnedModel_LoopLength(gWolf.clip);
        }
    } else if (next > gWolf.end) {
        next = gWolf.end;
    }
    gWolf.frame = next;
    gWolf.morphWeight = MAX(0.0f, gWolf.morphWeight - gWolf.morphStep * ticks);
}
