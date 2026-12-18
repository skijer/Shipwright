// The Barrel Pirate (Whale_00 family 96 `tonneau`), from rayman2-spike/out/enemies/barrel_pirate.md: it spots
// Rayman in a front cone with a clear line of sight, then punches him with a homing spring beam from its cannon
// every 3 s. Params 1 is the Seat_11 variant that walks a patrol line while idle.
#include "rayman_enemies.h"

#include <math.h>

#include "rayman_enemy_base.h"
#include "rayman_enemy_trace.h"
#include "rayman_fist.h"

#define BARREL_LEVEL "Whale_00"
#define BARREL_FAMILY 0x96
#define BEAM_FAMILY 0x94
#define BEAM_PART 0
#define BEAM_TIP_PART 1

#define STATE_IDLE 0
#define STATE_WALK 2
#define STATE_PUNCH 3

#define TICK_SECONDS (1.0f / RAYMAN_GAME_FPS)
#define HEALTH 20
// Balanced: 9 fists or 3 charged ones, and 3 bombs or Din's Fires, instead of 20 and 7.
#define BALANCED_HEALTH 9
#define BALANCED_HEAVY_HITS 3
#define PUNCH_DAMAGE_UNITS 12
#define CONE_REAR_LIMIT_METRES 1.0f
#define ALERT_LOSS_METRES 100.0f
#define PUNCH_INTERVAL_SECONDS 3.0f
#define LAUNCH_FRAME 37.0f
// 12 extension and 5 hold AI frames took 26 VI frames (0.433 s) in the m4_wb2 trace.
#define BEAM_EXTEND_FRAMES 12
#define BEAM_HOLD_FRAMES 5
#define BEAM_FRAME_SECONDS ((26.0f / 60.0f) / (BEAM_EXTEND_FRAMES + BEAM_HOLD_FRAMES))
#define BEAM_REMOVE_SECONDS 0.2f
#define BEAM_TARGET_RISE_METRES 1.5f
#define BEAM_WIDTH_SCALE 0.5f
#define BEAM_HIT_RADIUS_METRES 1.5f
#define CANNON_HEIGHT_METRES 5.85f
#define HURT_SPARK_RISE_METRES 3.75f
#define DEATH_EFFECT_RISE_METRES 3.0f
#define DEATH_SOUND 297
#define PATROL_PARAMS 1
#define PATROL_SPEED_METRES_PER_SECOND 5.06f
#define PATROL_LENGTH_METRES 35.42f
#define DUST_PUFFS 6
#define DUST_SPREAD_UNITS 3.0f

typedef enum BarrelMode {
    BARREL_IDLE,
    BARREL_ALERT,
    BARREL_WINDUP,
    BARREL_EXTEND,
    BARREL_RETRACT,
} BarrelMode;

typedef struct BarrelPirate {
    RaymanEnemy enemy;
    BarrelMode mode;
    float modeSeconds;
    float sincePunchSeconds;
    float previousFrame;
    Vec3f beamTarget;
    bool isBeamBlocked;
    uint8_t heldDamage;
    int16_t beamRoll;
    float patrolMetres;
} BarrelPirate;

typedef struct PunchSound {
    float frame;
    uint16_t bankIndex;
} PunchSound;

static const PunchSound kPunchSounds[] = {
    { 16.0f, 19 }, { 28.0f, 286 }, { 33.0f, 344 }, { 35.0f, 441 }, { 39.0f, 688 }, { 45.0f, 490 },
};

// The red lums' drop points, in Rayman 2 perso space (x side, y back, z up).
static const Vec3f kLumOffsets[] = { { -1.0f, 0.0f, 3.0f }, { 0.0f, 3.0f, 2.0f }, { 2.0f, -2.0f, 3.0f } };

// Loaded on the first barrel and kept for good, as the soul figures are.
static const RaymanFigure* sBeam;

static float ToMetres(float units) {
    return units / RAYMAN_GAME_UNITS_PER_METRE;
}

