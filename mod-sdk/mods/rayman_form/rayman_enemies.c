#include "rayman_enemies.h"

#include "rayman_enemy_base.h"

void RaymanEnemies_Register(const SOHModApi* api) {
    RaymanEnemyBase_Register(api);
    RaymanHenchman_Register(api);
    RaymanNinja_Register(api);
    RaymanShell_Register(api);
    RaymanSpider_Register(api);
    RaymanZombieChicken_Register(api);
    RaymanBarrelPirate_Register(api);
    RaymanHelicopterBomb_Register(api);
    RaymanMiniJano_Register(api);
}
