// Ninja Henchman of Astro_00 (family 2B dressed in objects table 00B4, AI model 01D8), 1:1 with
// rayman2-spike/out/enemies/ninja_henchman.md: it drops out of the sky beside Rayman, kicks or zaps, vanishes and
// comes back, and can only be hit while attacking. Timings are the spec's real-time values turned into 20 Hz ticks.
#include "rayman_enemies.h"

#include <math.h>

#include "rayman_enemy_base.h"
#include "rayman_enemy_trace.h"

#define TICKS_PER_SECOND 20.0f
#define MILLISECONDS_TO_TICKS(ms) ((uint16_t)((ms) * TICKS_PER_SECOND / 1000.0f + 0.5f))
#define TARGET_MODE_700_UNITS 4

#define STATE_APPEAR 77
#define STATE_KICK 78
#define STATE_INVISIBLE 79
#define STATE_VANISH 80
#define STATE_DEATH 81
#define STATE_ZAP 82
#define STATE_SMOKE 83

#define APPEAR_TICKS (773.0f * TICKS_PER_SECOND / 1000.0f)
#define APPEAR_HEIGHT_METRES 25.5f
#define SPOT_SPREAD_METRES 20.0f
#define SPOT_MAX_STEP_METRES 4.0f
#define SPOT_TRIES_PER_TICK 8
#define ENGAGE_METRES 40.0f
#define KICK_METRES 3.0f
#define CONTACT_METRES 2.0f
#define ZAP_TICKS MILLISECONDS_TO_TICKS(2083.0f)
#define ZAP_LAND_TICKS MILLISECONDS_TO_TICKS(1092.0f)
#define ZAP_PULSE_TICKS MILLISECONDS_TO_TICKS(250.0f)
#define ZAP_RANGE_METRES 40.0f
#define ZAP_REACH_METRES 6.0f
#define ZAP_HEIGHT_METRES 2.0f
#define SMOKE_TICKS MILLISECONDS_TO_TICKS(235.0f)
#define INVISIBLE_TICKS MILLISECONDS_TO_TICKS(1500.0f)
#define ECHO_TICKS MILLISECONDS_TO_TICKS(150.0f)
#define DEATH_ECHO_TICKS MILLISECONDS_TO_TICKS(84.0f)
#define HURT_ALPHA (128.0f / 255.0f)
#define PLAYER_CHEST_METRES 1.0f
#define PLAYER_STRIKE_RADIUS_METRES 1.0f

// Balanced: 3 Din's Fires or blasts, 2 charged fists, or 6 fists, arrows or slashes, instead of 15 hit points behind
// armour; it can also be hit while it vanishes after an attack.
#define BALANCED_HEALTH 6
#define BALANCED_HEAVY_HITS 2

#define CONTACT_DAMAGE 4
#define ZAP_DAMAGE 12
#define KICK_DAMAGE 20

#define SOUND_APPEAR 237
#define SOUND_ZAP_START 289
#define SOUND_WHOOSH 282
#define SOUND_ZAP_PULSE 238
#define SOUND_SMOKE 240
#define SOUND_HURT 241
#define SOUND_HURT_ECHO 242
#define SOUND_DEATH 225
#define SOUND_DEATH_ECHO 288
#define SOUND_BURST 239

typedef enum NinjaPhase {
    NINJA_INVISIBLE,
    NINJA_APPEAR,
    NINJA_KICK,
    NINJA_ZAP,
    NINJA_VANISH,
    NINJA_SMOKE,
} NinjaPhase;

typedef struct Ninja {
    RaymanEnemy enemy;
    NinjaPhase phase;
    uint16_t phaseTicks;
    Vec3f landing;
    Vec3f zapTarget;
    bool hasStruck;
    uint16_t echoSound;
    uint8_t echoTicks;
} Ninja;

