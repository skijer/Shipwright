#ifndef LIBBT_FONT_H
#define LIBBT_FONT_H

/* Decoded glyphs live until bt_unload_rom. */
void FreeFonts(void);
/* graphics_drawChar's layout: the glyph's ink width and the height of its texel cell, which centres it. */
bool GetFontGlyphMetrics(BtFont font, char character, uint32_t* outInkWidth, uint32_t* outCellHeight);

#endif
