#include "rayman_enemy_base.h"

#include "z64items.h"

#include <math.h>
#include <stdio.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "soh_assets.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

#include "rayman_audio.h"
#include "rayman_enemy_trace.h"
#include "rayman_fist.h"
#include "rayman_menu.h"

#define MAX_ENEMY_KINDS 24
#define MAX_ALERTED_ENEMIES 32
#define PROJECTILE_KEY "rayman_form.enemy_projectile"
#define DEATH_FLASH_FRAMES 16
#define TICKS_PER_SECOND 20.0f
#define ACTOR_VELOCITY_STEPS_PER_TICK 1.5f
#define DEGREES_TO_BINANG (65536.0f / 360.0f)
#define BINANG_TO_DEGREES (360.0f / 65536.0f)
#define ENEMY_GRAVITY -2.0f
#define ENEMY_MAX_FALL -20.0f
#define BGCHECK_WALL_AND_FLOOR ((1 << 0) | (1 << 2))
#define FULL_VOLUME_METRES 4.0f
#define SILENT_METRES 40.0f
#define FOCUS_HEIGHT_SHARE 0.6f
#define SHADOW_SCALE 1.6f
#define SOUL_FIGURE_SIZE 0.35f
#define SOUL_SPIN_PER_FRAME 0x300
#define HIT_MARK_WHITE 0
#define HIT_MARK_METAL 3
#define ARMOUR_DAMAGE_EFFECT 0xF
// A weapon that gets through armour lands like a charged fist: one blast fells a Henchman 800 as one charged fist does.
#define ARMOUR_BREAKING_POWER RAYMAN_FIST_POWER_CHARGED
// A sword touches for several frames; a touch this many vulnerable ticks after the last one is a new swing.
#define STRIKE_LOCK_TICKS 3
#define ENEMY_DAMAGE_FLAGS 0xFFCFFFFF
#define SOUL_FLAME_DL "__OTR__objects/object_gi_fire/gGiBlueFireFlameDL"

typedef struct EnemyKind {
    int16_t actorId;
    const RaymanEnemyDefinition* definition;
    DamageTable damageTable;
    DamageTable balancedDamageTable;
    char soulItemKey[64];
    char soulText[160];
    const RaymanFigure* soulFigure;
    bool isSoulFigureTried;
} EnemyKind;

typedef struct RaymanProjectile {
    Actor actor;
    ColliderCylinder collider;
    const RaymanProjectileDefinition* definition;
    const RaymanFigure* figure;
    RaymanPose pose;
    bool hasPose;
    float frame;
    int16_t lifeFrames;
    float fallSpeed;
} RaymanProjectile;

static const SOHModApi* sApi;
static EnemyKind sKinds[MAX_ENEMY_KINDS];
static uint32_t sKindCount;
static int16_t sProjectileActorId = -1;

// Every entry is how many hits the weapon takes off; zero leaves the enemy unhurt.
static DamageTable sDamageTable = {
    /* Deku nut      */ DMG_ENTRY(0, 0),
    /* Deku stick    */ DMG_ENTRY(1, 0),
    /* Slingshot     */ DMG_ENTRY(1, 0),
    /* Explosive     */ DMG_ENTRY(1, 0),
    /* Boomerang     */ DMG_ENTRY(1, 0),
    /* Normal arrow  */ DMG_ENTRY(1, 0),
    /* Hammer swing  */ DMG_ENTRY(1, 0),
    /* Hookshot      */ DMG_ENTRY(0, 0),
    /* Kokiri sword  */ DMG_ENTRY(1, 0),
    /* Master sword  */ DMG_ENTRY(1, 0),
    /* Giant's Knife */ DMG_ENTRY(1, 0),
    /* Fire arrow    */ DMG_ENTRY(1, 0),
    /* Ice arrow     */ DMG_ENTRY(1, 0),
    /* Light arrow   */ DMG_ENTRY(1, 0),
    /* Unk arrow 1   */ DMG_ENTRY(1, 0),
    /* Unk arrow 2   */ DMG_ENTRY(1, 0),
    /* Unk arrow 3   */ DMG_ENTRY(1, 0),
    /* Fire magic    */ DMG_ENTRY(1, 0),
    /* Ice magic     */ DMG_ENTRY(1, 0),
    /* Light magic   */ DMG_ENTRY(1, 0),
    /* Shield        */ DMG_ENTRY(0, 0),
    /* Mirror Ray    */ DMG_ENTRY(0, 0),
    /* Kokiri spin   */ DMG_ENTRY(1, 0),
    /* Giant spin    */ DMG_ENTRY(1, 0),
    /* Master spin   */ DMG_ENTRY(1, 0),
    /* Kokiri jump   */ DMG_ENTRY(1, 0),
    /* Giant jump    */ DMG_ENTRY(1, 0),
    /* Master jump   */ DMG_ENTRY(1, 0),
    /* Unknown 1     */ DMG_ENTRY(0, 0),
    /* Unblockable   */ DMG_ENTRY(0, 0),
    /* Hammer jump   */ DMG_ENTRY(1, 0),
    /* Unknown 2     */ DMG_ENTRY(0, 0),
};

static ColliderCylinderInit sBodyInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_ON | AC_TYPE_PLAYER, OC1_ON | OC1_TYPE_ALL, OC2_TYPE_1,
      COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0,
      { ENEMY_DAMAGE_FLAGS, 0x00, 0x00 },
      { ENEMY_DAMAGE_FLAGS, 0x00, 0x00 },
      TOUCH_ON | TOUCH_SFX_NORMAL,
      BUMP_ON,
      OCELEM_ON },
    { 0, 0, 0, { 0, 0, 0 } },
};