// Timers add whole ticks in floats; half a tick of slack keeps a 3.00 s wait from rounding up to 3.05 s.
static bool HasElapsed(float seconds, float limit) {
    return seconds >= limit - TICK_SECONDS * 0.5f;
}

static bool IsPatrolling(const BarrelPirate* barrel) {
    return barrel->enemy.actor.params == PATROL_PARAMS;
}

static bool IsPunching(const BarrelPirate* barrel) {
    return barrel->mode == BARREL_WINDUP || barrel->mode == BARREL_EXTEND || barrel->mode == BARREL_RETRACT;
}

static void EnterMode(BarrelPirate* barrel, PlayState* play, BarrelMode mode) {
    barrel->mode = mode;
    barrel->modeSeconds = 0.0f;
    RaymanEnemyTrace_Log(play, "barrel mode %d state S%u hp %u", mode, barrel->enemy.state, barrel->enemy.hitsLeft);
}

static Vec3f GetCannonPosition(const BarrelPirate* barrel) {
    return RaymanEnemy_GetOffsetPosition(&barrel->enemy, (Vec3f){ 0.0f, CANNON_HEIGHT_METRES, 0.0f });
}

static Vec3f GetBeamAim(PlayState* play) {
    const Player* player = GET_PLAYER(play);

    return (Vec3f){ player->actor.world.pos.x,
                    player->actor.world.pos.y + BEAM_TARGET_RISE_METRES * RAYMAN_GAME_UNITS_PER_METRE,
                    player->actor.world.pos.z };
}

// True when the segment is clear; otherwise `stop` is where it meets the scenery.
static bool IsSegmentClear(PlayState* play, Vec3f from, Vec3f to, Vec3f* stop) {
    CollisionPoly* poly;
    int32_t bgId;

    return !BgCheck_EntityLineTest1(&play->colCtx, &from, &to, stop, &poly, true, true, true, true, &bgId);
}

static bool HasLineOfSight(const BarrelPirate* barrel, PlayState* play) {
    Vec3f stop;

    return IsSegmentClear(play, barrel->enemy.actor.focus.pos, GET_PLAYER(play)->actor.focus.pos, &stop);
}

// The idle check of comport 05FD: Rayman less than 1 m behind the barrel's front and inside a cone whose
// half-width is (distance + 1) / 3.
static bool IsPlayerInCone(const BarrelPirate* barrel, PlayState* play) {
    const Actor* actor = &barrel->enemy.actor;
    const Vec3f player = GET_PLAYER(play)->actor.world.pos;
    const float yaw = actor->shape.rot.y * (RAYMAN_PI / 32768.0f);
    const float dx = ToMetres(player.x - actor->world.pos.x);
    const float dz = ToMetres(player.z - actor->world.pos.z);
    const float ahead = dx * sinf(yaw) + dz * cosf(yaw);
    const float side = dx * cosf(yaw) - dz * sinf(yaw);
    const float distance = RaymanEnemy_GetPlayerDistance3D(&barrel->enemy);

    return ahead > -CONE_REAR_LIMIT_METRES && fabsf(side) < (distance + 1.0f) / 3.0f;
}

static void Patrol(BarrelPirate* barrel) {
    RaymanEnemy* enemy = &barrel->enemy;
    const float step = PATROL_SPEED_METRES_PER_SECOND * TICK_SECONDS;

    if (enemy->state != STATE_WALK) {
        RaymanEnemy_SetState(enemy, STATE_WALK);
    }
    barrel->patrolMetres += step;
    if (barrel->patrolMetres >= PATROL_LENGTH_METRES || (enemy->actor.bgCheckFlags & BGCHECKFLAG_WALL)) {
        barrel->patrolMetres = 0.0f;
        enemy->actor.shape.rot.y += 0x8000;
    }
    RaymanEnemy_MoveForward(enemy, PATROL_SPEED_METRES_PER_SECOND);
}

