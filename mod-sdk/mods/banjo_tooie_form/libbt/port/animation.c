#include "generated/entrypoints.h"

#include <stdlib.h>

#include "port.h"
#include "pose.h"
#include "assets.h"
#include "../decomp/include/core2/anctrl.h"
#include "../decomp/include/core2/1E64F00.h"
#include "../decomp/include/core2/1EB2840.h"

/*
 * Replacement for core2/anctrl.c and the pose state of core2/1E64F00.c. The timer drives state timing
 * with or without a ROM; with one, func_8008B304 also samples the animation into bone transform lists.
 */
typedef enum PlaybackType {
    PLAYBACK_NONE,
    PLAYBACK_ONCE,
    PLAYBACK_LOOP,
    PLAYBACK_STOPPED,
    PLAYBACK_LOOP_SUBRANGE
} PlaybackType;

typedef enum TimingSource {
    TIMING_GAME_DELTA,
    TIMING_FIXED_30FPS,
    TIMING_INTRO_SYNC
} TimingSource;

typedef enum PoseCommand {
    POSE_COMMAND_NONE,
    POSE_COMMAND_BLEND_FROM_CURRENT,
    POSE_COMMAND_RESET_CURRENT
} PoseCommand;

/* 1E64F00 double-buffers the output pose and samples a blend target into a third list. */
typedef enum PoseBuffer {
    POSE_BUFFER_FIRST,
    POSE_BUFFER_SECOND,
    POSE_BUFFER_BLEND_TARGET,
    POSE_BUFFER_COUNT
} PoseBuffer;

typedef struct PoseState {
    s32 boneLists[POSE_BUFFER_COUNT];
    PoseBuffer currentBuffer;
    PoseCommand pendingCommand;
    bool hasTransitionFinished;
    bool isWaitingForFirstAnimation;
    bool isLooping;
} PoseState;

typedef struct AnimationTimer {
    f32 previousTimer;
    f32 timer;
    f32 subrangeStart;
    f32 subrangeEnd;
    f32 duration;
    f32 transitionDuration;
    f32 transitionProgress;
    f32 startPosition;
    AssetId requestedIndex;
    AssetId playingIndex;
    PlaybackType playbackType;
    TimingSource timingSource;
    bool isForward;
    bool isSmoothTransition;
    bool hasExplicitStart;
    bool isBlending;
    bool isLoopingPlayback;
    void (*poseCallback)(s32, s32);
    s32 poseCallbackArgument;
    PoseState pose;
} AnimationTimer;

#define FIXED_30FPS_DELTA 0.033333f
#define TIMER_MAX 0.999999f

static AnimationTimer* AsTimer(AnimCtrl* control)
{
    return (AnimationTimer*)control;
}

static f32 GetTimingDelta(const AnimationTimer* timer)
{
    if (timer->timingSource == TIMING_FIXED_30FPS) {
        return FIXED_30FPS_DELTA;
    }
    return time_getDelta();
}

static f32 KeepFraction(f32 value)
{
    return value - (f32)(s32)value;
}

static void AdvanceTransition(AnimationTimer* timer)
{
    if (!timer->isBlending) {
        return;
    }
    f32 progress = timer->transitionProgress + GetTimingDelta(timer) / timer->transitionDuration;
    if (progress >= 1.0f) {
        progress = 1.0f;
        timer->isBlending = false;
        timer->pose.hasTransitionFinished = true;
    }
    timer->transitionProgress = progress;
}

static f32 CalculateTimerStep(AnimationTimer* timer)
{
    AdvanceTransition(timer);
    timer->previousTimer = timer->timer;
    f32 step = GetTimingDelta(timer) / timer->duration;
    return timer->isForward ? step : -step;
}

static void AdvanceOnce(AnimationTimer* timer)
{
    f32 next = timer->timer + CalculateTimerStep(timer);
    if (next < 0.0f) {
        timer->timer = 0.0f;
        anctrl_setPlaybackType((AnimCtrl*)timer, PLAYBACK_STOPPED);
        return;
    }
    if (next > timer->subrangeEnd || next > TIMER_MAX) {
        next = next > timer->subrangeEnd ? timer->subrangeEnd : next;
        timer->timer = next > TIMER_MAX ? TIMER_MAX : next;
        anctrl_setPlaybackType((AnimCtrl*)timer, PLAYBACK_STOPPED);
        return;
    }
    timer->timer = KeepFraction(next);
}

