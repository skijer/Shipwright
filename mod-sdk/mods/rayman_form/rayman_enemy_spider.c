// Rayman 2's spider (morb_00 family 8D, AI model 0110, size 1), 1:1 with rayman2-spike/out/enemies/spider.md. Rayman 2
// wakes it with a level event; here it wakes when the player comes within the 15 m of that event's camera cut. OoT has
// no waypoint graph, so it walks straight at the player and jumps where the floor changes height.
#include "rayman_enemies.h"

#include <math.h>

#include "rayman_enemy_base.h"

#define TICKS_PER_SECOND RAYMAN_GAME_FPS
#define SECONDS_PER_TICK (1.0f / TICKS_PER_SECOND)

#define STATE_STAND 0
#define STATE_REAR 1
#define STATE_WALK 2
#define STATE_HOLD_HIGH 3
#define STATE_CROUCH 4
#define STATE_FALL 5
#define STATE_RISE 6
#define STATE_LAND 7
#define STATE_FLINCH 9
#define STATE_BITE 10

#define WAKE_METRES 15.0f
#define STOP_METRES 6.0f
#define STOP_PLAYER_SPEED 0.2f
#define RESUME_PLAYER_SPEED 0.1f
#define ATTACK_FACING_DEGREES 2.0f
// 20 degrees per AI tick; the trace's AI ticked every 2 VI while turning (m2_swpoke f334-338).
#define TURN_DEGREES_PER_SECOND (20.0f * 30.0f)
#define WALK_METRES_PER_SECOND 6.8f
#define WALK_RATE_BASE 100.0f
#define WALK_RATE_PER_METRE 5.4f
#define WALK_RATE_MAX 200.0f
#define FOOTSTEP_SECONDS (16.0f / 60.0f)

#define CONTACT_DAMAGE 12
#define BITE_DAMAGE 20
#define BITE_FIRST_FRAME 1.0f
#define BITE_END_FRAME 3.0f
// Reaches the 5.55 m between origins the measured bite landed at.
#define BITE_AHEAD_METRES 4.0f
#define BITE_HEIGHT_METRES 1.2f
#define BITE_RADIUS_METRES 2.0f

#define INVULNERABLE_TICKS ((uint8_t)(3000.0f * TICKS_PER_SECOND / 1000.0f))
#define INVULNERABLE_ALPHA (128.0f / 255.0f)

#define JUMP_MIN_RISE_METRES 1.5f
#define JUMP_MAX_REACH_METRES 12.0f
#define JUMP_LEDGE_PROBE_METRES 2.0f
#define JUMP_LANDING_SHORTFALL_METRES 4.0f
#define JUMP_LANDING_FLOOR_TOLERANCE_METRES 0.5f
#define JUMP_UP_APEX_ABOVE_TARGET_METRES 3.0f
#define JUMP_DOWN_APEX_ABOVE_START_METRES 1.0f
#define JUMP_GRAVITY 13.7f
#define JUMP_COOLDOWN_SECONDS 1.0f
#define JUMP_MAX_AIRBORNE_SECONDS 4.0f
#define JUMP_MIN_AIRBORNE_SECONDS 0.1f
#define FLOOR_PROBE_METRES 4.0f

#define SMOKE_HEIGHT_METRES 1.0f
#define SMOKE_SPREAD_METRES 3.0f
#define SMOKE_PUFFS 14
// The measured smoke stayed 86 VI (m2_spdie f54-140).
#define SMOKE_TICKS 29
#define LUM_HEIGHT_METRES 1.8f
#define DUST_RADIUS_METRES 3.0f

#define SOUND_HURT 420
#define SOUND_DEATH 301
#define SOUND_BITE 240
#define SOUND_LAND 394
#define SOUND_FOOTSTEP 82

typedef enum SpiderPhase {
    SPIDER_DORMANT,
    SPIDER_WALK,
    SPIDER_STAND,
    SPIDER_REAR,
    SPIDER_HOLD_HIGH,
    SPIDER_BITE,
    SPIDER_FLINCH,
    SPIDER_CROUCH,
    SPIDER_AIRBORNE,
    SPIDER_LAND,
} SpiderPhase;