static ColliderCylinderInit sStrikeInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0,
      { ENEMY_DAMAGE_FLAGS, 0x00, 0x00 },
      { 0, 0x00, 0 },
      TOUCH_ON | TOUCH_SFX_NORMAL,
      BUMP_NONE,
      OCELEM_NONE },
    { 0, 0, 0, { 0, 0, 0 } },
};

static ColliderCylinderInit sProjectileInit = {
    { COLTYPE_NONE, AT_ON | AT_TYPE_ENEMY, AC_NONE, OC1_NONE, OC2_NONE, COLSHAPE_CYLINDER },
    { ELEMTYPE_UNK0,
      { ENEMY_DAMAGE_FLAGS, 0x00, 0x00 },
      { 0, 0x00, 0 },
      TOUCH_ON | TOUCH_SFX_NORMAL,
      BUMP_NONE,
      OCELEM_NONE },
    { 0, 0, 0, { 0, 0, 0 } },
};

static const RaymanEnemy* sAlertedEnemies[MAX_ALERTED_ENEMIES];
static uint32_t sAlertedCount;

static float ToUnits(float metres) {
    return metres * RAYMAN_GAME_UNITS_PER_METRE;
}

static float ToUnitsPerTick(float metresPerSecond) {
    return ToUnits(metresPerSecond) / TICKS_PER_SECOND;
}

static EnemyKind* FindKind(int16_t actorId) {
    for (uint32_t index = 0; index < sKindCount; index++) {
        if (sKinds[index].actorId == actorId) {
            return &sKinds[index];
        }
    }
    return NULL;
}

static void EnterState(RaymanEnemy* enemy, uint32_t state) {
    const RaymanFigureState* found = RaymanModel_GetState(enemy->figure, state);

    if (found == NULL) {
        return;
    }
    enemy->state = state;
    enemy->anim = found->anim;
    enemy->frame = 0.0f;
    enemy->frameCount = (found->anim != RAYMAN_NO_INDEX) ? RaymanAnim_GetFrameCount(found->anim) : 0;
    enemy->framesPerTick = found->framesPerSecond / RAYMAN_GAME_FPS;
}

void RaymanEnemy_SetState(RaymanEnemy* enemy, uint32_t state) {
    if (RaymanModel_GetState(enemy->figure, state) == NULL) {
        return;
    }
    enemy->requestedState = state;
    enemy->hasRequestedStateEnded = false;
    EnterState(enemy, state);
}

bool RaymanEnemy_HasStateEnded(const RaymanEnemy* enemy) {
    return enemy->hasRequestedStateEnded;
}

// At the end of its animation a state chains to its ROM auto-next state, loops when that is itself, or holds.
static void AdvanceState(RaymanEnemy* enemy) {
    if (enemy->frameCount == 0) {
        return;
    }
    enemy->frame += enemy->framesPerTick;
    if (enemy->frame < enemy->frameCount) {
        return;
    }
    if (enemy->state == enemy->requestedState) {
        enemy->hasRequestedStateEnded = true;
    }

    const RaymanFigureState* state = RaymanModel_GetState(enemy->figure, enemy->state);
    const float leftover = enemy->frame - enemy->frameCount;

    if (state->next == RAYMAN_NO_INDEX) {
        enemy->frame = enemy->frameCount - 0.01f;
    } else if (state->next == enemy->state) {
        enemy->frame = fmodf(enemy->frame, (float)enemy->frameCount);
    } else {
        EnterState(enemy, state->next);
        enemy->frame = fminf(leftover, MAX(enemy->frameCount, 1) - 0.01f);
    }
}

void RaymanEnemy_FacePlayer(RaymanEnemy* enemy) {
    enemy->actor.shape.rot.y = enemy->actor.yawTowardsPlayer;
    enemy->actor.world.rot.y = enemy->actor.yawTowardsPlayer;
}

bool RaymanEnemy_TurnTowardPlayer(RaymanEnemy* enemy, float degreesPerSecond) {
    const int16_t step = (int16_t)CLAMP(degreesPerSecond * DEGREES_TO_BINANG / TICKS_PER_SECOND, 1.0f, 32767.0f);
    const bool isFacing = Math_StepToS(&enemy->actor.shape.rot.y, enemy->actor.yawTowardsPlayer, step);

    enemy->actor.world.rot.y = enemy->actor.shape.rot.y;
    return isFacing;
}

// Actor_UpdatePos moves an actor by R_UPDATE_RATE / 2 = 1.5 velocities per 20 Hz tick.
float RaymanEnemy_ToVelocity(float metresPerSecond) {
    return ToUnitsPerTick(metresPerSecond) / ACTOR_VELOCITY_STEPS_PER_TICK;
}

void RaymanEnemy_MoveForward(RaymanEnemy* enemy, float metresPerSecond) {
    enemy->actor.world.rot.y = enemy->actor.shape.rot.y;
    enemy->actor.speedXZ = RaymanEnemy_ToVelocity(metresPerSecond);
}

float RaymanEnemy_GetPlayerDistance(const RaymanEnemy* enemy) {
    return enemy->actor.xzDistToPlayer / RAYMAN_GAME_UNITS_PER_METRE;
}

float RaymanEnemy_GetPlayerDistance3D(const RaymanEnemy* enemy) {
    return sqrtf(SQ(enemy->actor.xzDistToPlayer) + SQ(enemy->actor.yDistToPlayer)) / RAYMAN_GAME_UNITS_PER_METRE;
}

