// Rayman 2's mini Jano (Vulca_10 `OLD_janold`, family 2F), measured in rayman2-spike/out/enemies/mini_jano.md:
// it rises from the ground, walks between random points, spits fireballs, grabs and chews, then burrows elsewhere.
#include "rayman_enemies.h"

#include <math.h>

#include "rayman_enemy_base.h"

#define JANO_LEVEL "Vulca_10"
#define JANO_FAMILY 0x2F
#define FIREBALL_FAMILY 0x33
#define FIREBALL_FLYING_STATE 6
// The purple cone every jano anim carries on channel 0x15; the AI deactivates that channel at once and the N64
// never loads its texture (RDRAM display lists of walk, spit, lunge and chew).
#define CONE_OBJECT 20

#define STATE_WALK 1
#define STATE_BURROW 5
#define STATE_EMERGE 6
#define STATE_DEATH 9
#define STATE_SPIT 11
#define STATE_SPIT_RECOVER 14
#define STATE_HURT 15
#define STATE_EMERGE_END 16
#define STATE_UNDERGROUND 17
#define STATE_CHEW 18
#define STATE_LUNGE 39

// The jano's AI values change every 125-135 ms (one engine tick in four); turns and decisions run on that clock.
#define AI_TICK_MS 130.0f
#define WAKE_METRES 100.0f
#define WALK_METRES_PER_SECOND 1.3f
#define WALK_TURN_DEGREES_PER_TICK 12.0f
#define AIM_TURN_DEGREES_PER_TICK 24.0f
#define WAYPOINT_REACHED_METRES 2.4f
#define LEGS_BEFORE_BURROWING 2
#define SPIT_INTERVAL_MS 6300.0f
#define SPIT_HIGHEST_PLAYER_METRES 4.0f
#define FIREBALL_AHEAD_METRES 2.0f
#define FIREBALL_RISE_METRES 1.4f
#define GRAB_METRES 3.5f
#define CHEW_MS 3500.0f
#define CHEW_STRIKE_METRES 1.0f
#define PLAYER_CENTRE_METRES 1.0f
#define RESPAWN_DELAY_MS 1000.0f
#define DEATHS_BEFORE_GONE 2
#define FADE_PER_SECOND (250.0f / 255.0f)
#define FADED_OUT_ALPHA (5.0f / 255.0f)
#define HITS_TO_KILL 3
#define HIT_SPACING_FRAMES 4
// 1 Rayman 2 hit point = 4 OoT health units.
#define DAMAGE_3_HP 12

// OoT has no waypoint graph: the arena's 14 waypoints lie 3-14 m from its centre, so points are drawn in that ring.
#define ROAM_NEAREST_METRES 3.0f
#define ROAM_FARTHEST_METRES 12.0f
#define ROAM_ATTEMPTS 12
#define ROAM_STEP_METRES 1.5f
#define ROAM_SIGHT_METRES 1.0f
#define EMERGE_DUST_METRES 2.5f

#define DEGREES_TO_BINANG (65536.0f / 360.0f)
#define TARGET_MODE_700_UNITS 4

typedef enum JanoPhase {
    JANO_UNDERGROUND,
    JANO_EMERGING,
    JANO_WALKING,
    JANO_AIMING,
    JANO_SPITTING,
    JANO_RECOVERING,
    JANO_HURT,
    JANO_LUNGING,
    JANO_CHEWING,
    JANO_BURROWING,
    JANO_DYING,
} JanoPhase;

typedef struct MiniJano {
    RaymanEnemy enemy;
    JanoPhase phase;
    float aiClockMs;
    uint32_t aiTicks;
    float phaseMs;
    float spitClockMs;
    bool isPlaced;
    Vec3f waypoint;
    uint8_t legsWalked;
    uint8_t deaths;
    bool canGrab;
    Vec3f heldAt;
    uint32_t soundState;
    float soundFrame;
} MiniJano;

typedef struct StateSound {
    uint32_t state;
    float frame;
    uint16_t bankIndex;
} StateSound;

