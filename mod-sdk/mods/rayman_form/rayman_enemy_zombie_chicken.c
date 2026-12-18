// Rayman 2's zombie chicken (morb_00 family 2C, AI model 00D7), 1:1 with rayman2-spike/out/enemies/zombie_chicken.md.
// Params bit 0 picks the AI's mode: 0 wanders (the randomizer's), 1 ambushes with the traced Chase_10 instance's
// designer variables. OoT has no waypoint graph, so the wanderer patrols random points around its spawn.
#include "rayman_enemies.h"

#include <math.h>

#include "rayman_enemy_base.h"

#define TICKS_PER_SECOND RAYMAN_GAME_FPS
#define SECONDS_PER_TICK (1.0f / TICKS_PER_SECOND)
#define PARAM_AMBUSH 1

#define STATE_FLAP 0
#define STATE_DASH 1
#define STATE_RISE 3
#define STATE_HIDDEN 8
#define STATE_FALL_APART 9

#define OPACITY_FULL 255.0f
#define OPACITY_HARMLESS 40.0f

#define FLIGHT_HEIGHT_METRES 2.15f
#define PATROL_METRES_PER_SECOND 10.0f
// The measured patrol ran back and forth over 27 m (m2_idle, ch1).
#define PATROL_RADIUS_METRES 13.5f
#define PATROL_MIN_LEG_METRES 5.0f
#define PATROL_PICK_TRIES 4
// The chicken's graph radii were not dumped; the spider's measured 2-4 m.
#define WAYPOINT_RADIUS_METRES 2.0f
// 10 % of the remaining yaw per AI tick; that trace ticked 0.8 times per VI (m2_idle f165-185).
#define TURN_KEEP_PER_AI_TICK 0.9f
#define TURN_AI_TICKS_PER_SECOND 48.0f

#define CONTACT_DAMAGE 12
#define CONTACT_METRES 3.0f
#define CENTRE_AHEAD_METRES 1.0f
#define PLAYER_CENTRE_HEIGHT_METRES 1.4f

#define DEATH_OPACITY 200.0f
#define DEATH_FADE_SECONDS 1.13f
#define DEATH_SECOND_CRACK_TICKS 2

#define AMBUSH_RISE_METRES_PER_SECOND 8.0f
#define AMBUSH_DASH_MAX_METRES_PER_SECOND 16.0f
// The Chase_10 trace: 2 m/s gained per tick, 14 m/s in 10 VI; opacity +200 in 14 VI and -24 every 13 VI.
#define AMBUSH_DASH_ACCELERATION 84.0f
#define AMBUSH_FADE_IN_PER_SECOND (200.0f * 60.0f / 14.0f)
#define AMBUSH_FADE_OUT_PER_SECOND (24.0f * 60.0f / 13.0f)
#define AMBUSH_FADE_IN_UNTIL 215.0f
#define AMBUSH_GONE_OPACITY 24.0f
#define AMBUSH_TRIGGER_METRES 10.0f
#define AMBUSH_HOME_LEASH_METRES 65.0f
#define AMBUSH_APPEARANCES 5
#define AMBUSH_SIDE_MIN_METRES 6.0f
#define AMBUSH_SIDE_MAX_METRES 8.0f
#define AMBUSH_AHEAD_METRES 25.0f
#define AMBUSH_DEPTH_METRES 7.0f

#define SOUND_FLAP 504
#define SOUND_FLAP_SECOND 505
#define SOUND_FALL_APART 503

typedef enum ChickenPhase {
    CHICKEN_PATROL,
    CHICKEN_HIDDEN,
    CHICKEN_RISE,
    CHICKEN_DASH,
} ChickenPhase;

typedef struct Chicken {
    RaymanEnemy enemy;
    ChickenPhase phase;
    bool isAmbush;
    bool isArmed;
    uint8_t appearancesLeft;
    float opacity;
    float dashSpeed;
    float previousFrame;
    Vec3f waypoint;
} Chicken;

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static void SetOpacity(Chicken* chicken, float opacity) {
    chicken->opacity = CLAMP(opacity, 0.0f, OPACITY_FULL);
    chicken->enemy.alpha = chicken->opacity / OPACITY_FULL;
}

static void SetPresence(Chicken* chicken, bool isPresent) {
    RaymanEnemy* enemy = &chicken->enemy;

    enemy->isHittable = isPresent;
    if (isPresent) {
        enemy->actor.flags |= ACTOR_FLAG_ATTENTION_ENABLED;
    } else {
        enemy->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    }
}

static float FindFloor(PlayState* play, Vec3f position) {
    CollisionPoly* poly;
    Vec3f probe = { position.x, position.y + ToUnits(FLIGHT_HEIGHT_METRES), position.z };

    return BgCheck_EntityRaycastFloor1(&play->colCtx, &poly, &probe);
}