float RaymanEnemy_GetPlayerHeight(const RaymanEnemy* enemy) {
    return enemy->actor.yDistToPlayer / RAYMAN_GAME_UNITS_PER_METRE;
}

float RaymanEnemy_GetPlayerAngle(const RaymanEnemy* enemy) {
    const int16_t offset = (int16_t)(enemy->actor.yawTowardsPlayer - enemy->actor.shape.rot.y);

    return fabsf(offset * BINANG_TO_DEGREES);
}

bool RaymanEnemy_IsPlayerWithin(const RaymanEnemy* enemy, float metres, float degrees) {
    return RaymanEnemy_GetPlayerDistance(enemy) <= metres && RaymanEnemy_GetPlayerAngle(enemy) <= degrees;
}

Vec3f RaymanEnemy_GetChannelPosition(const RaymanEnemy* enemy, uint32_t channel) {
    if (!enemy->hasPose) {
        return enemy->actor.focus.pos;
    }
    return RaymanModel_GetChannelPosition(&enemy->pose, channel, enemy->actor.world.pos, enemy->actor.shape.rot.y);
}

Vec3s RaymanEnemy_AimAtPlayer(PlayState* play, Vec3f origin) {
    Player* player = GET_PLAYER(play);
    Vec3f target = player->actor.focus.pos;

    return (Vec3s){ Math_Vec3f_Pitch(&origin, &target), Math_Vec3f_Yaw(&origin, &target), 0 };
}

Vec3f RaymanEnemy_GetOffsetPosition(const RaymanEnemy* enemy, Vec3f offsetMetres) {
    const float yaw = enemy->actor.shape.rot.y * (RAYMAN_PI / 32768.0f);
    const float side = ToUnits(offsetMetres.x);
    const float ahead = ToUnits(offsetMetres.z);

    return (Vec3f){ enemy->actor.world.pos.x + cosf(yaw) * side + sinf(yaw) * ahead,
                    enemy->actor.world.pos.y + ToUnits(offsetMetres.y),
                    enemy->actor.world.pos.z - sinf(yaw) * side + cosf(yaw) * ahead };
}

void RaymanEnemy_StrikeAt(RaymanEnemy* enemy, Vec3f centre, float radiusMetres) {
    Cylinder16* dim = &enemy->strike.dim;

    dim->radius = (int16_t)ToUnits(radiusMetres);
    dim->height = (int16_t)(dim->radius * 2);
    dim->pos.x = (int16_t)centre.x;
    dim->pos.y = (int16_t)(centre.y - dim->radius);
    dim->pos.z = (int16_t)centre.z;
    enemy->isStriking = true;
}

void RaymanEnemy_Strike(RaymanEnemy* enemy, Vec3f offsetMetres, float radiusMetres) {
    RaymanEnemy_StrikeAt(enemy, RaymanEnemy_GetOffsetPosition(enemy, offsetMetres), radiusMetres);
}

// Rayman 2 sounds play flat; distance to the player only fades them out.
void RaymanEnemy_PlaySound(const RaymanEnemy* enemy, uint16_t bankIndex) {
    const float metres = RaymanEnemy_GetPlayerDistance3D(enemy);
    const float fade = (metres - FULL_VOLUME_METRES) / (SILENT_METRES - FULL_VOLUME_METRES);

    RaymanAudio_PlayBankSound(bankIndex, 1.0f - CLAMP(fade, 0.0f, 1.0f));
}

static int32_t FindAlerted(const RaymanEnemy* enemy) {
    for (uint32_t index = 0; index < sAlertedCount; index++) {
        if (sAlertedEnemies[index] == enemy) {
            return (int32_t)index;
        }
    }
    return -1;
}

void RaymanEnemy_StartCombatMusic(const RaymanEnemy* enemy, RaymanTheme theme) {
    if (enemy->isDying) {
        return;
    }
    if (FindAlerted(enemy) < 0 && sAlertedCount < MAX_ALERTED_ENEMIES) {
        sAlertedEnemies[sAlertedCount++] = enemy;
    }
    if (!RaymanMusic_IsPlaying()) {
        RaymanMusic_Play(theme);
    }
}

static void ForgetAlert(const RaymanEnemy* enemy) {
    const int32_t index = FindAlerted(enemy);

    if (index < 0) {
        return;
    }
    sAlertedEnemies[index] = sAlertedEnemies[--sAlertedCount];
    if (sAlertedCount == 0 && RaymanMusic_GetTheme() != RAYMAN_THEME_SHELL_RIDE) {
        RaymanMusic_Stop();
    }
}

void RaymanEnemy_Vanish(RaymanEnemy* enemy, PlayState* play) {
    const uint8_t dropTable = enemy->definition->dropTable;

    if (dropTable != 0) {
        Item_DropCollectibleRandom(play, &enemy->actor, &enemy->actor.world.pos, (int16_t)(dropTable << 4));
    }
    GameInteractor_ExecuteOnEnemyDefeat(&enemy->actor);
    Actor_Kill(&enemy->actor);
}

void RaymanEnemy_Die(RaymanEnemy* enemy, PlayState* play) {
    if (enemy->isDying) {
        return;
    }
    enemy->isDying = true;
    ForgetAlert(enemy);
    enemy->deathFrame = 0;
    enemy->hitsLeft = 0;
    enemy->actor.colChkInfo.health = 0;
    enemy->actor.speedXZ = 0.0f;
    enemy->actor.flags &= ~ACTOR_FLAG_ATTENTION_ENABLED;
    Actor_SetDropFlag(&enemy->actor, &enemy->body.info, false);
    Enemy_StartFinishingBlow(play, &enemy->actor);
}

