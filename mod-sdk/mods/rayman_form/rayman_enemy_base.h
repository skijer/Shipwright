// Shared base of the Rayman 2 enemies: register a RaymanEnemyDefinition and the base runs the actor. It loads the
// family's figure, plays its ROM states (state fps, auto-next chaining), takes hits from Link and Rayman's fist with
// i-frames, hurts through AT colliders, flashes out and drops on death, and registers the soul and randomizer entry.
// Callbacks steer it with the helpers: distances in metres, speeds in m/s, angles in degrees, sounds by bank index.
#ifndef RAYMAN_ENEMY_BASE_H
#define RAYMAN_ENEMY_BASE_H

#include "rayman_model.h"
#include "rayman_music.h"

// The robot pirates' metal stops all of Link's weapons but explosions and Din's Fire.
#define RAYMAN_ROBOT_VULNERABLE_DAMAGE (DMG_EXPLOSIVE | DMG_MAGIC_FIRE)
// On, every enemy fights with its measured Rayman 2 stats; off (the default), with its OoT balance where it has one.
#define RAYMAN_ORIGINAL_ENEMY_STATS_CVAR "gMods.RaymanForm.OriginalEnemyStats"

// Stats tuned for OoT that deliberately leave Rayman 2's measured ones.
typedef struct RaymanEnemyBalance {
    uint8_t healthHits;
    // As the definition's armour; 0 lets every weapon through for 1 hit point.
    uint32_t vulnerableDamageFlags;
    // Weapons that take off heavyHits at once, such as a blast or Din's Fire.
    uint32_t heavyDamageFlags;
    uint8_t heavyHits;
} RaymanEnemyBalance;

typedef struct RaymanEnemy RaymanEnemy;
typedef void (*RaymanEnemyFunc)(RaymanEnemy* enemy, PlayState* play);
typedef bool (*RaymanEnemyDeathFunc)(RaymanEnemy* enemy, PlayState* play, uint32_t deathFrame);

typedef struct RaymanEnemyDefinition {
    const char* actorKey;
    const char* displayName;
    const char* levelName;
    uint16_t familyIndex;
    // Another objects table of the level the AI dresses the family in, or 0 for the family's own.
    uint16_t objectsTable;
    // Objects its AI switches off for good (DeactivateChannel); their channels are never drawn.
    const int16_t* deactivatedObjects;
    uint8_t deactivatedObjectCount;
    uint32_t firstState;
    float size;
    // The enemy's Rayman 2 hit points: a fist takes off its power (1, or 3 charged), any of Link's weapons 1, or a
    // charged fist's 3 when it gets through armour.
    uint8_t healthHits;
    // Armour: the OoT damage flags (DMG_*) of Link's weapons that hurt it; the others clang off. 0 lets all through.
    uint32_t vulnerableDamageFlags;
    // Its AI counts each hit it receives as one, whatever the fist's power.
    bool isHitPowerIgnored;
    uint8_t invulnerableFrames;
    // Drawn at this opacity while invulnerable; 0 flickers instead.
    float invulnerableAlpha;
    uint8_t contactDamage;
    uint8_t strikeDamage;
    float colliderRadiusMetres;
    float colliderHeightMetres;
    bool isFlying;
    uint32_t extraEnemyFlags;
    uint8_t dropTable;
    const char* soulKey;
    const char* soulName;
    const char* naviHint;
    uint32_t instanceSize;
    RaymanEnemyFunc init;
    RaymanEnemyFunc update;
    RaymanEnemyFunc onHurt;
    RaymanEnemyDeathFunc onDeath;
    // Draws what the enemy carries beyond its figure, such as a beam; called while the figure is shown.
    RaymanEnemyFunc drawExtra;
    // NULL keeps the measured stats in both modes.
    const RaymanEnemyBalance* balance;
} RaymanEnemyDefinition;

