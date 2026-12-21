#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct LvnxRustMenuDrawCommand {
    uint32_t kind; /* 0 = filled rectangle, 1 = text */
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
    char text[48];
} LvnxRustMenuDrawCommand;

void lvnx_rust_menu_set_open(uint32_t open, uint32_t now_ms);
void lvnx_rust_menu_set_features(uint32_t features);
void lvnx_rust_menu_navigate(uint32_t direction); /* 0 up, 1 down, 2 left, 3 right */
int32_t lvnx_rust_menu_back(void);                /* 1 requests closing the whole overlay */
int32_t lvnx_rust_menu_activate(void);             /* action id, or 0 when no action */
uint32_t lvnx_rust_menu_option_text(uint32_t option_id, uint32_t english, char* output, uint32_t capacity);
uint32_t lvnx_rust_menu_render(int32_t width, int32_t height, uint32_t now_ms,
                                LvnxRustMenuDrawCommand* output, uint32_t capacity);

#ifdef __cplusplus
}
#endif