// Each sound the emulator heard during a state, at the anim frame it started on.
static const StateSound kStateSounds[] = {
    { STATE_WALK, 1.0f, 382 },        { STATE_WALK, 6.0f, 81 },        { STATE_WALK, 14.0f, 382 },
    { STATE_SPIT, 0.0f, 110 },        { STATE_SPIT, 8.0f, 617 },       { STATE_SPIT_RECOVER, 0.0f, 226 },
    { STATE_EMERGE, 0.0f, 40 },       { STATE_EMERGE, 15.0f, 188 },    { STATE_EMERGE_END, 0.0f, 554 },
    { STATE_BURROW, 0.0f, 619 },      { STATE_BURROW, 0.0f, 261 },     { STATE_BURROW, 11.0f, 197 },
    { STATE_DEATH, 0.0f, 624 },       { STATE_DEATH, 2.0f, 616 },      { STATE_DEATH, 5.0f, 620 },
    { STATE_CHEW, 28.0f, 468 },       { STATE_CHEW, 33.0f, 621 },      { STATE_CHEW, 39.0f, 188 },
    { STATE_CHEW, 59.0f, 468 },       { STATE_CHEW, 75.0f, 623 },      { STATE_CHEW, 105.0f, 615 },
};

static const RaymanProjectileDefinition kFireball = {
    .levelName = JANO_LEVEL,
    .familyIndex = FIREBALL_FAMILY,
    .state = FIREBALL_FLYING_STATE,
    .part = 0,
    .size = 1.0f,
    .speedMetresPerSecond = 12.84f,
    .radiusMetres = 1.0f,
    .damage = DAMAGE_3_HP,
    .lifeFrames = 41,
    .burstSound = RAYMAN_NO_INDEX,
    .isPiercing = true,
};

static const int16_t kDeactivatedObjects[] = { CONE_OBJECT };

// Stands in for Rayman's dsgVar_85: one jano holds the player at a time, and none spits while he is held.
static uint32_t sHeldUntilFrame;

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static float GetTickMs(void) {
    return Rayman_GetDeltaSeconds() * 1000.0f;
}

static bool IsPlayerHeld(PlayState* play) {
    return sHeldUntilFrame >= play->gameplayFrames;
}

static void SetUnderground(MiniJano* jano, bool isUnderground) {
    RaymanEnemy* enemy = &jano->enemy;
    Actor* actor = &enemy->actor;

    enemy->isHidden = isUnderground;
    enemy->isIntangible = isUnderground;
    enemy->isHittable = false;
    actor->shape.shadowDraw = isUnderground ? NULL : ActorShadow_DrawCircle;
    actor->flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
}

static void SetTargetable(MiniJano* jano) {
    jano->enemy.isHittable = true;
    jano->enemy.actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
}

static void EnterPhase(MiniJano* jano, JanoPhase phase, uint32_t state) {
    jano->phase = phase;
    jano->phaseMs = 0.0f;
    jano->enemy.actor.speedXZ = 0.0f;
    RaymanEnemy_SetState(&jano->enemy, state);
}

static bool IsStandable(PlayState* play, Vec3f home, Vec3f* point) {
    CollisionPoly* poly;
    Vec3f probe = { point->x, home.y + ToUnits(ROAM_STEP_METRES), point->z };
    const float floorY = BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe);

    if (fabsf(floorY - home.y) > ToUnits(ROAM_STEP_METRES)) {
        return false;
    }

    Vec3f from = { home.x, home.y + ToUnits(ROAM_SIGHT_METRES), home.z };
    Vec3f to = { point->x, floorY + ToUnits(ROAM_SIGHT_METRES), point->z };
    Vec3f hit;
    int32_t bgId;

    if (BgCheck_EntityLineTest1(&play->colCtx, &from, &to, &hit, &poly, true, false, false, true, &bgId)) {
        return false;
    }
    point->y = floorY;
    return true;
}

static Vec3f PickRoamPoint(PlayState* play, const Actor* actor) {
    const Vec3f home = actor->home.pos;

    for (int32_t attempt = 0; attempt < ROAM_ATTEMPTS; attempt++) {
        const float angle = Rand_ZeroOne() * 2.0f * RAYMAN_PI;
        const float radius = ToUnits(ROAM_NEAREST_METRES + Rand_ZeroOne() * (ROAM_FARTHEST_METRES - ROAM_NEAREST_METRES));
        Vec3f point = { home.x + sinf(angle) * radius, home.y, home.z + cosf(angle) * radius };

        if (IsStandable(play, home, &point)) {
            return point;
        }
    }
    return home;
}

static void TurnTowardPlayerBy(RaymanEnemy* enemy, float maxDegrees) {
    const int16_t offset = (int16_t)(enemy->actor.yawTowardsPlayer - enemy->actor.shape.rot.y);
    const float maxStep = maxDegrees * DEGREES_TO_BINANG;

    enemy->actor.shape.rot.y += (int16_t)CLAMP((float)offset, -maxStep, maxStep);
}

