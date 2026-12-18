// The wolf blob, little-endian and 4-byte aligned: header, then the sections the field table points at.
#ifndef WOLF_BLOB_LAYOUT_H
#define WOLF_BLOB_LAYOUT_H

#define WOLF_BLOB_MAGIC "NEIWOLF1"
// Midna riding the wolf: same layout, md.bmd's skeleton, no sounds. Saved beside the wolf blob.
#define WOLF_MIDNA_BLOB_PATH "objects/forms/wolf_link/gWolfLinkMidnaData"
// Midna's lock-on dome, s_ball_yami: one joint, one bind-pose clip, and the material animations section.
#define WOLF_DOME_BLOB_PATH "objects/forms/wolf_link/gWolfLinkDomeData"
// After the dome's two textures come setMidnaBindEffect's particle textures, in this order.
#define WOLF_DOME_BIND_TEXTURE_COUNT 4
#define WOLF_DOME_BIND_BEAM 0
#define WOLF_DOME_BIND_HAIR 1
#define WOLF_DOME_BIND_DARK_HAIR 2
#define WOLF_DOME_BIND_SPARK 3
// Then the wolf senses' textures: their particles' (common-r.jpc) and the scent puff, Always.arc's moya.bti.
#define WOLF_DOME_SENSE_TEXTURE_COUNT 7
#define WOLF_DOME_SENSE_VIGNETTE 0
#define WOLF_DOME_SENSE_GRAIN 1
#define WOLF_DOME_SENSE_FLASH 2
#define WOLF_DOME_SENSE_STAR 3
#define WOLF_DOME_SENSE_SMUDGE 4
#define WOLF_DOME_SENSE_SMUDGE_MASK 5
#define WOLF_DOME_SENSE_SCENT 6
// The wolf's broken shackle, wl_kusari: one joint and its rest pose, drawn once per chain link.
#define WOLF_CHAIN_BLOB_PATH "objects/forms/wolf_link/gWolfLinkChainData"
#define WOLF_BLOB_VERSION 11
#define WOLF_BLOB_FIELDS_OFFSET 12
#define WOLF_BLOB_HEADER_SIZE (WOLF_BLOB_FIELDS_OFFSET + WOLF_BLOB_FIELD_COUNT * 4)

typedef enum {
    WOLF_BLOB_VERTEX_COUNT,
    WOLF_BLOB_BONE_COUNT,
    WOLF_BLOB_CLIP_COUNT,
    WOLF_BLOB_MATERIAL_COUNT,
    WOLF_BLOB_TEXTURE_COUNT,
    WOLF_BLOB_VERTICES,
    WOLF_BLOB_WEIGHTS,
    WOLF_BLOB_JOINTS,
    WOLF_BLOB_INVERSE_BINDS,
    WOLF_BLOB_MATERIALS,
    WOLF_BLOB_TEXTURES,
    WOLF_BLOB_CLIPS,
    WOLF_BLOB_NAMES,
    WOLF_BLOB_NAMES_SIZE,
    WOLF_BLOB_AUDIO,
    WOLF_BLOB_TOTAL_SIZE,
    WOLF_BLOB_MATERIAL_ANIMATIONS,
    WOLF_BLOB_TEXTURE_ANIMATIONS,
    WOLF_BLOB_CLIP_SOUNDS,
    WOLF_BLOB_MATERIAL_TEVS,
    WOLF_BLOB_FIELD_COUNT
} WolfBlobField;

