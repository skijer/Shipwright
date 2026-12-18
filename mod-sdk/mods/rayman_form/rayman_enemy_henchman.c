// Henchman 800, the purple shooter of morb_10 (family 2B in objects table 0044, AI model 006F, mode 0), 1:1 with
// rayman2-spike/out/enemies/henchman_800.md: it never walks, snaps to face Rayman, fires leading fireballs and
// punches at close range. Timings are the spec's real-time values (VI frames of 16.8 ms) turned into 20 Hz ticks.
// Balanced, it fights like Rayman 2's combat henchman (AI model 0069, FRH_sbire_gnak, rayman2-spike/out/enemies/
// bal_ai/Learn_31_0157.txt): bursts of 1-2 shots, each followed by a run to another spot around Rayman.
#include "rayman_enemies.h"

#include <math.h>

#include "rayman_enemy_base.h"
#include "rayman_enemy_trace.h"
#include "rayman_fist.h"

#define TICKS_PER_SECOND 20.0f
#define MILLISECONDS_TO_TICKS(ms) ((uint16_t)((ms) * TICKS_PER_SECOND / 1000.0f + 0.5f))
#define TARGET_MODE_700_UNITS 4

#define STATE_IDLE 0
#define STATE_SHOOT 3
#define STATE_RUN 72
#define STATE_AIM 7
#define STATE_HURT 9
#define STATE_MELEE_WIND_UP 42
#define STATE_MELEE_STRIKE 43
#define STATE_MELEE_RECOVER 44
#define STATE_DEATH_FALL 45
#define STATE_DEAD 56

#define ALERT_METRES 70.0f
#define CALM_METRES 71.0f
#define SHOT_RANGE_METRES 65.0f
#define MELEE_METRES 3.7f
#define SHOT_PERIOD_TICKS MILLISECONDS_TO_TICKS(1430.0f)
#define FIRST_SHOT_TICKS MILLISECONDS_TO_TICKS(100.0f)
#define SHOT_AFTER_HURT_TICKS MILLISECONDS_TO_TICKS(150.0f)
#define HURT_ECHO_TICKS MILLISECONDS_TO_TICKS(150.0f)
#define DEATH_ECHO_TICKS MILLISECONDS_TO_TICKS(84.0f)
#define DEATH_BURST_TICKS MILLISECONDS_TO_TICKS(900.0f)
#define DEATH_SLIDE_TICKS MILLISECONDS_TO_TICKS(933.0f)
#define DEATH_SLIDE_METRES 2.6f
#define DEATH_BURST_HEIGHT_METRES 2.8f
#define FADE_STEP_PER_TICK (15.0f / 255.0f)
#define INVULNERABLE_TICKS MILLISECONDS_TO_TICKS(2500.0f)
#define INVULNERABLE_ALPHA (127.0f / 255.0f)

// Model 0069: dsgVar_6/7 burst size, comport 14 runs at 10 m/s, arrives within 1.25 m, and punches under 3.2 m;
// comport 5 waits dsgVar_52 = 300 ms before the next burst. OoT has no waypoint graph, so the spot is a point on a
// circle around Rayman, a quarter to a sixth of a turn from where the henchman stands.
#define BURST_FEWEST_SHOTS 1
#define BURST_MOST_SHOTS 2
#define RUN_METRES_PER_SECOND 10.0f
#define ARRIVAL_METRES 1.25f
#define RUN_MELEE_METRES 3.2f
#define AFTER_RUN_SHOT_TICKS MILLISECONDS_TO_TICKS(300.0f)
#define RUN_TIMEOUT_TICKS MILLISECONDS_TO_TICKS(3000.0f)
#define SPOT_NEAREST_METRES 8.0f
#define SPOT_FARTHEST_METRES 20.0f
#define SPOT_FEWEST_DEGREES 30.0f
#define SPOT_MOST_DEGREES 60.0f
#define SPOT_MAX_STEP_METRES 2.0f
#define SPOT_TRIES 8
#define SPOT_SIGHT_HEIGHT_METRES 1.5f

