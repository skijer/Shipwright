#ifndef RAYMAN_ROM_H
#define RAYMAN_ROM_H

#include "rayman_host.h"

#define RAYMAN_FIX 0x8000
#define RAYMAN_NO_INDEX 0xFFFF
#define RAYMAN_NOT_FOUND UINT32_MAX

// Rayman 2 N64 struct types as the FAT tags them.
typedef enum RaymanRomType {
    RAYMAN_TYPE_FAMILY = 4,
    RAYMAN_TYPE_STATE = 5,
    RAYMAN_TYPE_OBJECTS_TABLE = 6,
    RAYMAN_TYPE_ANIMATION_REFERENCE = 8,
    RAYMAN_TYPE_TEXTURE_INFO_REF = 17,
    RAYMAN_TYPE_PALETTE = 21,
    RAYMAN_TYPE_VERTEX_ARRAY = 22,
    RAYMAN_TYPE_TRIANGLES_DATA = 23,
    RAYMAN_TYPE_ELEMENT_TRIANGLES = 24,
    RAYMAN_TYPE_ELEMENT_SPRITES = 25,
    RAYMAN_TYPE_GEOMETRIC_OBJECT = 31,
    RAYMAN_TYPE_VISUAL_MATERIAL = 34,
    RAYMAN_TYPE_PHYSICAL_OBJECT = 39,
    RAYMAN_TYPE_COMPRESSED_VECTORS = 50,
    RAYMAN_TYPE_TEXTURE_INFO = 63,
    RAYMAN_TYPE_OBJECTS_TABLE_DATA = 75,
    RAYMAN_TYPE_STATE_ARRAY_REF = 107,
    RAYMAN_TYPE_STATE_ARRAY = 108,
    RAYMAN_TYPE_VISUAL_LIST = 148,
    RAYMAN_TYPE_VISUAL_MATERIAL_TEXTURES = 156,
} RaymanRomType;

void RaymanRom_Register(const SOHModApi* api);
// Mods > Rayman: whether the ROM is loaded, and a button that copies a picked ROM to the mods folder.
void RaymanRom_RegisterMenu(const SOHModApi* api);
// Reads the Rayman 2 (USA) ROM from the mods folder the first time it is asked; true once it is in memory.
bool RaymanRom_LoadOnce(void);
bool RaymanRom_IsLoaded(void);
// Where a struct sits in data.bin: fix entries carry RAYMAN_FIX; others look in the level and the shared tables.
uint32_t RaymanRom_Find(uint16_t type, uint16_t index);
// Like RaymanRom_Find, but every level's table is searched too (palettes are shared that way).
uint32_t RaymanRom_FindAnywhere(uint16_t type, uint16_t index);
// Index of a level in the ROM's level list by its name (case ignored), or -1.
int32_t RaymanRom_FindLevel(const char* name);
// The level whose table RaymanRom_Find searches for structs without RAYMAN_FIX; -1 goes back to Learn_10.
void RaymanRom_SetLevel(int32_t level);
int32_t RaymanRom_GetLevel(void);
const uint8_t* RaymanRom_GetData(void);
uint32_t RaymanRom_GetDataSize(void);
// A texture's texels by the index its TextureInfo stores, already offset into the I4/I8/RGBA table.
uint32_t RaymanRom_GetTexturePointer(uint32_t tableIndex);
uint32_t RaymanRom_GetI8TableStart(void);
uint32_t RaymanRom_GetRgbaTableStart(void);
const uint8_t* RaymanRom_GetAnims(void);
uint32_t RaymanRom_GetAnimsSize(void);
const uint8_t* RaymanRom_GetShAnims(void);
uint32_t RaymanRom_GetShAnimsSize(void);
const uint8_t* RaymanRom_GetCutTable(void);

#endif
