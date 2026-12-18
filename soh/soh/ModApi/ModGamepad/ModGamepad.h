#ifndef SOH_MOD_API_MOD_GAMEPAD_H
#define SOH_MOD_API_MOD_GAMEPAD_H

#include <stdbool.h>
#include <stdint.h>

// Physical buttons in the Xbox layout, whatever the player bound in the controller mapper; these bits never change.
#define SOH_GAMEPAD_A (1u << 0)
#define SOH_GAMEPAD_B (1u << 1)
#define SOH_GAMEPAD_X (1u << 2)
#define SOH_GAMEPAD_Y (1u << 3)
#define SOH_GAMEPAD_LB (1u << 4)
#define SOH_GAMEPAD_RB (1u << 5)
#define SOH_GAMEPAD_LT (1u << 6)
#define SOH_GAMEPAD_RT (1u << 7)
#define SOH_GAMEPAD_BACK (1u << 8)
#define SOH_GAMEPAD_START (1u << 9)
#define SOH_GAMEPAD_LS (1u << 10)
#define SOH_GAMEPAD_RS (1u << 11)
#define SOH_GAMEPAD_DPAD_UP (1u << 12)
#define SOH_GAMEPAD_DPAD_DOWN (1u << 13)
#define SOH_GAMEPAD_DPAD_LEFT (1u << 14)
#define SOH_GAMEPAD_DPAD_RIGHT (1u << 15)

typedef enum {
    SOH_GAMEPAD_STICK_LEFT,
    SOH_GAMEPAD_STICK_RIGHT,
} SOHGamepadStick;

#ifdef __cplusplus
extern "C" {
#endif

bool ModGamepad_IsConnected(uint8_t port);
// Zero while game input is blocked (unfocused window, menu navigation), like the game's own gamepad input.
uint32_t ModGamepad_GetButtons(uint8_t port);
// x and y in -1..1, up and right positive; false (and zeroes) when no gamepad reads or input is blocked.
bool ModGamepad_GetStick(uint8_t port, uint8_t stick, float* x, float* y);

#ifdef __cplusplus
}
#endif

#endif
