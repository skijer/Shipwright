#include "mario_form.h"

#include "mario_body.h"
#include "mario_item.h"

static const SOHModApi* sApi;

// Mario speaks with his own sounds, so Link stays silent behind him.
static void MuteLinkVoice(Actor* actor, int32_t kind, uint16_t* sfxId, bool* handled) {
    if (kind == SOH_ACTOR_SFX_VOICE && sApi->IsFormActive(MARIO_FORM_KEY)) {
        *handled = true;
    }
}

void MarioForm_Register(const SOHModApi* api) {
    SOHFormDefinition form = { 0 };

    sApi = api;
    form.structSize = sizeof(form);
    form.key = MARIO_FORM_KEY;
    form.label = "Mario";
    form.kind = SOH_FORM_KIND_TAKEOVER;
    form.item = MARIO_MASK_KEY;
    form.motionScale = 1.0f;
    form.ocarinaInstrument = MARIO_OCARINA_INSTRUMENT;
    form.onEnter = MarioBody_Enter;
    form.onExit = MarioBody_Exit;
    form.update = MarioBody_Update;
    form.draw = MarioBody_Draw;
    api->RegisterForm(&form);
    SOH_REGISTER_HOOK_FOR_ID(api, OnActorPlaySfx, ACTOR_PLAYER, MuteLinkVoice);
}