static void UpdateIdle(BarrelPirate* barrel, PlayState* play) {
    if (IsPatrolling(barrel)) {
        Patrol(barrel);
    }
    if (!IsPlayerInCone(barrel, play) || !HasLineOfSight(barrel, play)) {
        return;
    }
    barrel->enemy.actor.speedXZ = 0.0f;
    RaymanEnemy_SetState(&barrel->enemy, STATE_IDLE);
    EnterMode(barrel, play, BARREL_ALERT);
    RaymanEnemy_StartCombatMusic(&barrel->enemy, RAYMAN_THEME_COMBAT_BARREL);
}

static void StartPunch(BarrelPirate* barrel, PlayState* play) {
    RaymanEnemy* enemy = &barrel->enemy;

    // A hit during the punch must wait in the barrel's single hit slot, so the punch lends it enough spare health
    // that the base cannot kill it before the slot is read.
    enemy->hitsLeft += HEALTH;
    barrel->heldDamage = 0;
    barrel->previousFrame = 0.0f;
    RaymanEnemy_SetState(enemy, STATE_PUNCH);
    EnterMode(barrel, play, BARREL_WINDUP);
}

static void SparkHurt(BarrelPirate* barrel, PlayState* play) {
    Vec3f spark = RaymanEnemy_GetOffsetPosition(&barrel->enemy, (Vec3f){ 0.0f, HURT_SPARK_RISE_METRES, 0.0f });

    EffectSsHitMark_SpawnFixedScale(play, 0, &spark);
}

static void EndPunch(BarrelPirate* barrel, PlayState* play) {
    RaymanEnemy* enemy = &barrel->enemy;

    enemy->hitsLeft -= HEALTH;
    enemy->actor.colChkInfo.health = enemy->hitsLeft;
    barrel->sincePunchSeconds = 0.0f;
    EnterMode(barrel, play, BARREL_ALERT);
    if (barrel->heldDamage == 0) {
        return;
    }
    enemy->hitsLeft -= MIN(barrel->heldDamage, enemy->hitsLeft);
    barrel->heldDamage = 0;
    enemy->actor.colChkInfo.health = enemy->hitsLeft;
    RaymanEnemyTrace_Log(play, "barrel held hit applied hp %u", enemy->hitsLeft);
    if (enemy->hitsLeft == 0) {
        RaymanEnemy_Die(enemy, play);
        return;
    }
    SparkHurt(barrel, play);
}

static void PlayPunchSounds(BarrelPirate* barrel) {
    const float frame = barrel->enemy.frame;

    for (uint32_t index = 0; index < ARRAY_COUNT(kPunchSounds); index++) {
        if (barrel->previousFrame < kPunchSounds[index].frame && frame >= kPunchSounds[index].frame) {
            RaymanEnemy_PlaySound(&barrel->enemy, kPunchSounds[index].bankIndex);
        }
    }
    barrel->previousFrame = frame;
}

// Cast from the cannon to the aim point: the beam homes while the way is clear and stops at the first wall.
static void AimBeam(BarrelPirate* barrel, PlayState* play) {
    if (barrel->isBeamBlocked) {
        return;
    }

    const Vec3f aim = GetBeamAim(play);
    Vec3f stop;

    barrel->beamTarget = aim;
    if (!IsSegmentClear(play, GetCannonPosition(barrel), aim, &stop)) {
        barrel->beamTarget = stop;
        barrel->isBeamBlocked = true;
    }
}

static void UpdateWindup(BarrelPirate* barrel, PlayState* play) {
    if (barrel->enemy.frame < LAUNCH_FRAME) {
        return;
    }
    barrel->isBeamBlocked = false;
    AimBeam(barrel, play);
    EnterMode(barrel, play, BARREL_EXTEND);
    RaymanEnemyTrace_Log(play, "barrel launch blocked %d frame %.1f", barrel->isBeamBlocked, barrel->enemy.frame);
}