#define AIM_HEIGHT_METRES 1.4f
#define AIM_LEAD_PER_METRE 0.06f
#define AIM_VERTICAL_LEAD_SHARE 0.2f
#define AIM_MAX_RISE 0.7f

#define SOUND_ALERT 289
#define SOUND_SHOT 298
#define SOUND_SHOT_BLAST 194
#define SOUND_FIREBALL_BURST 297
#define SOUND_MELEE 296
#define SOUND_HURT 241
#define SOUND_HURT_ECHO 242
#define SOUND_DEATH 225
#define SOUND_DEATH_ECHO 288
#define SOUND_BURST 239

typedef enum HenchmanMode {
    HENCHMAN_IDLE,
    HENCHMAN_AIM,
    HENCHMAN_SHOOT,
    HENCHMAN_MELEE,
    HENCHMAN_HURT,
    HENCHMAN_RUN,
} HenchmanMode;

typedef struct Henchman {
    RaymanEnemy enemy;
    HenchmanMode mode;
    uint16_t ticksSinceShot;
    uint8_t burstShotsLeft;
    Vec3f runSpot;
    uint16_t runTicks;
    bool hasStruck;
    uint16_t echoSound;
    uint8_t echoTicks;
    Vec3f slideStep;
} Henchman;

static const Vec3f kMuzzleMetres = { 0.4f, 2.1f, 1.3f };
static const Vec3f kFistMetres = { 0.0f, 1.2f, 2.5f };
static const float kFistRadiusMetres = 1.2f;

static const RaymanProjectileDefinition sFireball = {
    .levelName = "morb_10",
    .familyIndex = 0x8008,
    .state = 11,
    .part = 0,
    .size = 1.0f,
    .speedMetresPerSecond = 15.0f,
    .gravityMetresPerSecondSquared = 0.0f,
    .radiusMetres = 1.25f,
    .damage = 12,
    .lifeFrames = MILLISECONDS_TO_TICKS(4500.0f),
    .burstSound = SOUND_FIREBALL_BURST,
};

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static bool IsBalanced(const Henchman* henchman) {
    return henchman->enemy.balance != NULL;
}

static void StartBurst(Henchman* henchman) {
    const uint8_t shots = (uint8_t)(BURST_FEWEST_SHOTS + Rand_ZeroOne() * (BURST_MOST_SHOTS - BURST_FEWEST_SHOTS + 1));

    henchman->burstShotsLeft = MIN(shots, BURST_MOST_SHOTS);
}

static void PlaySoundWithEcho(Henchman* henchman, uint16_t sound, uint16_t echo, uint8_t echoTicks) {
    RaymanEnemy_PlaySound(&henchman->enemy, sound);
    henchman->echoSound = echo;
    henchman->echoTicks = echoTicks;
}

static void PlayEchoWhenDue(Henchman* henchman) {
    if (henchman->echoTicks == 0 || --henchman->echoTicks > 0) {
        return;
    }
    RaymanEnemy_PlaySound(&henchman->enemy, henchman->echoSound);
}

static void EnterIdle(Henchman* henchman) {
    henchman->mode = HENCHMAN_IDLE;
    RaymanEnemy_SetState(&henchman->enemy, STATE_IDLE);
}

static void EnterAim(Henchman* henchman) {
    henchman->mode = HENCHMAN_AIM;
    RaymanEnemy_SetState(&henchman->enemy, STATE_AIM);
}

static void Alert(Henchman* henchman, PlayState* play) {
    RaymanEnemyTrace_Log(play, "henchman ALERT dist %.2f", RaymanEnemy_GetPlayerDistance3D(&henchman->enemy));
    EnterAim(henchman);
    henchman->ticksSinceShot = SHOT_PERIOD_TICKS - FIRST_SHOT_TICKS;
    StartBurst(henchman);
    RaymanEnemy_PlaySound(&henchman->enemy, SOUND_ALERT);
    RaymanEnemy_StartCombatMusic(&henchman->enemy, RAYMAN_THEME_COMBAT_HENCHMAN);
}

