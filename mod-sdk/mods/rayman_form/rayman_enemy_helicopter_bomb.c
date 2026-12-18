// Rayman 2's helicopter bomb (nave_20 `Alw_Bombe_Model`, family 25), measured in
// rayman2-spike/out/enemies/helicopter_bomb.md: it homes on the player, arms within 10 m and blows up next to him.
#include "rayman_enemies.h"

#include <math.h>

#include "rayman_enemy_base.h"

#define STATE_FLYING 0
#define STATE_ARMED 1
#define TARGET_MODE_700_UNITS 4

// The bomb's AI runs on every engine tick, about 45 a second in nave_20; it is replayed here at that rate.
#define AI_TICKS_PER_SECOND 45.0f
#define AI_TICK_SECONDS (1.0f / AI_TICKS_PER_SECOND)
#define AIM_TICKS 4
#define BLAST_CHECK_TICKS 8
// The placed bombs start when their sector activates; OoT rooms have no such zone, so dsgVar_4's 70 m wakes them.
#define WAKE_METRES 70.0f
#define SLOWEST_METRES_PER_SECOND 12.0f
#define FASTEST_METRES_PER_SECOND 18.0f
// Balanced: half the measured speed, below Link's 7.2 m/s run on average, and on arming it stops and swells for 1 s,
// beeping, before it dives in; the fuse runs that much longer.
#define BALANCED_SLOWEST_METRES_PER_SECOND 6.0f
#define BALANCED_FASTEST_METRES_PER_SECOND 9.0f
#define BALANCED_WARNING_MS 1000.0f
#define SPEED_KEPT_PER_TICK 0.5f
#define TURN_SHARE_PER_TICK 0.1f
#define AIM_RISE_METRES 0.7f
#define HOVER_RISE_METRES 0.8f
#define ARMING_METRES 10.0f
#define HOMING_LIMIT_MS 20000.0f
#define FUSE_MS 5000.0f
#define BLAST_METRES 2.0f
#define PROPELLER_SOUND 456
#define PROPELLER_SOUND_MS 842.0f
#define ARMING_BEEP_SOUND 457
#define ARMED_SOUND 227
#define ARMED_SOUND_FRAME 9.0f
#define EXPLOSION_SOUND 297
// 1 Rayman 2 hit point = 4 OoT health units.
#define DAMAGE_3_HP 12

#define EXPLOSION_RISE_METRES 1.0f
#define SPARKS_PER_BURST 9
#define RED_SPARK_SCALE 1.0f
#define YELLOW_SPARK_SCALE 1.5f
#define SPARK_SIDE_SPEED 2.0f
#define SPARK_LOWEST_RISE_SPEED -0.2f
#define SPARK_HIGHEST_RISE_SPEED 6.0f
#define SPARK_GRAVITY -0.4f
#define SPARK_SIZE 1500
#define SPARK_LIFE_FRAMES 16
#define FLASH_SCALE 60
#define FLASH_GROWTH 15
#define SMOKE_PUFFS 3
#define SMOKE_SCALE 220
#define SMOKE_GROWTH 25

typedef enum BombPhase {
    BOMB_DORMANT,
    BOMB_HOMING,
    BOMB_ARMED,
    BOMB_EXPLODED,
} BombPhase;

typedef struct HelicopterBomb {
    RaymanEnemy enemy;
    BombPhase phase;
    float cruiseSpeed;
    Vec3f velocity;
    Vec3f aim;
    float tickClock;
    uint32_t ticks;
    float phaseMs;
    float propellerMs;
    float beepFrame;
    bool hasPlayedArmedSound;
} HelicopterBomb;

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static bool IsBalanced(const HelicopterBomb* bomb) {
    return bomb->enemy.balance != NULL;
}

static bool IsWarning(const HelicopterBomb* bomb) {
    return IsBalanced(bomb) && bomb->phase == BOMB_ARMED && bomb->phaseMs < BALANCED_WARNING_MS;
}

static float GetFuseMs(const HelicopterBomb* bomb) {
    return IsBalanced(bomb) ? FUSE_MS + BALANCED_WARNING_MS : FUSE_MS;
}

