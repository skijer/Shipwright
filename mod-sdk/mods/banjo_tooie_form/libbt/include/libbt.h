#ifndef LIBBT_H
#define LIBBT_H

/*
 * libbt: Banjo-Tooie's player moveset as a host-agnostic library.
 * The host owns the world (collision, camera, audio, rendering); libbt steps the player.
 * Units and conventions are the game's own: positions in game units, angles in degrees.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(LIBBT_STATIC)
#define LIBBT_API
#elif defined(_WIN32)
#ifdef LIBBT_BUILDING
#define LIBBT_API __declspec(dllexport)
#else
#define LIBBT_API __declspec(dllimport)
#endif
#else
#define LIBBT_API __attribute__((visibility("default")))
#endif

#define BT_BUTTON_A 0x8000
#define BT_BUTTON_B 0x4000
#define BT_BUTTON_Z 0x2000
#define BT_BUTTON_START 0x1000
#define BT_BUTTON_DPAD_UP 0x0800
#define BT_BUTTON_DPAD_DOWN 0x0400
#define BT_BUTTON_DPAD_LEFT 0x0200
#define BT_BUTTON_DPAD_RIGHT 0x0100
#define BT_BUTTON_L 0x0020
#define BT_BUTTON_R 0x0010
#define BT_BUTTON_C_UP 0x0008
#define BT_BUTTON_C_DOWN 0x0004
#define BT_BUTTON_C_LEFT 0x0002
#define BT_BUTTON_C_RIGHT 0x0001

#define BT_SURFACE_WATER 0x0001
#define BT_SURFACE_NO_LEDGE_GRAB 0x0002
/* Standing on these does what the game's pad objects do: arm the shock spring jump or the flight launch. */
#define BT_SURFACE_SHOCK_SPRING_PAD 0x0004
#define BT_SURFACE_FLIGHT_PAD 0x0008

typedef struct BtBanjo BtBanjo;

/* Vertices counter-clockwise seen from the side the surface faces. */
typedef struct BtTriangle {
    float vertices[3][3];
    uint32_t surfaceFlags;
    uint16_t material;
} BtTriangle;

/*
 * stickX/stickY: -1..1, quantised to the game's 1/80 steps. buttonsHeld: BT_BUTTON_* mask; presses
 * and releases are derived from frame to frame. cameraYaw: the game camera's yaw in degrees;
 * stick-up walks toward heading cameraYaw + 180 (heading 0 is +z, 90 is +x).
 */
typedef struct BtInput {
    float stickX;
    float stickY;
    uint16_t buttonsHeld;
    float cameraYaw;
} BtInput;

/* stateId is the game's BanjoStateId (decomp/include/bs/state.h); animationId its AssetId. */
typedef struct BtPlayerState {
    float position[3];
    float velocity[3];
    float facingYaw;
    int32_t stateId;
    int32_t previousStateId;
    int32_t health;
    int32_t maxHealth;
    int32_t transformation;
    int32_t animationId;
    float animationProgress;
    bool isGrounded;
} BtPlayerState;

typedef enum BtLogLevel {
    BT_LOG_DEBUG,
    BT_LOG_INFO,
    BT_LOG_WARNING,
    BT_LOG_ERROR
} BtLogLevel;

typedef enum BtCameraHint {
    BT_CAMERA_HINT_NONE,
    BT_CAMERA_HINT_SHAKE,
    BT_CAMERA_HINT_LEDGE,
    BT_CAMERA_HINT_FIRST_PERSON
} BtCameraHint;

/* The game's egg ids, as fired by Z with C-up/C-down and while aiming in first person. */
typedef enum BtEggType {
    BT_EGG_BLUE = 1,
    BT_EGG_FIRE = 2,
    BT_EGG_ICE = 3,
    BT_EGG_GRENADE = 4,
    BT_EGG_CLOCKWORK_KAZOOIE = 5,
    BT_EGG_PROXIMITY = 6,
    BT_EGG_GOLDEN = 7,
    /* Shots of the transformations, which ride the egg machinery: the bee's stinger, the washing machine's
       underpants and the submarine's torpedo (it explodes like a grenade). */
    BT_EGG_STINGER = 8,
    BT_EGG_UNDERPANTS = 9,
    BT_EGG_TORPEDO = 10
} BtEggType;

typedef struct BtHostCallbacks {
    void* userData;
    void (*playSound)(void* userData, int32_t soundId, float volume, int32_t pitch, const float position[3]);
    void (*spawnParticles)(void* userData, int32_t effectId, const float position[3]);
    void (*hintCamera)(void* userData, BtCameraHint hint, float amount);
    void (*log)(void* userData, BtLogLevel level, const char* message);
    /* The egg leaves position with velocity (game units per second); the host simulates it. */
    void (*fireEgg)(void* userData, BtEggType eggType, const float position[3], const float velocity[3]);
} BtHostCallbacks;

/* Ability ids are the game's own ABILITY_* values (decomp/include/abilities.h). */
typedef int32_t BtAbility;

/* Item ids are the game's inventory ids. */
typedef int32_t BtItem;
#define BT_ITEM_BLUE_EGGS 0x40
#define BT_ITEM_FIRE_EGGS 0x41
#define BT_ITEM_ICE_EGGS 0x42
#define BT_ITEM_GRENADE_EGGS 0x43
#define BT_ITEM_CLOCKWORK_KAZOOIE_EGGS 0x44
#define BT_ITEM_RED_FEATHERS 0x46
#define BT_ITEM_GOLD_FEATHERS 0x47

/* Pickups the game's shoe and boot boxes hand to the player on touch. */
typedef enum BtPickup {
    BT_PICKUP_WADING_BOOTS,
    BT_PICKUP_TURBO_TRAINERS,
    BT_PICKUP_SPRINGY_STEP_SHOES,
    BT_PICKUP_CLAW_CLAMBER_BOOTS
} BtPickup;

/* Who an instance plays: the pair, one of them after a split-up, or a Humba Wumba transformation. */
typedef enum BtCharacter {
    BT_CHARACTER_BANJO_KAZOOIE,
    BT_CHARACTER_BANJO,
    BT_CHARACTER_KAZOOIE,
    BT_CHARACTER_TRANSFORMED
} BtCharacter;

#define BT_MAX_BONES 128

/*
 * One skeleton bone of the player's current model. matrix is column-major (column-vector convention)
 * in model space and game units; place the model with translate(position) * rotateY(facingYaw).
 */
typedef struct BtBone {
    int32_t boneId;
    int32_t parentIndex;
    float pivot[3];
    float matrix[16];
} BtBone;

/* The pose the game would draw after the last step. parentIndex is -1 for roots. */
typedef struct BtPose {
    int32_t modelId;
    float skeletonScale;
    uint32_t boneCount;
    BtBone bones[BT_MAX_BONES];
} BtPose;

typedef enum BtViewMode {
    BT_VIEW_THIRD_PERSON,
    BT_VIEW_ENTERING_FIRST_PERSON,
    BT_VIEW_FIRST_PERSON,
    BT_VIEW_LEAVING_FIRST_PERSON
} BtViewMode;

/*
 * The camera the player's moves ask for. rotation is the game's (pitch, yaw, roll) in degrees: positive
 * pitch looks up and the camera looks toward heading yaw + 180. In third person it echoes the host's
 * camera (bt_banjo_set_camera). thirdPersonBlend runs 1 -> 0 into first person and back up when leaving;
 * hide the player model while it is 0.
 */