static void AdvanceLoop(AnimationTimer* timer)
{
    f32 next = timer->timer + CalculateTimerStep(timer);
    if (next < 0.0f) {
        next += 1.0f;
    }
    timer->timer = KeepFraction(next);
}

static void AdvanceLoopSubrange(AnimationTimer* timer)
{
    f32 next = timer->timer + CalculateTimerStep(timer);
    if (timer->subrangeEnd <= next) {
        f32 span = timer->subrangeEnd - timer->subrangeStart;
        next = timer->subrangeStart + KeepFraction((next - timer->subrangeStart) / span) * span;
    }
    timer->timer = next;
}

static void ApplyStartPosition(AnimationTimer* timer)
{
    if (timer->hasExplicitStart) {
        timer->timer = timer->startPosition;
    } else {
        timer->timer = timer->isForward ? 0.0f : TIMER_MAX;
    }
    timer->previousTimer = timer->timer;
}

static void ApplyDefaults(AnimationTimer* timer, f32 duration)
{
    timer->hasExplicitStart = false;
    timer->previousTimer = 0.0f;
    timer->startPosition = 0.0f;
    timer->isSmoothTransition = true;
    timer->subrangeStart = 0.0f;
    timer->subrangeEnd = 1.0f;
    timer->duration = duration;
    timer->transitionDuration = 0.2f;
    timer->isForward = true;
    timer->timingSource = TIMING_GAME_DELTA;
}

static bool HasPoseBuffer(const PoseState* pose, PoseBuffer buffer)
{
    return pose->boneLists[buffer] != 0;
}

/* func_8008BCEC: the original allocates a buffer the first time it is used. */
static BoneTransformList* AcquirePoseBuffer(PoseState* pose, PoseBuffer buffer)
{
    if (pose->boneLists[buffer] == 0) {
        pose->boneLists[buffer] = AllocateBoneTransformList();
    }
    return GetBoneTransformList(pose->boneLists[buffer]);
}

static void ResetPoseBuffer(PoseState* pose, PoseBuffer buffer)
{
    BoneTransformList* list = AcquirePoseBuffer(pose, buffer);
    if (list != NULL) {
        ResetBoneTransformList(list);
    }
}

static PoseBuffer GetOtherPoseBuffer(const PoseState* pose)
{
    return pose->currentBuffer == POSE_BUFFER_FIRST ? POSE_BUFFER_SECOND : POSE_BUFFER_FIRST;
}

static void SampleIntoPoseBuffer(AnimationTimer* timer, PoseBuffer buffer)
{
    BoneTransformList* list = AcquirePoseBuffer(&timer->pose, buffer);
    const u8* animation = asset_load(timer->playingIndex);
    if (list == NULL || animation == NULL || GetAssetType(timer->playingIndex) != ASSET_TYPE_ANIMATION) {
        return;
    }
    SampleAnimation(animation, timer->timer, timer->pose.isLooping, list);
}

static void ApplyPendingPoseCommand(PoseState* pose)
{
    if (pose->pendingCommand == POSE_COMMAND_BLEND_FROM_CURRENT && !pose->isWaitingForFirstAnimation) {
        if (HasPoseBuffer(pose, pose->currentBuffer)) {
            pose->currentBuffer = GetOtherPoseBuffer(pose);
            ResetPoseBuffer(pose, POSE_BUFFER_BLEND_TARGET);
        }
    } else if (pose->pendingCommand == POSE_COMMAND_RESET_CURRENT) {
        ResetPoseBuffer(pose, pose->currentBuffer);
    }
    pose->pendingCommand = POSE_COMMAND_NONE;
}