// Aims at Rayman's chest plus a lead on his velocity that grows with the distance, rising at most AIM_MAX_RISE.
static Vec3s AimFireball(const Henchman* henchman, PlayState* play, Vec3f muzzle) {
    const Player* player = GET_PLAYER(play);
    const float metres = RaymanEnemy_GetPlayerDistance3D(&henchman->enemy);
    const float lead = metres * AIM_LEAD_PER_METRE * TICKS_PER_SECOND;
    Vec3f direction = {
        player->actor.world.pos.x + player->actor.velocity.x * lead - muzzle.x,
        player->actor.world.pos.y + AIM_HEIGHT_METRES * RAYMAN_GAME_UNITS_PER_METRE +
            player->actor.velocity.y * lead * AIM_VERTICAL_LEAD_SHARE - muzzle.y,
        player->actor.world.pos.z + player->actor.velocity.z * lead - muzzle.z,
    };
    const float length = MAX(sqrtf(SQ(direction.x) + SQ(direction.y) + SQ(direction.z)), 1.0f);
    const float rise = CLAMP(direction.y / length, -AIM_MAX_RISE, AIM_MAX_RISE);

    return (Vec3s){ (int16_t)(-asinf(rise) * RAYMAN_BINANG_PER_RADIAN),
                    (int16_t)(atan2f(direction.x, direction.z) * RAYMAN_BINANG_PER_RADIAN), 0 };
}

static void Shoot(Henchman* henchman, PlayState* play) {
    const Vec3f muzzle = RaymanEnemy_GetOffsetPosition(&henchman->enemy, kMuzzleMetres);
    const Vec3s aim = AimFireball(henchman, play, muzzle);

    RaymanEnemyTrace_Log(play, "henchman SHOT dist %.2f muzzle %.1f %.1f %.1f pitch %d yaw %d",
                         RaymanEnemy_GetPlayerDistance3D(&henchman->enemy), muzzle.x, muzzle.y, muzzle.z, aim.x,
                         aim.y);

    henchman->mode = HENCHMAN_SHOOT;
    henchman->ticksSinceShot = 0;
    henchman->burstShotsLeft -= (henchman->burstShotsLeft > 0) ? 1 : 0;
    RaymanEnemy_SetState(&henchman->enemy, STATE_SHOOT);
    RaymanEnemy_SpawnProjectile(play, &sFireball, muzzle, aim);
    RaymanEnemy_PlaySound(&henchman->enemy, SOUND_SHOT);
    RaymanEnemy_PlaySound(&henchman->enemy, SOUND_SHOT_BLAST);
}

static void StartMelee(Henchman* henchman, PlayState* play) {
    RaymanEnemyTrace_Log(play, "henchman MELEE dist %.2f", RaymanEnemy_GetPlayerDistance3D(&henchman->enemy));
    henchman->mode = HENCHMAN_MELEE;
    henchman->hasStruck = false;
    henchman->enemy.strike.base.atFlags &= ~AT_HIT;
    RaymanEnemy_SetState(&henchman->enemy, STATE_MELEE_WIND_UP);
}

static void UpdateIdle(Henchman* henchman, PlayState* play) {
    if (RaymanEnemy_GetPlayerDistance3D(&henchman->enemy) < ALERT_METRES) {
        Alert(henchman, play);
    }
}

static bool IsSpotReachable(const Henchman* henchman, PlayState* play, Vec3f* spot) {
    const Vec3f from = henchman->enemy.actor.world.pos;
    const float rise = ToUnits(SPOT_SIGHT_HEIGHT_METRES);
    Vec3f probe = { spot->x, from.y + ToUnits(SPOT_MAX_STEP_METRES), spot->z };
    Vec3f eye = { from.x, from.y + rise, from.z };
    Vec3f target = { spot->x, from.y + rise, spot->z };
    CollisionPoly* poly;
    Vec3f hit;
    int32_t bgId;
    const float floorY = BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe);

    if (floorY <= BGCHECK_Y_MIN || fabsf(floorY - from.y) > ToUnits(SPOT_MAX_STEP_METRES)) {
        return false;
    }
    spot->y = floorY;
    return !BgCheck_EntityLineTest1(&play->colCtx, &eye, &target, &hit, &poly, true, true, false, true, &bgId);
}

