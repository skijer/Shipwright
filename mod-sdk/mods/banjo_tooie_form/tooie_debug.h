// The read-only table the form publishes for in-game test probes (banjo_tooie_tester); players never see it.
#ifndef TOOIE_DEBUG_H
#define TOOIE_DEBUG_H

#include "tooie_host.h"
#include "tooie_unlocks.h"

#define TOOIE_DEBUG_SERVICE "banjo_tooie_form.debug"

typedef struct TooieDebugService {
    bool (*ReadState)(BtPlayerState* outState, BtView* outView);
    BtEggType (*GetSelectedEgg)(void);
    uint32_t (*CountParticles)(void);
    uint32_t (*CountEggsFired)(void);
    uint32_t (*CountHudDraws)(void);
    uint32_t (*CountCollisionTriangles)(void);
    // Loudest sample the mixer wrote since the last call, 0..32767.
    int32_t (*TakeAudioPeak)(void);
    // Effect model particles drawn so far, climb paths declared for ladder and vine walls, and the climb itself.
    uint32_t (*CountModelParticleDraws)(void);
    uint32_t (*CountClamberPaths)(void);
    bool (*IsClambering)(void);
    // Splits the pair up (Banjo stays under control) and turns the controlled player into a transformation.
    bool (*SplitUp)(void);
    bool (*SetTransformation)(int32_t transformation);
    void (*ReadAir)(BtAirMeter* outAir);
    // Game units the view moved from the game camera's height to keep an airborne Banjo in sight.
    float (*GetCameraLift)(void);
    // libbt's live eggs and blasts, Banjo-Tooie units.
    uint32_t (*ReadEggs)(BtEgg* outEggs, uint32_t capacity);
    uint32_t (*ReadExplosions)(BtExplosion* outExplosions, uint32_t capacity);
    uint32_t (*CountEggEvents)(BtEggEventType type, BtEggType eggType);
    // Egg hits the game's collision found on enemies and objects and handed to libbt.
    uint32_t (*CountEggHits)(void);
    bool (*SelectEgg)(BtEggType eggType);
    // Clockwork Kazooie or the split-up half; false without one.
    bool (*ReadPartner)(BtPlayerState* outState, bool* outIsControlled, bool* outIsClockwork);
    uint32_t (*ReadHudDraws)(BtHudDraw* outDraws, uint32_t capacity);
    void (*SetHudHidden)(bool isHidden);
    // The menu's Transformation choice: asks for one as the combobox does, and what Banjo wears now.
    void (*RequestTransformation)(int32_t choice);
    int32_t (*GetTransformationChoice)(void);
    bool (*IsTransforming)(void);
    uint32_t (*ReadHitSpheres)(BtHitSphere* outSpheres, uint32_t capacity);
    // TooieAttacks_GetHitBit bits of the hit types that struck something in Hyrule since the last call.
    uint64_t (*TakeLandedHitTypes)(void);
    float (*GetBodyHeight)(void);
    // The menu's Character choice the player is now (0 pair, 1 Banjo, 2 Kazooie, 3 Dragon Kazooie).
    int32_t (*GetCharacterChoice)(void);
    bool (*IsDragonKazooie)(void);
    // A script that wrote the controller after the frame began hands it to Banjo again.
    void (*RecaptureInput)(void);
    float (*GetBodyRadius)(void);
    int32_t (*GetPoseAnimation)(void);
    // The sounds the form started since the last call, oldest first.
    uint32_t (*TakeSoundPlays)(BtSoundEvent* outEvents, uint32_t capacity);
    // Whether a Banjo-Tooie music track (Wonderwing's is 0xD) plays now.
    bool (*IsTunePlaying)(int32_t trackId);
    // Drops round: libbt's item counts, the honeycomb meter (TooieHealth_ReadMeter), the swim level, double air and
    // the golden statues standing.
    int32_t (*GetItemCount)(BtItem item);
    void (*ReadHealthMeter)(int32_t* outHoneycombs, int32_t* outMaxHoneycombs, int32_t* outUnits);
    int32_t (*GetSwimLevel)(void);
    bool (*HasDoubleAir)(void);
    uint32_t (*CountStatues)(void);
    uint32_t (*CountStatueDraws)(void);
    bool (*ReadStatuePosition)(uint32_t index, Vec3f* outPosition);
    bool (*IsJiggyMorphing)(void);
    // The Breegull Blaster's hands in first person and the clip they play (an asset id).
    bool (*IsBlasterShown)(void);
    int32_t (*GetBlasterAnimation)(void);
    // Ocarina round: the TooieInstrument Link's notes sound on, and the one the concert shows (NONE when unposed).
    int32_t (*GetOcarinaInstrument)(void);
    int32_t (*GetShownInstrument)(void);
    // Video staging (trailer_band): the ROM before Banjo is first worn, the whole Jiggy jig while the game drives Link
    // (TooiePoses_SetJigging), and an effect model (TooieFx_DrawModel).
    bool (*LoadRom)(void);
    void (*SetJigging)(bool isJigging);
    void (*DrawModel)(PlayState* play, int32_t modelId, const float position[3], const float rotation[3], float scale,
                      float alpha);
    // Unlocks round: what the loaded file has and what its shop asks, and libbt's own ability table.
    bool (*IsFormUnlocked)(TooieUnlockForm form);
    bool (*IsShoeUnlocked)(TooieUnlockShoe shoe);
    bool (*IsMoveUnlocked)(TooieUnlockMove move);
    TooieUnlockCurrency (*GetFormCurrency)(TooieUnlockForm form);
    int32_t (*GetFormPrice)(TooieUnlockForm form);
    int32_t (*GetCurrencyLeft)(TooieUnlockCurrency currency);
    bool (*HasAbility)(BtAbility ability);
    // Story round: the Shock Spring pad standing beside the scene's nth soft soil.
    bool (*ReadShockPad)(uint32_t index, Vec3f* outPosition);
} TooieDebugService;

void TooieDebug_Publish(const SOHModApi* api);

#endif
