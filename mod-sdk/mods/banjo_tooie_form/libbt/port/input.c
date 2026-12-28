#include "generated/entrypoints.h"

#include <math.h>
#include <string.h>

#include "port.h"
#include "../decomp/include/core1/1E2D890.h"

/*
 * Replaces core1's controller polling (func_8001608C). Each controller slot keeps, per button,
 * the number of frames it has been held, in the order of the game's table at D_800799E0.
 */
typedef enum HeldButtonSlot {
    HELD_A,
    HELD_B,
    HELD_C_LEFT,
    HELD_C_DOWN,
    HELD_C_UP,
    HELD_C_RIGHT,
    HELD_Z,
    HELD_L,
    HELD_R,
    HELD_DPAD_UP,
    HELD_DPAD_DOWN,
    HELD_DPAD_LEFT,
    HELD_DPAD_RIGHT,
    HELD_START,
    HELD_COUNT
} HeldButtonSlot;

static const u16 heldButtonMasks[HELD_COUNT] = {
    BT_BUTTON_A, BT_BUTTON_B, BT_BUTTON_C_LEFT, BT_BUTTON_C_DOWN, BT_BUTTON_C_UP, BT_BUTTON_C_RIGHT,
    BT_BUTTON_Z, BT_BUTTON_L, BT_BUTTON_R, BT_BUTTON_DPAD_UP, BT_BUTTON_DPAD_DOWN, BT_BUTTON_DPAD_LEFT,
    BT_BUTTON_DPAD_RIGHT, BT_BUTTON_START,
};

typedef struct Controller {
    s32 heldFrames[HELD_COUNT];
    f32 stick[2];
} Controller;

static Controller controllers[LIBBT_MAX_CONTROLLERS];

/* The game quantises each axis to 1/80 steps (func_80015D60). */
static f32 QuantizeStickAxis(float axis)
{
    float clamped = axis < -1.0f ? -1.0f : (axis > 1.0f ? 1.0f : axis);
    return roundf(clamped * 80.0f) / 80.0f;
}

static Controller* GetController(u8 controllerIndex)
{
    return &controllers[controllerIndex % LIBBT_MAX_CONTROLLERS];
}

void SetControllerInput(u8 controllerIndex, const BtInput* input)
{
    Controller* controller = GetController(controllerIndex);
    for (int slot = 0; slot < HELD_COUNT; slot++) {
        bool isHeld = (input->buttonsHeld & heldButtonMasks[slot]) != 0;
        controller->heldFrames[slot] = isHeld ? controller->heldFrames[slot] + 1 : 0;
    }
    controller->stick[0] = QuantizeStickAxis(input->stickX);
    controller->stick[1] = QuantizeStickAxis(input->stickY);
}

static void CopyHeldFrames(u8 controllerIndex, HeldButtonSlot first, s32 count, s32* destination)
{
    memcpy(destination, &GetController(controllerIndex)->heldFrames[first], sizeof(s32) * (size_t)count);
}

void func_80015E80(u8 controllerIndex, s32* faceButtons)
{
    CopyHeldFrames(controllerIndex, HELD_A, 6, faceButtons);
}

void func_80015F28(u8 controllerIndex, s32* shoulderButtons)
{
    CopyHeldFrames(controllerIndex, HELD_Z, 3, shoulderButtons);
}

s32 func_80015F84(u8 controllerIndex)
{
    return GetController(controllerIndex)->heldFrames[HELD_START];
}

void func_80015FFC(u8 controllerIndex, s32* dpadButtons)
{
    CopyHeldFrames(controllerIndex, HELD_DPAD_UP, 4, dpadButtons);
}

void func_80016068(u8 controllerIndex, f32* stick)
{
    stick[0] = GetController(controllerIndex)->stick[0];
    stick[1] = GetController(controllerIndex)->stick[1];
}