// A point around Rayman, as far as the henchman stands but kept in range, turned to a random side.
static bool FindRunSpot(const Henchman* henchman, PlayState* play, Vec3f* spot) {
    const Vec3f player = GET_PLAYER(play)->actor.world.pos;
    const float metres = CLAMP(RaymanEnemy_GetPlayerDistance(&henchman->enemy), SPOT_NEAREST_METRES,
                               SPOT_FARTHEST_METRES);
    const float bearing = (henchman->enemy.actor.yawTowardsPlayer + 0x8000) * (RAYMAN_PI / 32768.0f);

    for (int32_t attempt = 0; attempt < SPOT_TRIES; attempt++) {
        const float degrees = SPOT_FEWEST_DEGREES + Rand_ZeroOne() * (SPOT_MOST_DEGREES - SPOT_FEWEST_DEGREES);
        const float side = (Rand_ZeroOne() < 0.5f) ? -1.0f : 1.0f;
        const float angle = bearing + side * degrees * (RAYMAN_PI / 180.0f);

        *spot = (Vec3f){ player.x + sinf(angle) * ToUnits(metres), player.y, player.z + cosf(angle) * ToUnits(metres) };
        if (IsSpotReachable(henchman, play, spot)) {
            return true;
        }
    }
    return false;
}

static void StartRun(Henchman* henchman, PlayState* play) {
    if (!FindRunSpot(henchman, play, &henchman->runSpot)) {
        RaymanEnemyTrace_Log(play, "henchman RUN no spot");
        StartBurst(henchman);
        EnterAim(henchman);
        return;
    }
    RaymanEnemyTrace_Log(play, "henchman RUN to %.1f %.1f %.1f dist %.2f", henchman->runSpot.x, henchman->runSpot.y,
                         henchman->runSpot.z, RaymanEnemy_GetPlayerDistance3D(&henchman->enemy));
    henchman->mode = HENCHMAN_RUN;
    henchman->runTicks = 0;
    RaymanEnemy_SetState(&henchman->enemy, STATE_RUN);
}

static void EndRun(Henchman* henchman, PlayState* play) {
    RaymanEnemyTrace_Log(play, "henchman ARRIVE after %u ticks", henchman->runTicks);
    henchman->enemy.actor.speedXZ = 0.0f;
    henchman->ticksSinceShot = MAX(henchman->ticksSinceShot, SHOT_PERIOD_TICKS - AFTER_RUN_SHOT_TICKS);
    StartBurst(henchman);
    EnterAim(henchman);
}

static void UpdateRun(Henchman* henchman, PlayState* play) {
    RaymanEnemy* enemy = &henchman->enemy;
    const float spotMetres = Math_Vec3f_DistXZ(&enemy->actor.world.pos, &henchman->runSpot) /
                             RAYMAN_GAME_UNITS_PER_METRE;

    henchman->runTicks++;
    if (RaymanEnemy_GetPlayerDistance3D(enemy) < RUN_MELEE_METRES) {
        enemy->actor.speedXZ = 0.0f;
        StartMelee(henchman, play);
        return;
    }
    if (spotMetres < ARRIVAL_METRES || henchman->runTicks >= RUN_TIMEOUT_TICKS ||
        (henchman->runTicks > 1 && (enemy->actor.bgCheckFlags & BGCHECKFLAG_WALL))) {
        EndRun(henchman, play);
        return;
    }
    enemy->actor.shape.rot.y = Math_Vec3f_Yaw(&enemy->actor.world.pos, &henchman->runSpot);
    RaymanEnemy_MoveForward(enemy, RUN_METRES_PER_SECOND);
}

// Melee is checked before the shot, so Rayman closer than MELEE_METRES is never shot at.
static void UpdateAim(Henchman* henchman, PlayState* play) {
    const float metres = RaymanEnemy_GetPlayerDistance3D(&henchman->enemy);

    RaymanEnemy_FacePlayer(&henchman->enemy);
    if (metres > CALM_METRES) {
        EnterIdle(henchman);
        return;
    }
    if (metres < MELEE_METRES) {
        StartMelee(henchman, play);
        return;
    }
    if (metres < SHOT_RANGE_METRES && henchman->ticksSinceShot >= SHOT_PERIOD_TICKS) {
        Shoot(henchman, play);
    }
}