/* func_8008BEB4: while a smooth start blends, the output lerps from the last pose to the new animation. */
static void EvaluatePose(AnimationTimer* timer)
{
    PoseState* pose = &timer->pose;
    ApplyPendingPoseCommand(pose);
    PoseBuffer other = GetOtherPoseBuffer(pose);
    bool isBlending = timer->transitionProgress < 1.0f || pose->hasTransitionFinished;
    if (isBlending && HasPoseBuffer(pose, other) && !pose->isWaitingForFirstAnimation) {
        pose->hasTransitionFinished = false;
        SampleIntoPoseBuffer(timer, POSE_BUFFER_BLEND_TARGET);
        BoneTransformList* output = AcquirePoseBuffer(pose, pose->currentBuffer);
        BoneTransformList* from = AcquirePoseBuffer(pose, other);
        BoneTransformList* to = AcquirePoseBuffer(pose, POSE_BUFFER_BLEND_TARGET);
        if (output != NULL && from != NULL && to != NULL) {
            BlendBoneTransformLists(output, from, to, timer->transitionProgress);
        }
        return;
    }
    SampleIntoPoseBuffer(timer, pose->currentBuffer);
    if (pose->isWaitingForFirstAnimation && timer->playingIndex != 0) {
        pose->isWaitingForFirstAnimation = false;
    }
}

AnimCtrl* func_8008AD80(s32 unused)
{
    AnimationTimer* timer = calloc(1, sizeof(AnimationTimer));
    ApplyDefaults(timer, 2.1234f);
    timer->playbackType = PLAYBACK_NONE;
    timer->isLoopingPlayback = true;
    timer->transitionProgress = 1.0f;
    timer->pose.isWaitingForFirstAnimation = true;
    return (AnimCtrl*)timer;
}

void func_8008ADBC(AnimCtrl* control)
{
    AnimationTimer* timer = AsTimer(control);
    for (s32 buffer = 0; buffer < POSE_BUFFER_COUNT; buffer++) {
        FreeBoneTransformList(timer->pose.boneLists[buffer]);
    }
    free(control);
}

void func_8008ADE4(AnimCtrl* control)
{
    if (control == NULL) {
        return;
    }
    AnimationTimer* timer = AsTimer(control);
    switch (timer->playbackType) {
        case PLAYBACK_ONCE:
            AdvanceOnce(timer);
            break;
        case PLAYBACK_LOOP:
            AdvanceLoop(timer);
            break;
        case PLAYBACK_STOPPED:
            AdvanceTransition(timer);
            timer->previousTimer = timer->timer;
            break;
        case PLAYBACK_LOOP_SUBRANGE:
            AdvanceLoopSubrange(timer);
            break;
        case PLAYBACK_NONE:
            return;
        default:
            LogMessage(BT_LOG_WARNING, "anctrl: unknown playback type %d", timer->playbackType);
            return;
    }
    timer->pose.isLooping = timer->isLoopingPlayback;
}

AnimCtrl* func_8008AEB4(AnimCtrl* control)
{
    return control;
}

/* The ROM returns the pose state embedded in the controller; here the timer is that state. */
void* func_8008AEDC(AnimCtrl* control)
{
    return control;
}

f32 func_8008C0C8(void* poseState)
{
    return AsTimer((AnimCtrl*)poseState)->timer;
}

void anctrl_setIndex(AnimCtrl* control, AssetId index)
{
    AsTimer(control)->requestedIndex = index;
}

AssetId anctrl_getIndex(AnimCtrl* control)
{
    return AsTimer(control)->playingIndex;
}

void func_8008AEE4(AnimCtrl* control, void (*poseCallback)(s32, s32))
{
    AsTimer(control)->poseCallback = poseCallback;
}

void func_8008AF04(AnimCtrl* control, s32 poseCallbackArgument)
{
    AsTimer(control)->poseCallbackArgument = poseCallbackArgument;
}

/* Sets the loop playback type without its loop flag, as the original writes the type byte directly. */
void anctrl_reset(AnimCtrl* control)
{
    AnimationTimer* timer = AsTimer(control);
    timer->playbackType = PLAYBACK_LOOP;
    ApplyDefaults(timer, 2.5678f);
}

void anctrl_start(AnimCtrl* control)
{
    AnimationTimer* timer = AsTimer(control);
    bool isBlending = timer->isSmoothTransition && timer->playingIndex != 0;
    timer->pose.pendingCommand = isBlending ? POSE_COMMAND_BLEND_FROM_CURRENT : POSE_COMMAND_RESET_CURRENT;
    timer->playingIndex = timer->requestedIndex;
    ApplyStartPosition(timer);
    timer->isBlending = isBlending;
    timer->transitionProgress = isBlending ? 0.0f : 1.0f;
}