typedef struct Spider {
    RaymanEnemy enemy;
    SpiderPhase phase;
    float footstepSeconds;
    float jumpCooldownSeconds;
    float airborneSeconds;
    float groundGravity;
    Vec3f jumpTarget;
} Spider;

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static float GetPlayerSeparation(const RaymanEnemy* enemy) {
    return sqrtf(SQ(enemy->actor.xzDistToPlayer) + SQ(enemy->actor.yDistToPlayer)) / RAYMAN_GAME_UNITS_PER_METRE;
}

// The player's own run speed: being shoved by the spider's body or knocked back must not count as moving.
static float GetPlayerSpeed(PlayState* play) {
    const Vec3f velocity = GET_PLAYER(play)->actor.velocity;

    return sqrtf(SQ(velocity.x) + SQ(velocity.z)) / RaymanEnemy_ToVelocity(1.0f);
}

static bool IsJumping(const Spider* spider) {
    return spider->phase == SPIDER_CROUCH || spider->phase == SPIDER_AIRBORNE || spider->phase == SPIDER_LAND;
}

static bool IsHoldingLastFrame(const RaymanEnemy* enemy, uint32_t state) {
    return enemy->state == state && enemy->frame >= enemy->frameCount - 0.02f;
}

// Body contact hurts 3 HP; anywhere in the bite (S1, its auto-next S3, S10) it hurts 5.
static void SetBiteContact(RaymanEnemy* enemy, bool isBiting) {
    enemy->body.info.toucher.damage = isBiting ? BITE_DAMAGE : CONTACT_DAMAGE;
}

static void EnterPhase(Spider* spider, SpiderPhase phase, uint32_t state) {
    RaymanEnemy* enemy = &spider->enemy;

    spider->phase = phase;
    enemy->actor.speedXZ = 0.0f;
    SetBiteContact(enemy, phase == SPIDER_REAR || phase == SPIDER_HOLD_HIGH || phase == SPIDER_BITE);
    RaymanEnemy_SetState(enemy, state);
}

static void PlayFootsteps(Spider* spider) {
    spider->footstepSeconds -= SECONDS_PER_TICK;
    if (spider->footstepSeconds > 0.0f) {
        return;
    }
    spider->footstepSeconds += FOOTSTEP_SECONDS;
    RaymanEnemy_PlaySound(&spider->enemy, SOUND_FOOTSTEP);
}

static float FindFloor(PlayState* play, Vec3f position) {
    CollisionPoly* poly;
    Vec3f probe = { position.x, position.y + ToUnits(FLOOR_PROBE_METRES), position.z };

    return BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe);
}

// Lands short of the player, where the measured spider stopped to bite, unless that spot is off his floor.
static Vec3f ChooseLandingPoint(const Spider* spider, PlayState* play) {
    Actor* player = &GET_PLAYER(play)->actor;
    Vec3f origin = spider->enemy.actor.world.pos;
    const float reach = Math_Vec3f_DistXZ(&origin, &player->world.pos);
    const float shortfall = MIN(ToUnits(JUMP_LANDING_SHORTFALL_METRES), reach) / MAX(reach, 1.0f);
    Vec3f landing = { player->world.pos.x + (origin.x - player->world.pos.x) * shortfall, player->floorHeight,
                      player->world.pos.z + (origin.z - player->world.pos.z) * shortfall };
    const float floor = FindFloor(play, landing);

    if (fabsf(floor - player->floorHeight) > ToUnits(JUMP_LANDING_FLOOR_TOLERANCE_METRES)) {
        return (Vec3f){ player->world.pos.x, player->floorHeight, player->world.pos.z };
    }
    landing.y = floor;
    return landing;
}

static bool IsAtLedge(const Actor* actor, PlayState* play) {
    const float yaw = actor->shape.rot.y * (RAYMAN_PI / 32768.0f);
    const float ahead = ToUnits(JUMP_LEDGE_PROBE_METRES);
    const Vec3f probe = { actor->world.pos.x + sinf(yaw) * ahead, actor->world.pos.y,
                          actor->world.pos.z + cosf(yaw) * ahead };

    return FindFloor(play, probe) < actor->world.pos.y - ToUnits(JUMP_MIN_RISE_METRES);
}