static void UpdateShoot(Henchman* henchman, PlayState* play) {
    RaymanEnemy_FacePlayer(&henchman->enemy);
    if (!RaymanEnemy_HasStateEnded(&henchman->enemy)) {
        return;
    }
    if (IsBalanced(henchman) && henchman->burstShotsLeft == 0) {
        StartRun(henchman, play);
        return;
    }
    EnterAim(henchman);
}

// The engine chains wind-up, strike and recover; the recover is adopted as the requested state to see it end.
static void UpdateMelee(Henchman* henchman, PlayState* play) {
    RaymanEnemy* enemy = &henchman->enemy;

    if (enemy->state == STATE_MELEE_STRIKE && !henchman->hasStruck) {
        if (enemy->strike.base.atFlags & AT_HIT) {
            henchman->hasStruck = true;
            RaymanEnemyTrace_Log(play, "henchman MELEE_HIT");
            return;
        }
        if (enemy->requestedState != STATE_MELEE_STRIKE) {
            RaymanEnemy_SetState(enemy, STATE_MELEE_STRIKE);
            RaymanEnemy_PlaySound(enemy, SOUND_MELEE);
        }
        RaymanEnemy_Strike(enemy, kFistMetres, kFistRadiusMetres);
        return;
    }
    if (enemy->state == STATE_MELEE_RECOVER && enemy->requestedState != STATE_MELEE_RECOVER) {
        RaymanEnemy_SetState(enemy, STATE_MELEE_RECOVER);
        return;
    }
    if (enemy->requestedState == STATE_MELEE_RECOVER && RaymanEnemy_HasStateEnded(enemy)) {
        EnterIdle(henchman);
    }
}

static void UpdateHurt(Henchman* henchman) {
    if (RaymanEnemy_HasStateEnded(&henchman->enemy)) {
        EnterAim(henchman);
    }
}

static void UpdateHenchman(RaymanEnemy* enemy, PlayState* play) {
    Henchman* henchman = (Henchman*)enemy;

    PlayEchoWhenDue(henchman);
    henchman->ticksSinceShot = MIN(henchman->ticksSinceShot + 1, SHOT_PERIOD_TICKS);
    switch (henchman->mode) {
        case HENCHMAN_IDLE:
            UpdateIdle(henchman, play);
            break;
        case HENCHMAN_AIM:
            UpdateAim(henchman, play);
            break;
        case HENCHMAN_SHOOT:
            UpdateShoot(henchman, play);
            break;
        case HENCHMAN_MELEE:
            UpdateMelee(henchman, play);
            break;
        case HENCHMAN_HURT:
            UpdateHurt(henchman);
            break;
        case HENCHMAN_RUN:
            UpdateRun(henchman, play);
            break;
        default:
            EnterIdle(henchman);
            break;
    }
}

static void HurtHenchman(RaymanEnemy* enemy, PlayState* play) {
    Henchman* henchman = (Henchman*)enemy;

    RaymanEnemyTrace_Log(play, "henchman HURT hits_left %d", enemy->hitsLeft);
    henchman->mode = HENCHMAN_HURT;
    enemy->actor.speedXZ = 0.0f;
    henchman->ticksSinceShot = SHOT_PERIOD_TICKS - SHOT_AFTER_HURT_TICKS;
    RaymanEnemy_SetState(enemy, STATE_HURT);
    PlaySoundWithEcho(henchman, SOUND_HURT, SOUND_HURT_ECHO, HURT_ECHO_TICKS);
}

static void StartDeath(Henchman* henchman) {
    RaymanEnemy* enemy = &henchman->enemy;
    const float awayYaw = (enemy->actor.yawTowardsPlayer + 0x8000) * (RAYMAN_PI / 32768.0f);
    const float step = DEATH_SLIDE_METRES * RAYMAN_GAME_UNITS_PER_METRE / DEATH_SLIDE_TICKS;

    henchman->slideStep = (Vec3f){ sinf(awayYaw) * step, 0.0f, cosf(awayYaw) * step };
    RaymanEnemy_SetState(enemy, STATE_DEATH_FALL);
    PlaySoundWithEcho(henchman, SOUND_DEATH, SOUND_DEATH_ECHO, DEATH_ECHO_TICKS);
}

