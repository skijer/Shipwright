#ifndef LIB_SM64_H
#define LIB_SM64_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// Built into the mod that uses it, so nothing is exported.
#define SM64_LIB_FN

#ifdef __cplusplus
extern "C" {
#endif

// Custom action IDs added by this fork (Odyssey moveset). The host drives them
// with sm64_set_mario_action() and detects them via SM64MarioState.action.
// Values mirror the ACT_* definitions in src/decomp/include/sm64.h.
#define SM64_ACT_CAP_THROW 0x8000058A
#define SM64_ACT_ROLL 0x00808441
#define SM64_ACT_CAP_BOUNCE 0x03000884
#define SM64_ACT_SPIN_AIR 0x010008BF
#define SM64_ACT_SPIN_GROUND 0x0000058B

// Values of src/decomp/include/sm64.h and mario_animation_ids.h the host reads.
// The blue given to the red of his cap, which is otherwise the red of his shirt.
#define SM64_CAP_RED_MARK 0.004f
#define SM64_MARIO_VANISH_CAP 0x00000002
#define SM64_MARIO_METAL_CAP 0x00000004
#define SM64_MARIO_WING_CAP 0x00000008
#define SM64_MARIO_CAP_ON_HEAD 0x00000010
#define SM64_ACT_FLAG_AIR (1 << 11)
#define SM64_ACT_FLAG_SWIMMING (1 << 13)
#define SM64_ACT_FLAG_RIDING_SHELL (1 << 16)
#define SM64_ACT_FLAG_INVULNERABLE (1 << 17)
#define SM64_ACT_FLAG_ATTACKING (1 << 23)
#define SM64_ACT_GROUND_POUND 0x008008A9
#define SM64_ACT_GROUND_POUND_LAND 0x0080023C
#define SM64_ACT_PUNCHING 0x00800380
#define SM64_ACT_JUMP_KICK 0x018008AC
#define SM64_ACT_TRIPLE_JUMP 0x01000882
#define SM64_ACT_WATER_PUNCH 0x300024E1
#define SM64_ACT_FREEFALL 0x0100088C
#define SM64_ACT_WALKING 0x04000440
#define SM64_ACT_BURNING_GROUND 0x00020449
#define SM64_ACT_BURNING_JUMP 0x010208B4
#define SM64_ACT_BURNING_FALL 0x010208B5
#define SM64_ACT_LAVA_BOOST 0x010208B7
#define SM64_ACT_THROWN_FORWARD 0x010208BD
#define SM64_ACT_THROWN_BACKWARD 0x010208BE
#define SM64_ACT_RIDING_SHELL_GROUND 0x20810446
#define SM64_ACT_RIDING_SHELL_FALL 0x0081089B
#define SM64_ACT_WATER_IDLE 0x380022C0
#define SM64_ACT_WATER_SHELL_SWIMMING 0x300024D6
#define SM64_ACT_WATER_JUMP 0x01000889
#define SM64_ACT_WALKING 0x04000440
#define SM64_ACT_DIVE 0x0188088A
#define SM64_DIVE_SPEED 48.0f
#define SM64_TICKS_PER_SECOND 30.0f
#define SM64_ANIM_WALKING 0x48
#define SM64_MARIO_MAX_HEALTH 0x880

struct SM64Surface {
    int16_t type;
    int16_t force;
    uint16_t terrain;
    int32_t vertices[3][3];
};

struct SM64MarioInputs {
    float camLookX, camLookZ;
    float stickX, stickY;
    uint8_t buttonA, buttonB, buttonZ;
};

struct SM64ObjectTransform {
    float position[3];
    float eulerRotation[3];
};

struct SM64SurfaceObject {
    struct SM64ObjectTransform transform;
    uint32_t surfaceCount;
    struct SM64Surface* surfaces;
};

struct SM64MarioState {
    float position[3];
    float velocity[3];
    float faceAngle;
    float forwardVelocity;
    int16_t health;
    uint32_t action;
    int32_t animID;
    int16_t animFrame;
    uint32_t flags;
    uint32_t particleFlags;
    int16_t invincTimer;
};

struct SM64MarioGeometryBuffers {
    float* position;
    float* normal;
    float* color;
    float* uv;
    uint16_t numTrianglesUsed;
};

struct SM64WallCollisionData {
    /*0x00*/ float x, y, z;
    /*0x0C*/ float offsetY;
    /*0x10*/ float radius;
    /*0x14*/ int16_t unk14;
    /*0x16*/ int16_t numWalls;
    /*0x18*/ struct SM64SurfaceCollisionData* walls[4];
};

struct SM64FloorCollisionData {
    float unused[4]; // possibly position data?
    float normalX;
    float normalY;
    float normalZ;
    float originOffset;
};

struct SM64SurfaceObjectTransform {
    float aPosX, aPosY, aPosZ;
    float aVelX, aVelY, aVelZ;

    int16_t aFaceAnglePitch;
    int16_t aFaceAngleYaw;
    int16_t aFaceAngleRoll;

    int16_t aAngleVelPitch;
    int16_t aAngleVelYaw;
    int16_t aAngleVelRoll;
};

struct SM64SurfaceCollisionData {
    int16_t type;
    int16_t force;
    int8_t flags;
    int8_t room;
    int32_t lowerY;     // libsm64: 32 bit
    int32_t upperY;     // libsm64: 32 bit
    int32_t vertex1[3]; // libsm64: 32 bit
    int32_t vertex2[3]; // libsm64: 32 bit
    int32_t vertex3[3]; // libsm64: 32 bit
    struct {
        float x;
        float y;
        float z;
    } normal;
    float originOffset;

    uint8_t isValid;                              // libsm64: added field
    struct SM64SurfaceObjectTransform* transform; // libsm64: added field
    uint16_t terrain;                             // libsm64: added field
};

enum {
    SM64_TEXTURE_WIDTH = 64 * 15,
    SM64_TEXTURE_HEIGHT = 64,
    SM64_GEO_MAX_TRIANGLES = 1024,
};

typedef void (*SM64DebugPrintFunctionPtr)(const char*);
extern SM64_LIB_FN void sm64_register_debug_print_function(SM64DebugPrintFunctionPtr debugPrintFunction);

typedef void (*SM64PlaySoundFunctionPtr)(uint32_t soundBits, float* pos);
extern SM64_LIB_FN void sm64_register_play_sound_function(SM64PlaySoundFunctionPtr playSoundFunction);

extern SM64_LIB_FN void sm64_global_init(const uint8_t* rom, uint8_t* outTexture);
extern SM64_LIB_FN void sm64_global_terminate(void);

extern SM64_LIB_FN void sm64_audio_init(const uint8_t* rom);
extern SM64_LIB_FN uint32_t sm64_audio_tick(uint32_t numQueuedSamples, uint32_t numDesiredSamples,
                                            int16_t* audio_buffer);

extern SM64_LIB_FN void sm64_static_surfaces_load(const struct SM64Surface* surfaceArray, uint32_t numSurfaces);

extern SM64_LIB_FN int32_t sm64_mario_create(float x, float y, float z);
// Render-only puppet create (no floor/surface requirement) — see libsm64.c. Pair
// with sm64_mario_tick_puppet to render a remote player's Mario.
extern SM64_LIB_FN int32_t sm64_mario_create_puppet(float x, float y, float z);
extern SM64_LIB_FN void sm64_mario_tick(int32_t marioId, const struct SM64MarioInputs* inputs,
                                        struct SM64MarioState* outState, struct SM64MarioGeometryBuffers* outBuffers);
// Geometry-only puppet tick (no physics/action) — see libsm64.c. Used to render
// a remote player's Mario from network-synced position/angle/animation.
extern SM64_LIB_FN void sm64_mario_tick_puppet(int32_t marioId, struct SM64MarioGeometryBuffers* outBuffers);
extern SM64_LIB_FN void sm64_mario_delete(int32_t marioId);

// World transform of Mario's right hand at his last tick, in libsm64 units: where held props go.
extern SM64_LIB_FN void sm64_mario_get_hand_transform(int32_t marioId, float outTransform[4][4]);
// The same for his head joint: x up, y ahead.
extern SM64_LIB_FN void sm64_mario_get_head_transform(int32_t marioId, float outTransform[4][4]);
// His body's pitch, yaw and roll as drawn, in SM64 angles: swimming, the way he heads.
extern SM64_LIB_FN void sm64_mario_get_shown_angles(int32_t marioId, int16_t outAngles[3]);
extern SM64_LIB_FN void sm64_mario_get_torso_transform(int32_t marioId, float outTransform[4][4]);
extern SM64_LIB_FN void sm64_set_mario_action(int32_t marioId, uint32_t action);
extern SM64_LIB_FN void sm64_set_mario_action_arg(int32_t marioId, uint32_t action, uint32_t actionArg);

// libsm64 extension: install a sentinel Object as Mario's usedObj so the
// pickup / hold / throw action handlers run without crashing on a NULL
// heldObj deref. Call once after sm64_mario_create — usedObj stays valid
// across throws, so a single call is enough. Pair with set_mario_action
// (ACT_PICKING_UP / ACT_THROWING) for proper Mario animations.
extern SM64_LIB_FN void sm64_mario_grab_dummy(int32_t marioId);
extern SM64_LIB_FN void sm64_mario_release_dummy(int32_t marioId);
extern SM64_LIB_FN void sm64_set_mario_animation(int32_t marioId, int32_t animID);
extern SM64_LIB_FN void sm64_set_mario_anim_frame(int32_t marioId, int16_t animFrame);
// Read by the puppet tick only: a physics tick resets them every frame.
extern SM64_LIB_FN void sm64_set_mario_eye_state(int32_t marioId, int8_t eyeState);
extern SM64_LIB_FN void sm64_set_mario_hand_state(int32_t marioId, int8_t handState);
extern SM64_LIB_FN int16_t sm64_get_animation_frame_count(int32_t animID);
extern SM64_LIB_FN void sm64_set_mario_state(int32_t marioId, uint32_t flags);
extern SM64_LIB_FN void sm64_set_mario_position(int32_t marioId, float x, float y, float z);
extern SM64_LIB_FN void sm64_set_mario_angle(int32_t marioId, float x, float y, float z);
extern SM64_LIB_FN void sm64_set_mario_faceangle(int32_t marioId, float y);
extern SM64_LIB_FN void sm64_set_mario_velocity(int32_t marioId, float x, float y, float z);
extern SM64_LIB_FN void sm64_set_mario_forward_velocity(int32_t marioId, float vel);
extern SM64_LIB_FN void sm64_set_mario_invincibility(int32_t marioId, int16_t timer);
extern SM64_LIB_FN void sm64_set_mario_water_level(int32_t marioId, signed int level);
extern SM64_LIB_FN void sm64_set_mario_gas_level(int32_t marioId, signed int level);
extern SM64_LIB_FN void sm64_set_mario_health(int32_t marioId, uint16_t health);
extern SM64_LIB_FN void sm64_mario_take_damage(int32_t marioId, uint32_t damage, uint32_t subtype, float x, float y,
                                               float z);
// Sets him running in flames, as touching fire does.
extern SM64_LIB_FN void sm64_mario_catch_fire(int32_t marioId);
// The damage SM64 has yet to take from him, four per segment; taken over, it costs him nothing there.
extern SM64_LIB_FN int32_t sm64_mario_take_hurt_counter(int32_t marioId);
extern SM64_LIB_FN uint32_t sm64_get_mario_action(int32_t marioId);
extern SM64_LIB_FN void sm64_mario_heal(int32_t marioId, uint8_t healCounter);
extern SM64_LIB_FN void sm64_mario_kill(int32_t marioId);
extern SM64_LIB_FN void sm64_mario_interact_cap(int32_t marioId, uint32_t capFlag, uint16_t capTime, uint8_t playMusic);
// Lets the worn special cap run out on the next tick, its music with it.
extern SM64_LIB_FN void sm64_mario_end_cap(int32_t marioId);
extern SM64_LIB_FN void sm64_mario_extend_cap(int32_t marioId, uint16_t capTime);
extern SM64_LIB_FN bool sm64_mario_attack(int32_t marioId, float x, float y, float z, float hitboxHeight);

extern SM64_LIB_FN uint32_t sm64_surface_object_create(const struct SM64SurfaceObject* surfaceObject);
extern SM64_LIB_FN void sm64_surface_object_move(uint32_t objectId, const struct SM64ObjectTransform* transform);
extern SM64_LIB_FN void sm64_surface_object_delete(uint32_t objectId);

extern SM64_LIB_FN int32_t sm64_surface_find_wall_collision(float* xPtr, float* yPtr, float* zPtr, float offsetY,
                                                            float radius);
extern SM64_LIB_FN int32_t sm64_surface_find_wall_collisions(struct SM64WallCollisionData* colData);
extern SM64_LIB_FN float sm64_surface_find_ceil(float posX, float posY, float posZ,
                                                struct SM64SurfaceCollisionData** pceil);
extern SM64_LIB_FN float sm64_surface_find_floor_height_and_data(float xPos, float yPos, float zPos,
                                                                 struct SM64FloorCollisionData** floorGeo);
extern SM64_LIB_FN float sm64_surface_find_floor_height(float x, float y, float z);
extern SM64_LIB_FN float sm64_surface_find_floor(float xPos, float yPos, float zPos,
                                                 struct SM64SurfaceCollisionData** pfloor);
extern SM64_LIB_FN float sm64_surface_find_water_level(float x, float z);
extern SM64_LIB_FN float sm64_surface_find_poison_gas_level(float x, float z);

extern SM64_LIB_FN void sm64_seq_player_play_sequence(uint8_t player, uint8_t seqId, uint16_t arg2);
extern SM64_LIB_FN void sm64_play_music(uint8_t player, uint16_t seqArgs, uint16_t fadeTimer);
extern SM64_LIB_FN void sm64_stop_background_music(uint16_t seqId);
extern SM64_LIB_FN void sm64_fadeout_background_music(uint16_t arg0, uint16_t fadeOut);
extern SM64_LIB_FN uint16_t sm64_get_current_background_music();
extern SM64_LIB_FN void sm64_play_sound(int32_t soundBits, float* pos);
extern SM64_LIB_FN void sm64_play_sound_global(int32_t soundBits);
// The Koopa shell's song, until it is stopped.
extern SM64_LIB_FN void sm64_set_shell_music(bool isPlaying);
extern SM64_LIB_FN void sm64_set_sound_volume(float vol);

#ifdef __cplusplus
}
#endif

#endif // LIB_SM64_H