typedef struct BtView {
    BtViewMode mode;
    float position[3];
    float rotation[3];
    float forward[3];
    float fieldOfView;
    float thirdPersonBlend;
    bool isAiming;
    /* Egg cursor in -1..1 screen units, +y up; eggs fired now leave aimOrigin along aimDirection. */
    float aimCursor[2];
    float aimOrigin[3];
    float aimDirection[3];
} BtView;

LIBBT_API void bt_set_host_callbacks(const BtHostCallbacks* callbacks);

/*
 * Loads animations and skeletons from a Banjo-Tooie (USA) ROM image in any dump byte order; the bytes
 * are copied. Without a ROM the moveset still runs, timing animations without data: no root motion
 * (ledge climbs do not lift the player) and no pose.
 */
LIBBT_API bool bt_load_rom(const void* romBytes, size_t size);
LIBBT_API void bt_unload_rom(void);
LIBBT_API bool bt_is_rom_loaded(void);

/* Replaces the static world collision. The triangles are copied. */
LIBBT_API void bt_set_static_collision(const BtTriangle* triangles, uint32_t triangleCount);

LIBBT_API void bt_set_ability(BtAbility ability, bool isLearned);
LIBBT_API bool bt_has_ability(BtAbility ability);
LIBBT_API void bt_set_all_abilities(bool isLearned);

LIBBT_API BtBanjo* bt_banjo_create(const float position[3], float facingYaw);
LIBBT_API void bt_banjo_destroy(BtBanjo* banjo);

/* Advances one game frame. deltaSeconds is the game's frame time (1/30 s at full speed). */
LIBBT_API void bt_banjo_step(BtBanjo* banjo, const BtInput* input, float deltaSeconds, BtPlayerState* outState);

LIBBT_API void bt_banjo_get_state(const BtBanjo* banjo, BtPlayerState* outState);
LIBBT_API void bt_banjo_set_position(BtBanjo* banjo, const float position[3]);
/* Turns the player at once, as a respawn or a warp faces it. */
LIBBT_API void bt_banjo_set_facing(BtBanjo* banjo, float facingYaw);

/* False without a ROM or when the current model has no skeleton. */
LIBBT_API bool bt_banjo_get_pose(const BtBanjo* banjo, BtPose* outPose);

/*
 * Mesh path for hosts without an N64 renderer: the player's model skinned to the last step's pose, in
 * the same model space as BtPose. Colours are the model's vertex colours (the game lights them on the
 * CPU from the normals). UVs are normalised to the triangle's texture and may leave 0..1: wrap them
 * as its BtTexture says. textureIndex is -1 for untextured triangles.
 */
#define BT_MESH_DOUBLE_SIDED 0x1
#define BT_MESH_TRANSLUCENT 0x2
#define BT_MESH_ALPHA_TEST 0x4
/* The game generates UVs from the view-space normal (shine); uv holds the stored coordinates. */
#define BT_MESH_ENVIRONMENT_MAPPED 0x8

typedef struct BtMeshVertex {
    float position[3];
    float normal[3];
    float color[4];
    float uv[2];
} BtMeshVertex;

typedef struct BtMeshTriangle {
    BtMeshVertex vertices[3];
    int32_t textureIndex;
    uint32_t flags;
} BtMeshTriangle;

/* Enough for every player model in the game. */
#define BT_MESH_MAX_TRIANGLES 4096

/*
 * Where the game draws the model: translate(position + pivot) * rotateY(yaw) * rotateX(pitch) *
 * rotateZ(roll) * scale * translate(-(pivot + offset)), with BtPlayerState.position as position.
 * rotation is (pitch, yaw, roll) in degrees: yaw spins away from facingYaw (bill drill, turning back)
 * and pitch and roll tilt flight, swimming and slides. matrix is that product without the position,
 * column-major. A player light (Wonderwing's gold glow) tints the model while lightColor[3] > 0.
 */
typedef struct BtModelTransform {
    float rotation[3];
    float pivot[3];
    float offset[3];
    float scale;
    float matrix[16];
    float lightColor[4];
    /*
     * The colour the game multiplies the whole model by (its environment colour, func_80092750): the detonator
     * flushes red before it blows. 1, 1, 1, 1 when the model is drawn as it is.
     */
    float tintColor[4];
} BtModelTransform;

/* The host owns triangles and sets capacity; triangleCount stops at capacity. */
typedef struct BtMesh {
    int32_t modelId;
    uint32_t triangleCount;
    uint32_t capacity;
    BtMeshTriangle* triangles;
    BtModelTransform transform;
} BtMesh;

#define BT_TEXTURE_MIRROR_S 0x1
#define BT_TEXTURE_CLAMP_S 0x2
#define BT_TEXTURE_MIRROR_T 0x4
#define BT_TEXTURE_CLAMP_T 0x8

/* rgba: width * height RGBA8 texels, row 0 on top, owned by libbt until bt_unload_rom. */
typedef struct BtTexture {
    uint32_t width;
    uint32_t height;
    uint32_t wrapFlags;
    const uint8_t* rgba;
} BtTexture;

/* False without a ROM or when the current model is not a skinned player model. */
LIBBT_API bool bt_banjo_get_mesh(const BtBanjo* banjo, BtMesh* outMesh);
LIBBT_API uint32_t bt_get_model_texture_count(int32_t modelId);
LIBBT_API bool bt_get_model_texture(int32_t modelId, uint32_t textureIndex, BtTexture* outTexture);

/*
 * Display-list path for hosts that interpret F3DEX2 (libultraship). The blobs are the model asset's
 * own bytes, big-endian as stored: displayLists is an array of 8-byte Gfx commands, vertices of
 * 16-byte Vtx, normals one s8 x/y/z + pad per vertex. Segments the lists address: 1 = vertices,
 * 2 = textureData (texels and palettes stay big-endian), 3 = bt_get_render_mode_display_list(),
 * 7 = an empty list (the game's effect hook).
 */
typedef struct BtModelData {
    const uint8_t* displayLists;
    uint32_t displayListCommandCount;
    const uint8_t* vertices;
    uint32_t vertexCount;
    const uint8_t* normals;
    const uint8_t* textureData;
    size_t textureDataSize;
    /* Native-endian Gfx words to run before the draw calls (mip-map tiles); NULL when not needed. */
    const uint32_t* setupDisplayList;
    uint32_t setupCommandCount;
} BtModelData;

/* Native-endian Gfx words (w0, w1 pairs) of the game's render-mode table D_8011B9B0. */
LIBBT_API const uint32_t* bt_get_render_mode_display_list(uint32_t* outCommandCount);
LIBBT_API bool bt_get_model_data(int32_t modelId, BtModelData* outData);

#define BT_DRAW_MAX_MATRIX_LEVELS 4

/*
 * One G_DL of the current pose, in draw order. Lists with skinned seams pop the matrix stack to reach
 * the parent bone: push boneIndices[matrixLevelCount - 1] down to boneIndices[0] (each a BtPose bone
 * matrix, -1 for the model matrix alone), call displayListIndex, then pop once.
 */
typedef struct BtDrawCall {
    uint32_t displayListIndex;
    uint32_t matrixLevelCount;
    int32_t boneIndices[BT_DRAW_MAX_MATRIX_LEVELS];
} BtDrawCall;

/* Returns the number of calls written; selectors (eyes, Kazooie's parts) are already applied. */
LIBBT_API uint32_t bt_banjo_get_draw_calls(const BtBanjo* banjo, int32_t* outModelId, BtDrawCall* outCalls, uint32_t capacity);

