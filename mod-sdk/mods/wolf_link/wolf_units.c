#include "wolf_internal.h"

f32 RenderScale(void) {
    f32 scale = CVarGetFloat("gMods.WolfLink.Scale", 0.3f);
    return scale < 0.05f ? 0.3f : scale;
}

// TP runs 30 ticks a second; OoT runs its logic once every R_UPDATE_RATE / 60 seconds.
f32 TpTicks(void) {
    return R_UPDATE_RATE * 0.5f;
}

// The wolf is drawn at RenderScale, so TP lengths shrink by it and the wolf keeps its own proportions.
f32 TpLength(f32 tp) {
    return tp * RenderScale();
}

f32 TpSpeed(f32 tp) {
    return TpLength(tp) * TpTicks();
}

f32 TpAccel(f32 tp) {
    return TpSpeed(tp) * TpTicks();
}

f32 ToTpSpeed(f32 speed) {
    return speed / TpSpeed(1.0f);
}

s16 TpFrames(f32 tp) {
    return (s16)(tp / TpTicks() + 0.5f);
}

s32 AngleDistance(s16 a, s16 b) {
    return ABS((s16)(a - b));
}

void ChaseF(f32* value, f32 target, f32 tpStep) {
    Math_StepToF(value, target, tpStep * TpTicks());
}

// TP's cLib_addCalcAngleS over the TP ticks one OoT frame spans.
void AddCalcAngle(s16* angle, s16 target, s16 scale, s16 maxStep, s16 minStep) {
    f32 ticks = TpTicks();
    s16 difference = (s16)(target - *angle);
    if (difference == 0) {
        return;
    }
    f32 step = difference * (1.0f - powf(1.0f - 1.0f / scale, ticks));
    f32 stepMin = minStep * ticks;
    if (fabsf(step) > stepMin) {
        step = CLAMP(step, -maxStep * ticks, maxStep * ticks);
        *angle = (s16)(*angle + (s16)step);
    } else if (ABS(difference) <= stepMin) {
        *angle = target;
    } else {
        *angle = (s16)(*angle + (difference > 0 ? stepMin : -stepMin));
    }
}

// TP's cLib_addCalc over the TP ticks one OoT frame spans.
void AddCalcF(f32* value, f32 target, f32 scale, f32 maxStep, f32 minStep) {
    f32 ticks = TpTicks();
    f32 step = (target - *value) * (1.0f - powf(1.0f - scale, ticks));
    if (fabsf(step) < minStep * ticks) {
        Math_StepToF(value, target, minStep * ticks);
        return;
    }
    *value += CLAMP(step, -maxStep * ticks, maxStep * ticks);
}

bool IsLiveActor(PlayState* play, Actor* wanted) {
    for (s32 category = 0; category < ACTORCAT_MAX; category++) {
        for (Actor* actor = play->actorCtx.actorLists[category].head; actor != NULL; actor = actor->next) {
            if (actor == wanted) {
                return actor->update != NULL;
            }
        }
    }
    return false;
}