// Rayman's fist takes off its power in Rayman 2 hit points; Link's weapons take off what the damage table says.
static uint8_t CountHits(const RaymanEnemy* enemy, uint8_t fistPower) {
    const uint8_t hits = (fistPower > 0) ? fistPower : enemy->actor.colChkInfo.damage;

    if (enemy->definition->isHitPowerIgnored && hits > 0) {
        return 1;
    }
    return hits;
}

static bool IsArmoured(const RaymanEnemy* enemy) {
    const RaymanEnemyBalance* balance = enemy->balance;

    if (balance != NULL) {
        return balance->vulnerableDamageFlags != 0 || balance->heavyDamageFlags != 0;
    }
    return enemy->definition->vulnerableDamageFlags != 0;
}

// A blast or Din's Fire is one strike for as long as it lives; the player's swings are told apart by a pause.
static bool IsSameStrike(RaymanEnemy* enemy, PlayState* play, const Actor* source) {
    const bool isPlayer = source == &GET_PLAYER(play)->actor;
    const bool isSameStrike = source == enemy->strikeSource && (!isPlayer || enemy->strikeLockTicks > 0);

    enemy->strikeSource = source;
    enemy->strikeLockTicks = STRIKE_LOCK_TICKS;
    return isSameStrike;
}

// OoT's feedback for a weapon on metal, as on an Iron Knuckle's armour.
static void ClangOffArmour(RaymanEnemy* enemy, PlayState* play) {
    const Vec3s hit = enemy->body.info.bumper.hitPos;
    Vec3f at = { hit.x, hit.y, hit.z };

    EffectSsHitMark_SpawnFixedScale(play, HIT_MARK_METAL, &at);
    CollisionCheck_SpawnShieldParticlesMetalSound(play, &at, &enemy->actor.projectedPos);
}

// On armour, Link's hits count once per strike, and those the damage table marks as stopped only clang.
static bool IsStoppedByArmour(RaymanEnemy* enemy, PlayState* play, const Actor* source) {
    if (!IsArmoured(enemy)) {
        return false;
    }
    if (IsSameStrike(enemy, play, source)) {
        return true;
    }
    if (enemy->actor.colChkInfo.damageEffect != ARMOUR_DAMAGE_EFFECT) {
        return false;
    }
    RaymanEnemyTrace_Log(play, "armour clang");
    ClangOffArmour(enemy, play);
    return true;
}

static void TakeHits(RaymanEnemy* enemy, PlayState* play) {
    if (!(enemy->body.base.acFlags & AC_HIT)) {
        return;
    }
    enemy->body.base.acFlags &= ~AC_HIT;
    if (enemy->isDying || enemy->invulnerableTimer > 0) {
        return;
    }

    const Actor* source = enemy->body.base.ac;
    const uint8_t fistPower = RaymanFist_GetPower(source);

    if (fistPower == 0 && IsStoppedByArmour(enemy, play, source)) {
        return;
    }

    const uint8_t hits = CountHits(enemy, fistPower);

    if (hits == 0) {
        return;
    }
    enemy->hitsLeft -= MIN(hits, enemy->hitsLeft);
    enemy->actor.colChkInfo.health = enemy->hitsLeft;
    if (enemy->hitsLeft == 0) {
        RaymanEnemy_Die(enemy, play);
        return;
    }
    enemy->invulnerableTimer = enemy->definition->invulnerableFrames;
    if (enemy->definition->onHurt != NULL) {
        enemy->definition->onHurt(enemy, play);
    }
}

static bool IsActorAlive(PlayState* play, const Actor* wanted) {
    for (int32_t category = 0; category < ACTORCAT_MAX; category++) {
        for (const Actor* actor = play->actorCtx.actorLists[category].head; actor != NULL; actor = actor->next) {
            if (actor == wanted) {
                return actor->update != NULL;
            }
        }
    }
    return false;
}

// Dropped once its actor is gone, before a new actor can be spawned at the same address.
static void ForgetEndedStrike(RaymanEnemy* enemy, PlayState* play) {
    if (enemy->strikeSource != NULL && !IsActorAlive(play, enemy->strikeSource)) {
        enemy->strikeSource = NULL;
    }
}

// The definition's death hook plays the sequence; once it reports the end, the enemy flashes out and drops its loot.
static void UpdateDeath(RaymanEnemy* enemy, PlayState* play) {
    const RaymanEnemyDeathFunc onDeath = enemy->definition->onDeath;
    const bool isSequenceOver = onDeath == NULL || onDeath(enemy, play, enemy->deathFrame);

    if (enemy->actor.update == NULL) {
        return;
    }
    enemy->deathFrame++;
    if (!isSequenceOver) {
        return;
    }
    enemy->flashFrame++;
    enemy->isHidden = (enemy->flashFrame & 2) != 0;
    if (enemy->flashFrame >= DEATH_FLASH_FRAMES) {
        RaymanEnemy_Vanish(enemy, play);
    }
}

static void UpdateColliders(RaymanEnemy* enemy, PlayState* play) {
    Collider_UpdateCylinder(&enemy->actor, &enemy->body);
    if (enemy->isDying) {
        return;
    }
    if (enemy->isHittable && enemy->invulnerableTimer == 0) {
        enemy->strikeLockTicks -= (enemy->strikeLockTicks > 0) ? 1 : 0;
        CollisionCheck_SetAC(play, &play->colChkCtx, &enemy->body.base);
    }
    if (!enemy->isIntangible) {
        CollisionCheck_SetOC(play, &play->colChkCtx, &enemy->body.base);
    }
    if (enemy->isContactHarmful && enemy->definition->contactDamage > 0) {
        CollisionCheck_SetAT(play, &play->colChkCtx, &enemy->body.base);
    }
    if (enemy->isStriking) {
        CollisionCheck_SetAT(play, &play->colChkCtx, &enemy->strike.base);
        enemy->isStriking = false;
    }
}

