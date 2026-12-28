#include "tooie_debug.h"

#include "tooie_attacks.h"
#include "tooie_audio.h"
#include "tooie_blaster.h"
#include "tooie_body.h"
#include "tooie_clamber.h"
#include "tooie_camera.h"
#include "tooie_character.h"
#include "tooie_collision.h"
#include "tooie_concert.h"
#include "tooie_drops_statue.h"
#include "tooie_eggs.h"
#include "tooie_fx.h"
#include "tooie_health.h"
#include "tooie_input.h"
#include "tooie_hud.h"
#include "tooie_jiggy_morph.h"
#include "tooie_music.h"
#include "tooie_poses.h"
#include "tooie_rom.h"
#include "tooie_shock_pads.h"
#include "tooie_swim.h"
#include "tooie_transform.h"

static BtEggType GetSelectedEgg(void) {
    const BtBanjo* banjo = bt_get_controlled_banjo();

    return (banjo != NULL) ? bt_banjo_get_selected_egg(banjo) : BT_EGG_BLUE;
}

#define SPLIT_KAZOOIE_DISTANCE 100.0f
// TRANSFORM_11_CLOCKWORK of the game's transformations.
#define TOOIE_CLOCKWORK_TRANSFORMATION 0x11

static bool SplitUp(void) {
    BtBanjo* banjo = bt_get_controlled_banjo();
    BtPlayerState state;

    if (banjo == NULL) {
        return false;
    }
    bt_banjo_get_state(banjo, &state);

    const float kazooiePosition[3] = { state.position[0] + SPLIT_KAZOOIE_DISTANCE, state.position[1],
                                       state.position[2] };

    return bt_banjo_split(banjo, kazooiePosition);
}

static bool SetTransformation(int32_t transformation) {
    BtBanjo* banjo = bt_get_controlled_banjo();

    return banjo != NULL && bt_banjo_set_transformation(banjo, transformation);
}

static bool SelectEgg(BtEggType eggType) {
    return bt_banjo_select_egg(bt_get_controlled_banjo(), eggType);
}

static bool ReadPartner(BtPlayerState* outState, bool* outIsControlled, bool* outIsClockwork) {
    BtPlayerState banjo;
    BtView view;

    if (!TooieBody_ReadState(&banjo, &view) || !TooieBody_ReadPartnerState(outState)) {
        return false;
    }
    *outIsControlled = TooieBody_IsPartnerControlled();
    *outIsClockwork = outState->transformation == TOOIE_CLOCKWORK_TRANSFORMATION;
    return true;
}

static uint32_t ReadHitSpheres(BtHitSphere* outSpheres, uint32_t capacity) {
    const BtBanjo* banjo = bt_get_controlled_banjo();

    return (banjo != NULL) ? bt_banjo_get_hit_spheres(banjo, outSpheres, capacity) : 0;
}

static int32_t GetSwimLevel(void) {
    return TooieSwim_GetLevel();
}

static int32_t GetOcarinaInstrument(void) {
    const BtBanjo* banjo = TooieBody_GetBanjo();

    return banjo == NULL ? TOOIE_INSTRUMENT_NONE : TooieConcert_GetInstrument(banjo);
}

static const TooieDebugService kDebugService = {
    .ReadState = TooieBody_ReadState,
    .GetSelectedEgg = GetSelectedEgg,
    .CountParticles = TooieFx_CountParticles,
    .CountEggsFired = TooieEggs_CountFired,
    .CountHudDraws = TooieHud_CountDraws,
    .CountCollisionTriangles = TooieCollision_CountTriangles,
    .TakeAudioPeak = TooieAudio_TakePeak,
    .CountModelParticleDraws = TooieFx_CountModelParticleDraws,
    .CountClamberPaths = TooieClamber_CountPathsDeclared,
    .IsClambering = TooieClamber_IsClimbing,
    .SplitUp = SplitUp,
    .SetTransformation = SetTransformation,
    .ReadAir = bt_get_air,
    .GetCameraLift = TooieCamera_GetLift,
    .ReadEggs = bt_get_eggs,
    .ReadExplosions = bt_get_explosions,
    .CountEggEvents = TooieEggs_CountEvents,
    .CountEggHits = TooieEggs_CountReportedHits,
    .SelectEgg = SelectEgg,
    .ReadPartner = ReadPartner,
    .ReadHudDraws = TooieHud_ReadDraws,
    .SetHudHidden = TooieHud_SetHiddenForProbe,
    .RequestTransformation = TooieTransform_Request,
    .GetTransformationChoice = TooieTransform_GetChoice,
    .IsTransforming = TooieTransform_IsTransforming,
    .ReadHitSpheres = ReadHitSpheres,
    .TakeLandedHitTypes = TooieAttacks_TakeLandedHitTypes,
    .GetBodyHeight = TooieTransform_GetBodyHeight,
    .GetCharacterChoice = TooieCharacter_GetChoice,
    .IsDragonKazooie = bt_is_dragon_kazooie,
    .RecaptureInput = TooieInput_Capture,
    .GetBodyRadius = TooieTransform_GetBodyRadius,
    .GetPoseAnimation = TooieBody_GetPoseAnimation,
    .TakeSoundPlays = TooieAudio_TakePlays,
    .IsTunePlaying = TooieMusic_IsPlaying,
    .GetItemCount = bt_get_item_count,
    .ReadHealthMeter = TooieHealth_ReadMeter,
    .GetSwimLevel = GetSwimLevel,
    .HasDoubleAir = bt_has_double_air,
    .CountStatues = TooieDropsStatue_Count,
    .CountStatueDraws = TooieDropsStatue_CountDraws,
    .ReadStatuePosition = TooieDropsStatue_ReadPosition,
    .IsJiggyMorphing = TooieJiggyMorph_IsPlaying,
    .IsBlasterShown = TooieBlaster_IsShown,
    .GetBlasterAnimation = TooieBlaster_GetAnimation,
    .GetOcarinaInstrument = GetOcarinaInstrument,
    .GetShownInstrument = TooieConcert_GetShownInstrument,
    .LoadRom = TooieRom_LoadOnce,
    .SetJigging = TooiePoses_SetJigging,
    .DrawModel = TooieFx_DrawModel,
    .IsFormUnlocked = TooieUnlocks_IsFormUnlocked,
    .IsShoeUnlocked = TooieUnlocks_IsShoeUnlocked,
    .IsMoveUnlocked = TooieUnlocks_IsMoveUnlocked,
    .GetFormCurrency = TooieUnlocks_GetFormCurrency,
    .GetFormPrice = TooieUnlocks_GetFormPrice,
    .GetCurrencyLeft = TooieUnlocks_GetCurrencyLeft,
    .HasAbility = bt_has_ability,
    .ReadShockPad = TooieShockPads_ReadPosition,
};

void TooieDebug_Publish(const SOHModApi* api) {
    if (SOH_MOD_API_HAS(api, PublishService)) {
        api->PublishService(TOOIE_DEBUG_SERVICE, (void*)&kDebugService);
    }
}