static void Burst(Henchman* henchman, PlayState* play) {
    RaymanEnemy* enemy = &henchman->enemy;
    Vec3f centre = enemy->actor.world.pos;
    Vec3f still = { 0.0f, 0.0f, 0.0f };

    centre.y += DEATH_BURST_HEIGHT_METRES * RAYMAN_GAME_UNITS_PER_METRE;
    RaymanEnemy_SetState(enemy, STATE_DEAD);
    RaymanEnemy_PlaySound(enemy, SOUND_BURST);
    EffectSsDeadDb_Spawn(play, &centre, &still, &still, 150, 0, 255, 255, 255, 255, 120, 60, 200, 1, 9, false);
}

// Falls and slides away from Rayman, bursts after DEATH_BURST_TICKS, then fades out before the drop.
static bool UpdateHenchmanDeath(RaymanEnemy* enemy, PlayState* play, uint32_t deathFrame) {
    Henchman* henchman = (Henchman*)enemy;

    PlayEchoWhenDue(henchman);
    if (deathFrame == 0) {
        RaymanEnemyTrace_Log(play, "henchman DEATH");
        StartDeath(henchman);
    }
    if (deathFrame < DEATH_SLIDE_TICKS) {
        Math_Vec3f_Sum(&enemy->actor.world.pos, &henchman->slideStep, &enemy->actor.world.pos);
    }
    if (deathFrame == DEATH_BURST_TICKS) {
        RaymanEnemyTrace_Log(play, "henchman BURST");
        Burst(henchman, play);
    }
    if (deathFrame <= DEATH_BURST_TICKS) {
        return false;
    }
    enemy->alpha -= FADE_STEP_PER_TICK;
    if (enemy->alpha <= 0.0f) {
        RaymanEnemyTrace_Log(play, "henchman DROP");
        RaymanEnemy_Vanish(enemy, play);
    }
    return false;
}

static void InitHenchman(RaymanEnemy* enemy, PlayState* play) {
    enemy->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    enemy->actor.targetMode = TARGET_MODE_700_UNITS;
    EnterIdle((Henchman*)enemy);
}

static const RaymanEnemyBalance kBalance = {
    .healthHits = 3,
    .vulnerableDamageFlags = RAYMAN_ROBOT_VULNERABLE_DAMAGE,
    .heavyDamageFlags = RAYMAN_ROBOT_VULNERABLE_DAMAGE,
    .heavyHits = RAYMAN_FIST_POWER_CHARGED,
};

static const RaymanEnemyDefinition kHenchman = {
    .actorKey = "rayman_form.enemy.henchman_800",
    .displayName = "Henchman 800",
    .levelName = "morb_10",
    .familyIndex = 0x2B,
    .objectsTable = 0x44,
    .firstState = STATE_IDLE,
    .size = 1.0f,
    .healthHits = 3,
    .vulnerableDamageFlags = RAYMAN_ROBOT_VULNERABLE_DAMAGE,
    .invulnerableFrames = INVULNERABLE_TICKS,
    .invulnerableAlpha = INVULNERABLE_ALPHA,
    .strikeDamage = 20,
    .colliderRadiusMetres = 1.0f,
    .colliderHeightMetres = 3.6f,
    .dropTable = 1,
    .soulKey = "rayman2.henchman_800",
    .soulName = "Soul of Henchman 800",
    .naviHint = "Henchman 800&%cA pirate gunner. It shoots fireballs where you are %rheading%c, and punches if you "
                "get too close. Blades bounce off its metal: use %rbombs%c or %rDin's Fire%c!%w",
    .instanceSize = sizeof(Henchman),
    .init = InitHenchman,
    .update = UpdateHenchman,
    .onHurt = HurtHenchman,
    .onDeath = UpdateHenchmanDeath,
    .balance = &kBalance,
};

void RaymanHenchman_Register(const SOHModApi* api) {
    (void)api;
    RaymanEnemy_Register(&kHenchman);
}