static int32_t GetBeamCountdown(const BarrelPirate* barrel) {
    return BEAM_EXTEND_FRAMES - (int32_t)(barrel->modeSeconds / BEAM_FRAME_SECONDS);
}

// Effect type 5 of the AI, the dust cloud the punch raises where it lands.
static void RaiseDust(PlayState* play, Vec3f at) {
    static Color_RGBA8 sDustPrim = { 200, 190, 160, 255 };
    static Color_RGBA8 sDustEnv = { 120, 100, 70, 255 };
    Vec3f still = { 0.0f, 0.0f, 0.0f };

    for (int32_t puff = 0; puff < DUST_PUFFS; puff++) {
        Vec3f drift = { Rand_CenteredFloat(DUST_SPREAD_UNITS), Rand_ZeroFloat(DUST_SPREAD_UNITS),
                        Rand_CenteredFloat(DUST_SPREAD_UNITS) };

        func_8002829C(play, &at, &drift, &still, &sDustPrim, &sDustEnv, 400, 40);
    }
}

static void LandPunch(BarrelPirate* barrel, PlayState* play) {
    RaiseDust(play, barrel->beamTarget);
    if (!barrel->isBeamBlocked) {
        RaymanEnemy_StrikeAt(&barrel->enemy, barrel->beamTarget, BEAM_HIT_RADIUS_METRES);
    }
    RaymanEnemyTrace_Log(play, "barrel punch lands blocked %d", barrel->isBeamBlocked);
    EnterMode(barrel, play, BARREL_RETRACT);
}

static void UpdateExtend(BarrelPirate* barrel, PlayState* play) {
    const int32_t countdown = GetBeamCountdown(barrel);

    if (countdown <= 0) {
        AimBeam(barrel, play);
    } else if (!barrel->isBeamBlocked) {
        barrel->beamTarget = GetBeamAim(play);
    }
    barrel->beamRoll = (int16_t)Rand_ZeroFloat(65536.0f);
    if (countdown <= -BEAM_HOLD_FRAMES) {
        LandPunch(barrel, play);
    }
}

static void UpdateAlert(BarrelPirate* barrel, PlayState* play) {
    if (RaymanEnemy_GetPlayerDistance3D(&barrel->enemy) > ALERT_LOSS_METRES) {
        EnterMode(barrel, play, BARREL_IDLE);
        return;
    }
    if (HasElapsed(barrel->sincePunchSeconds, PUNCH_INTERVAL_SECONDS)) {
        StartPunch(barrel, play);
    }
}

static void UpdateBarrel(RaymanEnemy* enemy, PlayState* play) {
    BarrelPirate* barrel = (BarrelPirate*)enemy;

    barrel->modeSeconds += TICK_SECONDS;
    barrel->sincePunchSeconds += TICK_SECONDS;
    if (barrel->mode != BARREL_IDLE) {
        RaymanEnemy_FacePlayer(enemy);
    }
    if (IsPunching(barrel)) {
        PlayPunchSounds(barrel);
    }
    switch (barrel->mode) {
        case BARREL_IDLE:
            UpdateIdle(barrel, play);
            break;
        case BARREL_ALERT:
            UpdateAlert(barrel, play);
            break;
        case BARREL_WINDUP:
            UpdateWindup(barrel, play);
            break;
        case BARREL_EXTEND:
            UpdateExtend(barrel, play);
            break;
        case BARREL_RETRACT:
            if (HasElapsed(barrel->modeSeconds, BEAM_REMOVE_SECONDS)) {
                EndPunch(barrel, play);
            }
            break;
        default:
            EnterMode(barrel, play, BARREL_IDLE);
            break;
    }
}

// What the base just took off, as it counts it: the fist's power, or the weapon's damage table entry.
static uint8_t GetHitDamage(const RaymanEnemy* enemy) {
    const uint8_t fistPower = RaymanFist_GetPower(enemy->body.base.ac);

    return (fistPower > 0) ? fistPower : enemy->actor.colChkInfo.damage;
}

