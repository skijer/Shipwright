#ifndef SOH_MOD_API_MOD_BUTTONS_H
#define SOH_MOD_API_MOD_BUTTONS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Claims the next modifier button (M3 and up) and lists it under `label` in the input editor, unbound until the
// player binds it. Returns its mask in the pad's buttons, 0 when none is left; `key` keeps it across sessions.
uint32_t ModButtons_Register(const char* key, const char* label);

#ifdef __cplusplus
}

#include <string>
#include <vector>

struct ModModifierButton {
    std::string key;
    std::string name;
    std::string label;
    uint32_t mask;
};

const std::vector<ModModifierButton>& ModButtons_GetAll();
#endif

#endif