static const RaymanFigure* LoadDefinitionFigure(const RaymanEnemyDefinition* definition) {
    const uint16_t objectsTable = (definition->objectsTable != 0) ? definition->objectsTable : RAYMAN_NO_INDEX;

    if (!RaymanRom_LoadOnce()) {
        return NULL;
    }
    return RaymanModel_LoadDressedFigure(definition->levelName, definition->familyIndex, objectsTable);
}

static void InitEnemy(Actor* actor, PlayState* play) {
    RaymanEnemy* enemy = (RaymanEnemy*)actor;
    EnemyKind* kind = FindKind(actor->id);
    const RaymanEnemyDefinition* definition = (kind != NULL) ? kind->definition : NULL;
    const RaymanFigure* figure = (definition != NULL) ? LoadDefinitionFigure(definition) : NULL;

    if (figure == NULL) {
        Actor_Kill(actor);
        return;
    }
    const RaymanEnemyBalance* balance = RaymanEnemy_IsOriginalStats() ? NULL : definition->balance;

    enemy->definition = definition;
    enemy->balance = balance;
    enemy->figure = figure;
    enemy->hitsLeft = MAX((balance != NULL) ? balance->healthHits : definition->healthHits, 1);
    enemy->isContactHarmful = true;
    enemy->isHittable = true;
    enemy->alpha = 1.0f;
    actor->colChkInfo.health = enemy->hitsLeft;
    actor->colChkInfo.damageTable = (balance != NULL) ? &kind->balancedDamageTable : &kind->damageTable;
    actor->colChkInfo.mass = MASS_HEAVY;
    actor->gravity = definition->isFlying ? 0.0f : ENEMY_GRAVITY;
    actor->minVelocityY = ENEMY_MAX_FALL;
    Collider_InitCylinder(play, &enemy->body);
    Collider_SetCylinder(play, &enemy->body, actor, &sBodyInit);
    enemy->body.dim.radius = (int16_t)ToUnits(definition->colliderRadiusMetres * definition->size);
    enemy->body.dim.height = (int16_t)ToUnits(definition->colliderHeightMetres * definition->size);
    enemy->body.info.toucher.damage = definition->contactDamage;
    Collider_InitCylinder(play, &enemy->strike);
    Collider_SetCylinder(play, &enemy->strike, actor, &sStrikeInit);
    enemy->strike.info.toucher.damage = definition->strikeDamage;
    ActorShape_Init(&actor->shape, 0.0f, ActorShadow_DrawCircle, enemy->body.dim.radius * SHADOW_SCALE);
    RaymanEnemy_SetState(enemy, definition->firstState);
    if (definition->init != NULL) {
        definition->init(enemy, play);
    }
}

static void DestroyEnemy(Actor* actor, PlayState* play) {
    RaymanEnemy* enemy = (RaymanEnemy*)actor;

    ForgetAlert(enemy);
    if (enemy->figure == NULL) {
        return;
    }
    Collider_DestroyCylinder(play, &enemy->body);
    Collider_DestroyCylinder(play, &enemy->strike);
    RaymanModel_ReleaseFigure(enemy->figure);
}

static bool IsObjectDeactivated(const RaymanEnemyDefinition* definition, int16_t object) {
    for (uint8_t index = 0; index < definition->deactivatedObjectCount; index++) {
        if (definition->deactivatedObjects[index] == object) {
            return true;
        }
    }
    return false;
}

static bool PoseFigure(const RaymanEnemyDefinition* definition, uint16_t anim, float frame, RaymanPose* pose) {
    if (anim == RAYMAN_NO_INDEX || !RaymanAnim_EvaluatePose(anim, frame, pose)) {
        return false;
    }
    for (uint32_t channel = 0; channel < pose->channelCount; channel++) {
        if (IsObjectDeactivated(definition, pose->objectIndex[channel])) {
            pose->objectIndex[channel] = RAYMAN_NO_OBJECT;
        }
    }
    return true;
}

static void UpdateEnemy(Actor* actor, PlayState* play) {
    RaymanEnemy* enemy = (RaymanEnemy*)actor;
    const RaymanEnemyDefinition* definition = enemy->definition;

    TakeHits(enemy, play);
    if (enemy->isDying) {
        UpdateDeath(enemy, play);
    } else {
        if (enemy->invulnerableTimer > 0) {
            enemy->invulnerableTimer--;
            if (definition->invulnerableAlpha == 0.0f) {
                enemy->isHidden = (enemy->invulnerableTimer & 2) != 0;
            }
        }
        if (definition->update != NULL) {
            definition->update(enemy, play);
        }
    }
    if (actor->update == NULL) {
        return;
    }
    AdvanceState(enemy);
    enemy->hasPose = PoseFigure(definition, enemy->anim, enemy->frame, &enemy->pose);
    Actor_MoveXZGravity(actor);
    Actor_UpdateBgCheckInfo(play, actor, enemy->body.dim.height * 0.5f, enemy->body.dim.radius, enemy->body.dim.height,
                            BGCHECK_WALL_AND_FLOOR);
    UpdateColliders(enemy, play);
    ForgetEndedStrike(enemy, play);
    Actor_SetFocus(actor, enemy->body.dim.height * FOCUS_HEIGHT_SHARE);
}