static void HurtBarrel(RaymanEnemy* enemy, PlayState* play) {
    BarrelPirate* barrel = (BarrelPirate*)enemy;

    if (IsPunching(barrel)) {
        const uint8_t damage = GetHitDamage(enemy);
        const bool isEveryHitKept = enemy->balance != NULL;

        // Rayman 2's single hit slot keeps only the latest hit, so an earlier held one is given back too; the
        // balance keeps them all.
        enemy->hitsLeft += damage + (isEveryHitKept ? 0 : barrel->heldDamage);
        enemy->actor.colChkInfo.health = enemy->hitsLeft - HEALTH;
        barrel->heldDamage = damage + (isEveryHitKept ? barrel->heldDamage : 0);
        RaymanEnemyTrace_Log(play, "barrel hit held during punch damage %u held %u", damage, barrel->heldDamage);
        if (isEveryHitKept) {
            SparkHurt(barrel, play);
        }
        return;
    }
    RaymanEnemyTrace_Log(play, "barrel hit hp %u", enemy->hitsLeft);
    SparkHurt(barrel, play);
}

static void DropLums(BarrelPirate* barrel, PlayState* play) {
    for (uint32_t index = 0; index < ARRAY_COUNT(kLumOffsets); index++) {
        const Vec3f lum = kLumOffsets[index];
        Vec3f drop = RaymanEnemy_GetOffsetPosition(&barrel->enemy, (Vec3f){ lum.x, lum.z, -lum.y });

        Item_DropCollectible(play, &drop, ITEM00_HEART);
    }
}

// It bursts and vanishes on the frame it dies, with no death animation.
static bool KillBarrel(RaymanEnemy* enemy, PlayState* play, uint32_t deathFrame) {
    BarrelPirate* barrel = (BarrelPirate*)enemy;
    Vec3f burst = RaymanEnemy_GetOffsetPosition(enemy, (Vec3f){ 0.0f, DEATH_EFFECT_RISE_METRES, 0.0f });
    Vec3f still = { 0.0f, 0.0f, 0.0f };

    RaymanEnemyTrace_Log(play, "barrel dies");
    RaymanEnemy_PlaySound(enemy, DEATH_SOUND);
    EffectSsBomb2_SpawnLayered(play, &burst, &still, &still, 200, 25);
    EffectSsHitMark_SpawnFixedScale(play, 0, &burst);
    DropLums(barrel, play);
    RaymanEnemy_Vanish(enemy, play);
    return true;
}

static void InitBarrel(RaymanEnemy* enemy, PlayState* play) {
    BarrelPirate* barrel = (BarrelPirate*)enemy;

    if (sBeam == NULL) {
        sBeam = RaymanModel_LoadFigure(BARREL_LEVEL, BEAM_FAMILY);
    }
    // Its homing punch reaches Rayman wherever the camera looks.
    enemy->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    barrel->sincePunchSeconds = PUNCH_INTERVAL_SECONDS;
    EnterMode(barrel, play, BARREL_IDLE);
}

