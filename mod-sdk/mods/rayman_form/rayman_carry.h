// Carrying and throwing a powder keg or a plum (rayman2-spike/out/powerups/keg_carry.md, plum.md): Rayman lifts
// what he walks into, walks slowly with it over his head, throws it forward with B or straight up with A, and
// catches what falls back onto him.
#ifndef RAYMAN_CARRY_H
#define RAYMAN_CARRY_H

#include "rayman_powerups.h"

typedef struct RaymanCarryKind {
    const char* name;
    // Metres per second; the B throw goes along Rayman's facing.
    float forwardSpeed;
    float forwardRise;
    float upSpeed;
    // Where the thrown object leaves his hands, in metres above his feet.
    float releaseHeight;
    // The thrown object's fall in m/s². When set, a B throw at a Z target keeps its speed and aims to land on it.
    float aimGravity;
    // The object sits with its Rayman 2 origin at `origin` this frame.
    void (*hold)(Actor* object, Vec3f origin, int16_t yaw);
    // Let go at `origin` with `velocity` in metres per second; a zero velocity sets it down.
    void (*release)(Actor* object, PlayState* play, Vec3f origin, Vec3f velocity);
    // Where the object sits in his hands; NULL holds it 1.57 m over his feet and throws it from releaseHeight.
    Vec3f (*getHoldPoint)(const Player* player);
    // Whether B, standing still, sets the object down in front of him instead of throwing it; NULL always throws.
    bool (*canSetDown)(const Actor* object);
} RaymanCarryKind;

// Runs before the carried objects look at Rayman each frame: notices a landing, and drops the object when a hit or a
// respawn took Rayman out of carrying.
void RaymanCarry_Watch(const RaymanPowerupContext* context);
// Watch's second half alone, for carriers that do not need the landing.
void RaymanCarry_DropIfKnockedOut(PlayState* play);
// Puts the object straight into his hands (a summon); false while he cannot carry.
bool RaymanCarry_Hold(const RaymanPowerupContext* context, Actor* object, const RaymanCarryKind* kind);
// Lifts a resting object he walks into or lands next to; true once he starts lifting it.
bool RaymanCarry_TryPickUp(const RaymanPowerupContext* context, Actor* object, const RaymanCarryKind* kind);
// Lifts a resting object at once, as a button press asks; false while he cannot carry.
bool RaymanCarry_Lift(const RaymanPowerupContext* context, Actor* object, const RaymanCarryKind* kind);
// Catches an object falling onto him; `objectOrigin` is its Rayman 2 origin and it falls when `isFalling`.
bool RaymanCarry_TryCatch(const RaymanPowerupContext* context, Actor* object, const RaymanCarryKind* kind,
                          Vec3f objectOrigin, bool isFalling);
bool RaymanCarry_IsHolding(const Actor* object);
// Lifting, holding, throwing or setting down anything.
bool RaymanCarry_IsBusy(void);
// Holding it over his head, on the ground and not walking: the keg can be lit there.
bool RaymanCarry_IsStandingWith(const Actor* object);
// Takes the object out of his hands without throwing it; he is left in whatever move takes him next.
void RaymanCarry_Forget(void);

#endif
