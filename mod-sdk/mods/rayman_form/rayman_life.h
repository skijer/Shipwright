// Rayman's own life, an option: while he is out, damage and healing are his and Link's hearts wait untouched.
#ifndef RAYMAN_LIFE_H
#define RAYMAN_LIFE_H

#include "rayman_host.h"

#define RAYMAN_LIFE_OPTION "rayman_form.own_life"
// life_upgrade.md: Rayman 2 goes from 30 to 110 hit points, ten a life upgrade; ten points are one heart here.
#define RAYMAN_LIFE_BASE_HEARTS 3
#define RAYMAN_LIFE_MAX_UPGRADES 8

void RaymanLife_Register(const SOHModApi* api);
void RaymanLife_RegisterMenu(const SOHModApi* api);
// Whether the loaded file gives Rayman a life of his own, whoever is out.
bool RaymanLife_IsSeparate(void);
int32_t RaymanLife_GetUpgrades(void);
// Changes his maximum and refills him.
void RaymanLife_SetUpgrades(int32_t upgrades);
// Whether whoever is out, Rayman or Link, misses any health.
bool RaymanLife_IsHurt(void);

#endif
