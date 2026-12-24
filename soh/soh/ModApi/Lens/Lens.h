#ifndef SOH_MOD_API_LENS_H
#define SOH_MOD_API_LENS_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Keeps the Lens of Truth on, free of magic, for as long as the owner holds its claim.
bool Lens_Request(const char* owner, bool showsCircle);
void Lens_Release(const char* owner);
// False while only circle-less claims hold the lens: their reveal covers the whole screen.
bool Lens_ShowsCircle(void);

#ifdef __cplusplus
}

void Lens_Init();
#endif

#endif