/*
 * The host's third-person camera, where first person starts from and returns to. Without it libbt
 * places one behind the player along BtInput.cameraYaw.
 */
LIBBT_API void bt_banjo_set_camera(BtBanjo* banjo, const float position[3], const float rotation[3]);
LIBBT_API void bt_banjo_get_view(const BtBanjo* banjo, BtView* outView);

/* Shared by every instance, like the game's save file. */
LIBBT_API void bt_set_item_count(BtItem item, int32_t count);
LIBBT_API int32_t bt_get_item_count(BtItem item);

/*
 * Touching a footwear box: the shoes last durationSeconds (the box's own setting in the game's maps).
 * False when the player lacks the ability or cannot wear them, as the box refuses then. Of Banjo-Kazooie's
 * transformations only the crocodile wears any: the Turbo Trainers, as in Bubblegloop Swamp.
 */
LIBBT_API bool bt_banjo_touch_pickup(BtBanjo* banjo, BtPickup pickup, float durationSeconds);

LIBBT_API BtCharacter bt_banjo_get_character(const BtBanjo* banjo);

/* Split-up pads: Kazooie leaves as a new instance (the partner, stepped like any other) and walks */
/* to kazooiePosition. bt_banjo_rejoin destroys the Kazooie handle and returns the merged pair. */
LIBBT_API bool bt_banjo_split(BtBanjo* banjo, const float kazooiePosition[3]);
LIBBT_API BtBanjo* bt_banjo_get_partner(const BtBanjo* banjo);
LIBBT_API BtBanjo* bt_banjo_rejoin(BtBanjo* banjo);
LIBBT_API bool bt_is_split_up(void);

/*
 * Standing on a split-up pad: call each step the player touches one, and leave when it steps off.
 * The pair on Banjo's pad may split up with A; once split, A on your own pad swaps the controller to
 * the other half, which bt_banjo_is_controlled then reports (the half left behind stays frozen).
 */
LIBBT_API bool bt_banjo_touch_split_pad(BtBanjo* banjo, const float padPosition[3], float padYaw);
LIBBT_API void bt_banjo_leave_split_pad(BtBanjo* banjo);
LIBBT_API bool bt_banjo_is_controlled(const BtBanjo* banjo);

/* The instance the controller drives (the last one stepped, or its partner while that one waits). */
LIBBT_API BtBanjo* bt_get_controlled_banjo(void);
/* The egg type Z with C-up/C-down and first-person aiming fire; a tap of R cycles it. */
LIBBT_API BtEggType bt_banjo_get_selected_egg(const BtBanjo* banjo);
/* The egg types R cycles through that the player has learned, in the game's order; returns the count. */
LIBBT_API uint32_t bt_banjo_get_egg_cycle(const BtBanjo* banjo, BtEggType* outEggTypes, uint32_t capacity);
/* Rises each time the game flashes item's counter (an empty shot, cycling eggs); poll it to slide counters in. */
LIBBT_API uint32_t bt_get_item_show_count(BtItem item);

/*
 * Sprites (asset type 7: HUD icons, collectibles, portraits) decoded to RGBA8, owned by libbt until
 * bt_unload_rom. Every frame of a sprite shares its canvas size. 0 frames: not a sprite or no ROM.
 */
LIBBT_API uint32_t bt_get_sprite_frame_count(int32_t assetId);
LIBBT_API bool bt_get_sprite(int32_t assetId, uint32_t frame, BtTexture* outTexture);

/* False without a ROM. bt_banjo_get_mesh fills the same into BtMesh.transform. */
LIBBT_API bool bt_banjo_get_model_transform(const BtBanjo* banjo, BtModelTransform* outTransform);

/* What a particle belongs to, read from the sprite the game draws it with. */
typedef enum BtEffectKind {
    BT_EFFECT_OTHER,
    BT_EFFECT_DUST,
    BT_EFFECT_FEATHER,
    BT_EFFECT_SPARKLE,
    BT_EFFECT_SPLASH,
    BT_EFFECT_RIPPLE,
    BT_EFFECT_BUBBLE,
    BT_EFFECT_SMOKE,
    BT_EFFECT_FLAME,
    BT_EFFECT_SNOW
} BtEffectKind;

/* Sprite frames span this many game units at scale 1, whatever their size in texels. */
#define BT_SPRITE_UNITS 184.0f

/* Ripples lie flat on the water instead of facing the camera. */
#define BT_PARTICLE_FLAT 0x1
/* The particle ends where it falls through floorHeight (splash drops end on the water). */
#define BT_PARTICLE_ENDS_ON_FLOOR 0x2
/* The particle ends where it rises through ceilingHeight (bubbles end at the surface). */
#define BT_PARTICLE_ENDS_ON_CEILING 0x4
/* Bounces leave the scale alone instead of shrinking it by bounciness. */
#define BT_PARTICLE_BOUNCE_KEEPS_SIZE 0x8
/* Bounces slow the horizontal speed by bounciness too. */
#define BT_PARTICLE_BOUNCE_SLOWS_SIDEWAYS 0x10
/* dragPerFrame slows the model rotation instead of the velocity. */
#define BT_PARTICLE_ROTATION_DRAG 0x20
/* The effect model turns to face the camera, as the game draws the sonar ring, instead of modelRotation. */
#define BT_PARTICLE_MODEL_FACES_CAMERA 0x40

/*
 * One particle the player's moves spawned, as the game's emitters set it up; the host animates and
 * draws it. Units are game units and seconds. After delaySeconds it appears at position and moves
 * by velocity, which gains acceleration every second. scale runs startScale -> endScale over
 * lifetimeSeconds; the game draws any sprite frame scale * BT_SPRITE_UNITS across. Alpha is
 * color[3] times a fade that rises until fadeInEnd and falls after fadeOutStart (lifetime fractions).
 * The sprite's frames play from startFrame at framesPerSecond; rotation turns by spinPerSecond
 * (degrees) about the view axis.
 */
typedef struct BtParticle {
    BtEffectKind kind;
    int32_t spriteId;
    uint32_t flags;
    float delaySeconds;
    float position[3];
    float velocity[3];
    float acceleration[3];
    float lifetimeSeconds;
    float startScale;
    float endScale;
    float color[4];
    float fadeInEnd;
    float fadeOutStart;
    float startFrame;
    float framesPerSecond;
    float rotation;
    float spinPerSecond;
    float floorHeight;
    float ceilingHeight;
    /*
     * Effect models (wing and pack whack shards): non-zero modelId draws that model asset
     * (bt_get_model_mesh) instead of spriteId, scale times its own size, turned by modelRotation
     * (pitch, yaw, roll in degrees) that turns by modelSpinPerSecond.
     */
    int32_t modelId;
    float modelRotation[3];
    float modelSpinPerSecond[3];
    /* Drawn this far from position (game units) without moving it. */
    float drawOffset[3];
    /*
     * bt_advance_particle's world collision: the particle bounces bounceCount times off the static
     * collision, keeping bounciness of its speed each time, and ends on the last bounce.
     */
    uint32_t bounceCount;
    float bounciness;
    /* Velocity kept per 1/30 s (1: no drag). */
    float dragPerFrame;
    /* Scale pulses per axis by 1 -/+ pulseAmplitude over pulsePeriodSeconds, starting at pulsePhase. */
    float pulsePeriodSeconds;
    float pulsePhase[3];
    float pulseAmplitude[3];
    /* Draw the sprite mirrored. */
    bool isMirrored;
    /* Seconds since the particle appeared; bt_advance_particle keeps it (negative while delayed). */
    float ageSeconds;
} BtParticle;