static void DrawEnemy(Actor* actor, PlayState* play) {
    RaymanEnemy* enemy = (RaymanEnemy*)actor;
    const float invulnerableAlpha = enemy->definition->invulnerableAlpha;
    const bool isFaded = enemy->invulnerableTimer > 0 && invulnerableAlpha > 0.0f;
    const float alpha = enemy->alpha * (isFaded ? invulnerableAlpha : 1.0f);

    if (!enemy->hasPose || enemy->isHidden || alpha <= 0.0f) {
        return;
    }
    RaymanModel_DrawFigure(play, enemy->figure, &enemy->pose, actor->world.pos, actor->shape.rot.y,
                           enemy->definition->size, alpha);
    if (enemy->definition->drawExtra != NULL) {
        enemy->definition->drawExtra(enemy, play);
    }
}

static void PoseProjectile(RaymanProjectile* projectile) {
    const RaymanFigureState* state = RaymanModel_GetState(projectile->figure, projectile->definition->state);

    if (state == NULL || state->anim == RAYMAN_NO_INDEX) {
        return;
    }
    projectile->frame += state->framesPerSecond / RAYMAN_GAME_FPS;
    projectile->hasPose = RaymanAnim_EvaluatePose(state->anim, projectile->frame, &projectile->pose);
}

static void BurstProjectile(RaymanProjectile* projectile, PlayState* play) {
    EffectSsHitMark_SpawnFixedScale(play, HIT_MARK_WHITE, &projectile->actor.world.pos);
    if (projectile->definition->burstSound != RAYMAN_NO_INDEX) {
        RaymanAudio_PlayBankSound(projectile->definition->burstSound, 1.0f);
    }
    Actor_Kill(&projectile->actor);
}

static bool HasHitWall(RaymanProjectile* projectile, PlayState* play, Vec3f from) {
    CollisionPoly* poly;
    Vec3f hit;
    int32_t bgId;

    if (!BgCheck_EntityLineTest1(&play->colCtx, &from, &projectile->actor.world.pos, &hit, &poly, true, true, true,
                                 true, &bgId)) {
        return false;
    }
    projectile->actor.world.pos = hit;
    return true;
}

// The definition is set right after the spawn, so the first update finishes what init could not.
static bool PrepareProjectile(RaymanProjectile* projectile) {
    const RaymanProjectileDefinition* definition = projectile->definition;

    if (projectile->figure != NULL) {
        return true;
    }
    if (definition == NULL) {
        return false;
    }
    projectile->figure = RaymanModel_LoadFigure(definition->levelName, definition->familyIndex);
    projectile->lifeFrames = (int16_t)definition->lifeFrames;
    projectile->collider.dim.radius = (int16_t)ToUnits(definition->radiusMetres);
    projectile->collider.dim.height = (int16_t)(projectile->collider.dim.radius * 2);
    projectile->collider.dim.yShift = (int16_t)-projectile->collider.dim.radius;
    projectile->collider.info.toucher.damage = definition->damage;
    return projectile->figure != NULL;
}

static void InitProjectile(Actor* actor, PlayState* play) {
    RaymanProjectile* projectile = (RaymanProjectile*)actor;

    actor->flags |= ACTOR_FLAG_UPDATE_CULLING_DISABLED | ACTOR_FLAG_DRAW_CULLING_DISABLED;
    Collider_InitCylinder(play, &projectile->collider);
    Collider_SetCylinder(play, &projectile->collider, actor, &sProjectileInit);
}

static void DestroyProjectile(Actor* actor, PlayState* play) {
    RaymanProjectile* projectile = (RaymanProjectile*)actor;

    Collider_DestroyCylinder(play, &projectile->collider);
    if (projectile->figure != NULL) {
        RaymanModel_ReleaseFigure(projectile->figure);
    }
}

static void UpdateProjectile(Actor* actor, PlayState* play) {
    RaymanProjectile* projectile = (RaymanProjectile*)actor;

    if (!PrepareProjectile(projectile)) {
        Actor_Kill(actor);
        return;
    }
    const RaymanProjectileDefinition* definition = projectile->definition;

    if (!definition->isPiercing && (projectile->collider.base.atFlags & (AT_HIT | AT_BOUNCED))) {
        BurstProjectile(projectile, play);
        return;
    }
    const Vec3f from = actor->world.pos;
    const float speed = ToUnitsPerTick(definition->speedMetresPerSecond);
    const float pitch = actor->world.rot.x * (RAYMAN_PI / 32768.0f);
    const float yaw = actor->world.rot.y * (RAYMAN_PI / 32768.0f);

    projectile->fallSpeed += ToUnitsPerTick(definition->gravityMetresPerSecondSquared) / TICKS_PER_SECOND;
    actor->world.pos.x += sinf(yaw) * cosf(pitch) * speed;
    actor->world.pos.y -= sinf(pitch) * speed + projectile->fallSpeed;
    actor->world.pos.z += cosf(yaw) * cosf(pitch) * speed;
    PoseProjectile(projectile);
    if (HasHitWall(projectile, play, from) || --projectile->lifeFrames <= 0) {
        BurstProjectile(projectile, play);
        return;
    }
    Collider_UpdateCylinder(actor, &projectile->collider);
    CollisionCheck_SetAT(play, &play->colChkCtx, &projectile->collider.base);
}