static const Vec3f kKickMetres = { 0.0f, 1.5f, 2.0f };
static const float kKickRadiusMetres = 1.5f;

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static void PlaySoundWithEcho(Ninja* ninja, uint16_t sound, uint16_t echo, uint8_t echoTicks) {
    RaymanEnemy_PlaySound(&ninja->enemy, sound);
    ninja->echoSound = echo;
    ninja->echoTicks = echoTicks;
}

static void PlayEchoWhenDue(Ninja* ninja) {
    if (ninja->echoTicks == 0 || --ninja->echoTicks > 0) {
        return;
    }
    RaymanEnemy_PlaySound(&ninja->enemy, ninja->echoSound);
}

static void EnterPhase(Ninja* ninja, NinjaPhase phase, uint32_t state) {
    ninja->phase = phase;
    ninja->phaseTicks = 0;
    ninja->hasStruck = false;
    ninja->enemy.strike.base.atFlags &= ~AT_HIT;
    RaymanEnemy_SetState(&ninja->enemy, state);
}

// Gone means unseen, untargetable and passed through; only the kick and the zap can be hit.
static void SetPresence(Ninja* ninja, bool isPresent, bool isHittable) {
    RaymanEnemy* enemy = &ninja->enemy;

    enemy->isHidden = !isPresent;
    enemy->isIntangible = !isPresent;
    enemy->isHittable = isHittable;
    if (isPresent) {
        enemy->actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
    } else {
        enemy->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    }
}

static void StrikePlayer(Ninja* ninja, PlayState* play, uint8_t damage) {
    Vec3f chest = GET_PLAYER(play)->actor.world.pos;

    chest.y += ToUnits(PLAYER_CHEST_METRES);
    ninja->enemy.strike.info.toucher.damage = damage;
    RaymanEnemy_StrikeAt(&ninja->enemy, chest, PLAYER_STRIKE_RADIUS_METRES);
}

static bool HasStrikeLanded(const Ninja* ninja) {
    return (ninja->enemy.strike.base.atFlags & AT_HIT) != 0;
}

static void Vanish(Ninja* ninja, float alpha, bool isHittable) {
    EnterPhase(ninja, NINJA_VANISH, STATE_VANISH);
    SetPresence(ninja, true, isHittable);
    ninja->enemy.alpha = alpha;
    RaymanEnemy_PlaySound(&ninja->enemy, SOUND_WHOOSH);
}

// Rayman 2 snaps to the nearest waypoint of the arena graph; OoT has none, so the floor under the random point is used.
static bool FindSpotNearPlayer(PlayState* play, Vec3f* spot) {
    const Vec3f player = GET_PLAYER(play)->actor.world.pos;

    for (int32_t attempt = 0; attempt < SPOT_TRIES_PER_TICK; attempt++) {
        CollisionPoly* floor;
        Vec3f probe = { player.x + Rand_CenteredFloat(ToUnits(SPOT_SPREAD_METRES)),
                        player.y + ToUnits(SPOT_MAX_STEP_METRES),
                        player.z + Rand_CenteredFloat(ToUnits(SPOT_SPREAD_METRES)) };
        const float floorY = BgCheck_EntityRaycastFloor1(&play->colCtx, &floor, &probe);

        if (floorY > BGCHECK_Y_MIN && fabsf(floorY - player.y) < ToUnits(SPOT_MAX_STEP_METRES)) {
            *spot = (Vec3f){ probe.x, floorY, probe.z };
            return true;
        }
    }
    return false;
}

static bool IsPlayerInArena(Ninja* ninja, PlayState* play) {
    Vec3f player = GET_PLAYER(play)->actor.world.pos;

    return Math_Vec3f_DistXYZ(&ninja->enemy.actor.home.pos, &player) < ToUnits(ENGAGE_METRES);
}

