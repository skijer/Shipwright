#include "ModGamepad.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include <libultraship/libultraship.h>
#include <SDL2/SDL.h>

namespace {

struct ButtonBit {
    SDL_GameControllerButton button;
    uint32_t bit;
};

constexpr ButtonBit kButtonBits[] = {
    { SDL_CONTROLLER_BUTTON_A, SOH_GAMEPAD_A },
    { SDL_CONTROLLER_BUTTON_B, SOH_GAMEPAD_B },
    { SDL_CONTROLLER_BUTTON_X, SOH_GAMEPAD_X },
    { SDL_CONTROLLER_BUTTON_Y, SOH_GAMEPAD_Y },
    { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SOH_GAMEPAD_LB },
    { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SOH_GAMEPAD_RB },
    { SDL_CONTROLLER_BUTTON_BACK, SOH_GAMEPAD_BACK },
    { SDL_CONTROLLER_BUTTON_START, SOH_GAMEPAD_START },
    { SDL_CONTROLLER_BUTTON_LEFTSTICK, SOH_GAMEPAD_LS },
    { SDL_CONTROLLER_BUTTON_RIGHTSTICK, SOH_GAMEPAD_RS },
    { SDL_CONTROLLER_BUTTON_DPAD_UP, SOH_GAMEPAD_DPAD_UP },
    { SDL_CONTROLLER_BUTTON_DPAD_DOWN, SOH_GAMEPAD_DPAD_DOWN },
    { SDL_CONTROLLER_BUTTON_DPAD_LEFT, SOH_GAMEPAD_DPAD_LEFT },
    { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SOH_GAMEPAD_DPAD_RIGHT },
};

std::unordered_map<int32_t, SDL_GameController*> GetPortGamepads(uint8_t port) {
    if (port >= MAXCONTROLLERS) {
        return {};
    }
    return Ship::Context::GetRawInstance()
        ->GetControlDeck()
        ->GetConnectedPhysicalDeviceManager()
        ->GetConnectedSDLGamepadsForPort(port);
}

bool IsGamepadInputBlocked() {
    return Ship::Context::GetRawInstance()->GetControlDeck()->GamepadGameInputBlocked();
}

// The same trigger threshold the controller mapper uses to turn a trigger into a button.
int16_t GetTriggerThreshold() {
    const int32_t percentage = Ship::Context::GetRawInstance()
                                   ->GetControlDeck()
                                   ->GetGlobalSDLDeviceSettings()
                                   ->GetTriggerAxisThresholdPercentage();

    return static_cast<int16_t>(SDL_JOYSTICK_AXIS_MAX * (percentage / 100.0f));
}

uint32_t ReadGamepadButtons(SDL_GameController* gamepad, int16_t triggerThreshold) {
    uint32_t buttons = 0;

    for (const ButtonBit& entry : kButtonBits) {
        if (SDL_GameControllerGetButton(gamepad, entry.button)) {
            buttons |= entry.bit;
        }
    }
    if (SDL_GameControllerGetAxis(gamepad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > triggerThreshold) {
        buttons |= SOH_GAMEPAD_LT;
    }
    if (SDL_GameControllerGetAxis(gamepad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > triggerThreshold) {
        buttons |= SOH_GAMEPAD_RT;
    }
    return buttons;
}

float ToUnitAxis(int16_t value) {
    return std::clamp(value / static_cast<float>(SDL_JOYSTICK_AXIS_MAX), -1.0f, 1.0f);
}

} // namespace

extern "C" bool ModGamepad_IsConnected(uint8_t port) {
    return !GetPortGamepads(port).empty();
}

extern "C" uint32_t ModGamepad_GetButtons(uint8_t port) {
    if (IsGamepadInputBlocked()) {
        return 0;
    }
    const int16_t triggerThreshold = GetTriggerThreshold();
    uint32_t buttons = 0;

    for (const auto& [instanceId, gamepad] : GetPortGamepads(port)) {
        buttons |= ReadGamepadButtons(gamepad, triggerThreshold);
    }
    return buttons;
}

// With several gamepads on one port, the most deflected stick wins, as when the mapper merges them.
extern "C" bool ModGamepad_GetStick(uint8_t port, uint8_t stick, float* x, float* y) {
    *x = 0.0f;
    *y = 0.0f;
    if (stick > SOH_GAMEPAD_STICK_RIGHT || IsGamepadInputBlocked()) {
        return false;
    }
    const bool isRight = stick == SOH_GAMEPAD_STICK_RIGHT;
    const auto axisX = isRight ? SDL_CONTROLLER_AXIS_RIGHTX : SDL_CONTROLLER_AXIS_LEFTX;
    const auto axisY = isRight ? SDL_CONTROLLER_AXIS_RIGHTY : SDL_CONTROLLER_AXIS_LEFTY;
    bool hasRead = false;
    float strongest = -1.0f;

    for (const auto& [instanceId, gamepad] : GetPortGamepads(port)) {
        const float readX = ToUnitAxis(SDL_GameControllerGetAxis(gamepad, axisX));
        const float readY = -ToUnitAxis(SDL_GameControllerGetAxis(gamepad, axisY));
        const float deflection = std::hypot(readX, readY);

        hasRead = true;
        if (deflection > strongest) {
            strongest = deflection;
            *x = readX;
            *y = readY;
        }
    }
    return hasRead;
}