static void DrawProjectile(Actor* actor, PlayState* play) {
    RaymanProjectile* projectile = (RaymanProjectile*)actor;
    const RaymanProjectileDefinition* definition = projectile->definition;

    if (projectile->figure == NULL) {
        return;
    }
    if (projectile->hasPose) {
        RaymanModel_DrawFigure(play, projectile->figure, &projectile->pose, actor->world.pos, actor->world.rot.y,
                               definition->size, 1.0f);
        return;
    }
    RaymanModel_DrawPart(play, projectile->figure, definition->part, actor->world.pos, actor->world.rot.y,
                         definition->size);
}

const RaymanProjectileDefinition* RaymanEnemy_GetProjectileDefinition(const Actor* actor) {
    if (actor == NULL || sProjectileActorId < 0 || actor->id != sProjectileActorId) {
        return NULL;
    }
    return ((const RaymanProjectile*)actor)->definition;
}

Actor* RaymanEnemy_SpawnProjectile(PlayState* play, const RaymanProjectileDefinition* projectile, Vec3f origin,
                                   Vec3s rotation) {
    if (sProjectileActorId < 0) {
        return NULL;
    }

    RaymanProjectile* spawned = (RaymanProjectile*)Actor_Spawn(&play->actorCtx, play, sProjectileActorId, origin.x,
                                                               origin.y, origin.z, rotation.x, rotation.y, 0, 0);

    if (spawned == NULL) {
        return NULL;
    }
    spawned->definition = projectile;
    return &spawned->actor;
}

// Ship's enemy soul flame, which its own enemies' souls burn in.
static void DrawSoulFlame(PlayState* play) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    gSPSegment(POLY_XLU_DISP++, 8,
               (uintptr_t)Gfx_TwoTexScrollEx(play->state.gfxCtx, 0, 0, 0, 16, 32, 1, play->state.frames,
                                             -8 * play->state.frames, 16, 32, 0, 0, 1, -8));
    Matrix_Push();
    Matrix_Translate(0.0f, -70.0f, 0.0f, MTXMODE_APPLY);
    Matrix_Scale(5.0f, 5.0f, 5.0f, MTXMODE_APPLY);
    Matrix_ReplaceRotation(&play->billboardMtxF);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_MODELVIEW | G_MTX_LOAD);
    gDPSetGrayscaleColor(POLY_XLU_DISP++, 200, 60, 60, 255);
    gSPGrayscale(POLY_XLU_DISP++, true);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)SOUL_FLAME_DL);
    gSPGrayscale(POLY_XLU_DISP++, false);
    Matrix_Pop();
    CLOSE_DISPS(play->state.gfxCtx);
}

static EnemyKind* FindKindOfSoul(GetItemEntry* getItemEntry) {
    const SOHCustomItemDefinition* item = SOH_MOD_API_HAS(sApi, FindCustomItemByRuntimeId)
                                              ? sApi->FindCustomItemByRuntimeId(getItemEntry->tableId)
                                              : NULL;

    if (item == NULL) {
        return NULL;
    }
    for (uint32_t index = 0; index < sKindCount; index++) {
        if (strcmp(sKinds[index].soulItemKey, item->key) == 0) {
            return &sKinds[index];
        }
    }
    return NULL;
}

// The soul holds the enemy itself, spinning in its first state; the figure is kept for good once loaded.
static void DrawSoul(PlayState* play, GetItemEntry* getItemEntry) {
    EnemyKind* kind = FindKindOfSoul(getItemEntry);
    Vec3f origin = { 0.0f, 0.0f, 0.0f };
    Vec3f position;
    RaymanPose pose;

    DrawSoulFlame(play);
    if (kind == NULL) {
        return;
    }
    if (!kind->isSoulFigureTried) {
        kind->isSoulFigureTried = true;
        kind->soulFigure = LoadDefinitionFigure(kind->definition);
    }

    const uint16_t anim = RaymanModel_GetStateAnim(kind->soulFigure, kind->definition->firstState);

    if (!PoseFigure(kind->definition, anim, (float)play->gameplayFrames, &pose)) {
        return;
    }
    Matrix_MultVec3f(&origin, &position);
    RaymanModel_DrawFigure(play, kind->soulFigure, &pose, position,
                           (int16_t)(play->gameplayFrames * SOUL_SPIN_PER_FRAME),
                           SOUL_FIGURE_SIZE * kind->definition->size, 1.0f);
}

static void LogFailedRegistration(const char* key) {
    char line[128];

    snprintf(line, sizeof(line), "Could not register %s", key);
    sApi->Log(line);
}

static void RegisterSoul(EnemyKind* kind) {
    static const SOHCustomItemRandomizer sSoulRandomizer = {
        .structSize = sizeof(SOHCustomItemRandomizer),
        .flags = SOH_CUSTOM_ITEM_RANDO_ADVANCEMENT,
        .type = SOH_CUSTOM_ITEM_TYPE_ITEM,
    };
    const RaymanEnemyDefinition* definition = kind->definition;

    snprintf(kind->soulItemKey, sizeof(kind->soulItemKey), "soul.%s", definition->soulKey);
    snprintf(kind->soulText, sizeof(kind->soulText), "You got the %%r%s%%w!&%s can now be defeated.",
             definition->soulName, definition->displayName);

    SOHCustomItemDefinition soul = Z64Items_Define(kind->soulItemKey, gBossSoulTex, NULL);

    soul.displayName = definition->soulName;
    soul.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO;
    Z64Items_SetTextbox(&soul, kind->soulText);
    Z64Items_SetGetItemModel(&soul, gBossSoulSkullDL);
    soul.getItemEntry.drawFunc = DrawSoul;
    Z64Items_SetLogic(&soul, &sSoulRandomizer);
    if (!Z64Items_Register(sApi, &soul)) {
        LogFailedRegistration(kind->soulItemKey);
    }
}

