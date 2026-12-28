#include "generated/entrypoints.h"

#include <string.h>

#include "port.h"
#include "../decomp/include/ba/cough.h"
#include "../decomp/include/core2/1E7AB30.h"
#include "../decomp/include/core2/1EAD6C0.h"
#include "../decomp/include/core2/1EB2840.h"
#include "../decomp/include/core2/1EB3750.h"
#include "../decomp/include/core2/1EB45C0.h"
#include "../decomp/include/core2/1ECE0B0.h"
#include "../decomp/include/core2/1EABAC0.h"

/*
 * The game's HUD gauges (core2/1EA78C0): countdown meters the HUD draws in segments. Gauge 1 is the air
 * meter: the swim states push a drain when the player dives (baairbar) and pop it at the surface, the
 * fraction of air left carrying over between drains. Empty air drowns the player a honeycomb at a time.
 */
#define GAUGE_COUNT 9
#define AIR_GAUGE 1
#define DRAIN_SURFACE 0
#define DRAIN_WATER 1
#define NO_DRAIN 9
#define DRAIN_SLOTS 2
#define NORMAL_AIR_BUBBLES 6
#define DOUBLE_AIR_BUBBLES 10
#define FLAG_1BF_DOUBLE_AIR 0x1BF
#define CHEAT_9_INFINITE_AIR 9
#define MESSAGE_STOP_COUGHING 0x57
#define MESSAGE_START_COUGHING 0x56
#define COUGH_STATE_COUGHING 2
/* Transformations that never run out of air (func_800CF580). */
#define AIRLESS_TRANSFORM_MASK 0x1A000
/* D_8011AA34: which of func_800CE59C's checks hold each gauge still. */
#define HOLD_WHILE_BUSY 0x1
#define HOLD_WHILE_PRESSING 0x2
#define HOLD_IN_CUTSCENE 0x4
#define HOLD_WHILE_DRONE 0x8

typedef void (*GaugeEmptyCallback)(s32 gauge, s32 argument);

typedef struct Gauge {
    f32 seconds;
    f32 previousSeconds;
    s16 previousSegments;
    s16 segments;
    f32 maxSeconds;
    s16 maxSegments;
    s8 userCount;
    bool isPaused;
    bool isHeldThisFrame;
    GaugeEmptyCallback onEmpty;
    s32 emptyArgument;
} Gauge;

/* D_8011AA80, the drains baairbar uses; the game plays the water drain's bubble at the sound's own pitch. */
typedef struct AirDrain {
    f32 secondsPerBubble;
    s16 bubbleSoundId;
    s16 bubbleSoundVolume;
    f32 bubbleSoundPitch;
    s32 drownMessage;
    bool makesCough;
    f32 drownDamageSeconds;
} AirDrain;

static const AirDrain kAirDrains[] = {
    [DRAIN_SURFACE] = { 0.1f, 0x3E9, 0x4650, 1.2f, 0, false, 0.0f },
    [DRAIN_WATER] = { 10.0f, 0x46, 0x6D60, 1.0f, 0x11, false, 2.0f },
};

/* D_8011AA30: the HUD item display each gauge shows its segments in. */
static const s16 kGaugeDisplays[GAUGE_COUNT] = { 0xCC, 0xCD, 0xCE, 0xC9, 0xF4, 0xF6, 0x104, 0x117, 0xCC };

static const u8 kGaugeHolds[GAUGE_COUNT] = {
    HOLD_WHILE_BUSY | HOLD_WHILE_PRESSING | HOLD_IN_CUTSCENE | HOLD_WHILE_DRONE,
    HOLD_IN_CUTSCENE | HOLD_WHILE_DRONE,
    HOLD_IN_CUTSCENE | HOLD_WHILE_DRONE,
    HOLD_IN_CUTSCENE | HOLD_WHILE_DRONE,
    HOLD_IN_CUTSCENE,
    HOLD_IN_CUTSCENE,
    HOLD_IN_CUTSCENE,
    0,
    0,
};

typedef struct AirState {
    s16 drains[DRAIN_SLOTS];
    s16 swallowedSurfacings;
    s16 announcedBubbles;
    bool isDrowning;
    f32 drownDamageSeconds;
    f32 drownTimer;
    s32 drownMessage;
} AirState;

static Gauge gauges[GAUGE_COUNT];
static AirState air;