/* Moves the particles spawned since the last call into out; returns how many were written. */
LIBBT_API uint32_t bt_take_particles(BtParticle* outParticles, uint32_t capacity);

/*
 * Highest wall the grounded player walks straight up, like a stair step (default 30). Hosts whose
 * stairs are taller give theirs; the ground snap on the way down is half of it.
 */
LIBBT_API void bt_set_step_height(float height);

/*
 * Sounds the player's moves start, in the game's terms. soundId names a sound of the game's bank
 * (bt_get_sound); pitch multiplies its own rate; volume 0..1 is the game's 0..0x7FFF. A play that the
 * game holds on to (loops, the flight wind, engines) gets updates and a stop under its voiceId; any
 * other play ends with its samples. Positions are in game units and the listener is the host's camera:
 * attenuated sounds are full volume within innerRadius and fade out to silence at outerRadius; the
 * others (the player's own voice and moves) are only panned.
 * BtHostCallbacks.playSound hears every play too, with the pitch in its volume argument and the game's
 * 0..0x7FFF volume in its pitch argument.
 */
typedef enum BtSoundEventType {
    BT_SOUND_EVENT_PLAY,
    BT_SOUND_EVENT_UPDATE,
    BT_SOUND_EVENT_STOP
} BtSoundEventType;

typedef struct BtSoundEvent {
    BtSoundEventType type;
    uint32_t voiceId;
    int32_t soundId;
    float pitch;
    float volume;
    bool isPositioned;
    bool isAttenuated;
    float position[3];
    float innerRadius;
    float outerRadius;
} BtSoundEvent;

/* Moves the sound events since the last call into out, oldest first; returns how many were written. */
LIBBT_API uint32_t bt_take_sound_events(BtSoundEvent* outEvents, uint32_t capacity);

/*
 * One sound of the game's bank, decoded from the ROM to mono 16-bit PCM; samples stay owned by libbt
 * until bt_unload_rom. The game plays it at sampleRate * pitchRatio * BtSoundEvent.pitch samples per
 * second. Volume follows the envelope: up to attackLevel over attackSeconds, then toward decayLevel over
 * decaySeconds and held there (decaySeconds < 0: no decay); a stop fades out over releaseSeconds.
 * Looping sounds repeat [loopStart, loopEnd) until stopped. A play of the sound also starts nextSoundId
 * (0: none), each sound after its own delaySeconds.
 */
typedef struct BtSound {
    const int16_t* samples;
    uint32_t sampleCount;
    uint32_t sampleRate;
    float pitchRatio;
    float gain;
    /* -1 left, 0 centre, 1 right. */
    float pan;
    float attackSeconds;
    float attackLevel;
    float decaySeconds;
    float decayLevel;
    float releaseSeconds;
    bool isLooping;
    uint32_t loopStart;
    uint32_t loopEnd;
    float delaySeconds;
    int32_t nextSoundId;
} BtSound;

/* False without a ROM or for ids outside the sound effect bank. */
LIBBT_API bool bt_get_sound(int32_t soundId, BtSound* outSound);

/*
 * One key of the game's music instrument that MIDI program names (the banjo is 44, the kazoo 49), as its music
 * plays it: pitchRatio sounds the key with the instrument's detune at sampleRate. Decodes the instrument the first
 * time, so call it where the player steps. False without a ROM or when the instrument has no sound for the key.
 */
LIBBT_API bool bt_get_instrument_note(int32_t program, int32_t key, int32_t velocity, BtSound* outSound);

/*
 * BtTriangle.material is the game's floor material: (material & 0x1F00) picks the footstep and landing
 * sounds, from 0x100 (plain ground) to 0x1100. Floors of material 0 are silent underfoot, as in the game.
 */

/*
 * Any model asset in its rest pose (effect models, props), in the same layout as bt_banjo_get_mesh with
 * an identity transform at scale 1. False without a ROM or when modelId is not a model.
 */
LIBBT_API bool bt_get_model_mesh(int32_t modelId, BtMesh* outMesh);
/*
 * A model posed by an animation, without a player: portraits of forms the player does not wear. progress runs 0..1
 * over the animation's frames, wrapping. Banjo-Kazooie models (BT_BK_MODEL_BASE ids) take Banjo-Kazooie animation
 * asset ids.
 */
typedef struct BtModelPortrait {
    int32_t modelId;
    int32_t animationId;
    float progress;
    /* The pair's models: Kazooie out of the backpack, as bt_banjo_set_pose_kazooie_out shows her. */
    bool isKazooieOut;
    /*
     * 0, or the colour palette asset the game tints a white model with (func_80093070): the Breegull Blaster's
     * hands 0x982 wear 0xC3A, its third-person 0x983 wears 0xC3E.
     */
    int32_t paletteId;
    /* The pair's models without the backpack Banjo wears, as his pack moves hide it to draw their own. */
    bool isBackpackHidden;
    /* Not NULL: the parts a player shows (bt_banjo_get_model_parts) instead of the idle look and the two flags above. */
    const struct BtModelParts* parts;
    /* With boneCount above 0, the bones bt_banjo_play_bone_pose takes, worn instead of the animation. */
    const struct BtBoneTransform* bones;
    uint32_t boneCount;
} BtModelPortrait;

/* Which of its parts a player's model shows (BaUnknown138: eyelids, Kazooie, wings, backpack, staff). */
typedef struct BtModelParts {
    float eyelids[2];
    uint8_t shown[12];
} BtModelParts;

/*
 * In bt_get_model_mesh's layout. Player models show their idle look (eyes open, Kazooie folded in the backpack unless
 * isKazooieOut, Mumbo holding his staff). False without the ROM, or when the animation is missing or does not fit.
 */
LIBBT_API bool bt_get_posed_model_mesh(const BtModelPortrait* portrait, BtMesh* outMesh);

/*
 * Turns the player into one of the game's transformations (TRANSFORM_* of decomp/include/transformations.h:
 * 1 the pair, 2 snowball, 6 bee, 7 washing machine, 8 Stony, 0xC submarine, 0xD Mumbo, 0xE Golden Goliath,
 * 0xF detonator, 0x10 van, 0x11 clockwork, 0x12/0x13 small and large T-Rex), as Humba's wigwam does
 * without its cutscene: the transformation's model, moves and idle state. False for unknown ids.
 */
LIBBT_API bool bt_banjo_set_transformation(BtBanjo* banjo, int32_t transformation);

/*
 * Steps a particle taken from bt_take_particles the way the game's emitters do: the delay, age, velocity,
 * acceleration, drag, spin and bounces off the static collision. False once the particle has ended
 * (lifetime over, last bounce, or floorHeight / ceilingHeight crossed as its flags ask).
 */
LIBBT_API bool bt_advance_particle(BtParticle* particle, float deltaSeconds);
/* The particle's scale per axis now: its start-to-end scale with the pulse applied. */
LIBBT_API void bt_get_particle_scale(const BtParticle* particle, float outScale[3]);

/*
 * Claw Clamber Boots trails, the game's footprint splines: the player wearing the boots who walks onto
 * points[0] climbs along the points, up walls and ceilings, to the last one (at most
 * BT_CLAMBER_PATH_MAX_POINTS, at least 2). End the trail on the floor past the top edge, as Tooie's do; a
 * trail that ends climbing gets that point added from the static collision when a ledge is there. Returns
 * the path id, -1 when full or invalid. Paths stay until removed or cleared.
 */