// Weapons the plain table ignores stay silent on armour; the others get through it or are marked to clang off.
static void BuildDamageTable(EnemyKind* kind) {
    const uint32_t vulnerableFlags = kind->definition->vulnerableDamageFlags;

    kind->damageTable = sDamageTable;
    if (vulnerableFlags == 0) {
        return;
    }
    for (uint32_t index = 0; index < ARRAY_COUNT(kind->damageTable.table); index++) {
        const bool isVulnerable = (vulnerableFlags & (1u << index)) != 0;

        if (sDamageTable.table[index] == DMG_ENTRY(0, 0)) {
            continue;
        }
        kind->damageTable.table[index] =
            isVulnerable ? DMG_ENTRY(ARMOUR_BREAKING_POWER, 0) : DMG_ENTRY(0, ARMOUR_DAMAGE_EFFECT);
    }
}

// Heavy weapons take off the balance's heavy hits, the others that get through 1, and the rest clang off.
static void BuildBalancedDamageTable(EnemyKind* kind) {
    const RaymanEnemyBalance* balance = kind->definition->balance;

    if (balance == NULL) {
        return;
    }
    kind->balancedDamageTable = sDamageTable;
    for (uint32_t index = 0; index < ARRAY_COUNT(kind->balancedDamageTable.table); index++) {
        const uint32_t flag = 1u << index;
        const bool isVulnerable = balance->vulnerableDamageFlags == 0 || (balance->vulnerableDamageFlags & flag);

        if (sDamageTable.table[index] == DMG_ENTRY(0, 0)) {
            continue;
        }
        if (balance->heavyDamageFlags & flag) {
            kind->balancedDamageTable.table[index] = DMG_ENTRY(balance->heavyHits, 0);
            continue;
        }
        kind->balancedDamageTable.table[index] = isVulnerable ? DMG_ENTRY(1, 0) : DMG_ENTRY(0, ARMOUR_DAMAGE_EFFECT);
    }
}

int16_t RaymanEnemy_Register(const RaymanEnemyDefinition* definition) {
    if (sApi == NULL || sKindCount == MAX_ENEMY_KINDS || !SOH_MOD_API_HAS(sApi, RegisterActor)) {
        return -1;
    }

    EnemyKind* kind = &sKinds[sKindCount];
    SOHActorDefinition actor = { 0 };

    kind->definition = definition;
    BuildDamageTable(kind);
    BuildBalancedDamageTable(kind);
    if (definition->soulKey != NULL) {
        RegisterSoul(kind);
    }
    actor.structSize = sizeof(actor);
    actor.key = definition->actorKey;
    actor.description = definition->displayName;
    actor.category = ACTORCAT_ENEMY;
    actor.actorFlags = ACTOR_FLAG_ATTENTION_ENABLED | ACTOR_FLAG_HOSTILE;
    actor.objectId = OBJECT_GAMEPLAY_KEEP;
    actor.instanceSize = MAX(definition->instanceSize, sizeof(RaymanEnemy));
    actor.init = InitEnemy;
    actor.destroy = DestroyEnemy;
    actor.update = UpdateEnemy;
    actor.draw = DrawEnemy;
    actor.enemyFlags = SOH_ACTOR_ENEMY | definition->extraEnemyFlags;
    actor.naviHint = definition->naviHint;
    actor.soulKey = definition->soulKey;
    actor.enemyOrigin = SOH_ENEMY_ORIGIN_CUSTOM;
    kind->actorId = sApi->RegisterActor(&actor);
    if (kind->actorId < 0) {
        LogFailedRegistration(definition->actorKey);
        return -1;
    }
    sKindCount++;
    return kind->actorId;
}

bool RaymanEnemy_IsOriginalStats(void) {
    return CVarGetInteger(RAYMAN_ORIGINAL_ENEMY_STATS_CVAR, 0) != 0;
}

void RaymanEnemyBase_RegisterMenu(const SOHModApi* api) {
    SOHModMenuWidget toggle =
        RaymanMenu_MakeWidget(RAYMAN_MENU_CONFIG, SOH_MOD_MENU_CHECKBOX, "Rayman 2 original enemy stats");

    toggle.cvar = RAYMAN_ORIGINAL_ENEMY_STATS_CVAR;
    toggle.tooltip = "Rayman 2's enemies fight with the stats measured in Rayman 2. Off, some are retuned for OoT: "
                     "fewer hit points on the Barrel Pirate and the Ninja Henchman, a slower Shell and Helicopter "
                     "Bomb that warn before they charge, and a Henchman 800 that moves around in combat. Applies to "
                     "enemies spawned after the change.";
    toggle.defaultInt = 0;
    api->RegisterMenuWidget(&toggle);
}

void RaymanEnemyBase_Register(const SOHModApi* api) {
    SOHActorDefinition projectile = { 0 };

    sApi = api;
    if (!SOH_MOD_API_HAS(api, RegisterActor)) {
        return;
    }
    projectile.structSize = sizeof(projectile);
    projectile.key = PROJECTILE_KEY;
    projectile.description = "Rayman 2 enemy projectile";
    projectile.category = ACTORCAT_MISC;
    projectile.objectId = OBJECT_GAMEPLAY_KEEP;
    projectile.instanceSize = sizeof(RaymanProjectile);
    projectile.init = InitProjectile;
    projectile.destroy = DestroyProjectile;
    projectile.update = UpdateProjectile;
    projectile.draw = DrawProjectile;
    sProjectileActorId = api->RegisterActor(&projectile);
}