// Rayman 2 jumps on graph links; here it jumps where walking cannot follow: a wall up to a higher player, or a ledge
// down to a lower one.
static bool TryStartJump(Spider* spider, PlayState* play) {
    const Actor* actor = &spider->enemy.actor;
    const Actor* player = &GET_PLAYER(play)->actor;
    const float rise = (player->floorHeight - actor->world.pos.y) / RAYMAN_GAME_UNITS_PER_METRE;
    const float reach = actor->xzDistToPlayer / RAYMAN_GAME_UNITS_PER_METRE;
    const bool isBlockedBelowPlayer = rise > JUMP_MIN_RISE_METRES && (actor->bgCheckFlags & BGCHECKFLAG_WALL);
    const bool isAbovePlayer = rise < -JUMP_MIN_RISE_METRES;

    if (spider->jumpCooldownSeconds > 0.0f || !(actor->bgCheckFlags & BGCHECKFLAG_GROUND) ||
        player->floorHeight <= BGCHECK_Y_MIN || reach > JUMP_MAX_REACH_METRES) {
        return false;
    }
    if (!isBlockedBelowPlayer && !(isAbovePlayer && IsAtLedge(actor, play))) {
        return false;
    }
    spider->jumpTarget = ChooseLandingPoint(spider, play);
    EnterPhase(spider, SPIDER_CROUCH, STATE_CROUCH);
    return true;
}

// Rayman 2's func #140 ballistic: the apex is 3 m above a higher target or 1 m above the start going down. The measured
// fall was g = 13.7 m/s^2, not the 9.81 the AI plans with, so this plans and flies with the measured one.
static void LaunchJump(Spider* spider) {
    Actor* actor = &spider->enemy.actor;
    const float startHeight = actor->world.pos.y / RAYMAN_GAME_UNITS_PER_METRE;
    const float targetHeight = spider->jumpTarget.y / RAYMAN_GAME_UNITS_PER_METRE;
    const float apex = (targetHeight >= startHeight) ? targetHeight + JUMP_UP_APEX_ABOVE_TARGET_METRES
                                                     : startHeight + JUMP_DOWN_APEX_ABOVE_START_METRES;
    const float riseSpeed = sqrtf(2.0f * JUMP_GRAVITY * (apex - startHeight));
    const float flightSeconds = riseSpeed / JUMP_GRAVITY + sqrtf(2.0f * (apex - targetHeight) / JUMP_GRAVITY);
    const float reach = Math_Vec3f_DistXZ(&actor->world.pos, &spider->jumpTarget) / RAYMAN_GAME_UNITS_PER_METRE;

    EnterPhase(spider, SPIDER_AIRBORNE, STATE_RISE);
    actor->shape.rot.y = Math_Vec3f_Yaw(&actor->world.pos, &spider->jumpTarget);
    actor->world.rot.y = actor->shape.rot.y;
    actor->speedXZ = RaymanEnemy_ToVelocity(reach / flightSeconds);
    actor->velocity.y = RaymanEnemy_ToVelocity(riseSpeed);
    actor->gravity = -RaymanEnemy_ToVelocity(JUMP_GRAVITY * SECONDS_PER_TICK);
    spider->airborneSeconds = 0.0f;
}

static void Land(Spider* spider, PlayState* play) {
    Actor* actor = &spider->enemy.actor;
    Vec3f dustCentre = actor->world.pos;

    actor->gravity = spider->groundGravity;
    actor->velocity.y = 0.0f;
    EnterPhase(spider, SPIDER_LAND, STATE_LAND);
    RaymanEnemy_PlaySound(&spider->enemy, SOUND_LAND);
    Actor_SpawnFloorDustRing(play, actor, &dustCentre, ToUnits(DUST_RADIUS_METRES), 11, 4.0f, 300, 30, true);
    spider->jumpCooldownSeconds = JUMP_COOLDOWN_SECONDS;
}