static Vec3f GetAimPoint(PlayState* play) {
    const Vec3f feet = GET_PLAYER(play)->actor.world.pos;

    return (Vec3f){ feet.x, feet.y + ToUnits(AIM_RISE_METRES), feet.z };
}

static float GetAimDistance(HelicopterBomb* bomb, PlayState* play) {
    Vec3f aimPoint = GetAimPoint(play);

    return Math_Vec3f_DistXYZ(&bomb->enemy.actor.world.pos, &aimPoint) / RAYMAN_GAME_UNITS_PER_METRE;
}

static void UpdateAim(HelicopterBomb* bomb, PlayState* play) {
    Vec3f aimPoint = GetAimPoint(play);
    Vec3f gap;

    Math_Vec3f_Diff(&aimPoint, &bomb->enemy.actor.world.pos, &gap);

    const float length = sqrtf(SQ(gap.x) + SQ(gap.y) + SQ(gap.z));

    if (length > 0.0f) {
        bomb->aim = (Vec3f){ gap.x / length, gap.y / length, gap.z / length };
    }
}

static void SpawnSparks(PlayState* play, Vec3f centre, float scale, Color_RGBA8 colour) {
    Vec3f accel = { 0.0f, SPARK_GRAVITY, 0.0f };
    Color_RGBA8 envColour = colour;
    const float metresPerSecondToUnits = RAYMAN_GAME_UNITS_PER_METRE * Rayman_GetDeltaSeconds();

    for (int32_t index = 0; index < SPARKS_PER_BURST; index++) {
        const float rise = SPARK_LOWEST_RISE_SPEED + Rand_ZeroOne() * (SPARK_HIGHEST_RISE_SPEED - SPARK_LOWEST_RISE_SPEED);
        Vec3f velocity = { Rand_CenteredFloat(2.0f * SPARK_SIDE_SPEED) * scale * metresPerSecondToUnits,
                           rise * scale * metresPerSecondToUnits,
                           Rand_CenteredFloat(2.0f * SPARK_SIDE_SPEED) * scale * metresPerSecondToUnits };

        EffectSsKiraKira_SpawnDispersed(play, &centre, &velocity, &accel, &colour, &envColour,
                                        (int16_t)(SPARK_SIZE * scale), SPARK_LIFE_FRAMES);
    }
}

// Rayman 2 draws a red and a yellow spark burst, a glow flash and a smoke flipbook; OoT's closest effects stand in.
static void SpawnExplosion(PlayState* play, Vec3f origin) {
    const Vec3f centre = { origin.x, origin.y + ToUnits(EXPLOSION_RISE_METRES), origin.z };
    Vec3f still = { 0.0f, 0.0f, 0.0f };
    Vec3f smokeRise = { 0.0f, 0.6f, 0.0f };
    Color_RGBA8 smokeTint = { 234, 237, 157, 255 };
    Color_RGBA8 smokeShade = { 90, 90, 90, 255 };
    Vec3f flashAt = centre;

    SpawnSparks(play, centre, RED_SPARK_SCALE, (Color_RGBA8){ 255, 60, 30, 255 });
    SpawnSparks(play, centre, YELLOW_SPARK_SCALE, (Color_RGBA8){ 255, 230, 60, 255 });
    EffectSsBomb2_SpawnLayered(play, &flashAt, &still, &still, FLASH_SCALE, FLASH_GROWTH);
    for (int32_t puff = 0; puff < SMOKE_PUFFS; puff++) {
        Vec3f smokeAt = { centre.x + Rand_CenteredFloat(ToUnits(1.0f)), centre.y, centre.z + Rand_CenteredFloat(ToUnits(1.0f)) };

        func_8002829C(play, &smokeAt, &smokeRise, &still, &smokeTint, &smokeShade, SMOKE_SCALE, SMOKE_GROWTH);
    }
}

