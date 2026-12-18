// The walking Shell (Rodeo_40 family 23 `obus`), from rayman2-spike/out/enemies/shell.md: it wakes when Rayman comes
// within 15 m, chases him and explodes on contact or on any hit, tires after 6 s of running, and reappears at its
// spawn point 2.13 s after each explosion. It never dies for good, so clear and timed rooms never get one.
#include "rayman_enemies.h"

#include <math.h>

#include "rayman_enemy_base.h"
#include "rayman_enemy_trace.h"
#include "rayman_fist.h"

#define STATE_DORMANT 0
#define STATE_RUN 1
#define STATE_STUMBLE 2
#define STATE_RISE 5
#define STATE_PANT 6
#define STATE_STARTLE 11
#define STATE_EXPLODED 17

#define TICK_SECONDS (1.0f / RAYMAN_GAME_FPS)
#define WAKE_METRES 15.0f
#define EXPLODE_METRES 1.5f
#define DIRECT_HIT_METRES 3.0f
// The original sends a direct 5 HP hit within 3 m and a 2 HP blast, and Rayman takes whichever he reads first; the
// port always deals the designed direct hit.
#define DIRECT_HIT_UNITS 20
#define STARTLE_SECONDS 0.50f
#define CHASE_SECONDS 6.03f
#define STUMBLE_SECONDS 1.92f
#define PANT_SECONDS 5.97f
#define RISE_SECONDS 0.63f
#define RESPAWN_SECONDS 2.13f
#define WALL_EXPLODE_SECONDS 1.332f
// Balanced: its speed swings up to 1.1 times the target, so 5.5 m/s peaks at 6.05 m/s, about 85% of Link's run
// (speed 6, 7.2 m/s), against 9 m/s measured; a 1 s wind-up with the run cry replaces the 0.5 s silent wake.
#define BALANCED_CHASE_SPEED 5.5f
#define BALANCED_STARTLE_SECONDS 1.0f
#define START_SPEED 1.0f
#define CHASE_SPEED 9.0f
#define TIRED_SPEED 0.1f
#define SPEED_GROWTH 1.1f
#define SPEED_DECAY 0.8f
// The speed controller runs once per engine frame; the S1 ramp (1 to 8.2 m/s by x1.1 steps in 0.73 s) puts it at 30 Hz.
#define ENGINE_FRAME_SECONDS (1.0f / 30.0f)
#define TURN_RATE_PER_SECOND 4.1f
#define STEP_FRAME_A 0.0f
#define STEP_FRAME_B 8.0f
#define SOUND_RUN_START 223
#define SOUND_STEP 37
#define SOUND_EXPLODE 297
#define SOUND_STUMBLE_A 269
#define SOUND_STUMBLE_B 395
#define SOUND_PANT 265
#define SOUND_RISE 302
// Every hit explodes the shell and refills it, so it carries more than a charged fist takes to stay out of death.
#define HEALTH_HITS (RAYMAN_FIST_POWER_CHARGED + 1)

typedef enum ShellMode {
    SHELL_DORMANT,
    SHELL_STARTLE,
    SHELL_CHASE,
    SHELL_STUMBLE,
    SHELL_PANT,
    SHELL_RISE,
    SHELL_EXPLODED,
} ShellMode;

typedef struct Shell {
    RaymanEnemy enemy;
    ShellMode mode;
    float modeSeconds;
    float speed;
    float speedTarget;
    float engineSeconds;
    float wallSeconds;
    float previousFrame;
} Shell;

// Timers add whole ticks in floats; half a tick of slack keeps a 0.50 s wait from rounding up a tick.
static bool HasElapsed(float seconds, float limit) {
    return seconds >= limit - TICK_SECONDS * 0.5f;
}

static void EnterMode(Shell* shell, PlayState* play, ShellMode mode, uint32_t state) {
    shell->mode = mode;
    shell->modeSeconds = 0.0f;
    shell->previousFrame = 0.0f;
    RaymanEnemy_SetState(&shell->enemy, state);
    RaymanEnemyTrace_Log(play, "shell mode %d state S%u distance %.2f", mode, state,
                         RaymanEnemy_GetPlayerDistance3D(&shell->enemy));
}

static bool IsBalanced(const Shell* shell) {
    return shell->enemy.balance != NULL;
}

static bool HasFrameCrossed(const Shell* shell, float frame) {
    const float current = shell->enemy.frame;

    if (current < shell->previousFrame) {
        return frame >= shell->previousFrame || frame <= current;
    }
    return shell->previousFrame < frame && frame <= current;
}

// Speed is multiplied toward its target once per 30 Hz engine frame, which keeps it swinging around the target.
static void UpdateSpeed(Shell* shell) {
    shell->engineSeconds += TICK_SECONDS;
    while (shell->engineSeconds >= ENGINE_FRAME_SECONDS) {
        shell->engineSeconds -= ENGINE_FRAME_SECONDS;
        shell->speed *= (shell->speed < shell->speedTarget) ? SPEED_GROWTH : SPEED_DECAY;
    }
    RaymanEnemy_MoveForward(&shell->enemy, shell->speed);
}