void func_800C4208(s32 soundId, f32 pitch, s32 volume, f32* position, f32 innerRadius, f32 outerRadius);

static Gauge* GetGauge(s32 id)
{
    if (id < 0 || id >= GAUGE_COUNT) {
        LogMessage(BT_LOG_WARNING, "HUD gauge %d does not exist", id);
        return &gauges[AIR_GAUGE];
    }
    return &gauges[id];
}

/* func_800CE49C: a segment stays lit while any of its share is left. */
static void UpdateSegments(Gauge* gauge)
{
    if (gauge->maxSeconds <= 0.0f) {
        gauge->segments = 0;
        return;
    }
    gauge->segments = (s16)(1.0f + gauge->seconds / gauge->maxSeconds * gauge->maxSegments - 0.0001f);
}

void func_800CE88C(s32 id, s32 isAddingUser)
{
    Gauge* gauge = GetGauge(id);
    if (isAddingUser) {
        gauge->userCount++;
        return;
    }
    if (gauge->userCount != 0) {
        gauge->userCount--;
    }
}

void func_800CE8D8(s32 id, f32 maxSeconds, s32 maxSegments)
{
    Gauge* gauge = GetGauge(id);
    gauge->isPaused = false;
    gauge->onEmpty = NULL;
    gauge->maxSegments = (s16)maxSegments;
    gauge->segments = (s16)maxSegments;
    gauge->previousSegments = (s16)maxSegments;
    gauge->maxSeconds = maxSeconds;
    gauge->previousSeconds = maxSeconds;
    gauge->seconds = maxSeconds;
}

static void SetGaugeEmptyCallback(s32 id, GaugeEmptyCallback onEmpty, s32 argument)
{
    Gauge* gauge = GetGauge(id);
    gauge->onEmpty = onEmpty;
    gauge->emptyArgument = argument;
}

static void SetGaugeSeconds(s32 id, f32 seconds)
{
    Gauge* gauge = GetGauge(id);
    if (gauge->maxSeconds < seconds) {
        gauge->maxSeconds = seconds;
    }
    gauge->previousSeconds = seconds;
    gauge->seconds = seconds;
    UpdateSegments(gauge);
}

f32 func_800CEA60(s32 id)
{
    return GetGauge(id)->seconds;
}

s32 func_800CEA84(s32 id)
{
    return GetGauge(id)->segments;
}

s32 func_800CEAA8(s32 id)
{
    return GetGauge(id)->userCount > 0;
}

s32 func_800CEAD0(s32 id)
{
    return GetGauge(id)->seconds == 0.0f;
}

/* func_800CE59C */
static bool CanGaugeDrain(s32 id)
{
    s32 index = character_getActiveIndex();
    u8 holds = kGaugeHolds[id];
    if ((holds & HOLD_IN_CUTSCENE) && func_800DB9B0()) {
        return false;
    }
    if ((holds & HOLD_WHILE_BUSY) && func_800F6D24(index)) {
        return false;
    }
    if ((holds & HOLD_WHILE_PRESSING) && func_800F8004(index)) {
        return false;
    }
    return !((holds & HOLD_WHILE_DRONE) && func_800F68B8(index));
}

static void EmptyGauge(Gauge* gauge, s32 id)
{
    gauge->seconds = 0.0f;
    GaugeEmptyCallback onEmpty = gauge->onEmpty;
    if (onEmpty != NULL) {
        s32 argument = gauge->emptyArgument;
        gauge->onEmpty = NULL;
        gauge->emptyArgument = 0;
        onEmpty(id, argument);
    }
    gauge->userCount = 0;
}

/* func_800CE628 */
static void DrainGauges(void)
{
    for (s32 id = 0; id < GAUGE_COUNT; id++) {
        Gauge* gauge = &gauges[id];
        if (gauge->userCount > 0 && !gauge->isPaused && !gauge->isHeldThisFrame && CanGaugeDrain(id)) {
            gauge->previousSeconds = gauge->seconds;
            gauge->previousSegments = gauge->segments;
            gauge->seconds -= time_getDelta();
            if (gauge->seconds < 0.0f) {
                EmptyGauge(gauge, id);
            }
            UpdateSegments(gauge);
            func_800D2498((u32)kGaugeDisplays[id], (u32)gauge->segments, 0);
        }
        gauge->isHeldThisFrame = false;
    }
}