void func_8008B10C(AnimCtrl* control, f32 position)
{
    AsTimer(control)->timer = position;
}

void anctrl_setPlaybackType(AnimCtrl* control, s32 playbackType)
{
    AnimationTimer* timer = AsTimer(control);
    timer->playbackType = (PlaybackType)playbackType;
    switch (playbackType) {
        case PLAYBACK_ONCE:
        case PLAYBACK_STOPPED:
            timer->isLoopingPlayback = false;
            break;
        case PLAYBACK_LOOP:
        case PLAYBACK_LOOP_SUBRANGE:
            timer->isLoopingPlayback = true;
            break;
        default:
            break;
    }
}

s32 anctrl_getPlaybackType(AnimCtrl* control)
{
    return AsTimer(control)->playbackType;
}

void func_8008B188(AnimCtrl* control, s32 isForward)
{
    AsTimer(control)->isForward = isForward != 0;
}

s32 func_8008B28C(AnimCtrl* control)
{
    return AsTimer(control)->isForward;
}

void anctrl_setSmoothTransition(AnimCtrl* control, s32 isSmooth)
{
    AsTimer(control)->isSmoothTransition = isSmooth != 0;
}

void anctrl_setDuration(AnimCtrl* control, f32 duration)
{
    AsTimer(control)->duration = duration;
}

f32 func_8008B2AC(AnimCtrl* control)
{
    return AsTimer(control)->duration;
}

void func_8008B1C8(AnimCtrl* control, f32 transitionDuration)
{
    AsTimer(control)->transitionDuration = transitionDuration;
}

void anctrl_setSubrange(AnimCtrl* control, f32 start, f32 end)
{
    AnimationTimer* timer = AsTimer(control);
    timer->subrangeStart = KeepFraction(start);
    timer->subrangeEnd = end != 1.0f ? KeepFraction(end) : end;
}

void anctrl_setStart(AnimCtrl* control, f32 start)
{
    AnimationTimer* timer = AsTimer(control);
    timer->hasExplicitStart = true;
    timer->startPosition = start;
}

f32 anctrl_getAnimTimer(AnimCtrl* control)
{
    return AsTimer(control)->timer;
}

void func_8008B2E8(AnimCtrl* control, s32 timingSource)
{
    AsTimer(control)->timingSource = (TimingSource)timingSource;
}

/* Poses need animation data, so without a ROM this keeps the timer-only behaviour. */
void func_8008B304(AnimCtrl* control)
{
    if (control == NULL || !AreRomAssetsLoaded()) {
        return;
    }
    AnimationTimer* timer = AsTimer(control);
    EvaluatePose(timer);
    if (timer->poseCallback != NULL) {
        timer->poseCallback(timer->pose.boneLists[timer->pose.currentBuffer], timer->poseCallbackArgument);
    }
}

s32 anctrl_isStopped(AnimCtrl* control)
{
    return AsTimer(control)->playbackType == PLAYBACK_STOPPED;
}

/* True when the timer crossed `position` during the last update, wrap-around included. */
int anctrl_isAt(AnimCtrl* control, f32 position)
{
    AnimationTimer* timer = AsTimer(control);
    f32 current = timer->timer;
    f32 previous = timer->previousTimer;
    if (current == previous) {
        return 0;
    }
    if (timer->isForward) {
        if (previous < current) {
            return previous <= position && position < current;
        }
        return previous <= position || position < current;
    }
    if (current < previous) {
        return position <= previous && current < position;
    }
    return position <= previous || current < position;
}

/* Returns the current pose's bone transform list handle. */
s32 func_8008B4D4(AnimCtrl* control)
{
    if (control == NULL || !AreRomAssetsLoaded()) {
        return 0;
    }
    AnimationTimer* timer = AsTimer(control);
    AcquirePoseBuffer(&timer->pose, timer->pose.currentBuffer);
    return timer->pose.boneLists[timer->pose.currentBuffer];
}

s32 func_8008B4F4(void)
{
    return (s32)sizeof(AnimationTimer);
}
