// lvnx_title_marker.h - the viking cursors.
//   0 = the ORIGINAL title menu marker (the game's own cursor, from the title screen)
//   1..5 = Erik, Baleog, Olaf (HUD portraits, head only), Fang, Scorch (LV2 sheets)
// kTitleMarker* = the title menu cursor; kInvPointer* = the smaller
// inventory MOUSE pointer (half size). 0 = transparent, 1.. = palette index.
#pragma once
#include <stdint.h>

static const int kTitleMarkerW0 = 19;
static const int kTitleMarkerH0 = 16;
static const uint32_t kTitleMarkerPal0[9] = { 0x000000, 0x585858, 0x909090, 0xF8F8F8, 0xF84010, 0x800000, 0xB85800, 0xF8A840, 0xF8F000 };
static const uint8_t kTitleMarkerPix0[16][19] = {
    { 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 1, 2, 0, 1, 1, 2, 2, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 2, 3, 1, 1, 2, 2, 3, 3, 2, 1, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 1, 2, 3, 1, 4, 4, 2, 2, 3, 4, 5, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 1, 2, 5, 5, 5, 4, 4, 5, 5, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 5, 5, 5, 6, 3, 0, 5, 6, 7, 6, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 5, 6, 7, 5, 7, 7, 7, 6, 7, 3, 7, 6, 0, 0, 0, 0, 0 },
    { 0, 0, 5, 6, 7, 4, 7, 7, 6, 5, 6, 7, 7, 6, 0, 0, 0, 0, 0 },
    { 0, 5, 5, 5, 4, 4, 7, 6, 4, 5, 5, 5, 5, 0, 0, 0, 0, 0, 0 },
    { 0, 5, 5, 0, 5, 4, 5, 4, 4, 5, 4, 4, 5, 0, 0, 0, 0, 0, 0 },
    { 0, 5, 0, 0, 5, 4, 5, 4, 5, 4, 5, 5, 5, 0, 0, 0, 0, 0, 0 },
    { 5, 5, 0, 0, 0, 5, 5, 4, 5, 4, 4, 5, 5, 0, 0, 0, 0, 0, 0 },
    { 5, 0, 0, 0, 0, 0, 5, 8, 5, 4, 4, 5, 7, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 5, 4, 5, 4, 5, 5, 5, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 5, 5, 4, 5, 0, 4, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 5, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
};
static const int kTitleMarkerW1 = 18;
static const int kTitleMarkerH1 = 18;
static const uint32_t kTitleMarkerPal1[8] = { 0x000000, 0x909090, 0x585858, 0xF8F8F8, 0xF84010, 0x800000, 0xB85800, 0xF8A840 };
static const uint8_t kTitleMarkerPix1[18][18] = {
    { 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 2, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 2, 1, 3, 0, 0, 1, 3, 3, 1, 0, 3, 3, 2, 0, 0, 0, 0 },
    { 0, 1, 3, 1, 0, 2, 1, 1, 3, 3, 1, 3, 1, 2, 0, 0, 0, 0 },
    { 0, 3, 3, 2, 2, 1, 4, 4, 1, 3, 3, 1, 1, 5, 0, 0, 0, 0 },
    { 0, 1, 3, 3, 1, 2, 0, 0, 4, 1, 1, 3, 5, 4, 5, 0, 0, 0 },
    { 0, 2, 1, 3, 5, 5, 6, 6, 0, 4, 4, 5, 4, 0, 0, 0, 0, 0 },
    { 0, 0, 2, 1, 0, 4, 6, 3, 3, 0, 5, 5, 7, 7, 6, 0, 0, 0 },
    { 5, 4, 5, 7, 7, 4, 6, 3, 3, 0, 5, 6, 7, 3, 7, 6, 0, 0 },
    { 4, 4, 5, 7, 6, 4, 7, 1, 1, 7, 7, 7, 7, 7, 7, 6, 0, 0 },
    { 4, 4, 5, 7, 5, 4, 7, 7, 7, 6, 6, 7, 7, 7, 7, 6, 0, 0 },
    { 5, 5, 4, 5, 4, 4, 7, 6, 6, 5, 5, 6, 7, 7, 6, 0, 0, 0 },
    { 7, 6, 5, 4, 4, 4, 6, 4, 4, 4, 5, 5, 5, 5, 5, 0, 6, 7 },
    { 7, 7, 6, 5, 4, 4, 5, 4, 4, 4, 5, 4, 4, 5, 5, 0, 7, 7 },
    { 7, 7, 6, 5, 4, 4, 5, 4, 4, 5, 4, 4, 4, 5, 4, 0, 6, 7 },
    { 7, 6, 0, 6, 5, 4, 5, 4, 4, 5, 4, 4, 5, 5, 4, 0, 0, 6 },
    { 0, 0, 6, 6, 5, 4, 4, 5, 4, 5, 4, 5, 4, 5, 0, 0, 0, 5 },
    { 5, 6, 6, 7, 5, 4, 4, 4, 5, 4, 4, 5, 4, 5, 4, 0, 0, 5 },
};
static const int kTitleMarkerW2 = 18;
static const int kTitleMarkerH2 = 18;
static const uint32_t kTitleMarkerPal2[5] = { 0x000000, 0xF8F8F8, 0x909090, 0x585858, 0x303030 };
static const uint8_t kTitleMarkerPix2[18][18] = {
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 2, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 1, 2, 0, 0, 0, 0, 0, 0, 2, 1, 2, 0 },
    { 0, 0, 0, 0, 0, 2, 1, 2, 0, 2, 2, 2, 1, 1, 2, 1, 1, 0 },
    { 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 1, 1, 2, 1, 1, 3, 3, 2 },
    { 0, 0, 0, 0, 0, 2, 1, 1, 1, 2, 4, 2, 1, 2, 1, 1, 2, 1 },
    { 0, 0, 0, 0, 0, 2, 1, 1, 2, 4, 4, 4, 2, 1, 4, 2, 3, 3 },
    { 0, 0, 0, 0, 0, 0, 2, 2, 4, 3, 3, 1, 1, 0, 4, 3, 3, 2 },
    { 0, 0, 1, 0, 0, 1, 2, 4, 2, 2, 3, 1, 1, 4, 3, 2, 2, 2 },
    { 1, 0, 1, 1, 1, 2, 2, 4, 3, 2, 2, 3, 3, 3, 2, 3, 2, 2 },
    { 0, 1, 1, 2, 2, 2, 0, 3, 4, 3, 2, 2, 1, 1, 2, 3, 3, 4 },
    { 1, 2, 4, 4, 4, 0, 0, 4, 3, 2, 2, 1, 1, 2, 3, 2, 2, 2 },
    { 2, 4, 3, 3, 3, 4, 0, 4, 3, 2, 2, 1, 1, 3, 2, 2, 2, 2 },
    { 4, 3, 3, 3, 3, 4, 0, 4, 2, 2, 2, 1, 1, 3, 2, 2, 3, 3 },
    { 3, 3, 3, 3, 3, 4, 0, 4, 3, 2, 2, 1, 1, 3, 2, 2, 2, 2 },
    { 3, 3, 3, 3, 4, 4, 0, 0, 4, 3, 2, 1, 2, 3, 2, 2, 2, 2 },
    { 4, 4, 4, 4, 0, 0, 4, 0, 0, 4, 3, 2, 1, 3, 2, 2, 2, 2 },
    { 2, 2, 2, 3, 2, 0, 3, 3, 0, 0, 4, 4, 1, 4, 3, 2, 2, 2 },
};
static const int kTitleMarkerW3 = 18;
static const int kTitleMarkerH3 = 18;
static const uint32_t kTitleMarkerPal3[5] = { 0x000000, 0x585858, 0xF8F8F8, 0x909090, 0x303030 };
static const uint8_t kTitleMarkerPix3[18][18] = {
    { 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0 },
    { 3, 0, 0, 0, 1, 3, 3, 3, 1, 0, 1, 2, 0, 0, 0, 0, 0, 0 },
    { 2, 0, 1, 3, 3, 3, 3, 3, 3, 1, 3, 1, 0, 1, 1, 3, 2, 3 },
    { 2, 3, 4, 1, 3, 3, 2, 1, 1, 3, 2, 3, 1, 0, 4, 4, 0, 1 },
    { 2, 2, 4, 3, 1, 2, 3, 2, 2, 2, 3, 1, 2, 0, 4, 4, 4, 1 },
    { 4, 1, 4, 2, 2, 2, 2, 2, 1, 2, 2, 3, 1, 0, 0, 4, 4, 1 },
    { 3, 4, 3, 1, 3, 2, 3, 3, 2, 1, 3, 1, 1, 1, 1, 0, 4, 1 },
    { 4, 4, 1, 4, 4, 1, 1, 4, 1, 1, 1, 4, 3, 3, 2, 1, 0, 1 },
    { 3, 3, 3, 3, 3, 2, 2, 4, 1, 3, 3, 1, 3, 3, 3, 1, 0, 1 },
    { 3, 3, 3, 2, 2, 2, 3, 2, 2, 1, 1, 1, 1, 1, 1, 0, 4, 1 },
    { 3, 3, 2, 2, 2, 3, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4 },
    { 0, 0, 2, 2, 2, 3, 2, 2, 0, 3, 3, 3, 3, 3, 0, 2, 3, 1 },
    { 0, 3, 2, 2, 2, 3, 2, 2, 3, 0, 0, 2, 2, 0, 3, 2, 3, 1 },
    { 0, 3, 2, 2, 2, 3, 2, 2, 3, 0, 0, 0, 0, 0, 3, 2, 3, 1 },
    { 1, 0, 3, 2, 2, 2, 2, 2, 1, 3, 0, 0, 0, 0, 3, 2, 3, 1 },
    { 1, 0, 0, 3, 2, 2, 2, 2, 3, 4, 3, 3, 3, 1, 2, 2, 3, 1 },
    { 3, 1, 0, 0, 3, 3, 2, 2, 2, 3, 1, 4, 4, 3, 2, 3, 1, 3 },
    { 3, 1, 0, 4, 0, 0, 3, 2, 3, 2, 2, 3, 3, 2, 3, 1, 3, 3 },
};
static const int kTitleMarkerW4 = 15;
static const int kTitleMarkerH4 = 16;
static const uint32_t kTitleMarkerPal4[15] = { 0x000000, 0x201000, 0x482000, 0x704010, 0x906030, 0xE0A880, 0xB08000, 0xC8C800, 0xB88050, 0x989898, 0x505050, 0x500000, 0xE0E0E0, 0xA00000, 0xF80000 };
static const uint8_t kTitleMarkerPix4[16][15] = {
    { 1, 2, 2, 1, 0, 0, 0, 0, 0, 0, 2, 2, 3, 4, 0 },
    { 2, 4, 5, 4, 0, 3, 0, 3, 0, 0, 1, 4, 1, 2, 0 },
    { 2, 3, 3, 3, 0, 6, 6, 2, 6, 0, 7, 1, 1, 2, 0 },
    { 0, 3, 4, 7, 6, 7, 2, 6, 6, 6, 7, 7, 3, 2, 0 },
    { 0, 2, 4, 2, 0, 8, 7, 7, 6, 7, 7, 8, 4, 3, 0 },
    { 7, 1, 3, 3, 2, 8, 8, 6, 4, 6, 4, 8, 3, 0, 0 },
    { 2, 0, 1, 3, 3, 0, 2, 2, 8, 4, 8, 2, 3, 0, 0 },
    { 3, 2, 2, 2, 2, 0, 0, 2, 9, 2, 3, 2, 0, 0, 0 },
    { 0, 3, 2, 0, 2, 2, 3, 4, 8, 4, 0, 4, 3, 0, 0 },
    { 0, 2, 3, 2, 2, 4, 8, 3, 4, 4, 8, 4, 4, 0, 0 },
    { 0, 0, 4, 2, 3, 3, 4, 0, 0, 10, 11, 12, 4, 3, 0 },
    { 0, 8, 2, 8, 2, 2, 3, 0, 0, 13, 14, 11, 4, 4, 0 },
    { 3, 4, 2, 4, 2, 14, 4, 0, 0, 13, 11, 8, 4, 2, 0 },
    { 3, 4, 2, 2, 11, 13, 13, 2, 0, 11, 0, 8, 4, 0, 0 },
    { 3, 8, 3, 2, 0, 0, 0, 2, 3, 0, 2, 4, 2, 3, 4 },
    { 0, 2, 4, 4, 0, 0, 0, 0, 0, 0, 8, 4, 4, 3, 0 },
};
static const int kTitleMarkerW5 = 16;
static const int kTitleMarkerH5 = 16;
static const uint32_t kTitleMarkerPal5[11] = { 0x000000, 0x004800, 0x286800, 0x282000, 0x88D000, 0x408800, 0x60B000, 0xA09800, 0x002800, 0xB0F800, 0x404040 };
static const uint8_t kTitleMarkerPix5[16][16] = {
    { 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 0, 0 },
    { 0, 0, 0, 3, 2, 0, 0, 0, 0, 0, 0, 2, 3, 0, 0, 0 },
    { 0, 1, 4, 1, 1, 5, 0, 0, 0, 0, 5, 1, 1, 4, 5, 0 },
    { 1, 4, 6, 6, 6, 2, 5, 0, 0, 5, 1, 6, 6, 6, 4, 5 },
    { 0, 0, 5, 4, 1, 6, 2, 2, 2, 1, 1, 1, 4, 5, 0, 0 },
    { 0, 0, 0, 0, 7, 1, 1, 1, 1, 1, 5, 7, 0, 0, 0, 0 },
    { 0, 0, 0, 1, 2, 1, 5, 4, 4, 6, 8, 5, 2, 0, 0, 0 },
    { 0, 0, 0, 1, 8, 1, 6, 4, 9, 4, 2, 8, 8, 0, 0, 0 },
    { 0, 0, 0, 1, 2, 4, 2, 6, 9, 6, 2, 6, 4, 1, 0, 0 },
    { 0, 0, 0, 2, 6, 6, 4, 1, 4, 6, 1, 4, 6, 6, 0, 0 },
    { 0, 0, 0, 0, 1, 1, 1, 1, 4, 8, 1, 1, 1, 1, 0, 0 },
    { 0, 0, 0, 10, 2, 6, 6, 1, 9, 1, 1, 6, 6, 1, 10, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 5, 1, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 6, 1, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 1, 5, 0, 0, 0, 0, 0, 0, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0 },
};
static const int kInvPointerW0 = 10;
static const int kInvPointerH0 = 8;
static const uint32_t kInvPointerPal0[8] = { 0x000000, 0x585858, 0x909090, 0xF8F8F8, 0x800000, 0xF84010, 0xB85800, 0xF8A840 };
static const uint8_t kInvPointerPix0[8][10] = {
    { 0, 1, 1, 1, 2, 1, 0, 0, 0, 0 },
    { 0, 2, 1, 2, 3, 2, 4, 0, 0, 0 },
    { 0, 1, 4, 4, 5, 4, 6, 0, 0, 0 },
    { 0, 4, 7, 7, 6, 7, 7, 0, 0, 0 },
    { 4, 4, 5, 7, 5, 4, 4, 0, 0, 0 },
    { 4, 0, 4, 4, 4, 4, 4, 0, 0, 0 },
    { 4, 0, 0, 4, 4, 4, 7, 0, 0, 0 },
    { 0, 0, 0, 4, 4, 4, 5, 0, 0, 0 },
};
static const int kInvPointerW1 = 9;
static const int kInvPointerH1 = 9;
static const uint32_t kInvPointerPal1[8] = { 0x000000, 0x909090, 0x585858, 0xF8F8F8, 0xF84010, 0x800000, 0xB85800, 0xF8A840 };
static const uint8_t kInvPointerPix1[9][9] = {
    { 0, 1, 0, 0, 0, 0, 0, 0, 0 },
    { 2, 1, 2, 1, 3, 3, 2, 0, 0 },
    { 3, 3, 2, 4, 1, 3, 5, 5, 0 },
    { 2, 1, 5, 6, 4, 5, 7, 6, 0 },
    { 4, 5, 4, 6, 3, 7, 7, 7, 0 },
    { 4, 5, 4, 7, 6, 6, 7, 6, 0 },
    { 7, 5, 4, 4, 4, 5, 5, 5, 7 },
    { 7, 6, 4, 5, 4, 4, 5, 4, 6 },
    { 5, 6, 5, 4, 4, 4, 4, 4, 5 },
};
static const int kInvPointerW2 = 9;
static const int kInvPointerH2 = 9;
static const uint32_t kInvPointerPal2[5] = { 0x000000, 0xF8F8F8, 0x909090, 0x303030, 0x585858 };
static const uint8_t kInvPointerPix2[9][9] = {
    { 0, 0, 0, 1, 0, 0, 0, 1, 0 },
    { 0, 0, 2, 1, 2, 2, 1, 2, 2 },
    { 0, 0, 1, 1, 2, 1, 2, 1, 2 },
    { 0, 0, 2, 1, 3, 3, 1, 3, 4 },
    { 1, 1, 1, 2, 2, 4, 4, 4, 2 },
    { 1, 3, 2, 4, 4, 2, 1, 2, 2 },
    { 3, 4, 4, 3, 2, 2, 1, 2, 2 },
    { 4, 4, 3, 3, 4, 2, 4, 2, 2 },
    { 3, 3, 2, 4, 3, 3, 1, 2, 2 },
};
static const int kInvPointerW3 = 9;
static const int kInvPointerH3 = 9;
static const uint32_t kInvPointerPal3[5] = { 0x000000, 0x585858, 0x909090, 0xF8F8F8, 0x303030 };
static const uint8_t kInvPointerPix3[9][9] = {
    { 1, 0, 1, 2, 1, 3, 0, 0, 0 },
    { 3, 1, 2, 2, 2, 2, 1, 4, 3 },
    { 3, 4, 3, 3, 3, 2, 3, 4, 4 },
    { 4, 1, 2, 2, 1, 1, 1, 1, 1 },
    { 2, 2, 3, 3, 1, 1, 2, 1, 1 },
    { 2, 3, 3, 3, 3, 3, 2, 2, 4 },
    { 2, 3, 3, 3, 2, 3, 3, 2, 2 },
    { 1, 2, 3, 3, 2, 2, 2, 3, 2 },
    { 2, 4, 2, 3, 3, 1, 2, 2, 2 },
};
static const int kInvPointerW4 = 8;
static const int kInvPointerH4 = 8;
static const uint32_t kInvPointerPal4[10] = { 0x000000, 0x482000, 0x704010, 0xB08000, 0xC8C800, 0xB88050, 0x906030, 0x505050, 0x500000, 0xA00000 };
static const uint8_t kInvPointerPix4[8][8] = {
    { 1, 1, 2, 2, 0, 1, 2, 0 },
    { 2, 2, 3, 3, 3, 4, 1, 0 },
    { 1, 2, 5, 4, 3, 5, 2, 0 },
    { 1, 1, 2, 1, 5, 1, 2, 0 },
    { 2, 1, 1, 2, 6, 6, 2, 0 },
    { 5, 1, 2, 6, 7, 8, 6, 0 },
    { 2, 1, 1, 6, 9, 5, 6, 0 },
    { 2, 6, 0, 1, 2, 6, 2, 6 },
};
static const int kInvPointerW5 = 8;
static const int kInvPointerH5 = 8;
static const uint32_t kInvPointerPal5[8] = { 0x000000, 0x004800, 0x286800, 0x60B000, 0x408800, 0x88D000, 0x002800, 0x404040 };
static const uint8_t kInvPointerPix5[8][8] = {
    { 0, 1, 2, 0, 0, 2, 2, 0 },
    { 1, 3, 1, 4, 4, 1, 3, 4 },
    { 0, 4, 1, 2, 1, 1, 5, 0 },
    { 0, 1, 1, 5, 5, 6, 2, 0 },
    { 0, 1, 3, 2, 3, 2, 3, 0 },
    { 0, 7, 1, 1, 5, 1, 1, 7 },
    { 0, 0, 0, 4, 1, 0, 0, 0 },
    { 0, 0, 0, 1, 4, 0, 0, 0 },
};
static const int kTitleMarkerN = 6;
static const int* const kTitleMarkerW[6] = { &kTitleMarkerW0, &kTitleMarkerW1, &kTitleMarkerW2, &kTitleMarkerW3, &kTitleMarkerW4, &kTitleMarkerW5 };
static const int* const kTitleMarkerH[6] = { &kTitleMarkerH0, &kTitleMarkerH1, &kTitleMarkerH2, &kTitleMarkerH3, &kTitleMarkerH4, &kTitleMarkerH5 };
static const uint32_t* const kTitleMarkerPal[6] = { kTitleMarkerPal0, kTitleMarkerPal1, kTitleMarkerPal2, kTitleMarkerPal3, kTitleMarkerPal4, kTitleMarkerPal5 };
static const uint8_t* const kTitleMarkerPix[6] = { &kTitleMarkerPix0[0][0], &kTitleMarkerPix1[0][0], &kTitleMarkerPix2[0][0], &kTitleMarkerPix3[0][0], &kTitleMarkerPix4[0][0], &kTitleMarkerPix5[0][0] };
static const int* const kInvPointerW[6] = { &kInvPointerW0, &kInvPointerW1, &kInvPointerW2, &kInvPointerW3, &kInvPointerW4, &kInvPointerW5 };
static const int* const kInvPointerH[6] = { &kInvPointerH0, &kInvPointerH1, &kInvPointerH2, &kInvPointerH3, &kInvPointerH4, &kInvPointerH5 };
static const uint32_t* const kInvPointerPal[6] = { kInvPointerPal0, kInvPointerPal1, kInvPointerPal2, kInvPointerPal3, kInvPointerPal4, kInvPointerPal5 };
static const uint8_t* const kInvPointerPix[6] = { &kInvPointerPix0[0][0], &kInvPointerPix1[0][0], &kInvPointerPix2[0][0], &kInvPointerPix3[0][0], &kInvPointerPix4[0][0], &kInvPointerPix5[0][0] };