// The beam is part 0 of the beam family stretched (0.5, length, 0.5) along its -Y axis and spun about it at random
// every frame, as the AI zooms it; part 1 caps its tip.
static void PoseBeam(const BarrelPirate* barrel, Vec3f cannon, float lengthMetres, RaymanPose* pose) {
    const Vec3f target = barrel->beamTarget;
    const float horizontal = sqrtf(SQ(target.x - cannon.x) + SQ(target.z - cannon.z));
    const float slope = atan2f(target.y - cannon.y, horizontal);
    const float roll = barrel->beamRoll * (RAYMAN_PI / 32768.0f);
    const Vec3f along = { 0.0f, -cosf(slope), sinf(slope) };
    const Vec3f across = { 0.0f, sinf(slope), cosf(slope) };
    const Vec3f side = { cosf(roll), across.y * sinf(roll), across.z * sinf(roll) };
    const Vec3f lift = { -sinf(roll), across.y * cosf(roll), across.z * cosf(roll) };

    memset(pose, 0, sizeof(*pose));
    pose->channelCount = 2;
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        const float width = (channel == 0) ? BEAM_WIDTH_SCALE : 1.0f;
        float(*m)[4] = pose->world[channel].m;

        m[0][0] = side.x * width;
        m[1][0] = side.y * width;
        m[2][0] = side.z * width;
        m[0][2] = lift.x * width;
        m[1][2] = lift.y * width;
        m[2][2] = lift.z * width;
    }
    pose->world[0].m[1][1] = -along.y * lengthMetres;
    pose->world[0].m[2][1] = -along.z * lengthMetres;
    pose->world[1].m[1][1] = -along.y;
    pose->world[1].m[2][1] = -along.z;
    pose->world[1].m[1][3] = along.y * lengthMetres;
    pose->world[1].m[2][3] = along.z * lengthMetres;
    pose->objectIndex[0] = BEAM_PART;
    pose->objectIndex[1] = BEAM_TIP_PART;
}

static void DrawBeam(const BarrelPirate* barrel, PlayState* play) {
    Vec3f cannon = GetCannonPosition(barrel);
    Vec3f target = barrel->beamTarget;
    const int32_t countdown = GetBeamCountdown(barrel);
    const float reach = ToMetres(Math_Vec3f_DistXYZ(&cannon, &target));
    const bool isGrowing = barrel->mode == BARREL_EXTEND && countdown > 0;
    const float length = isGrowing ? reach / countdown : reach;
    RaymanPose pose;

    PoseBeam(barrel, cannon, length, &pose);
    RaymanModel_DrawFigure(play, sBeam, &pose, cannon, Math_Vec3f_Yaw(&cannon, &target), 1.0f, 1.0f);
}

static void DrawBarrelBeam(RaymanEnemy* enemy, PlayState* play) {
    const BarrelPirate* barrel = (const BarrelPirate*)enemy;

    if (sBeam == NULL || (barrel->mode != BARREL_EXTEND && barrel->mode != BARREL_RETRACT)) {
        return;
    }
    DrawBeam(barrel, play);
}

static const RaymanEnemyBalance kBalance = {
    .healthHits = BALANCED_HEALTH,
    .vulnerableDamageFlags = RAYMAN_ROBOT_VULNERABLE_DAMAGE,
    .heavyDamageFlags = RAYMAN_ROBOT_VULNERABLE_DAMAGE,
    .heavyHits = BALANCED_HEAVY_HITS,
};

static const RaymanEnemyDefinition kBarrelPirate = {
    .actorKey = "rayman_form.enemy.barrel_pirate",
    .displayName = "Barrel Pirate",
    .levelName = BARREL_LEVEL,
    .familyIndex = BARREL_FAMILY,
    .firstState = STATE_IDLE,
    .size = 1.0f,
    .healthHits = HEALTH,
    .vulnerableDamageFlags = RAYMAN_ROBOT_VULNERABLE_DAMAGE,
    .strikeDamage = PUNCH_DAMAGE_UNITS,
    .colliderRadiusMetres = 1.7f,
    .colliderHeightMetres = 7.0f,
    .soulKey = "rayman2.barrel_pirate",
    .soulName = "Soul of the Barrel Pirate",
    .naviHint = "A pirate barrel! Its spring punch homes in on you. Wait for the punch to end, then bomb it or burn "
                "it with Din's Fire!",
    .instanceSize = sizeof(BarrelPirate),
    .init = InitBarrel,
    .update = UpdateBarrel,
    .onHurt = HurtBarrel,
    .onDeath = KillBarrel,
    .drawExtra = DrawBarrelBeam,
    .balance = &kBalance,
};

void RaymanBarrelPirate_Register(const SOHModApi* api) {
    (void)api;
    RaymanEnemy_Register(&kBarrelPirate);
}