struct RaymanEnemy {
    Actor actor;
    ColliderCylinder body;
    ColliderCylinder strike;
    const RaymanEnemyDefinition* definition;
    // The balance it spawned with; NULL when it fights with the measured stats.
    const RaymanEnemyBalance* balance;
    const RaymanFigure* figure;
    RaymanPose pose;
    bool hasPose;
    uint32_t state;
    uint32_t requestedState;
    bool hasRequestedStateEnded;
    uint16_t anim;
    uint16_t frameCount;
    float frame;
    float framesPerTick;
    uint8_t hitsLeft;
    uint8_t invulnerableTimer;
    bool isDying;
    uint32_t deathFrame;
    uint8_t flashFrame;
    bool isContactHarmful;
    bool isStriking;
    bool isHidden;
    float alpha;
    bool isHittable;
    bool isIntangible;
    const Actor* strikeSource;
    uint8_t strikeLockTicks;
};

typedef struct RaymanProjectileDefinition {
    const char* levelName;
    uint16_t familyIndex;
    uint32_t state;
    uint32_t part;
    float size;
    float speedMetresPerSecond;
    float gravityMetresPerSecondSquared;
    float radiusMetres;
    uint8_t damage;
    uint16_t lifeFrames;
    uint16_t burstSound;
    // Flies on through whatever it hits, until its life or a wall ends it.
    bool isPiercing;
} RaymanProjectileDefinition;

void RaymanEnemyBase_Register(const SOHModApi* api);
void RaymanEnemyBase_RegisterMenu(const SOHModApi* api);
bool RaymanEnemy_IsOriginalStats(void);
int16_t RaymanEnemy_Register(const RaymanEnemyDefinition* definition);

void RaymanEnemy_SetState(RaymanEnemy* enemy, uint32_t state);
bool RaymanEnemy_HasStateEnded(const RaymanEnemy* enemy);

void RaymanEnemy_FacePlayer(RaymanEnemy* enemy);
bool RaymanEnemy_TurnTowardPlayer(RaymanEnemy* enemy, float degreesPerSecond);
// The actor velocity (speedXZ, velocity.y) that moves at this many metres per second.
float RaymanEnemy_ToVelocity(float metresPerSecond);
void RaymanEnemy_MoveForward(RaymanEnemy* enemy, float metresPerSecond);
float RaymanEnemy_GetPlayerDistance(const RaymanEnemy* enemy);
float RaymanEnemy_GetPlayerDistance3D(const RaymanEnemy* enemy);
float RaymanEnemy_GetPlayerHeight(const RaymanEnemy* enemy);
float RaymanEnemy_GetPlayerAngle(const RaymanEnemy* enemy);
bool RaymanEnemy_IsPlayerWithin(const RaymanEnemy* enemy, float metres, float degrees);

Vec3f RaymanEnemy_GetChannelPosition(const RaymanEnemy* enemy, uint32_t channel);
Vec3s RaymanEnemy_AimAtPlayer(PlayState* play, Vec3f origin);
// NULL when the actor is not a Rayman 2 projectile.
const RaymanProjectileDefinition* RaymanEnemy_GetProjectileDefinition(const Actor* actor);
Actor* RaymanEnemy_SpawnProjectile(PlayState* play, const RaymanProjectileDefinition* projectile, Vec3f origin,
                                   Vec3s rotation);
// Offsets are in the enemy's frame: x to its side, y up, z ahead.
Vec3f RaymanEnemy_GetOffsetPosition(const RaymanEnemy* enemy, Vec3f offsetMetres);
void RaymanEnemy_Strike(RaymanEnemy* enemy, Vec3f offsetMetres, float radiusMetres);
void RaymanEnemy_StrikeAt(RaymanEnemy* enemy, Vec3f centre, float radiusMetres);
void RaymanEnemy_PlaySound(const RaymanEnemy* enemy, uint16_t bankIndex);
// The enemy has spotted Rayman: its fight theme starts unless music already plays, and the fight music ends once no
// spotting enemy is left alive.
void RaymanEnemy_StartCombatMusic(const RaymanEnemy* enemy, RaymanTheme theme);

void RaymanEnemy_Die(RaymanEnemy* enemy, PlayState* play);
void RaymanEnemy_Vanish(RaymanEnemy* enemy, PlayState* play);

#endif