static void UpdateInvisible(Ninja* ninja, PlayState* play) {
    RaymanEnemy* enemy = &ninja->enemy;

    if (ninja->phaseTicks < INVISIBLE_TICKS || !IsPlayerInArena(ninja, play) ||
        !FindSpotNearPlayer(play, &ninja->landing)) {
        return;
    }
    RaymanEnemyTrace_Log(play, "ninja APPEAR at %.1f %.1f %.1f", ninja->landing.x, ninja->landing.y,
                         ninja->landing.z);
    EnterPhase(ninja, NINJA_APPEAR, STATE_APPEAR);
    SetPresence(ninja, true, false);
    enemy->alpha = 0.0f;
    enemy->actor.world.pos = ninja->landing;
    enemy->actor.world.pos.y += ToUnits(APPEAR_HEIGHT_METRES);
    RaymanEnemy_FacePlayer(enemy);
    RaymanEnemy_PlaySound(enemy, SOUND_APPEAR);
    RaymanEnemy_StartCombatMusic(enemy, RAYMAN_THEME_COMBAT_NINJA);
}

// Touching Rayman hurts him and sends the ninja away; the attack waits one tick to learn whether the touch landed.
static bool StrikeOnContact(Ninja* ninja, PlayState* play) {
    if (HasStrikeLanded(ninja)) {
        RaymanEnemyTrace_Log(play, "ninja CONTACT_HIT");
        Vanish(ninja, 1.0f, ninja->enemy.balance != NULL);
        return true;
    }
    if (ninja->hasStruck || RaymanEnemy_GetPlayerDistance3D(&ninja->enemy) >= CONTACT_METRES) {
        return false;
    }
    ninja->hasStruck = true;
    StrikePlayer(ninja, play, CONTACT_DAMAGE);
    return true;
}

static void StartZap(Ninja* ninja, PlayState* play) {
    RaymanEnemyTrace_Log(play, "ninja ZAP dist %.2f", RaymanEnemy_GetPlayerDistance3D(&ninja->enemy));
    EnterPhase(ninja, NINJA_ZAP, STATE_ZAP);
    SetPresence(ninja, true, true);
    ninja->zapTarget = GET_PLAYER(play)->actor.world.pos;
    ninja->zapTarget.y += ToUnits(ZAP_HEIGHT_METRES);
    RaymanEnemy_PlaySound(&ninja->enemy, SOUND_ZAP_START);
    RaymanEnemy_PlaySound(&ninja->enemy, SOUND_WHOOSH);
}

static void StartKick(Ninja* ninja, PlayState* play) {
    RaymanEnemyTrace_Log(play, "ninja KICK dist %.2f", RaymanEnemy_GetPlayerDistance3D(&ninja->enemy));
    EnterPhase(ninja, NINJA_KICK, STATE_KICK);
    SetPresence(ninja, true, true);
    ninja->enemy.strike.info.toucher.damage = KICK_DAMAGE;
    RaymanEnemy_PlaySound(&ninja->enemy, SOUND_WHOOSH);
}

static void UpdateAppear(Ninja* ninja, PlayState* play) {
    RaymanEnemy* enemy = &ninja->enemy;
    const float progress = MIN(ninja->phaseTicks / APPEAR_TICKS, 1.0f);

    RaymanEnemy_FacePlayer(enemy);
    enemy->alpha = progress;
    enemy->actor.world.pos.y = ninja->landing.y + ToUnits(APPEAR_HEIGHT_METRES) * (1.0f - progress);
    if (StrikeOnContact(ninja, play) || progress < 1.0f) {
        return;
    }
    if (RaymanEnemy_GetPlayerDistance3D(enemy) < KICK_METRES) {
        StartKick(ninja, play);
        return;
    }
    StartZap(ninja, play);
}

static void UpdateKick(Ninja* ninja, PlayState* play) {
    RaymanEnemy* enemy = &ninja->enemy;

    RaymanEnemy_FacePlayer(enemy);
    if (HasStrikeLanded(ninja) && !ninja->hasStruck) {
        ninja->hasStruck = true;
        RaymanEnemyTrace_Log(play, "ninja KICK_HIT");
    }
    if (!ninja->hasStruck) {
        RaymanEnemy_Strike(enemy, kKickMetres, kKickRadiusMetres);
    }
    if (RaymanEnemy_HasStateEnded(enemy)) {
        Vanish(ninja, 1.0f, ninja->enemy.balance != NULL);
    }
}