#define BT_CLAMBER_PATH_MAX_POINTS 64
LIBBT_API int32_t bt_add_clamber_path(const float (*points)[3], uint32_t pointCount);
LIBBT_API void bt_remove_clamber_path(int32_t pathId);
LIBBT_API void bt_clear_clamber_paths(void);
/* True while the player climbs a clamber path. */
LIBBT_API bool bt_banjo_is_clambering(const BtBanjo* banjo);

/*
 * The air meter (the game's HUD gauge 1): bubbles drain while the player is under water and refill at
 * the surface; empty air drowns the player a honeycomb every few seconds until it surfaces. seconds and
 * maxSeconds are on the current drain's scale (the surface one refills in moments); bubbles are lit ones.
 */
typedef struct BtAirMeter {
    float seconds;
    float maxSeconds;
    uint32_t bubbles;
    uint32_t maxBubbles;
    bool isUnderwater;
    bool isDrowning;
} BtAirMeter;

LIBBT_API void bt_get_air(BtAirMeter* outAir);

/*
 * The knockback and hurt reaction away from sourcePosition, as an enemy hit plays it, without costing
 * health: for hosts that own the player's health and hurt the player from their own world. Does nothing while
 * bt_banjo_is_invulnerable.
 */
LIBBT_API void bt_banjo_hurt(BtBanjo* banjo, const float sourcePosition[3]);
/*
 * True while the player's state shrugs off an enemy's hit, as the game's message handlers do: Wonderwing, the
 * money van, the daddy T-Rex, the statue and Kazooie's talon torpedo. Hosts skip both the damage and the knockback.
 */
LIBBT_API bool bt_banjo_is_invulnerable(const BtBanjo* banjo);
/* Honeycombs, as BtPlayerState.health reports them. */
LIBBT_API void bt_banjo_set_health(BtBanjo* banjo, int32_t health);

/* The game's text fonts. BT_FONT_DIGITS draws 0-9 and ':'; any other character gets its spare glyph. */
typedef enum BtFont {
    BT_FONT_TEXT = 0,
    BT_FONT_DIGITS = 3
} BtFont;

/*
 * The character's glyph decoded to RGBA8 (the game tints it with the text colour), owned by libbt until
 * bt_unload_rom; widths are even, an odd glyph padded with a clear column. False without a ROM or when the
 * font has no glyph for it.
 */
LIBBT_API bool bt_get_font_glyph(BtFont font, char character, BtTexture* outGlyph);

/*
 * Kazooie's eggs (the game's egg actors) belong to libbt: bt_banjo_step fires them and bt_step_eggs, once
 * per game frame after the players stepped, moves them against the static collision, rolls their sprites,
 * trails their particles, plays their sounds, breaks, bounces, hatches and explodes them. Units are game
 * units. Hosts draw each egg as its sprite (spriteId, frame), scale * BT_SPRITE_UNITS across, faded by alpha,
 * and run their own hit test for what libbt cannot see (the host's actors): a hit egg goes to bt_egg_hit.
 * BtHostCallbacks.fireEgg still hears every egg fired.
 */
typedef enum BtEggPhase {
    /* Shot ahead or aimed in first person: straight on until it hits something or times out. */
    BT_EGG_PHASE_FLYING,
    /* Laid behind: it falls, bounces and pops after a few seconds; walking over it picks it back up. */
    BT_EGG_PHASE_BOUNCING,
    /* A proximity egg that came to rest, stuck to the floor or wall it hit. */
    BT_EGG_PHASE_LANDED,
    /* A proximity mine, faded: it explodes when a target (bt_set_egg_targets) comes near. */
    BT_EGG_PHASE_ARMED
} BtEggPhase;

typedef struct BtEgg {
    uint32_t id;
    BtEggType type;
    BtEggPhase phase;
    float position[3];
    /* Where it was a step ago: sweep hit tests from here, the game hits along the whole move. */
    float previousPosition[3];
    float velocity[3];
    /* (pitch, yaw, roll) in degrees; an egg stuck to a surface lies on it. */
    float rotation[3];
    float scale;
    int32_t spriteId;
    uint32_t frame;
    float alpha;
    float ageSeconds;
    /* The radius the game hits things with (suegg_entrypoint_9). */
    float hitRadius;
    /* Shots drawn as a model (bt_get_model_mesh) instead of the sprite: 0 for sprites; scale applies to it. */
    int32_t modelId;
} BtEgg;

/* A grenade, proximity or Clockwork Kazooie blast: hurts what is within radius, which grows to maxRadius. */
typedef struct BtExplosion {
    uint32_t id;
    BtEggType eggType;
    float position[3];
    float radius;
    float maxRadius;
    float ageSeconds;
} BtExplosion;

typedef enum BtEggEventType {
    BT_EGG_EVENT_FIRED,
    BT_EGG_EVENT_BOUNCED,
    /* The shell cracked: it hit a wall or a host target, or its time ran out. */
    BT_EGG_EVENT_SHATTERED,
    /* An explosion started (bt_get_explosions has it); radius is its full blast radius. */
    BT_EGG_EVENT_EXPLODED,
    /* The player picked the egg back up; its item count rose by one. */
    BT_EGG_EVENT_COLLECTED,
    /* A proximity egg became a mine; radius is its blast radius. */
    BT_EGG_EVENT_ARMED,
    /* A clockwork egg landed and Clockwork Kazooie hatched at position; see bt_banjo_get_partner. */
    BT_EGG_EVENT_HATCHED
} BtEggEventType;

typedef struct BtEggEvent {
    BtEggEventType type;
    /* The egg's id, or the explosion's for BT_EGG_EVENT_EXPLODED. */
    uint32_t eggId;
    BtEggType eggType;
    float position[3];
    float radius;
} BtEggEvent;

LIBBT_API void bt_step_eggs(float deltaSeconds);
LIBBT_API uint32_t bt_get_eggs(BtEgg* outEggs, uint32_t capacity);
LIBBT_API uint32_t bt_get_explosions(BtExplosion* outExplosions, uint32_t capacity);
/* Moves the egg events since the last call into out, oldest first; returns how many were written. */
LIBBT_API uint32_t bt_take_egg_events(BtEggEvent* outEvents, uint32_t capacity);
/*
 * The host's hit test found the egg on something: it breaks there as on a wall, a grenade or proximity egg
 * explodes and a clockwork egg hatches. False when no live egg has that id.
 */
LIBBT_API bool bt_egg_hit(uint32_t eggId);
/* What proximity mines watch for (the host's enemies), replaced on each call. */
LIBBT_API void bt_set_egg_targets(const float (*positions)[3], uint32_t count);
/* Removes every egg, explosion and pending egg event, as a scene change does. */
LIBBT_API void bt_clear_eggs(void);

/*
 * Clockwork Kazooie: a clockwork egg that lands hatches her as the firing player's partner
 * (bt_banjo_get_partner), who takes the controller (bt_banjo_is_controlled) while the player waits frozen.
 * The stick walks her, A jumps, B detonates her and her timer runs out after 20 seconds; then the controller
 * goes back and the owner's next bt_banjo_step destroys her: fetch the partner after stepping the owner.
 */
/*
 * Puts the player on eggType as R would. Proximity eggs (the game's multiplayer weapon) join the cycle after
 * Clockwork Kazooie once selected; golden eggs switch to the game's golden-egg cheat, whose eggs never run
 * out, until another type is selected. False for unknown types.
 */
