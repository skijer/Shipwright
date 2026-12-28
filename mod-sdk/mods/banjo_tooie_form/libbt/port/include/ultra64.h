#ifndef LIBBT_ULTRA64_H
#define LIBBT_ULTRA64_H

/* Native stand-in for libultra: only the types the player code names, sized as on the N64. */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;
typedef volatile uint8_t vu8;
typedef volatile uint16_t vu16;
typedef volatile uint32_t vu32;
typedef volatile uint64_t vu64;
typedef volatile int8_t vs8;
typedef volatile int16_t vs16;
typedef volatile int32_t vs32;
typedef volatile int64_t vs64;
typedef float f32;
typedef double f64;

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif

/* libultra's os_libc block copies. */
#define bzero(destination, size) memset((destination), 0, (size))
#define bcopy(source, destination, size) memmove((destination), (source), (size))

#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif

#ifndef NULL
#define NULL ((void*)0)
#endif

typedef struct {
    u32 words[2];
} Gfx;

typedef union {
    s32 m[4][4];
    s64 forceAlignment;
} Mtx;

typedef float MtxF_t[4][4];

typedef struct {
    s16 ob[3];
    u16 flag;
    s16 tc[2];
    u8 cn[4];
} Vtx_t;

typedef union {
    Vtx_t v;
    s64 forceAlignment;
} Vtx;

typedef struct {
    s16 vp[4];
    s16 vt[4];
} Vp_t;

typedef union {
    Vp_t vp;
    s64 forceAlignment;
} Vp;

typedef void* OSMesg;
typedef s32 OSPri;
typedef s32 OSId;
typedef u64 OSTime;

typedef struct OSMesgQueue {
    void* mtqueue;
    void* fullqueue;
    s32 validCount;
    s32 first;
    s32 msgCount;
    OSMesg* msg;
} OSMesgQueue;

typedef struct OSThread {
    u8 opaque[0x1B0];
} OSThread;

typedef struct {
    u64 fp[16];
} __OSThreadOddFpStorage;

typedef struct OSTimer {
    u8 opaque[0x20];
} OSTimer;

typedef struct OSContPad {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno_;
} OSContPad;

typedef struct OSContStatus {
    u16 type;
    u8 status;
    u8 errno_;
} OSContStatus;

typedef struct OSIoMesg {
    u8 opaque[0x18];
} OSIoMesg;

typedef struct OSPiHandle {
    u8 opaque[0x74];
} OSPiHandle;

typedef struct OSTask {
    u8 opaque[0x40];
} OSTask;

typedef struct OSScTask {
    u8 opaque[0x60];
} OSScTask;

typedef struct OSPfs {
    u8 opaque[0x68];
} OSPfs;

typedef struct ALHeap {
    u8 opaque[0x14];
} ALHeap;

typedef struct OSViMode {
    u8 opaque[0x50];
} OSViMode;

#define CONT_A 0x8000
#define CONT_B 0x4000
#define CONT_G 0x2000
#define CONT_START 0x1000
#define CONT_UP 0x0800
#define CONT_DOWN 0x0400
#define CONT_LEFT 0x0200
#define CONT_RIGHT 0x0100
#define CONT_L 0x0020
#define CONT_R 0x0010
#define CONT_E 0x0008
#define CONT_D 0x0004
#define CONT_C 0x0002
#define CONT_F 0x0001

#define A_BUTTON CONT_A
#define B_BUTTON CONT_B
#define L_TRIG CONT_L
#define R_TRIG CONT_R
#define Z_TRIG CONT_G
#define START_BUTTON CONT_START
#define U_JPAD CONT_UP
#define L_JPAD CONT_LEFT
#define R_JPAD CONT_RIGHT
#define D_JPAD CONT_DOWN
#define U_CBUTTONS CONT_E
#define L_CBUTTONS CONT_C
#define R_CBUTTONS CONT_F
#define D_CBUTTONS CONT_D

#endif