static void TurnTowardPlayer(Shell* shell) {
    Actor* actor = &shell->enemy.actor;
    const int16_t error = (int16_t)(actor->yawTowardsPlayer - actor->shape.rot.y);
    const float share = 1.0f - expf(-TURN_RATE_PER_SECOND * TICK_SECONDS);

    actor->shape.rot.y += (int16_t)(error * share);
    actor->world.rot.y = actor->shape.rot.y;
}

static void SetPresent(Shell* shell, bool isPresent) {
    Actor* actor = &shell->enemy.actor;

    actor->flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    if (isPresent) {
        actor->flags |= ACTOR_FLAG_ATTENTION_ENABLED;
    }
    shell->enemy.isHittable = isPresent;
    shell->enemy.isIntangible = !isPresent;
    shell->enemy.isHidden = !isPresent;
}

static void Explode(Shell* shell, PlayState* play) {
    RaymanEnemy* enemy = &shell->enemy;
    const float distance = RaymanEnemy_GetPlayerDistance3D(enemy);
    Vec3f burst = enemy->actor.world.pos;
    Vec3f still = { 0.0f, 0.0f, 0.0f };

    RaymanEnemy_PlaySound(enemy, SOUND_EXPLODE);
    EffectSsBomb2_SpawnLayered(play, &burst, &still, &still, 100, 19);
    if (distance < DIRECT_HIT_METRES) {
        RaymanEnemy_StrikeAt(enemy, burst, DIRECT_HIT_METRES);
    }
    RaymanEnemyTrace_Log(play, "shell explodes distance %.2f direct %d", distance, distance < DIRECT_HIT_METRES);
    enemy->actor.speedXZ = 0.0f;
    shell->speed = 0.0f;
    SetPresent(shell, false);
    EnterMode(shell, play, SHELL_EXPLODED, STATE_EXPLODED);
}

static void Respawn(Shell* shell, PlayState* play) {
    Actor* actor = &shell->enemy.actor;

    actor->world.pos = actor->home.pos;
    actor->prevPos = actor->home.pos;
    actor->shape.rot.y = actor->home.rot.y;
    actor->world.rot.y = actor->home.rot.y;
    actor->velocity.y = 0.0f;
    SetPresent(shell, true);
    EnterMode(shell, play, SHELL_DORMANT, STATE_DORMANT);
}

// The balance stretches the wake animation over its longer wind-up and gives the run cry at its start.
static void Startle(Shell* shell, PlayState* play) {
    EnterMode(shell, play, SHELL_STARTLE, STATE_STARTLE);
    if (!IsBalanced(shell)) {
        return;
    }
    shell->enemy.framesPerTick *= STARTLE_SECONDS / BALANCED_STARTLE_SECONDS;
    RaymanEnemy_PlaySound(&shell->enemy, SOUND_RUN_START);
}

static void StartChase(Shell* shell, PlayState* play) {
    const bool isBalanced = IsBalanced(shell);

    shell->speed = START_SPEED;
    shell->speedTarget = isBalanced ? BALANCED_CHASE_SPEED : CHASE_SPEED;
    shell->engineSeconds = 0.0f;
    shell->wallSeconds = 0.0f;
    if (!isBalanced) {
        RaymanEnemy_PlaySound(&shell->enemy, SOUND_RUN_START);
    }
    EnterMode(shell, play, SHELL_CHASE, STATE_RUN);
}

static bool IsBlockedTooLong(Shell* shell) {
    const Actor* actor = &shell->enemy.actor;

    shell->wallSeconds = (actor->bgCheckFlags & BGCHECKFLAG_WALL) ? shell->wallSeconds + TICK_SECONDS : 0.0f;
    return HasElapsed(shell->wallSeconds, WALL_EXPLODE_SECONDS);
}

static void UpdateChase(Shell* shell, PlayState* play) {
    const Actor* actor = &shell->enemy.actor;

    TurnTowardPlayer(shell);
    UpdateSpeed(shell);
    if (HasFrameCrossed(shell, STEP_FRAME_A) || HasFrameCrossed(shell, STEP_FRAME_B)) {
        RaymanEnemy_PlaySound(&shell->enemy, SOUND_STEP);
    }
    if (RaymanEnemy_GetPlayerDistance3D(&shell->enemy) < EXPLODE_METRES || IsBlockedTooLong(shell) ||
        (actor->bgCheckFlags & BGCHECKFLAG_WATER)) {
        Explode(shell, play);
        return;
    }
    if (HasElapsed(shell->modeSeconds, CHASE_SECONDS)) {
        shell->speedTarget = TIRED_SPEED;
        RaymanEnemy_PlaySound(&shell->enemy, SOUND_STUMBLE_A);
        RaymanEnemy_PlaySound(&shell->enemy, SOUND_STUMBLE_B);
        EnterMode(shell, play, SHELL_STUMBLE, STATE_STUMBLE);
    }
}