// f32 x, y, z; s8 normal x, y, z; u8 alpha; f32 u, v.
#define WOLF_BLOB_VERTEX_SIZE 24
// u8 bone[4]; u8 weight[4].
#define WOLF_BLOB_WEIGHT_SIZE 8
// s16 parent; u16 WOLF_JOINT_* flags.
#define WOLF_BLOB_JOINT_SIZE 4
#define WOLF_BLOB_INVERSE_BIND_SIZE 64
// u32 first vertex; u32 vertex count; s32 texture; u8 color[4]; u32 WOLF_MATERIAL_* flags; u32 name offset.
#define WOLF_BLOB_MATERIAL_SIZE 24
// u32 key name offset; u16 width; u16 height; u8 wrap s; u8 wrap t; u16 0; u32 RGBA8 offset.
#define WOLF_BLOB_TEXTURE_SIZE 16
// u32 name offset; u16 frame count; u16 0; u32 frames offset, frameCount * boneCount bone frames of 9 f32.
#define WOLF_BLOB_CLIP_SIZE 12
#define WOLF_BLOB_BONE_FRAME_SIZE 36
// The sound effects as TP's JAudio2 plays them. Header: u32 count and section offset of, in order: sounds,
// sequence bytes, instruments, oscillators, envelope points, waves. A blob without sounds has an all-zero header.
#define WOLF_BLOB_AUDIO_HEADER_SIZE 48
#define WOLF_BLOB_AUDIO_SOUNDS 0
// TP's whole sound effect sequence collection: big-endian JASSeqParser bytecode.
#define WOLF_BLOB_AUDIO_SEQUENCES 1
#define WOLF_BLOB_AUDIO_INSTRUMENTS 2
#define WOLF_BLOB_AUDIO_OSCILLATORS 3
#define WOLF_BLOB_AUDIO_ENVELOPE 4
#define WOLF_BLOB_AUDIO_WAVES 5
#define WOLF_BLOB_AUDIO_TABLE_COUNT 6
// Per sound: name[32]; u32 sequence start; f32 volume; f32 pitch; u32 random bits (Z2SoundInfo::getSwBit).
#define WOLF_BLOB_SOUND_NAME_SIZE 32
#define WOLF_BLOB_SOUND_SIZE (WOLF_BLOB_SOUND_NAME_SIZE + 16)
// Per instrument: u8 bank; u8 program; u8 percussion; u8 0; f32 volume; f32 pitch; s32 oscillator[2] (-1: none);
// u32 region count; u32 regions offset.
#define WOLF_BLOB_INSTRUMENT_SIZE 28
// Per key region: u8 key; u8 0; u16 release; s32 wave (-1: none); f32 volume; f32 pitch; f32 pan.
#define WOLF_BLOB_KEY_REGION_SIZE 20
// Per oscillator: u32 target; f32 rate; s32 attack point; s32 release point (-1: none); f32 scale; f32 vertex.
#define WOLF_BLOB_OSCILLATOR_SIZE 24
// Per envelope point: s16 mode; s16 time; s16 value (JASOscillator::Point).
#define WOLF_BLOB_ENVELOPE_POINT_SIZE 6
// Per wave: f32 sample rate; u8 base key; u8 looping; u16 0; u32 loop start; u32 loop end; u32 sample count;
// u32 s16 PCM offset.
#define WOLF_BLOB_WAVE_SIZE 24

// Material animations, 0 when the blob has none. Header: u16 colour frame count; u16 texture matrix frame
// count; u8 colour loop mode; u8 texture matrix loop mode (J3D: 0 once, 2 repeat); u16 0.
#define WOLF_BLOB_MATERIAL_ANIMATIONS_HEADER_SIZE 8
// Then one per material: u8 BRK-animated register mask; u8 texture matrix count; u16 0; u32 registers offset;
// u32 texture matrix centers offset; u32 texture matrix frames offset. Offsets count from the blob start.
#define WOLF_BLOB_MATERIAL_ANIMATION_SIZE 16
// Per colour frame, 8 registers of s16 RGBA (GXColorS10): tevColor[0..3] (GX C0..C2, [3] unused), konst K0..K3.
#define WOLF_BLOB_TEV_REGISTER_COUNT 8
#define WOLF_BLOB_TEV_REGISTER_SIZE 8
// Per texture matrix slot n (GX_TEXMTX0 + 3n): f32 center u, v.
#define WOLF_BLOB_TEX_MATRIX_CENTER_SIZE 8
// Per texture matrix frame, slot-minor: f32 scale u, v; rotation degrees; translation u, v.
// These are J3DTextureSRTInfo values; s_ball_yami's go through J3DGetTextureMtxOld about their center.
#define WOLF_BLOB_TEX_MATRIX_FRAME_SIZE 20

// u32 count, then per animation: u32 name offset; u16 frame count; u16 track count; u32 tracks offset.
#define WOLF_BLOB_TEXTURE_ANIMATION_SIZE 12
// Per track: u16 material; u8 WOLF_TEXTURE_TRACK_*; u8 0; u32 values offset. Pattern values: s16 texture per
// frame. Offset values: f32 u, v per frame, added to the baked UVs. Offsets count from the blob start.
#define WOLF_BLOB_TEXTURE_TRACK_SIZE 8
#define WOLF_TEXTURE_TRACK_PATTERN 0
#define WOLF_TEXTURE_TRACK_OFFSET 1
// One per material: u8 WOLF_TEV_*; u8 0; s16 sphere map texture; s16 glow texture (-1: none); u16 0;
// f32 sphere map scale; u8 low[4] (GX C1); u8 high[4] (K1); u8 glow[4] (K2).
#define WOLF_BLOB_MATERIAL_TEV_SIZE 24
#define WOLF_TEV_PLAIN 0
// Midna's hair: lerp(low, high, 4 * texel * sphere map) + glow * glow texel, unlit.
#define WOLF_TEV_ENV_LERP 1
// u32 count, then per sound: u16 clip; u8 volume (0..127); u8 0; f32 frame; f32 pitch; u32 name offset.
#define WOLF_BLOB_CLIP_SOUND_SIZE 16

#define WOLF_JOINT_SCALE_COMPENSATION 1

#define WOLF_MATERIAL_ALPHA_TEST 1
#define WOLF_MATERIAL_TRANSLUCENT 2
#define WOLF_MATERIAL_DOUBLE_SIDED 4
#define WOLF_MATERIAL_HIDDEN 8
// Its first texture matrix is a Maya one: a V translation moves the texture down.
#define WOLF_MATERIAL_MAYA_TEX_MATRIX 16

#define WOLF_WRAP_CLAMP 0
#define WOLF_WRAP_REPEAT 1
#define WOLF_WRAP_MIRROR 2

#endif
