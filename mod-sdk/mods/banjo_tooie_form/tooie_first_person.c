#include "tooie_first_person.h"

#include <math.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "tooie_blaster.h"
#include "tooie_body.h"
#include "tooie_transform.h"

#define FIRST_PERSON_CVAR "gMods.BanjoTooieForm.FirstPerson"
// The eyes sit this far up the form's height; the camera stands just ahead of the body, so none of it is in view.
#define EYE_HEIGHT_SHARE 0.85f
#define AHEAD_OF_BODY_SHARE 1.2f
#define LOOK_DISTANCE 100.0f

static const SOHModApi* sApi;

bool TooieFirstPerson_IsOn(void) {
    return CVarGetInteger(FIRST_PERSON_CVAR, 0) != 0;
}

void TooieFirstPerson_Toggle(void) {
    CVarSetInteger(FIRST_PERSON_CVAR, !TooieFirstPerson_IsOn());
    CVarSave();
}

// Banjo-Tooie's own first person (C-Up looking, egg aiming) keeps its view; this one only replaces the third person.
static void LookThroughEyes(Camera* camera, Vec3f* eye, Vec3f* at, Vec3f* up) {
    BtPlayerState state;
    BtView view;

    if (!TooieFirstPerson_IsOn() || !sApi->IsFormActive(TOOIE_FORM_KEY) || sApi->IsFormSuspended() ||
        !TooieBody_ReadState(&state, &view) || view.mode != BT_VIEW_THIRD_PERSON) {
        return;
    }

    const Vec3f feet = Tooie_ToGameUnits(state.position);
    const float yaw = state.facingYaw * TOOIE_RADIANS_PER_DEGREE;
    const Vec3f forward = { sinf(yaw), 0.0f, cosf(yaw) };
    const float ahead = TooieTransform_GetBodyRadius() * AHEAD_OF_BODY_SHARE;
    const float height = TooieTransform_GetBodyHeight() * EYE_HEIGHT_SHARE;

    eye->x = feet.x + forward.x * ahead;
    eye->y = feet.y + height;
    eye->z = feet.z + forward.z * ahead;
    at->x = eye->x + forward.x * LOOK_DISTANCE;
    at->y = eye->y;
    at->z = eye->z + forward.z * LOOK_DISTANCE;
    // The game's up vector belongs to its own look direction; kept, it rolls this one.
    *up = (Vec3f){ 0.0f, 1.0f, 0.0f };
}

void TooieFirstPerson_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnCameraResolveView, LookThroughEyes);
    TooieBlaster_Register(api);
}
