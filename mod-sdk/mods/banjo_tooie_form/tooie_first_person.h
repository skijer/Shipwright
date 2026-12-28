// First-person mode: the pair walks with the Breegull Blaster (tooie_blaster_walk.c); anyone else sees through the
// form's eyes while it moves as usual. C-up's aiming is Banjo-Tooie's own and does not depend on it.
#ifndef TOOIE_FIRST_PERSON_H
#define TOOIE_FIRST_PERSON_H

#include "tooie_host.h"

void TooieFirstPerson_Register(const SOHModApi* api);
bool TooieFirstPerson_IsOn(void);
void TooieFirstPerson_Toggle(void);

#endif
