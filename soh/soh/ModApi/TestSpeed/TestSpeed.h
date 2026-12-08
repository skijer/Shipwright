#ifndef SOH_MOD_API_TEST_SPEED_H
#define SOH_MOD_API_TEST_SPEED_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Uncapped: one logic frame per presented frame, presented as fast as the machine runs. Runtime only, never saved,
// so a crashed or abandoned test cannot leave the next boot uncapped.
void TestSpeed_SetUncapped(const char* owner, bool isUncapped);
bool TestSpeed_IsUncapped(void);

#ifdef __cplusplus
}
#endif

#endif
