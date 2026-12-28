#ifndef BK_SPRITE_H
#define BK_SPRITE_H

#include <stdbool.h>
#include <stdint.h>

// One frame composed onto the sprite's canvas, in the CI4 texels the RDP loads.
typedef struct BkSpriteFrame {
    uint8_t* pixels;
    // RGBA16 colours, big endian.
    const uint8_t* palette;
    // The canvas texel that lands on the sprite's position.
    int16_t originX;
    int16_t originY;
} BkSpriteFrame;

typedef struct BkSprite {
    uint8_t* data;
    BkSpriteFrame* frames;
    uint32_t frameCount;
    uint16_t width;
    uint16_t height;
    // Banjo-Kazooie units the canvas spans at scale 1.
    float canvasUnits;
} BkSprite;

// Assumes a sprite with 4-bit palettes (Banjo-Kazooie's pickups); false for any other asset.
bool BkSprite_Load(BkSprite* sprite, uint16_t assetId);
void BkSprite_Free(BkSprite* sprite);

#endif