static float FindFlightHeight(PlayState* play, Vec3f position, float fallback) {
    const float floor = FindFloor(play, position);

    return (floor > BGCHECK_Y_MIN) ? floor + ToUnits(FLIGHT_HEIGHT_METRES) : fallback;
}

static void ChooseWaypoint(Chicken* chicken, PlayState* play) {
    Actor* actor = &chicken->enemy.actor;

    for (int32_t attempt = 0; attempt < PATROL_PICK_TRIES; attempt++) {
        const float angle = Rand_ZeroOne() * 2.0f * RAYMAN_PI;
        const float radius = sqrtf(Rand_ZeroOne()) * ToUnits(PATROL_RADIUS_METRES);

        chicken->waypoint = (Vec3f){ actor->home.pos.x + sinf(angle) * radius, actor->home.pos.y,
                                     actor->home.pos.z + cosf(angle) * radius };
        if (Math_Vec3f_DistXZ(&chicken->waypoint, &actor->world.pos) >= ToUnits(PATROL_MIN_LEG_METRES)) {
            break;
        }
    }
    chicken->waypoint.y = FindFlightHeight(play, chicken->waypoint, actor->home.pos.y);
}

// The body turns a share of the remaining angle; the flight itself heads straight for the waypoint.
static void TurnBodyToward(Actor* actor, int16_t yaw) {
    const float share = 1.0f - powf(TURN_KEEP_PER_AI_TICK, TURN_AI_TICKS_PER_SECOND * SECONDS_PER_TICK);
    const int16_t error = (int16_t)(yaw - actor->shape.rot.y);

    actor->shape.rot.y += (int16_t)(error * share);
}

static void UpdatePatrol(Chicken* chicken, PlayState* play) {
    Actor* actor = &chicken->enemy.actor;
    const bool isBlocked = (actor->bgCheckFlags & BGCHECKFLAG_WALL) != 0;

    if (isBlocked || Math_Vec3f_DistXYZ(&actor->world.pos, &chicken->waypoint) <= ToUnits(WAYPOINT_RADIUS_METRES)) {
        ChooseWaypoint(chicken, play);
    }

    const float distance = MAX(Math_Vec3f_DistXYZ(&actor->world.pos, &chicken->waypoint), 1.0f);
    const float speed = RaymanEnemy_ToVelocity(PATROL_METRES_PER_SECOND);

    actor->world.rot.y = Math_Vec3f_Yaw(&actor->world.pos, &chicken->waypoint);
    actor->speedXZ = speed * Math_Vec3f_DistXZ(&actor->world.pos, &chicken->waypoint) / distance;
    actor->velocity.y = speed * (chicken->waypoint.y - actor->world.pos.y) / distance;
    TurnBodyToward(actor, actor->world.rot.y);
}

// Its only attack: centres under 3 m apart, the chicken's 1 m ahead of it and the player's 1.4 m up.
static void TryTouchPlayer(Chicken* chicken, PlayState* play) {
    RaymanEnemy* enemy = &chicken->enemy;
    const Actor* player = &GET_PLAYER(play)->actor;
    const float yaw = enemy->actor.shape.rot.y * (RAYMAN_PI / 32768.0f);
    Vec3f centre = { enemy->actor.world.pos.x + sinf(yaw) * ToUnits(CENTRE_AHEAD_METRES), enemy->actor.world.pos.y,
                     enemy->actor.world.pos.z + cosf(yaw) * ToUnits(CENTRE_AHEAD_METRES) };
    Vec3f playerCentre = { player->world.pos.x, player->world.pos.y + ToUnits(PLAYER_CENTRE_HEIGHT_METRES),
                           player->world.pos.z };
    const Vec3f reach = { 0.0f, 0.0f, CENTRE_AHEAD_METRES };

    if (chicken->opacity <= OPACITY_HARMLESS) {
        return;
    }
    if (Math_Vec3f_DistXYZ(&centre, &playerCentre) >= ToUnits(CONTACT_METRES)) {
        return;
    }
    RaymanEnemy_Strike(enemy, reach, CONTACT_METRES);
}

// Animation events of the flap loop (anim 667): 504 on frame 0, 505 on frame 1.
static void PlayFlapSounds(Chicken* chicken) {
    const RaymanEnemy* enemy = &chicken->enemy;
    const float frame = enemy->frame;

    if (frame < chicken->previousFrame) {
        RaymanEnemy_PlaySound(enemy, SOUND_FLAP);
    } else if (chicken->previousFrame < 1.0f && frame >= 1.0f) {
        RaymanEnemy_PlaySound(enemy, SOUND_FLAP_SECOND);
    }
    chicken->previousFrame = frame;
}