// The fire lands where Rayman stood when the zap began; stepping ZAP_REACH_METRES away dodges it.
static void LandZap(Ninja* ninja, PlayState* play) {
    Vec3f still = { 0.0f, 0.0f, 0.0f };
    Vec3f player = GET_PLAYER(play)->actor.world.pos;
    const bool isInRange = RaymanEnemy_GetPlayerDistance3D(&ninja->enemy) < ZAP_RANGE_METRES;
    const bool isInReach = Math_Vec3f_DistXYZ(&ninja->zapTarget, &player) < ToUnits(ZAP_REACH_METRES);

    RaymanEnemyTrace_Log(play, "ninja ZAP_LAND in_range %d in_reach %d", isInRange, isInReach);
    EffectSsBomb2_SpawnLayered(play, &ninja->zapTarget, &still, &still, 100, 19);
    if (isInRange && isInReach) {
        StrikePlayer(ninja, play, ZAP_DAMAGE);
    }
}

static void UpdateZap(Ninja* ninja, PlayState* play) {
    const uint16_t ticks = ninja->phaseTicks;

    RaymanEnemy_FacePlayer(&ninja->enemy);
    if (ticks < ZAP_LAND_TICKS && ticks > 0 && ticks % ZAP_PULSE_TICKS == 0) {
        RaymanEnemy_PlaySound(&ninja->enemy, SOUND_ZAP_PULSE);
    }
    if (ticks == ZAP_LAND_TICKS) {
        LandZap(ninja, play);
    }
    if (ticks < ZAP_LAND_TICKS && StrikeOnContact(ninja, play)) {
        return;
    }
    if (ticks >= ZAP_TICKS) {
        Vanish(ninja, 1.0f, ninja->enemy.balance != NULL);
    }
}

static void UpdateVanish(Ninja* ninja, PlayState* play) {
    Vec3f still = { 0.0f, 0.0f, 0.0f };
    Vec3f smoke = ninja->enemy.actor.world.pos;

    if (!RaymanEnemy_HasStateEnded(&ninja->enemy)) {
        return;
    }
    RaymanEnemyTrace_Log(play, "ninja SMOKE");
    EnterPhase(ninja, NINJA_SMOKE, STATE_SMOKE);
    smoke.y += ToUnits(ZAP_HEIGHT_METRES);
    EffectSsDeadDb_Spawn(play, &smoke, &still, &still, 120, 0, 255, 255, 255, 255, 60, 60, 60, 1, 9, false);
    RaymanEnemy_PlaySound(&ninja->enemy, SOUND_SMOKE);
}

static void UpdateSmoke(Ninja* ninja, PlayState* play) {
    if (ninja->phaseTicks < SMOKE_TICKS) {
        return;
    }
    RaymanEnemyTrace_Log(play, "ninja INVISIBLE");
    EnterPhase(ninja, NINJA_INVISIBLE, STATE_INVISIBLE);
    SetPresence(ninja, false, false);
}

static void UpdateNinja(RaymanEnemy* enemy, PlayState* play) {
    Ninja* ninja = (Ninja*)enemy;

    PlayEchoWhenDue(ninja);
    ninja->phaseTicks++;
    switch (ninja->phase) {
        case NINJA_INVISIBLE:
            UpdateInvisible(ninja, play);
            break;
        case NINJA_APPEAR:
            UpdateAppear(ninja, play);
            break;
        case NINJA_KICK:
            UpdateKick(ninja, play);
            break;
        case NINJA_ZAP:
            UpdateZap(ninja, play);
            break;
        case NINJA_VANISH:
            UpdateVanish(ninja, play);
            break;
        case NINJA_SMOKE:
            UpdateSmoke(ninja, play);
            break;
        default:
            EnterPhase(ninja, NINJA_INVISIBLE, STATE_INVISIBLE);
            SetPresence(ninja, false, false);
            break;
    }
    enemy->actor.shape.shadowAlpha = enemy->isHidden ? 0 : (uint8_t)(enemy->alpha * 255.0f);
}