LIBBT_API bool bt_banjo_select_egg(BtBanjo* banjo, BtEggType eggType);
LIBBT_API bool bt_banjo_is_clockwork(const BtBanjo* banjo);
/* Seconds before Clockwork Kazooie bursts on her own, as her HUD counter shows them. */
LIBBT_API float bt_banjo_get_clockwork_seconds(const BtBanjo* banjo);

/*
 * Banjo-Tooie's HUD, as the game lays it out: counters slide in from the screen edge when they change, open a
 * bar with their count and leave after two seconds (eggs, feathers, the honeycomb meter, the air bubbles,
 * Clockwork Kazooie's timer...). Coordinates are the game's 304x228 framebuffer pixels.
 */
#define BT_HUD_SCREEN_WIDTH 304
#define BT_HUD_SCREEN_HEIGHT 228

typedef enum BtHudImageKind {
    /* bt_get_sprite(assetId, index) */
    BT_HUD_IMAGE_SPRITE,
    /* bt_get_font_glyph((BtFont)assetId, (char)index) */
    BT_HUD_IMAGE_GLYPH,
    /* bt_get_model_texture(assetId, index): the counter bar's background */
    BT_HUD_IMAGE_MODEL_TEXTURE
} BtHudImageKind;

/* The screen edge the counter belongs to, for hosts wider than 4:3. */
typedef enum BtHudAnchor {
    BT_HUD_ANCHOR_LEFT,
    BT_HUD_ANCHOR_CENTER,
    BT_HUD_ANCHOR_RIGHT
} BtHudAnchor;

/*
 * One textured rectangle: texelRect (left, top, right, bottom, in texels; reversed edges mirror) of the image
 * stretched over size, centred on center, then turned clockwise by rotation degrees about its centre and
 * multiplied by color. Draw them in order.
 */
typedef struct BtHudDraw {
    BtHudImageKind imageKind;
    int32_t assetId;
    uint32_t index;
    float texelRect[4];
    float center[2];
    float size[2];
    float rotation;
    uint8_t color[4];
    BtHudAnchor anchor;
} BtHudDraw;

/* health and maxHealth in honeycombs: the host's, which the honeycomb meter shows instead of the player's. */
typedef struct BtHudInput {
    float deltaSeconds;
    int32_t health;
    int32_t maxHealth;
    /* A cutscene or textbox: the game puts its counters away meanwhile. */
    bool isBusy;
    /* The host's health changed by less than a honeycomb: the meter still comes out, as any change shows it. */
    bool hasHealthChanged;
} BtHudInput;

/* Once per game frame after the players stepped; then bt_hud_get_draws has the frame's HUD. */
LIBBT_API void bt_hud_step(const BtHudInput* input);
/* Copies up to capacity draws and returns how many; NULL returns the count. */
LIBBT_API uint32_t bt_hud_get_draws(BtHudDraw* outDraws, uint32_t capacity);
/* Puts every counter away at once, as a new map does. */
LIBBT_API void bt_hud_reset(void);

/*
 * Humba Wumba's transformation as her wigwam plays it: the player freezes, sparkles swirl up around it, the
 * model changes in a flash and the new form's idle starts (about 6 seconds, the game's bsdronexform). The
 * transformation ids are bt_banjo_set_transformation's; 1 turns the player back into the pair. False when
 * the id is unknown or the player's current move cannot take the message (a cutscene state, a knockback).
 */
LIBBT_API bool bt_banjo_transform(BtBanjo* banjo, int32_t transformation);
/* True from bt_banjo_transform until the new form's idle starts (each form plays the sequence in its own state). */
LIBBT_API bool bt_banjo_is_transforming(const BtBanjo* banjo);

/*
 * The Breegull Blaster: the pair takes Kazooie out like a gun and walks in first person (the game's bsfirstp,
 * transformation 9); Z fires the selected egg, B lunges with the beak bayonet and R cycles the eggs. The view
 * reports first person while it lasts. Entering needs the pair standing on the ground; leaving puts Kazooie away.
 */
typedef enum BtBlasterControls {
    /* Stick up/down walks, stick left/right turns, C-left/C-right strafe, C-up/C-down look up and down. */
    BT_BLASTER_CONTROLS_STICK,
    /* C-up/C-down walk, C-left/C-right strafe, the stick turns and looks up and down. */
    BT_BLASTER_CONTROLS_C_BUTTONS
} BtBlasterControls;

LIBBT_API bool bt_banjo_enter_breegull_blaster(BtBanjo* banjo);
/* isInstant drops the pair back into its idle at once, for hosts that must end it now (a cutscene, a hit). */
LIBBT_API bool bt_banjo_leave_breegull_blaster(BtBanjo* banjo, bool isInstant);
/* True from entering until Kazooie is put away. */
LIBBT_API bool bt_banjo_is_breegull_blaster(const BtBanjo* banjo);
/* Applies to the blaster now running: call it each step, as the game resets the scheme on entering. */
LIBBT_API void bt_banjo_set_blaster_controls(BtBanjo* banjo, BtBlasterControls controls);

/* The game draws the hands with a camera of their own at the eyes, narrower than the world's. */
#define BT_BLASTER_HANDS_FIELD_OF_VIEW 40.0f
#define BT_BLASTER_HANDS_NEAR 1.0f
#define BT_BLASTER_HANDS_FAR 1000.0f

/* Banjo's hands holding Kazooie, placed in that camera's space (it looks down -z with +y up). */
typedef struct BtBlasterHands {
    float position[3];
    float tiltDegrees;
    float scale;
    /* The animation Kazooie plays now, 0 without one. */
    int32_t animationId;
    float animationProgress;
} BtBlasterHands;

/* False while the hands are out of view: outside the blaster, or while it is being taken out or put away. */
LIBBT_API bool bt_banjo_get_blaster_hands(const BtBanjo* banjo, BtBlasterHands* outHands);
/* The hands' mesh in their current pose, in bt_get_model_mesh's layout. False without a ROM or out of view. */
LIBBT_API bool bt_banjo_get_blaster_hands_mesh(const BtBanjo* banjo, BtMesh* outMesh);

/*
 * Dragon Kazooie (the game's save flag 0x3EC, which Humba sets in Isle o' Hags): Kazooie wears her dragon
 * model in the pair and alone, B breathes fire instead of pecking or wing-whacking, and fire eggs never run out.
 */
LIBBT_API void bt_set_dragon_kazooie(bool isDragon);
LIBBT_API bool bt_is_dragon_kazooie(void);

/*
 * The game's hit types: what the player's moves do to whatever they touch, as its actors read them
 * (func_8008EF3C). Values from BT_HIT_SONAR on are libbt's own, for effects the game gives its actors another way.
 */