static void Hide(Chicken* chicken) {
    RaymanEnemy* enemy = &chicken->enemy;

    chicken->phase = CHICKEN_HIDDEN;
    enemy->actor.speedXZ = 0.0f;
    enemy->actor.velocity.y = 0.0f;
    SetPresence(chicken, false);
    RaymanEnemy_SetState(enemy, STATE_HIDDEN);
}

static float PickPopUpSide(void) {
    const float side = Rand_CenteredFloat(2.0f * AMBUSH_SIDE_MAX_METRES);

    if (side >= 0.0f) {
        return CLAMP(side, AMBUSH_SIDE_MIN_METRES, AMBUSH_SIDE_MAX_METRES);
    }
    return CLAMP(side, -AMBUSH_SIDE_MAX_METRES, -AMBUSH_SIDE_MIN_METRES);
}

// Rayman 2 teleports it to Rayman + (25, r, -7) m in its world axes, which are OoT's (x, -z, y).
static void PopUp(Chicken* chicken, PlayState* play) {
    RaymanEnemy* enemy = &chicken->enemy;
    const Vec3f player = GET_PLAYER(play)->actor.world.pos;

    enemy->actor.world.pos = (Vec3f){ player.x + ToUnits(AMBUSH_AHEAD_METRES), player.y - ToUnits(AMBUSH_DEPTH_METRES),
                                      player.z - ToUnits(PickPopUpSide()) };
    chicken->phase = CHICKEN_RISE;
    SetOpacity(chicken, 1.0f);
    enemy->actor.prevPos = enemy->actor.world.pos;
    SetPresence(chicken, true);
    RaymanEnemy_SetState(enemy, STATE_RISE);
    RaymanEnemy_FacePlayer(enemy);
    enemy->actor.velocity.y = RaymanEnemy_ToVelocity(AMBUSH_RISE_METRES_PER_SECOND);
}

static void UpdateHidden(Chicken* chicken, PlayState* play) {
    Actor* actor = &chicken->enemy.actor;
    const float separation = sqrtf(SQ(actor->xzDistToPlayer) + SQ(actor->yDistToPlayer));

    chicken->isArmed |= separation < ToUnits(AMBUSH_TRIGGER_METRES);
    if (chicken->isArmed &&
        Math_Vec3f_DistXYZ(&actor->home.pos, &actor->world.pos) < ToUnits(AMBUSH_HOME_LEASH_METRES)) {
        PopUp(chicken, play);
    }
}

static void UpdateRise(Chicken* chicken, PlayState* play) {
    RaymanEnemy* enemy = &chicken->enemy;
    const bool isAbovePlayerFeet = enemy->actor.world.pos.y >= GET_PLAYER(play)->actor.world.pos.y;

    if (chicken->opacity < AMBUSH_FADE_IN_UNTIL) {
        SetOpacity(chicken, chicken->opacity + AMBUSH_FADE_IN_PER_SECOND * SECONDS_PER_TICK);
        return;
    }
    if (!isAbovePlayerFeet) {
        return;
    }
    chicken->phase = CHICKEN_DASH;
    chicken->dashSpeed = 0.0f;
    enemy->actor.velocity.y = 0.0f;
    RaymanEnemy_SetState(enemy, STATE_DASH);
    RaymanEnemy_FacePlayer(enemy);
}

// The heading is fixed when the dash starts; the chicken fades out on the way and comes back while it has appearances
// left.
static void UpdateDash(Chicken* chicken) {
    RaymanEnemy* enemy = &chicken->enemy;

    chicken->dashSpeed =
        MIN(chicken->dashSpeed + AMBUSH_DASH_ACCELERATION * SECONDS_PER_TICK, AMBUSH_DASH_MAX_METRES_PER_SECOND);
    RaymanEnemy_MoveForward(enemy, chicken->dashSpeed);
    SetOpacity(chicken, chicken->opacity - AMBUSH_FADE_OUT_PER_SECOND * SECONDS_PER_TICK);
    if (chicken->opacity > AMBUSH_GONE_OPACITY) {
        return;
    }
    chicken->appearancesLeft--;
    if (chicken->appearancesLeft == 0) {
        Actor_Kill(&enemy->actor);
        return;
    }
    Hide(chicken);
}

static void UpdateChicken(RaymanEnemy* enemy, PlayState* play) {
    Chicken* chicken = (Chicken*)enemy;

    switch (chicken->phase) {
        case CHICKEN_PATROL:
            UpdatePatrol(chicken, play);
            break;
        case CHICKEN_HIDDEN:
            UpdateHidden(chicken, play);
            return;
        case CHICKEN_RISE:
            UpdateRise(chicken, play);
            return;
        case CHICKEN_DASH:
            UpdateDash(chicken);
            break;
        default:
            Hide(chicken);
            return;
    }
    PlayFlapSounds(chicken);
    TryTouchPlayer(chicken, play);
}

