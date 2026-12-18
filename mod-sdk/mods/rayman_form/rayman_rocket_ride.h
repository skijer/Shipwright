// The rocket barrel ride (rayman2-spike/out/powerups/rocket_barrel.md): a lit powder keg flies at 20 m/s with Rayman
// hanging under it, steered by the stick, until A lets go, its fuse runs out or it crashes.
#ifndef RAYMAN_ROCKET_RIDE_H
#define RAYMAN_ROCKET_RIDE_H

#include "rayman_host.h"

typedef struct RaymanRocket {
    Actor* keg;
    // The keg's Rayman 2 origin over its actor position, in game units.
    float originHeight;
    float yaw;
    float pitchDegrees;
    float yawRateDegrees;
    float fuseSeconds;
    float flightSeconds;
    float takeoffY;
    bool hasRider;
    bool isWarning;
} RaymanRocket;

// Rayman 2's chase view behind the keg while he rides it, eased out after he lets go.
void RaymanRocketRide_ViewFromBehind(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up);
void RaymanRocketRide_RegisterMenu(const SOHModApi* api);
// Lights the keg Rayman holds over his head: he hangs under it and it takes off.
void RaymanRocketRide_Ignite(PlayState* play, RaymanRocket* rocket, Actor* keg, float originHeight);
// One frame of flight; true when the keg must blow up now (crash or fuse).
bool RaymanRocketRide_Fly(PlayState* play, RaymanRocket* rocket);
// The keg blew up or vanished: a rider drops from it.
void RaymanRocketRide_Detach(PlayState* play, RaymanRocket* rocket);

#endif
