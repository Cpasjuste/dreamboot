//
// Fit texts in a given width
//

#ifndef DREAMBOOT_TEXT_H
#define DREAMBOOT_TEXT_H

#include <stddef.h>

enum TextSide {
    TEXT_START, // keep the start of the text
    TEXT_END    // keep the end of the text (paths)
};

// copy the text to "dst", with "..." in place of what doesn't fit in "width" pixels
void text_shorten(char *dst, size_t size, const char *text, float width, int side);

// copy the visible part of a scrolling text to "dst", "frame" is the number of frames since the start
void text_scroll(char *dst, size_t size, const char *text, float width, int frame);

#endif //DREAMBOOT_TEXT_H