// After a bite the player must first leave its reach: the original bite kills Rayman, so it never grabs twice.
static bool CanGrab(MiniJano* jano, PlayState* play) {
    const Player* player = GET_PLAYER(play);
    const bool isWithinReach = RaymanEnemy_GetPlayerDistance3D(&jano->enemy) < GRAB_METRES;

    if (!isWithinReach) {
        jano->canGrab = true;
    }
    return isWithinReach && jano->canGrab && (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) &&
           player->invincibilityTimer == 0 && !IsPlayerHeld(play);
}

static bool CanSpit(MiniJano* jano, PlayState* play) {
    return jano->spitClockMs >= SPIT_INTERVAL_MS &&
           RaymanEnemy_GetPlayerHeight(&jano->enemy) < SPIT_HIGHEST_PLAYER_METRES && !IsPlayerHeld(play);
}

static void StartWalking(MiniJano* jano, PlayState* play) {
    jano->waypoint = PickRoamPoint(play, &jano->enemy.actor);
    EnterPhase(jano, JANO_WALKING, STATE_WALK);
}

static void SpitFireball(MiniJano* jano, PlayState* play) {
    Actor* actor = &jano->enemy.actor;
    const Vec3f origin = { actor->world.pos.x + Math_SinS(actor->shape.rot.y) * ToUnits(FIREBALL_AHEAD_METRES),
                           actor->world.pos.y + ToUnits(FIREBALL_RISE_METRES),
                           actor->world.pos.z + Math_CosS(actor->shape.rot.y) * ToUnits(FIREBALL_AHEAD_METRES) };

    RaymanEnemy_SpawnProjectile(play, &kFireball, origin, (Vec3s){ 0, actor->shape.rot.y, 0 });
}

// The chewing animation draws Rayman in the jaws, so the held player is hidden meanwhile.
static void Release(MiniJano* jano, PlayState* play) {
    if (jano->phase != JANO_CHEWING) {
        return;
    }
    sHeldUntilFrame = 0;
    jano->canGrab = false;
    GET_PLAYER(play)->stateFlags2 &= ~PLAYER_STATE2_DISABLE_DRAW;
}

// The original chews Rayman to death; here the measured 3 HP lands where the player is held and lets him go.
static void BiteHeldPlayer(MiniJano* jano) {
    RaymanEnemy* enemy = &jano->enemy;
    const float yaw = enemy->actor.shape.rot.y * (RAYMAN_PI / 32768.0f);
    const float dx = (jano->heldAt.x - enemy->actor.world.pos.x) / RAYMAN_GAME_UNITS_PER_METRE;
    const float dz = (jano->heldAt.z - enemy->actor.world.pos.z) / RAYMAN_GAME_UNITS_PER_METRE;
    const float rise = (jano->heldAt.y - enemy->actor.world.pos.y) / RAYMAN_GAME_UNITS_PER_METRE;
    const Vec3f offset = { dx * cosf(yaw) - dz * sinf(yaw), rise + PLAYER_CENTRE_METRES,
                           dx * sinf(yaw) + dz * cosf(yaw) };

    RaymanEnemy_Strike(enemy, offset, CHEW_STRIKE_METRES);
}

static void HoldPlayer(MiniJano* jano, PlayState* play) {
    Player* player = GET_PLAYER(play);

    sHeldUntilFrame = play->gameplayFrames + 1;
    player->stateFlags2 |= PLAYER_STATE2_DISABLE_DRAW;
    player->actor.world.pos = jano->heldAt;
    player->actor.velocity = (Vec3f){ 0.0f, 0.0f, 0.0f };
    player->actor.speedXZ = 0.0f;
    player->linearVelocity = 0.0f;
}

static void UpdateUnderground(MiniJano* jano, PlayState* play) {
    if (!jano->isPlaced && jano->phaseMs >= RESPAWN_DELAY_MS) {
        jano->isPlaced = true;
        jano->enemy.actor.world.pos = PickRoamPoint(play, &jano->enemy.actor);
    }
    if (!jano->isPlaced || (jano->aiTicks & 1) != 0 || RaymanEnemy_GetPlayerDistance3D(&jano->enemy) >= WAKE_METRES) {
        return;
    }
    RaymanEnemy_FacePlayer(&jano->enemy);
    SetUnderground(jano, false);
    EnterPhase(jano, JANO_EMERGING, STATE_EMERGE);
}