static void ReviveHidden(Chicken* chicken) {
    RaymanEnemy* enemy = &chicken->enemy;

    enemy->isDying = false;
    enemy->hitsLeft = 1;
    enemy->actor.colChkInfo.health = 1;
    chicken->appearancesLeft--;
    Hide(chicken);
}

static void SpawnSparkle(PlayState* play, Vec3f origin) {
    static Vec3f sDrift = { 0.0f, 0.5f, 0.0f };
    static Vec3f sStill = { 0.0f, 0.0f, 0.0f };
    static Color_RGBA8 sWhite = { 255, 255, 255, 255 };
    static Color_RGBA8 sPale = { 200, 220, 255, 0 };
    Vec3f position = { origin.x + Rand_CenteredFloat(ToUnits(4.0f)), origin.y + Rand_CenteredFloat(ToUnits(3.0f)),
                       origin.z + Rand_CenteredFloat(ToUnits(4.0f)) };

    EffectSsKiraKira_SpawnDispersed(play, &position, &sDrift, &sStill, &sWhite, &sPale, 1500, 12);
}

// Falls apart (S9) at opacity 200 and fades to nothing in 1.13 s. The base's finishing-blow freeze stands in for the
// AI's measured 0.2 s reaction to the fist.
static bool UpdateChickenDeath(RaymanEnemy* enemy, PlayState* play, uint32_t deathFrame) {
    Chicken* chicken = (Chicken*)enemy;

    if (deathFrame == 0) {
        enemy->actor.velocity.y = 0.0f;
        RaymanEnemy_SetState(enemy, STATE_FALL_APART);
    }
    if (deathFrame == 0 || deathFrame == DEATH_SECOND_CRACK_TICKS) {
        RaymanEnemy_PlaySound(enemy, SOUND_FALL_APART);
    }
    SetOpacity(chicken, DEATH_OPACITY * (1.0f - deathFrame * SECONDS_PER_TICK / DEATH_FADE_SECONDS));
    SpawnSparkle(play, enemy->actor.world.pos);
    if (chicken->opacity > 0.0f) {
        return false;
    }
    if (chicken->isAmbush && chicken->appearancesLeft > 1) {
        ReviveHidden(chicken);
        return false;
    }
    RaymanEnemy_Vanish(enemy, play);
    return true;
}

static void InitChicken(RaymanEnemy* enemy, PlayState* play) {
    Chicken* chicken = (Chicken*)enemy;
    Actor* actor = &enemy->actor;

    chicken->isAmbush = (actor->params & PARAM_AMBUSH) != 0;
    enemy->isContactHarmful = false;
    // Rayman 2 refused the chicken's push on Rayman: it flies through the player instead of shoving him.
    enemy->isIntangible = true;
    enemy->body.dim.yShift = (int16_t)(-enemy->body.dim.height / 2);
    SetOpacity(chicken, OPACITY_FULL);
    if (chicken->isAmbush) {
        // It pops up 25 m off, often behind the camera, where OoT would stop updating it.
        actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
        chicken->appearancesLeft = AMBUSH_APPEARANCES;
        Hide(chicken);
        return;
    }
    actor->world.pos.y = FindFlightHeight(play, actor->world.pos, actor->world.pos.y);
    actor->home.pos = actor->world.pos;
    chicken->phase = CHICKEN_PATROL;
    ChooseWaypoint(chicken, play);
}

static const RaymanEnemyDefinition kZombieChicken = {
    .actorKey = "rayman_form.enemy.zombie_chicken",
    .displayName = "Zombie Chicken",
    .levelName = "morb_00",
    .familyIndex = 0x2C,
    .firstState = STATE_FLAP,
    .size = 1.0f,
    .healthHits = 1,
    .contactDamage = CONTACT_DAMAGE,
    .strikeDamage = CONTACT_DAMAGE,
    .colliderRadiusMetres = 2.0f,
    .colliderHeightMetres = 4.0f,
    .isFlying = true,
    .soulKey = "rayman2.zombie_chicken",
    .soulName = "Soul of the Zombie Chicken",
    .naviHint = "Zombie Chicken&%cA dead bird on patrol. It hurts to touch, "
                "but %rone hit%c finishes it!%w",
    .instanceSize = sizeof(Chicken),
    .init = InitChicken,
    .update = UpdateChicken,
    .onDeath = UpdateChickenDeath,
};

void RaymanZombieChicken_Register(const SOHModApi* api) {
    (void)api;
    RaymanEnemy_Register(&kZombieChicken);
}
