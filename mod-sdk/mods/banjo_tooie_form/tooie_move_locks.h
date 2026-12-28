#ifndef TOOIE_MOVE_LOCKS_H
#define TOOIE_MOVE_LOCKS_H

#include "tooie_host.h"

// Before Banjo steps: libbt lets him fire a selected egg he never learned, as its game always knows blue eggs, so the
// selection moves to a learned egg and no egg at all switches Kazooie's eggs off.
void TooieMoveLocks_Apply(BtBanjo* banjo);

#endif