static void UpdateWalkingTick(MiniJano* jano, PlayState* play) {
    TurnTowardPlayerBy(&jano->enemy, WALK_TURN_DEGREES_PER_TICK);
    if (Math_Vec3f_DistXZ(&jano->enemy.actor.world.pos, &jano->waypoint) < ToUnits(WAYPOINT_REACHED_METRES)) {
        jano->legsWalked++;
        if (jano->legsWalked >= LEGS_BEFORE_BURROWING) {
            EnterPhase(jano, JANO_BURROWING, STATE_BURROW);
            return;
        }
        jano->waypoint = PickRoamPoint(play, &jano->enemy.actor);
    }
    if (CanGrab(jano, play)) {
        RaymanEnemy_FacePlayer(&jano->enemy);
        EnterPhase(jano, JANO_LUNGING, STATE_LUNGE);
        return;
    }
    if (CanSpit(jano, play)) {
        EnterPhase(jano, JANO_AIMING, STATE_WALK);
    }
}

static void UpdateAimingTick(MiniJano* jano) {
    const int16_t offset = (int16_t)(jano->enemy.actor.yawTowardsPlayer - jano->enemy.actor.shape.rot.y);

    if (fabsf(offset / DEGREES_TO_BINANG) >= AIM_TURN_DEGREES_PER_TICK) {
        TurnTowardPlayerBy(&jano->enemy, AIM_TURN_DEGREES_PER_TICK);
        return;
    }
    jano->spitClockMs = 0.0f;
    EnterPhase(jano, JANO_SPITTING, STATE_SPIT);
}

static void RunAiTick(MiniJano* jano, PlayState* play) {
    switch (jano->phase) {
        case JANO_UNDERGROUND:
            UpdateUnderground(jano, play);
            break;
        case JANO_WALKING:
            UpdateWalkingTick(jano, play);
            break;
        case JANO_AIMING:
            UpdateAimingTick(jano);
            break;
        default:
            break;
    }
    jano->aiTicks++;
}

static void Walk(MiniJano* jano) {
    Actor* actor = &jano->enemy.actor;

    actor->world.rot.y = Math_Vec3f_Yaw(&actor->world.pos, &jano->waypoint);
    actor->speedXZ = RaymanEnemy_ToVelocity(WALK_METRES_PER_SECOND);
}

static void UpdateAnimatedPhase(MiniJano* jano, PlayState* play) {
    RaymanEnemy* enemy = &jano->enemy;
    const bool hasEnded = RaymanEnemy_HasStateEnded(enemy);

    switch (jano->phase) {
        case JANO_EMERGING:
            if (enemy->state == STATE_EMERGE && hasEnded) {
                Actor_SpawnFloorDustRing(play, &enemy->actor, &enemy->actor.world.pos, ToUnits(EMERGE_DUST_METRES), 11,
                                         8.0f, 500, 10, true);
                SetTargetable(jano);
                RaymanEnemy_SetState(enemy, STATE_EMERGE_END);
            } else if (enemy->state == STATE_EMERGE_END && hasEnded) {
                StartWalking(jano, play);
            }
            break;
        case JANO_WALKING:
            Walk(jano);
            break;
        case JANO_SPITTING:
            if (hasEnded) {
                RaymanEnemy_FacePlayer(enemy);
                SpitFireball(jano, play);
                EnterPhase(jano, JANO_RECOVERING, STATE_SPIT_RECOVER);
            }
            break;
        case JANO_RECOVERING:
            if (hasEnded) {
                EnterPhase(jano, JANO_WALKING, STATE_WALK);
            }
            break;
        case JANO_HURT:
            if (hasEnded) {
                EnterPhase(jano, JANO_AIMING, STATE_WALK);
            }
            break;
        case JANO_LUNGING:
            if (!hasEnded) {
                break;
            }
            if (!CanGrab(jano, play)) {
                EnterPhase(jano, JANO_WALKING, STATE_WALK);
                break;
            }
            jano->heldAt = GET_PLAYER(play)->actor.world.pos;
            EnterPhase(jano, JANO_CHEWING, STATE_CHEW);
            HoldPlayer(jano, play);
            break;
        case JANO_CHEWING:
            if (jano->phaseMs < CHEW_MS) {
                HoldPlayer(jano, play);
                break;
            }
            BiteHeldPlayer(jano);
            Release(jano, play);
            EnterPhase(jano, JANO_WALKING, STATE_WALK);
            break;
        case JANO_BURROWING:
            if (hasEnded) {
                SetUnderground(jano, true);
                jano->isPlaced = false;
                jano->legsWalked = 0;
                EnterPhase(jano, JANO_UNDERGROUND, STATE_UNDERGROUND);
            }
            break;
        default:
            break;
    }
}

static bool HasReachedFrame(const MiniJano* jano, float frame) {
    const float now = jano->enemy.frame;
    const float before = jano->soundFrame;

    if (now < before) {
        return before < frame || now >= frame;
    }
    return before < frame && now >= frame;
}

