#include "Lens.h"

#include <map>
#include <string>

#include "soh/Enhancements/game-interactor/GameInteractor.h"

extern "C" {
#include "macros.h"
#include "z64.h"
#include "functions.h"
#include "variables.h"
extern PlayState* gPlayState;
}

namespace {

std::map<std::string, bool> sClaims;
bool sIsHoldingLens = false;

bool IsLensItemOn() {
    return gSaveContext.magicState == MAGIC_STATE_CONSUME_LENS;
}

void HoldClaimedLens() {
    if (gPlayState == nullptr) {
        return;
    }
    const bool wantsLens = !sClaims.empty() && gPlayState->csCtx.state == CS_STATE_IDLE;
    if (wantsLens) {
        gPlayState->actorCtx.lensActive = true;
        sIsHoldingLens = true;
        return;
    }
    if (!sIsHoldingLens) {
        return;
    }
    sIsHoldingLens = false;
    if (!IsLensItemOn()) {
        gPlayState->actorCtx.lensActive = false;
    }
}

} // namespace

extern "C" bool Lens_Request(const char* owner, bool showsCircle) {
    if (owner == nullptr) {
        return false;
    }
    sClaims[owner] = showsCircle;
    return true;
}

extern "C" void Lens_Release(const char* owner) {
    if (owner != nullptr) {
        sClaims.erase(owner);
    }
}

extern "C" bool Lens_ShowsCircle(void) {
    if (sClaims.empty() || IsLensItemOn()) {
        return true;
    }
    for (const auto& [owner, showsCircle] : sClaims) {
        if (showsCircle) {
            return true;
        }
    }
    return false;
}

void Lens_Init() {
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnPlayerUpdate>([]() { HoldClaimedLens(); });
}
