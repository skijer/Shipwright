#ifndef RAYMAN_ENEMIES_H
#define RAYMAN_ENEMIES_H

#include "rayman_host.h"

// The client's Rayman 2 enemies, each a custom actor the enemy randomizer can place.
void RaymanEnemies_Register(const SOHModApi* api);

void RaymanHenchman_Register(const SOHModApi* api);
void RaymanNinja_Register(const SOHModApi* api);
void RaymanShell_Register(const SOHModApi* api);
void RaymanSpider_Register(const SOHModApi* api);
void RaymanZombieChicken_Register(const SOHModApi* api);
void RaymanBarrelPirate_Register(const SOHModApi* api);
void RaymanHelicopterBomb_Register(const SOHModApi* api);
void RaymanMiniJano_Register(const SOHModApi* api);

#endif