static void PlayStateSounds(MiniJano* jano) {
    RaymanEnemy* enemy = &jano->enemy;

    if (enemy->state != jano->soundState) {
        jano->soundState = enemy->state;
        jano->soundFrame = -1.0f;
    }
    for (uint32_t index = 0; index < ARRAY_COUNT(kStateSounds); index++) {
        const StateSound* sound = &kStateSounds[index];

        if (sound->state == enemy->state && HasReachedFrame(jano, sound->frame)) {
            RaymanEnemy_PlaySound(enemy, sound->bankIndex);
        }
    }
    jano->soundFrame = enemy->frame;
}

static void InitJano(RaymanEnemy* enemy, PlayState* play) {
    MiniJano* jano = (MiniJano*)enemy;

    SetUnderground(jano, true);
    jano->phase = JANO_UNDERGROUND;
    jano->isPlaced = true;
    jano->canGrab = true;
    jano->soundState = RAYMAN_NO_INDEX;
    enemy->actor.targetMode = TARGET_MODE_700_UNITS;
}

static void UpdateJano(RaymanEnemy* enemy, PlayState* play) {
    MiniJano* jano = (MiniJano*)enemy;
    const float tickMs = GetTickMs();

    jano->phaseMs += tickMs;
    jano->spitClockMs += tickMs;
    jano->aiClockMs += tickMs;
    while (jano->aiClockMs >= AI_TICK_MS) {
        jano->aiClockMs -= AI_TICK_MS;
        RunAiTick(jano, play);
    }
    UpdateAnimatedPhase(jano, play);
    PlayStateSounds(jano);
}

// Every non-lethal hit sends it straight back to aiming, so it turns and spits at once.
static void HurtJano(RaymanEnemy* enemy, PlayState* play) {
    MiniJano* jano = (MiniJano*)enemy;

    Release(jano, play);
    EnterPhase(jano, JANO_HURT, STATE_HURT);
    PlayStateSounds(jano);
}

// Death fades out at 250/255 a second; the first one sends it underground to rise elsewhere, the second is final.
static bool KillJano(RaymanEnemy* enemy, PlayState* play, uint32_t deathFrame) {
    MiniJano* jano = (MiniJano*)enemy;

    if (deathFrame == 0) {
        Release(jano, play);
        EnterPhase(jano, JANO_DYING, STATE_DEATH);
        enemy->alpha = 1.0f;
    }
    PlayStateSounds(jano);
    enemy->alpha -= FADE_PER_SECOND * Rayman_GetDeltaSeconds();
    if (enemy->alpha > FADED_OUT_ALPHA) {
        return false;
    }
    enemy->alpha = 0.0f;
    jano->deaths++;
    if (jano->deaths >= DEATHS_BEFORE_GONE) {
        return true;
    }
    enemy->isDying = false;
    enemy->alpha = 1.0f;
    enemy->hitsLeft = HITS_TO_KILL;
    enemy->actor.colChkInfo.health = HITS_TO_KILL;
    SetUnderground(jano, true);
    jano->isPlaced = false;
    jano->legsWalked = 0;
    EnterPhase(jano, JANO_UNDERGROUND, STATE_UNDERGROUND);
    return false;
}

static const RaymanEnemyDefinition kMiniJano = {
    .actorKey = "rayman_form.enemy.mini_jano",
    .displayName = "Mini Jano",
    .levelName = JANO_LEVEL,
    .familyIndex = JANO_FAMILY,
    .deactivatedObjects = kDeactivatedObjects,
    .deactivatedObjectCount = ARRAY_COUNT(kDeactivatedObjects),
    .firstState = STATE_UNDERGROUND,
    .size = 1.0f,
    .healthHits = HITS_TO_KILL,
    .isHitPowerIgnored = true,
    .invulnerableFrames = HIT_SPACING_FRAMES,
    .strikeDamage = DAMAGE_3_HP,
    .colliderRadiusMetres = 1.5f,
    .colliderHeightMetres = 3.0f,
    .extraEnemyFlags = SOH_ACTOR_ENEMY_NOT_IN_WATER,
    .soulKey = "rayman2.mini_jano",
    .soulName = "Mini Jano Soul",
    .naviHint = "A mini Jano! Hit it three times before it eats you!",
    .instanceSize = sizeof(MiniJano),
    .init = InitJano,
    .update = UpdateJano,
    .onHurt = HurtJano,
    .onDeath = KillJano,
};

void RaymanMiniJano_Register(const SOHModApi* api) {
    RaymanEnemy_Register(&kMiniJano);
}