// Only the proximity blast hurts: it reaches the player's origin within 2 m of the point 0.7 m above it.
static void Explode(HelicopterBomb* bomb, PlayState* play, bool isHarmful) {
    RaymanEnemy* enemy = &bomb->enemy;

    SpawnExplosion(play, enemy->actor.world.pos);
    RaymanEnemy_PlaySound(enemy, EXPLOSION_SOUND);
    if (isHarmful) {
        RaymanEnemy_Strike(enemy, (Vec3f){ 0.0f, -AIM_RISE_METRES, 0.0f }, BLAST_METRES);
    }
    bomb->phase = BOMB_EXPLODED;
    enemy->isHidden = true;
    enemy->isHittable = false;
    enemy->isIntangible = true;
}

static void Wake(HelicopterBomb* bomb) {
    const bool isBalanced = IsBalanced(bomb);
    const float slowest = isBalanced ? BALANCED_SLOWEST_METRES_PER_SECOND : SLOWEST_METRES_PER_SECOND;
    const float fastest = isBalanced ? BALANCED_FASTEST_METRES_PER_SECOND : FASTEST_METRES_PER_SECOND;

    bomb->phase = BOMB_HOMING;
    bomb->phaseMs = 0.0f;
    bomb->cruiseSpeed = slowest + Rand_ZeroOne() * (fastest - slowest);
    bomb->propellerMs = PROPELLER_SOUND_MS;
}

static void Arm(HelicopterBomb* bomb) {
    bomb->phase = BOMB_ARMED;
    bomb->phaseMs = 0.0f;
    bomb->beepFrame = -1.0f;
    RaymanEnemy_SetState(&bomb->enemy, STATE_ARMED);
}

// Its first speed target uses the random speed negated, so the very first tick pushes away from the player.
static void RunAiTick(HelicopterBomb* bomb, PlayState* play) {
    Actor* actor = &bomb->enemy.actor;
    const float sign = (bomb->ticks == 0) ? -1.0f : 1.0f;
    const float hoverHeight = GET_PLAYER(play)->actor.world.pos.y + ToUnits(HOVER_RISE_METRES);
    const bool isWarning = IsWarning(bomb);
    const float cruiseSpeed = isWarning ? 0.0f : bomb->cruiseSpeed;

    if (bomb->ticks % AIM_TICKS == 0) {
        UpdateAim(bomb, play);
    }
    bomb->velocity.x = SPEED_KEPT_PER_TICK * bomb->velocity.x +
                       (1.0f - SPEED_KEPT_PER_TICK) * bomb->aim.x * cruiseSpeed * sign;
    bomb->velocity.z = SPEED_KEPT_PER_TICK * bomb->velocity.z +
                       (1.0f - SPEED_KEPT_PER_TICK) * bomb->aim.z * cruiseSpeed * sign;
    bomb->velocity.y = (hoverHeight - actor->world.pos.y) / RAYMAN_GAME_UNITS_PER_METRE;
    actor->world.pos.x += ToUnits(bomb->velocity.x) * AI_TICK_SECONDS;
    actor->world.pos.y += ToUnits(bomb->velocity.y) * AI_TICK_SECONDS;
    actor->world.pos.z += ToUnits(bomb->velocity.z) * AI_TICK_SECONDS;

    const int16_t aimYaw = (int16_t)(atan2f(bomb->aim.x, bomb->aim.z) * RAYMAN_BINANG_PER_RADIAN);
    const int16_t turnLeft = (int16_t)(aimYaw - actor->shape.rot.y);

    actor->shape.rot.y += (int16_t)(turnLeft * TURN_SHARE_PER_TICK);
    actor->world.rot.y = actor->shape.rot.y;
    if (bomb->phase == BOMB_ARMED && !isWarning && bomb->ticks % BLAST_CHECK_TICKS == 0 &&
        GetAimDistance(bomb, play) < BLAST_METRES) {
        Explode(bomb, play, true);
    }
    bomb->ticks++;
}