typedef enum BtHitType {
    BT_HIT_NONE = 0,
    BT_HIT_BEAK_BUSTER = 0x1,
    /* Beak barge and Stony's kick. */
    BT_HIT_BARGE = 0x2,
    BT_HIT_BEAK_BOMB = 0x3,
    BT_HIT_PECK = 0x4,
    BT_HIT_RAT_A_TAT_RAP = 0x5,
    BT_HIT_WONDERWING = 0x6,
    BT_HIT_LIGHT_PECK = 0x8,
    BT_HIT_SNOWBALL = 0x9,
    BT_HIT_FALLING = 0xA,
    BT_HIT_BILL_DRILL = 0xB,
    BT_HIT_PACK_WHACK = 0xC,
    BT_HIT_BREEGULL_BASH = 0xD,
    BT_HIT_GOLIATH_KICK = 0xE,
    BT_HIT_MUMBO_WAND = 0xF,
    BT_HIT_GOLIATH_STOMP = 0x10,
    BT_HIT_DETONATOR = 0x11,
    /* The van is always this: it runs things over and nothing hurts it. */
    BT_HIT_VAN = 0x12,
    /* The Taxi Pack landing on what it scoops up. */
    BT_HIT_TAXI_PACK = 0x13,
    /* Kazooie boosting as the torpedo: she is the waiting Banjo's partner (bt_banjo_get_partner). */
    BT_HIT_TALON_TORPEDO = 0x14,
    BT_HIT_WING_WHACK = 0x15,
    BT_HIT_DADDY_T_REX = 0x17,
    BT_HIT_BABY_T_REX = 0x18,
    BT_HIT_FLAME = 0x19,
    /* The submarine's sonar ring, growing out from it over three seconds. */
    BT_HIT_SONAR = 0x40,
    /* A T-Rex roar: what hears it within radius cowers. */
    BT_HIT_ROAR = 0x41,
    /* Banjo-Kazooie's crocodile snapping its jaws (BS_6E_CROC_BITE, HITBOX_9_CROC_BITE). */
    BT_HIT_CROC_BITE = 0x42
} BtHitType;

/* hitType BT_HIT_NONE: a body sphere that touches without hurting. */
typedef struct BtHitSphere {
    int32_t hitType;
    float position[3];
    float radius;
} BtHitSphere;

/*
 * Where the player can touch the world this frame: its body spheres (the game's three player spheres, which
 * every transformation sizes for itself; their hit type is the move's), then the areas its moves swung during
 * the last step (Dragon Kazooie's flames, Mumbo's wand zap), the sonar ring and a roar. Shots ride the eggs
 * (bt_get_eggs). Returns how many were written.
 */
#define BT_HIT_SPHERE_CAPACITY 16
LIBBT_API uint32_t bt_banjo_get_hit_spheres(const BtBanjo* banjo, BtHitSphere* outSpheres, uint32_t capacity);

/*
 * Poses the player with any animation asset (type 6) at progress 0..1 (its first to last frame) instead of the
 * moveset's pose, for a host that moves the player itself (cutscenes): bt_banjo_get_pose, bt_banjo_get_mesh,
 * bt_banjo_get_model_transform and bt_banjo_get_model_point then show it on the current model, upright and facing
 * the player's yaw, until the next bt_banjo_step. The animation must fit the current model's skeleton. False
 * without a ROM or when animationId is not an animation.
 */
LIBBT_API bool bt_banjo_play_pose(BtBanjo* banjo, int32_t animationId, float progress, bool isLooping);
/* Frames from an animation's first to its last; 0 without a ROM or when animationId is not an animation. */
LIBBT_API uint32_t bt_get_animation_frame_count(int32_t animationId);
/*
 * Where the current model's geo pins one of its points (ids are per model: hands, feet, beak...) in the pose last
 * stepped or played, in world units. False without a ROM or when the model has no such point.
 */
LIBBT_API bool bt_banjo_get_model_point(const BtBanjo* banjo, int32_t pointId, float outPosition[3]);

/*
 * Makes the player one character at once, as if split up already: Banjo or Kazooie alone (no other half exists,
 * bt_is_split_up is true) with that half's moves, model and HUD portrait, or the pair again. Kazooie wears her dragon
 * model alone too while bt_is_dragon_kazooie. False for BT_CHARACTER_TRANSFORMED or while the player has a partner.
 */
LIBBT_API bool bt_banjo_set_character(BtBanjo* banjo, BtCharacter character);

/*
 * Something the player can climb, as the game's trees, poles and ladders declare themselves: a vertical line from
 * bottom up to topHeight that the player hangs radius away from. On a pole the stick turns the player around it;
 * isFacingFixed keeps the player on the side facingYaw points to (a ladder or a climbable wall, facingYaw its
 * outward normal). canExitTop jumps the player off forward at the top; otherwise the climb stops there. soundSet
 * picks the game's climbing sounds, 1 to 3.
 */
typedef struct BtClimbable {
    float bottom[3];
    float topHeight;
    float radius;
    float facingYaw;
    bool isFacingFixed;
    bool canExitTop;
    int32_t soundSet;
} BtClimbable;

/*
 * Declares a climbable the player touches this frame, every frame while it does, as the game's props do: a player
 * off the ground grabs it and climbs with the stick, A jumps off, and the climb ends at the first step without a
 * declaration. False when the climbable is invalid.
 */
LIBBT_API bool bt_banjo_touch_climbable(BtBanjo* banjo, const BtClimbable* climbable);
/* True while the player hangs on or climbs a climbable. */
LIBBT_API bool bt_banjo_is_climbing(const BtBanjo* banjo);

/*
 * Music the player's moves start, as the game's numbered tracks: Wonderwing's tune is track 0xD, for one. A play
 * lasts until its stop; a fade moves the track's volume to volume (0..1, the game's 0..0x7FFF) over fadeSeconds.
 */
typedef enum BtMusicEventType {
    BT_MUSIC_EVENT_PLAY,
    BT_MUSIC_EVENT_STOP,
    BT_MUSIC_EVENT_FADE
} BtMusicEventType;

typedef struct BtMusicEvent {
    BtMusicEventType type;
    int32_t trackId;
    float volume;
    float fadeSeconds;
} BtMusicEvent;

/* Moves the music events since the last call into out, oldest first; returns how many were written. */
LIBBT_API uint32_t bt_take_music_events(BtMusicEvent* outEvents, uint32_t capacity);

/*
 * A track of the game's music played from the ROM: its sequence on the game's instruments, at the game's volume
 * for the track. Create it on the thread that steps the player; render and then destroy it on any one thread.
 */
typedef struct BtMusic BtMusic;

/* NULL without a ROM or for a track the game does not have. */
LIBBT_API BtMusic* bt_music_create(int32_t trackId);
/*
 * Adds the next frameCount stereo frames at sampleRate to interleaved left/right samples in the 16-bit range,
 * scaled by volume. False once the track has ended; looping tracks never end.
 */
LIBBT_API bool bt_music_render(BtMusic* music, float* stereoFrames, uint32_t frameCount, uint32_t sampleRate,
                               float volume);
LIBBT_API void bt_music_destroy(BtMusic* music);

/*
 * Banjo's backpack where the game draws it as a model of its own (Sack Pack, Shack Pack, Snooze Pack, Taxi Pack,
 * the pack whack's swing, Breegull Bash), skinned to the player's pose. Place it with outMesh->transform, as the
 * player's mesh. False while no backpack model shows.
 */
LIBBT_API bool bt_banjo_get_backpack_mesh(const BtBanjo* banjo, BtMesh* outMesh);

/*
 * What a copy of the player drawn elsewhere (a network peer) needs besides bt_banjo_get_state and the mesh transform:
 * the parts shown, and the animation of the backpack that draws apart. False when there is none to show.
 */
LIBBT_API bool bt_banjo_get_model_parts(const BtBanjo* banjo, BtModelParts* outParts);
LIBBT_API bool bt_banjo_get_backpack_animation(const BtBanjo* banjo, int32_t* outAnimationId, float* outProgress);

/*
 * Sizes the player for a host whose passages are smaller than Tooie's: the collision body (height and radius), the
 * model about its feet, its points and its hit spheres scale by scale (1, the default, is the game's own size).
 * Speeds and jump heights stay the game's.
 */