static void HurtNinja(RaymanEnemy* enemy, PlayState* play) {
    Ninja* ninja = (Ninja*)enemy;

    RaymanEnemyTrace_Log(play, "ninja HURT hits_left %d", enemy->hitsLeft);
    Vanish(ninja, HURT_ALPHA, false);
    PlaySoundWithEcho(ninja, SOUND_HURT, SOUND_HURT_ECHO, ECHO_TICKS);
}

static bool UpdateNinjaDeath(RaymanEnemy* enemy, PlayState* play, uint32_t deathFrame) {
    Ninja* ninja = (Ninja*)enemy;
    Vec3f still = { 0.0f, 0.0f, 0.0f };
    Vec3f burst = enemy->actor.world.pos;

    PlayEchoWhenDue(ninja);
    if (deathFrame == 0) {
        RaymanEnemyTrace_Log(play, "ninja DEATH");
        enemy->alpha = 1.0f;
        RaymanEnemy_SetState(enemy, STATE_DEATH);
        PlaySoundWithEcho(ninja, SOUND_DEATH, SOUND_DEATH_ECHO, DEATH_ECHO_TICKS);
        return false;
    }
    if (!RaymanEnemy_HasStateEnded(enemy)) {
        return false;
    }
    burst.y += ToUnits(ZAP_HEIGHT_METRES);
    EffectSsDeadDb_Spawn(play, &burst, &still, &still, 150, 0, 255, 255, 255, 255, 40, 40, 40, 1, 9, false);
    RaymanEnemy_PlaySound(enemy, SOUND_BURST);
    RaymanEnemyTrace_Log(play, "ninja DROP");
    RaymanEnemy_Vanish(enemy, play);
    return false;
}

static void InitNinja(RaymanEnemy* enemy, PlayState* play) {
    Ninja* ninja = (Ninja*)enemy;

    enemy->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    enemy->actor.targetMode = TARGET_MODE_700_UNITS;
    EnterPhase(ninja, NINJA_INVISIBLE, STATE_INVISIBLE);
    SetPresence(ninja, false, false);
    ninja->phaseTicks = INVISIBLE_TICKS;
}

static const RaymanEnemyBalance kBalance = {
    .healthHits = BALANCED_HEALTH,
    .heavyDamageFlags = RAYMAN_ROBOT_VULNERABLE_DAMAGE,
    .heavyHits = BALANCED_HEAVY_HITS,
};

static const RaymanEnemyDefinition kNinja = {
    .actorKey = "rayman_form.enemy.ninja_henchman",
    .displayName = "Ninja Henchman",
    .levelName = "Astro_00",
    .familyIndex = 0x2B,
    .objectsTable = 0xB4,
    .firstState = STATE_INVISIBLE,
    .size = 1.0f,
    .healthHits = 15,
    .vulnerableDamageFlags = RAYMAN_ROBOT_VULNERABLE_DAMAGE,
    .colliderRadiusMetres = 1.0f,
    .colliderHeightMetres = 3.9f,
    .isFlying = true,
    .dropTable = 1,
    .soulKey = "rayman2.ninja_henchman",
    .soulName = "Soul of the Ninja Henchman",
    .naviHint = "Ninja Henchman&%cIt drops from the sky and vanishes again. Dodge its %rfire%c and hit it only "
                "while it attacks, with %rbombs%c or %rDin's Fire%c!%w",
    .instanceSize = sizeof(Ninja),
    .init = InitNinja,
    .update = UpdateNinja,
    .onHurt = HurtNinja,
    .onDeath = UpdateNinjaDeath,
    .balance = &kBalance,
};

void RaymanNinja_Register(const SOHModApi* api) {
    (void)api;
    RaymanEnemy_Register(&kNinja);
}