static void PlayFlightSounds(HelicopterBomb* bomb, float tickMs) {
    RaymanEnemy* enemy = &bomb->enemy;

    bomb->propellerMs += tickMs;
    if (bomb->propellerMs >= PROPELLER_SOUND_MS) {
        bomb->propellerMs -= PROPELLER_SOUND_MS;
        RaymanEnemy_PlaySound(enemy, PROPELLER_SOUND);
    }
    if (bomb->phase != BOMB_ARMED) {
        return;
    }
    if (enemy->frame < bomb->beepFrame || bomb->beepFrame < 0.0f) {
        RaymanEnemy_PlaySound(enemy, ARMING_BEEP_SOUND);
    }
    if (!bomb->hasPlayedArmedSound && enemy->frame >= ARMED_SOUND_FRAME) {
        bomb->hasPlayedArmedSound = true;
        RaymanEnemy_PlaySound(enemy, ARMED_SOUND);
    }
    bomb->beepFrame = enemy->frame;
}

static void Fly(HelicopterBomb* bomb, PlayState* play, float tickMs) {
    bomb->phaseMs += tickMs;
    bomb->tickClock += tickMs / 1000.0f;
    while (bomb->tickClock >= AI_TICK_SECONDS && bomb->phase != BOMB_EXPLODED) {
        bomb->tickClock -= AI_TICK_SECONDS;
        RunAiTick(bomb, play);
    }
    if (bomb->phase == BOMB_HOMING &&
        (GetAimDistance(bomb, play) < ARMING_METRES || bomb->phaseMs > HOMING_LIMIT_MS)) {
        Arm(bomb);
    } else if (bomb->phase == BOMB_ARMED && bomb->phaseMs > GetFuseMs(bomb)) {
        Explode(bomb, play, false);
    }
    if (bomb->phase != BOMB_EXPLODED) {
        PlayFlightSounds(bomb, tickMs);
    }
}

// OoT stops updating actors far off screen, which would keep the bomb from ever seeing the player come within 70 m.
static void InitBomb(RaymanEnemy* enemy, PlayState* play) {
    enemy->actor.targetMode = TARGET_MODE_700_UNITS;
    enemy->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
}

static void UpdateBomb(RaymanEnemy* enemy, PlayState* play) {
    HelicopterBomb* bomb = (HelicopterBomb*)enemy;
    const float tickMs = Rayman_GetDeltaSeconds() * 1000.0f;

    enemy->actor.speedXZ = 0.0f;
    enemy->actor.velocity.y = 0.0f;
    switch (bomb->phase) {
        case BOMB_DORMANT:
            if (GetAimDistance(bomb, play) < WAKE_METRES) {
                Wake(bomb);
            }
            break;
        case BOMB_HOMING:
        case BOMB_ARMED:
            Fly(bomb, play, tickMs);
            break;
        case BOMB_EXPLODED:
            RaymanEnemy_Vanish(enemy, play);
            break;
        default:
            break;
    }
}

// Any hit, of any power, blows it up at once and harms no one.
static bool BlowUpWhenHit(RaymanEnemy* enemy, PlayState* play, uint32_t deathFrame) {
    Explode((HelicopterBomb*)enemy, play, false);
    RaymanEnemy_Vanish(enemy, play);
    return true;
}

static const RaymanEnemyBalance kBalance = {
    .healthHits = 1,
};

static const RaymanEnemyDefinition kHelicopterBomb = {
    .actorKey = "rayman_form.enemy.helicopter_bomb",
    .displayName = "Helicopter Bomb",
    .levelName = "nave_20",
    .familyIndex = 0x25,
    .firstState = STATE_FLYING,
    .size = 1.0f,
    .healthHits = 1,
    .strikeDamage = DAMAGE_3_HP,
    .colliderRadiusMetres = 0.9f,
    .colliderHeightMetres = 2.0f,
    .isFlying = true,
    .soulKey = "rayman2.helicopter_bomb",
    .soulName = "Helicopter Bomb Soul",
    .naviHint = "A helicopter bomb! One punch sets it off before it reaches you!",
    .instanceSize = sizeof(HelicopterBomb),
    .init = InitBomb,
    .update = UpdateBomb,
    .onDeath = BlowUpWhenHit,
    .balance = &kBalance,
};

void RaymanHelicopterBomb_Register(const SOHModApi* api) {
    RaymanEnemy_Register(&kHelicopterBomb);
}