/* func_800CF6D0 */
static s32 CountAirBubbles(void)
{
    return flag_getValue(FLAG_1BF_DOUBLE_AIR) ? DOUBLE_AIR_BUBBLES : NORMAL_AIR_BUBBLES;
}

s32 func_800CF6D0(void)
{
    return CountAirBubbles();
}

static const AirDrain* GetAirDrain(s32 drain)
{
    if (drain < 0 || drain >= (s32)(sizeof(kAirDrains) / sizeof(kAirDrains[0]))) {
        LogMessage(BT_LOG_WARNING, "air drain %d is not ported", drain);
        return &kAirDrains[DRAIN_WATER];
    }
    return &kAirDrains[drain];
}

/* func_800CEF00 */
static f32 GetMaxAir(s32 drain)
{
    return CountAirBubbles() * GetAirDrain(drain)->secondsPerBubble;
}

/* func_800CF640: the gauge's user count reads as a flag, so the drain pushed first rules. */
static s32 GetCurrentDrain(void)
{
    return func_800CEAA8(AIR_GAUGE) ? air.drains[0] : DRAIN_SURFACE;
}

/* func_800CF67C: the fraction of air left, which survives every change of drain. */
f32 func_800CF67C(void)
{
    return func_800CEA60(AIR_GAUGE) / GetMaxAir(GetCurrentDrain());
}

static bool IsCoughing(void)
{
    PlayerState* player = GetActivePlayer();
    return player != NULL && _bacough_entrypoint_1(player) == COUGH_STATE_COUGHING;
}

static void SendToActivePlayer(u32 message)
{
    func_800F7B9C(character_getActiveIndex(), message);
}

static void SwitchAirDrain(s32 drain, f32 fractionLeft)
{
    f32 maxAir = GetMaxAir(drain);
    func_800CE8D8(AIR_GAUGE, maxAir, CountAirBubbles());
    SetGaugeSeconds(AIR_GAUGE, fractionLeft * maxAir);
}

static void DrownPlayer(s32 gauge, s32 argument);

/* func_800CF2D4: the player went under. */
void func_800CF2D4(s32 drain)
{
    if (cheat_isActive(CHEAT_9_INFINITE_AIR)) {
        return;
    }
    air.drains[func_800CEAA8(AIR_GAUGE)] = (s16)drain;
    f32 fractionLeft = func_800CF67C();
    SwitchAirDrain(drain, fractionLeft);
    SetGaugeEmptyCallback(AIR_GAUGE, DrownPlayer, 0);
    func_800CE88C(AIR_GAUGE, true);
    bool makesCough = GetAirDrain(drain)->makesCough;
    if (IsCoughing()) {
        if (!makesCough) {
            SendToActivePlayer(MESSAGE_STOP_COUGHING);
        }
    } else if (makesCough) {
        SendToActivePlayer(MESSAGE_START_COUGHING);
    }
}

/* func_800CF494: the player came up; after drowning, the first surfacing only ends the swallowed dive. */
void func_800CF494(void)
{
    if (cheat_isActive(CHEAT_9_INFINITE_AIR)) {
        return;
    }
    s32 isDiving = func_800CEAA8(AIR_GAUGE);
    if (air.swallowedSurfacings != 0) {
        air.swallowedSurfacings--;
        return;
    }
    if (!isDiving) {
        return;
    }
    air.drains[isDiving] = NO_DRAIN;
    f32 fractionLeft = func_800CF67C();
    func_800CE88C(AIR_GAUGE, false);
    SwitchAirDrain(GetCurrentDrain(), fractionLeft);
    if (IsCoughing()) {
        SendToActivePlayer(MESSAGE_STOP_COUGHING);
    }
}

/* func_800CF160: the first honeycomb goes at once, the rest every damage interval. */
static void StartDrowning(f32 damageSeconds, s32 message)
{
    air.isDrowning = true;
    air.drownDamageSeconds = damageSeconds;
    air.drownMessage = message;
    air.drownTimer = 0.0f;
}

/* func_800CF734: out of air, the dive ends on the gauge and the player drowns until it surfaces. */
static void DrownPlayer(s32 gauge, s32 argument)
{
    const AirDrain* drain = GetAirDrain(GetCurrentDrain());
    if (drain->drownDamageSeconds > 0.0f) {
        StartDrowning(drain->drownDamageSeconds, drain->drownMessage);
    }
    s32 diveCount = func_800CEAA8(AIR_GAUGE);
    for (s32 dive = 0; dive < diveCount; dive++) {
        func_800CF494();
    }
    air.swallowedSurfacings = (s16)diveCount;
    SetGaugeEmptyCallback(AIR_GAUGE, DrownPlayer, 0);
}