LIBBT_API void bt_banjo_set_body_scale(BtBanjo* banjo, float scale);

/* The footwear the player has on now (the shoes' timer has not run out); false barefoot. */
LIBBT_API bool bt_banjo_get_footwear(const BtBanjo* banjo, BtPickup* outPickup);

/*
 * One bone of a pose the host builds itself, as an animation's channels give it: rotation is a unit quaternion
 * (x, y, z, w) from the parent bone's frame, scale per axis, and translation moves the bone's pivot by
 * translation * BtPose.skeletonScale in the parent's frame.
 */
typedef struct BtBoneTransform {
    int32_t boneId;
    float rotation[4];
    float scale[3];
    float translation[3];
} BtBoneTransform;

/*
 * Like bt_banjo_play_pose with bones the host computes (a clip of another game retargeted onto the current model):
 * bones missing from bones keep the rest pose. False without a ROM or for a bone id the game's lists cannot hold.
 */
LIBBT_API bool bt_banjo_play_bone_pose(BtBanjo* banjo, const BtBoneTransform* bones, uint32_t count);

/*
 * While the host poses the pair, shows Kazooie out of the backpack with both wings, as her own moves do (the pose
 * decides where she is), or keeps her hidden in it whatever the player was doing. Without a call she shows as the last
 * step left her. Ends with the next bt_banjo_step.
 */
LIBBT_API void bt_banjo_set_pose_kazooie_out(BtBanjo* banjo, bool isOut);

/*
 * How far shut each eyelid of the player's model is, 0 open to 1 closed (Mumbo's mask has none). They stay so
 * until the next call or a change of model; libbt runs no blinking of its own.
 */
LIBBT_API void bt_banjo_set_eyelids(BtBanjo* banjo, float left, float right);

/*
 * Banjo-Kazooie's transformations, which Banjo-Tooie lacks: Mumbo's termite, pumpkin, walrus and crocodile with their
 * own moves, models, animations and sounds, run by the Banjo-Kazooie decomp's player code on libbt's collision. They
 * take bt_banjo_set_transformation and bt_banjo_transform ids like Humba's and need a Banjo-Kazooie (USA 1.0) ROM
 * (bt_load_bk_rom); one player at a time can wear one. While it does, BtPlayerState.stateId is BT_BK_STATE_BASE plus
 * the BK decomp's bs_e state and animationId is the BK animation asset; bt_banjo_get_mesh draws the BK model (modelId
 * BT_BK_MODEL_BASE plus its asset id, textures through bt_get_model_texture) and sounds come from Banjo-Kazooie's bank
 * (soundId BT_BK_SOUND_BASE plus its sfx id, decoded by bt_get_sound). bt_banjo_play_pose, draw calls, model points
 * and the backpack have nothing to show for them.
 */
#define BT_TRANSFORM_BK_TERMITE 0x102
#define BT_TRANSFORM_BK_PUMPKIN 0x103
#define BT_TRANSFORM_BK_WALRUS 0x104
#define BT_TRANSFORM_BK_CROCODILE 0x105
#define BT_BK_STATE_BASE 0x1000
#define BT_BK_MODEL_BASE 0x10000
#define BT_BK_SOUND_BASE 0x10000

/* Copies the ROM in any dump byte order. False when it is not Banjo-Kazooie (USA 1.0). */
LIBBT_API bool bt_load_bk_rom(const void* romBytes, size_t size);
LIBBT_API void bt_unload_bk_rom(void);
LIBBT_API bool bt_is_bk_rom_loaded(void);
/* Whether bt_banjo_set_transformation can take the id now: the Banjo-Kazooie ones need bt_load_bk_rom. */
LIBBT_API bool bt_is_transformation_available(int32_t transformation);

/*
 * With BT_SURFACE_WATER: water as cold as Freezeezy Peak's. Wading or swimming at its surface (not diving) costs a
 * honeycomb at once and another every 4 seconds, with the hurt reaction; Banjo-Kazooie's walrus swims in it unharmed.
 */
#define BT_SURFACE_ICY_WATER 0x0010

/*
 * Banjo-Kazooie's walrus sled, as Freezeezy Peak's race seats it: true puts the walrus on the sled (faster, A jumps,
 * stateId BT_BK_STATE_BASE + 0x7D/0x7E), false steps it off. False when the player is not the walrus.
 */
LIBBT_API bool bt_banjo_set_walrus_sled(BtBanjo* banjo, bool isOnSled);

/*
 * Adds delta to item's count as a pickup does (the game's inventory_addValue): the item's HUD counter comes out with
 * the new count, unlike bt_set_item_count. The count never drops below 0.
 */
LIBBT_API void bt_add_item_count(BtItem item, int32_t delta);

/* The game's double air (save flag 0x1BF): the air meter holds 10 bubbles instead of 6, 100 seconds under water. */
LIBBT_API void bt_set_double_air(bool hasDoubleAir);
LIBBT_API bool bt_has_double_air(void);

/*
 * Mumbo's spell on one of his pads, as the pad starts it: an idle Mumbo raises his wand and loops the casting clip
 * with its tune (track 0x60) until bt_banjo_end_spell, then lowers it and stands again. False unless the player is
 * Mumbo standing idle. The host plays the spell's work (what the pad conjures) while bt_banjo_is_casting.
 */
LIBBT_API bool bt_banjo_cast_spell(BtBanjo* banjo);
LIBBT_API void bt_banjo_end_spell(BtBanjo* banjo);
LIBBT_API bool bt_banjo_is_casting(const BtBanjo* banjo);

/*
 * Standing on a Shock Spring pad the host draws itself, called before each step the player touches it: holding A
 * there jumps into the shock spring, as BT_SURFACE_SHOCK_SPRING_PAD's floors do. Ignored in the air and by
 * characters without the move (Banjo alone, the transformations).
 */
LIBBT_API void bt_banjo_touch_shock_spring_pad(BtBanjo* banjo);

/*
 * Banjo alone's Taxi Pack. While bt_banjo_is_taxi_scooping the pack sweeps the ground ahead of him; a host that finds
 * something there says so with bt_banjo_load_taxi and hides it once bt_banjo_get_taxi_lift ends. The pack then stays
 * loaded, through other states and moves, until Banjo tips it out (Z + C-left, then B) or a hit in the open pack drops
 * it: bt_take_taxi_release gives the place once. bt_banjo_empty_taxi forgets a passenger that no longer exists.
 */
typedef struct BtTaxiLift {
    float packPosition[3];
    /* How far the passenger has moved from where it stood into the pack, 0 to 1, and its size on the way. */
    float toPack;
    float scale;
} BtTaxiLift;

typedef struct BtTaxiRelease {
    float position[3];
    float yaw;
    bool isTipped;
} BtTaxiRelease;

LIBBT_API bool bt_banjo_is_taxi_scooping(const BtBanjo* banjo);
LIBBT_API bool bt_banjo_load_taxi(BtBanjo* banjo);
LIBBT_API bool bt_banjo_is_taxi_loaded(const BtBanjo* banjo);
LIBBT_API void bt_banjo_empty_taxi(BtBanjo* banjo);
LIBBT_API bool bt_banjo_get_taxi_lift(const BtBanjo* banjo, BtTaxiLift* outLift);
LIBBT_API bool bt_take_taxi_release(BtTaxiRelease* outRelease);

#ifdef __cplusplus
}
#endif

#endif