static void UpdateStartle(Shell* shell, PlayState* play) {
    if (RaymanEnemy_GetPlayerDistance3D(&shell->enemy) < EXPLODE_METRES) {
        Explode(shell, play);
        return;
    }
    if (HasElapsed(shell->modeSeconds, IsBalanced(shell) ? BALANCED_STARTLE_SECONDS : STARTLE_SECONDS)) {
        StartChase(shell, play);
    }
}

static void UpdateTired(Shell* shell, PlayState* play) {
    switch (shell->mode) {
        case SHELL_STUMBLE:
            UpdateSpeed(shell);
            if (HasElapsed(shell->modeSeconds, STUMBLE_SECONDS)) {
                shell->enemy.actor.speedXZ = 0.0f;
                EnterMode(shell, play, SHELL_PANT, STATE_PANT);
            }
            break;
        case SHELL_PANT:
            if (HasFrameCrossed(shell, 0.0f)) {
                RaymanEnemy_PlaySound(&shell->enemy, SOUND_PANT);
            }
            if (HasElapsed(shell->modeSeconds, PANT_SECONDS)) {
                EnterMode(shell, play, SHELL_RISE, STATE_RISE);
            }
            break;
        case SHELL_RISE:
            if (HasElapsed(shell->modeSeconds, RISE_SECONDS)) {
                RaymanEnemy_PlaySound(&shell->enemy, SOUND_RISE);
                Startle(shell, play);
            }
            break;
        default:
            break;
    }
}

static void UpdateShell(RaymanEnemy* enemy, PlayState* play) {
    Shell* shell = (Shell*)enemy;

    shell->modeSeconds += TICK_SECONDS;
    switch (shell->mode) {
        case SHELL_DORMANT:
            if (RaymanEnemy_GetPlayerDistance3D(enemy) < WAKE_METRES) {
                Startle(shell, play);
            }
            break;
        case SHELL_STARTLE:
            UpdateStartle(shell, play);
            break;
        case SHELL_CHASE:
            UpdateChase(shell, play);
            break;
        case SHELL_STUMBLE:
        case SHELL_PANT:
        case SHELL_RISE:
            UpdateTired(shell, play);
            break;
        case SHELL_EXPLODED:
            if (HasElapsed(shell->modeSeconds, RESPAWN_SECONDS)) {
                Respawn(shell, play);
            }
            break;
        default:
            Respawn(shell, play);
            break;
    }
    enemy->isHidden = shell->mode == SHELL_EXPLODED;
    shell->previousFrame = enemy->frame;
}

static void HurtShell(RaymanEnemy* enemy, PlayState* play) {
    Shell* shell = (Shell*)enemy;

    enemy->hitsLeft = HEALTH_HITS;
    enemy->actor.colChkInfo.health = HEALTH_HITS;
    RaymanEnemyTrace_Log(play, "shell hit");
    if (shell->mode != SHELL_EXPLODED) {
        Explode(shell, play);
    }
}

static void InitShell(RaymanEnemy* enemy, PlayState* play) {
    Shell* shell = (Shell*)enemy;

    // It chases from behind the camera and keeps its timers running while unseen.
    enemy->actor.flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED;
    enemy->isContactHarmful = false;
    EnterMode(shell, play, SHELL_DORMANT, STATE_DORMANT);
}

static const RaymanEnemyBalance kBalance = {
    .healthHits = HEALTH_HITS,
};

static const RaymanEnemyDefinition kShell = {
    .actorKey = "rayman_form.enemy.shell",
    .displayName = "Shell",
    .levelName = "Rodeo_40",
    .familyIndex = 0x23,
    .firstState = STATE_DORMANT,
    .size = 1.0f,
    .healthHits = HEALTH_HITS,
    .strikeDamage = DIRECT_HIT_UNITS,
    .colliderRadiusMetres = 0.75f,
    .colliderHeightMetres = 1.62f,
    .extraEnemyFlags = SOH_ACTOR_ENEMY_NOT_IN_CLEAR_ROOMS | SOH_ACTOR_ENEMY_NOT_IN_TIMED_ROOMS,
    .soulKey = "rayman2.shell",
    .soulName = "Soul of the Shell",
    .naviHint = "A walking shell! It runs at you and blows up. Punch it from afar, or outrun it until it tires.",
    .instanceSize = sizeof(Shell),
    .init = InitShell,
    .update = UpdateShell,
    .onHurt = HurtShell,
    .balance = &kBalance,
};

void RaymanShell_Register(const SOHModApi* api) {
    (void)api;
    RaymanEnemy_Register(&kShell);
}