static void UpdateAirborne(Spider* spider, PlayState* play) {
    RaymanEnemy* enemy = &spider->enemy;
    const bool isLanded =
        (enemy->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && spider->airborneSeconds >= JUMP_MIN_AIRBORNE_SECONDS;

    spider->airborneSeconds += SECONDS_PER_TICK;
    if (isLanded || spider->airborneSeconds > JUMP_MAX_AIRBORNE_SECONDS) {
        Land(spider, play);
        return;
    }
    if (enemy->state == STATE_RISE && enemy->actor.velocity.y < 0.0f) {
        RaymanEnemy_SetState(enemy, STATE_FALL);
    }
}

static void StartWalking(Spider* spider) {
    EnterPhase(spider, SPIDER_WALK, STATE_WALK);
    spider->footstepSeconds = 0.0f;
}

// Walking is driven by the animation, its rate 100-200 % by the distance to the player.
static void UpdateWalk(Spider* spider, PlayState* play) {
    RaymanEnemy* enemy = &spider->enemy;
    const float distance = GetPlayerSeparation(enemy);
    const float rate =
        CLAMP(WALK_RATE_BASE + WALK_RATE_PER_METRE * distance, WALK_RATE_BASE, WALK_RATE_MAX) / WALK_RATE_BASE;
    const RaymanFigureState* walk = RaymanModel_GetState(enemy->figure, STATE_WALK);

    if (GetPlayerSpeed(play) < STOP_PLAYER_SPEED && distance < STOP_METRES) {
        EnterPhase(spider, SPIDER_STAND, STATE_STAND);
        return;
    }
    if (TryStartJump(spider, play)) {
        return;
    }
    RaymanEnemy_TurnTowardPlayer(enemy, TURN_DEGREES_PER_SECOND);
    RaymanEnemy_MoveForward(enemy, WALK_METRES_PER_SECOND * rate);
    enemy->framesPerTick = walk->framesPerSecond / RAYMAN_GAME_FPS * rate;
    PlayFootsteps(spider);
}

static void UpdateStand(Spider* spider, PlayState* play) {
    RaymanEnemy* enemy = &spider->enemy;

    if (GetPlayerSpeed(play) > RESUME_PLAYER_SPEED || GetPlayerSeparation(enemy) > STOP_METRES) {
        StartWalking(spider);
        return;
    }
    RaymanEnemy_TurnTowardPlayer(enemy, TURN_DEGREES_PER_SECOND);
    if (RaymanEnemy_GetPlayerAngle(enemy) < ATTACK_FACING_DEGREES) {
        EnterPhase(spider, SPIDER_REAR, STATE_REAR);
    }
}

// The bite lands on frames 1-2 of S10; after it the spider stands for one engine tick and judges again.
static void UpdateBite(Spider* spider, PlayState* play) {
    RaymanEnemy* enemy = &spider->enemy;
    const Vec3f reach = { 0.0f, BITE_HEIGHT_METRES, BITE_AHEAD_METRES };

    if (RaymanEnemy_HasStateEnded(enemy)) {
        EnterPhase(spider, SPIDER_STAND, STATE_STAND);
        UpdateStand(spider, play);
        return;
    }
    if (enemy->frame >= BITE_FIRST_FRAME && enemy->frame < BITE_END_FRAME) {
        RaymanEnemy_Strike(enemy, reach, BITE_RADIUS_METRES);
    }
}

static void UpdateSpider(RaymanEnemy* enemy, PlayState* play) {
    Spider* spider = (Spider*)enemy;

    spider->jumpCooldownSeconds = MAX(spider->jumpCooldownSeconds - SECONDS_PER_TICK, 0.0f);
    switch (spider->phase) {
        case SPIDER_DORMANT:
            if (GetPlayerSeparation(enemy) < WAKE_METRES) {
                StartWalking(spider);
                RaymanEnemy_StartCombatMusic(enemy, RAYMAN_THEME_SPIDER_CHASE);
            }
            break;
        case SPIDER_WALK:
            UpdateWalk(spider, play);
            break;
        case SPIDER_STAND:
            UpdateStand(spider, play);
            break;
        case SPIDER_REAR:
            if (RaymanEnemy_HasStateEnded(enemy)) {
                spider->phase = SPIDER_HOLD_HIGH;
            }
            break;
        case SPIDER_HOLD_HIGH:
            if (IsHoldingLastFrame(enemy, STATE_HOLD_HIGH)) {
                RaymanEnemy_PlaySound(enemy, SOUND_BITE);
                EnterPhase(spider, SPIDER_BITE, STATE_BITE);
            }
            break;
        case SPIDER_BITE:
            UpdateBite(spider, play);
            break;
        case SPIDER_CROUCH:
            if (RaymanEnemy_HasStateEnded(enemy)) {
                LaunchJump(spider);
            }
            break;
        case SPIDER_AIRBORNE:
            UpdateAirborne(spider, play);
            break;
        case SPIDER_FLINCH:
        case SPIDER_LAND:
            if (RaymanEnemy_HasStateEnded(enemy)) {
                StartWalking(spider);
            }
            break;
        default:
            StartWalking(spider);
            break;
    }
}

static void HurtSpider(RaymanEnemy* enemy, PlayState* play) {
    Spider* spider = (Spider*)enemy;

    RaymanEnemy_PlaySound(enemy, SOUND_HURT);
    RaymanEnemy_FacePlayer(enemy);
    if (IsJumping(spider)) {
        return;
    }
    EnterPhase(spider, SPIDER_FLINCH, STATE_FLINCH);
}

static void SpawnGreenSmoke(PlayState* play, Vec3f centre) {
    static Vec3f sRise = { 0.0f, 0.6f, 0.0f };
    static Vec3f sStill = { 0.0f, 0.0f, 0.0f };

    for (int32_t puff = 0; puff < SMOKE_PUFFS; puff++) {
        Vec3f position = { centre.x + Rand_CenteredFloat(ToUnits(SMOKE_SPREAD_METRES)),
                           centre.y + Rand_CenteredFloat(ToUnits(SMOKE_SPREAD_METRES * 0.5f)),
                           centre.z + Rand_CenteredFloat(ToUnits(SMOKE_SPREAD_METRES)) };

        EffectSsDeadDb_Spawn(play, &position, &sRise, &sStill, 100, 8, 200, 220, 150, 200, 160, 190, 110, 1,
                             SMOKE_TICKS, false);
    }
}

// Rayman 2 drops a red lum, its heal, only when Rayman is hurt; OoT's heal is a recovery heart.
static void DropLumHeart(PlayState* play, Vec3f origin) {
    Vec3f position = { origin.x, origin.y + ToUnits(LUM_HEIGHT_METRES), origin.z };

    if (gSaveContext.health >= gSaveContext.healthCapacity) {
        return;
    }
    Item_DropCollectible(play, &position, ITEM00_HEART);
}

// No death animation: the sound, the smoke 1 m up, the heal, and the spider is gone at once.
static bool UpdateSpiderDeath(RaymanEnemy* enemy, PlayState* play, uint32_t deathFrame) {
    const Vec3f origin = enemy->actor.world.pos;
    const Vec3f smoke = { origin.x, origin.y + ToUnits(SMOKE_HEIGHT_METRES), origin.z };

    RaymanEnemy_PlaySound(enemy, SOUND_DEATH);
    SpawnGreenSmoke(play, smoke);
    DropLumHeart(play, origin);
    RaymanEnemy_Vanish(enemy, play);
    return true;
}

static void InitSpider(RaymanEnemy* enemy, PlayState* play) {
    Spider* spider = (Spider*)enemy;

    spider->groundGravity = enemy->actor.gravity;
    EnterPhase(spider, SPIDER_DORMANT, STATE_STAND);
    enemy->framesPerTick = 0.0f;
}

static const RaymanEnemyDefinition kSpider = {
    .actorKey = "rayman_form.enemy.spider",
    .displayName = "Spider",
    .levelName = "morb_00",
    .familyIndex = 0x8D,
    .firstState = STATE_STAND,
    .size = 1.0f,
    .healthHits = 6,
    .invulnerableFrames = INVULNERABLE_TICKS,
    .invulnerableAlpha = INVULNERABLE_ALPHA,
    .contactDamage = CONTACT_DAMAGE,
    .strikeDamage = BITE_DAMAGE,
    .colliderRadiusMetres = 1.6f,
    .colliderHeightMetres = 2.4f,
    .soulKey = "rayman2.spider",
    .soulName = "Soul of the Spider",
    .naviHint = "Spider&%cA giant spider. It bites when you stand still; keep "
                "moving and hit it %rsix times%c!%w",
    .instanceSize = sizeof(Spider),
    .init = InitSpider,
    .update = UpdateSpider,
    .onHurt = HurtSpider,
    .onDeath = UpdateSpiderDeath,
};

void RaymanSpider_Register(const SOHModApi* api) {
    (void)api;
    RaymanEnemy_Register(&kSpider);
}
