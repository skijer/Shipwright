#include "wolf_internal.h"
#include "wolf_senses.h"

// Each behaviour module registers its hooks here, once, when the mod starts.
void InitWolfModules(void) {
    InitWolfSwim();
    InitWolfLedge();
    InitWolfCarry();
    InitWolfInteract();
    InitWolfPosture();
    InitWolfHowl();
    InitWolfDamage();
    InitWolfBody();
    InitWolfSenses();
}