/* func_800CF580 */
static bool DoesPlayerNeedAir(void)
{
    s32 index = character_getActiveIndex();
    if (cheat_isActive(CHEAT_9_INFINITE_AIR) || !character_existsAtIndex(index) || func_800F6D24(index)) {
        return false;
    }
    return !character_includedInTransformMask(index, AIRLESS_TRANSFORM_MASK) &&
           bs_getSplitStatus() != SPLIT_STATE_TALON_TORPEDO;
}

static void AnnounceBubbleChange(void)
{
    s16 bubbles = (s16)func_800CEA84(AIR_GAUGE);
    if (bubbles == air.announcedBubbles) {
        return;
    }
    const AirDrain* drain = GetAirDrain(GetCurrentDrain());
    func_800C4208(drain->bubbleSoundId, drain->bubbleSoundPitch, drain->bubbleSoundVolume, NULL, 0.0f, 0.0f);
    air.announcedBubbles = bubbles;
}

/* func_800CF01C: at the surface the air refills in a fraction of a second. */
static void RefillAir(void)
{
    s32 pendingDives = func_800CEAA8(AIR_GAUGE) + air.swallowedSurfacings;
    f32 maxSurfaceAir = GetMaxAir(DRAIN_SURFACE);
    if (!DoesPlayerNeedAir()) {
        gauges[AIR_GAUGE].isHeldThisFrame = true;
        return;
    }
    f32 seconds = func_800CEA60(AIR_GAUGE);
    if (pendingDives == 0 && seconds < maxSurfaceAir) {
        f32 refilled = seconds + time_getDelta();
        SetGaugeSeconds(AIR_GAUGE, refilled > maxSurfaceAir ? maxSurfaceAir : refilled);
    }
    AnnounceBubbleChange();
}

/* func_800CF190: a honeycomb every damage interval; at zero health the drown message starts the death. */
static void UpdateDrowning(void)
{
    if (func_800CF67C() != 0.0f) {
        air.isDrowning = false;
        return;
    }
    PlayerState* player = GetActivePlayer();
    if (player == NULL || !DoesPlayerNeedAir()) {
        return;
    }
    timer_reachedZero(&air.drownTimer);
    if (air.drownTimer > 0.0f) {
        return;
    }
    air.drownTimer = air.drownDamageSeconds;
    player_affectCurrentHealth(player, -1);
    if (player_getCurrentHealth(player) == 0) {
        SendToActivePlayer((u32)air.drownMessage);
        air.isDrowning = false;
    }
}

void UpdateAirMeter(void)
{
    RefillAir();
    if (air.isDrowning) {
        UpdateDrowning();
    }
    DrainGauges();
}

/* gclevel's map setup (func_800CEF7C): a fresh map starts with full air at the surface. */
void ResetAirMeter(void)
{
    memset(gauges, 0, sizeof(gauges));
    memset(&air, 0, sizeof(air));
    func_800CE8D8(AIR_GAUGE, GetMaxAir(DRAIN_SURFACE), CountAirBubbles());
    air.drains[0] = DRAIN_SURFACE;
    air.drains[1] = NO_DRAIN;
    air.announcedBubbles = (s16)func_800CEA84(AIR_GAUGE);
}

void bt_get_air(BtAirMeter* outAir)
{
    const Gauge* gauge = &gauges[AIR_GAUGE];
    outAir->seconds = gauge->seconds;
    outAir->maxSeconds = gauge->maxSeconds;
    outAir->bubbles = gauge->segments > 0 ? (uint32_t)gauge->segments : 0;
    outAir->maxBubbles = gauge->maxSegments > 0 ? (uint32_t)gauge->maxSegments : 0;
    outAir->isUnderwater = gauge->userCount > 0;
    outAir->isDrowning = air.isDrowning;
}

void bt_set_double_air(bool hasDoubleAir)
{
    InitializeEngine();
    flag_setValue(FLAG_1BF_DOUBLE_AIR, hasDoubleAir ? 1 : 0);
}

bool bt_has_double_air(void)
{
    InitializeEngine();
    return flag_getValue(FLAG_1BF_DOUBLE_AIR) != 0;
}
