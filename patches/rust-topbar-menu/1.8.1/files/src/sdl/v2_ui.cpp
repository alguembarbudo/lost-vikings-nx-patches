// UX stage 3: options menu + debug tools overlay. See v2_ui.h.
#include "v2_ui.h"

#ifndef LVNX_MENU_OVERLAY_PATCH
#define LVNX_MENU_OVERLAY_PATCH 0
#endif
#ifndef LVNX_RUST_MENU_PATCH
#define LVNX_RUST_MENU_PATCH 0
#endif
#if LVNX_RUST_MENU_PATCH
#include "lvnx_rust_menu_ffi.h"
#endif
#if defined(LOST_VIKINGS_SWITCH) && defined(LVNX_ENABLE_EMULATORS)
#include "sameboy_emulator.h"
#include "mgba_emulator.h"
#include "play.h"
#endif
#include "v2_boot_trace.h"
#include "v2_net.h"        // multiplayer host/join actions in the UI
#include "v2_coop.h"
#include "v2_stats.h"      // 2026-09-11: the STATS overlay's figures
#include <cstdio>
#include <cstring>
#include <string>
#include <cstdlib>
#include "lv2_sprite_preview_data.h"
#include "lvnx_native_font.h"   // the original DOS 8x8 UI font (title layout)
#include "lvnx_title_marker.h"  // the title menu's viking-head cursor
#include "lvnx_title_logo.h"    // the original logo for the title stage
#ifdef LOST_VIKINGS_SWITCH
extern "C" {
#include <switch/applets/libapplet.h> // HOME-menu request for homebrew LibraryApplet mode
}
#endif

V2Options v2_options;
std::atomic<bool> v2_ui_menu_open{false};
std::atomic<bool> v2_ui_title_options_done{false};
std::atomic<bool> v2_ui_title_options_request{false};
std::atomic<bool> v2_ui_title_options_opened{false};
std::atomic<bool> v2_ui_title_password_request{false};
std::atomic<bool> v2_ui_game_paused{false};
std::atomic<bool> v2_ui_inventory_open{false};
std::atomic<uint16_t> v2_ui_inventory_nav_edges{0};
// Where the game's inventory selection is on screen (game thread publishes it).
static std::atomic<int> g_inv_sel_x{-1};
static std::atomic<int> g_inv_sel_y{-1};
static std::atomic<bool> g_inv_sel_active{false};
void v2_ui_inventory_cursor_update(bool active, int x, int y) {
    g_inv_sel_x.store(x, std::memory_order_relaxed);
    g_inv_sel_y.store(y, std::memory_order_relaxed);
    g_inv_sel_active.store(active, std::memory_order_release);
}
std::atomic<bool> v2_ui_password_screen_active{false};
std::atomic<bool> v2_ui_password_error{false};
std::atomic<bool> v2_ui_emulator_active{false};
static std::atomic<bool> v2_ui_gameplay_active{false};
static std::atomic<bool> v2_ui_title_screen_active{false};

void v2_ui_set_native_title_active(bool active) {
    const bool was_active = v2_ui_title_screen_active.exchange(active, std::memory_order_acq_rel);
    // These are mode transitions, not per-frame resets. Clearing inventory on
    // every gameplay tick was one source of the extra/misaligned cursor state.
    if (was_active != active) {
        v2_ui_password_screen_active.store(false, std::memory_order_release);
        v2_ui_password_error.store(false, std::memory_order_release);
        v2_ui_inventory_open.store(false, std::memory_order_release);
        v2_ui_inventory_nav_edges.store(0, std::memory_order_release);
    }
}

void v2_ui_set_gameplay_active(bool active) {
    const bool was_active = v2_ui_gameplay_active.exchange(active, std::memory_order_acq_rel);
    // The game thread calls this once per frame. Reset transient UI state only
    // when entering/leaving gameplay, never while a menu or inventory is open.
    if (was_active != active) {
        if (active) {
            v2_ui_title_screen_active.store(false, std::memory_order_release);
            v2_ui_password_screen_active.store(false, std::memory_order_release);
            v2_ui_password_error.store(false, std::memory_order_release);
            v2_ui_inventory_open.store(false, std::memory_order_release);
            v2_ui_inventory_nav_edges.store(0, std::memory_order_release);
        } else {
            v2_ui_menu_open.store(false, std::memory_order_release);
            v2_ui_game_paused.store(false, std::memory_order_release);
            v2_ui_inventory_open.store(false, std::memory_order_release);
            v2_ui_inventory_nav_edges.store(0, std::memory_order_release);
        }
    }
}
std::atomic<bool> v2_ui_req_restart{false};
std::atomic<int>  v2_ui_req_save{-1};
std::atomic<int>  v2_ui_req_load{-1};
std::atomic<int>  v2_ui_req_level{-1};
std::atomic<int>  v2_ui_req_character{-1};
std::atomic<int>  v2_ui_req_net_host{-1};
std::atomic<bool> v2_ui_req_net_join{false};
char              v2_ui_net_addr[64] = "127.0.0.1:7420";
std::atomic<int>  v2_ui_net_players{3};
std::atomic<int>  v2_ui_net_delay{2};
std::atomic<bool> v2_ui_rewind_hold{false};
V2UiLevel v2_ui_levels[64];
std::atomic<int> v2_ui_nlevels{0};
extern bool g_debug_mode;

// ---------------------------------------------------------------- options --
static const char* OPT_PATH = "v2_options.cfg";

// The Switch process working directory is not stable across homebrew launchers.
// Prefer the game's own SD directory, then keep the desktop/current-dir fallback.
static FILE* v2_options_open(const char* mode) {
#ifdef LOST_VIKINGS_SWITCH
    if (FILE* f = fopen("sdmc:/switch/lost-vikings-nx/v2_options.cfg", mode))
        return f;
#endif
    return fopen(OPT_PATH, mode);
}

char v2_options_lang_code[8] = "pt-BR";
char v2_options_sc55_roms[256] = "";
char v2_options_mt32_roms[256] = "";
void v2_options_ensure_loaded() {
    static std::atomic<bool> done{false};
    if (done.exchange(true)) return;
#ifdef LOST_VIKINGS_SWITCH
    // console default: SUBPIXEL off; an explicit value in the cfg still wins
    v2_options.subpixel = false;
#endif
    FILE* f = v2_options_open("r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        char key[64]; int val = 0; char sval[16];
        if (sscanf(line, " language = %15[A-Za-z-]", sval) == 1) { strncpy(v2_options_lang_code, sval, 7); v2_options_lang_code[7] = 0; continue; }
        { char pv[256]; if (sscanf(line, " sc55_roms = %255s", pv) == 1) { snprintf(v2_options_sc55_roms, sizeof v2_options_sc55_roms, "%s", pv); continue; } }
        { char pv[256]; if (sscanf(line, " mt32_roms = %255s", pv) == 1) { snprintf(v2_options_mt32_roms, sizeof v2_options_mt32_roms, "%s", pv); continue; } }
        if (sscanf(line, " %63[a-z_] = %d", key, &val) == 2) {
            if (!strcmp(key, "parallax")) v2_options.parallax = val != 0;
            else if (!strcmp(key, "scenes")) v2_options.scenes = val != 0;
            else if (!strcmp(key, "snes_balance")) v2_options.snes_balance = val != 0;
            else if (!strcmp(key, "smooth")) v2_options.smooth = (val >= 0 && val <= 2) ? val : 1;   // 0 NONE, 1 AUTO (an old cfg's ON = the new default), 2 ON
            else if (!strcmp(key, "console_finale")) v2_options.console_finale = val != 0;
            else if (!strcmp(key, "filter")) v2_options.filter = (val >= 0 && val <= 5) ? val : 1;   // out of range: the default, SHARP
            else if (!strcmp(key, "subpixel")) v2_options.subpixel = val != 0;   // 2026-09-15: the sub-pixel presentation (render_v2.h V2PresentLayers)
            else if (!strcmp(key, "motion")) v2_options.motion = (val >= 0 && val <= 1) ? val : 1;   // 2026-09-15: MOTION < ORIGINAL | EXACT >
            else if (!strcmp(key, "camera")) v2_options.camera = (val >= 0 && val <= 1) ? val : 1;   // 2026-09-15: CAMERA < ORIGINAL | SMOOTH >
            else if (!strcmp(key, "split_screen")) v2_options.split_screen = (val >= 0 && val <= 3) ? val : 0;
            else if (!strcmp(key, "frame_delay")) v2_options.frame_delay = val != 0;   // 2026-09-15: FRAME DLY (v2_timing.h)
            else if (!strcmp(key, "viking_keys")) v2_options.viking_keys = val != 0;   // 2026-10-06: KEYS 1/2/3 (direct viking selection)
            else if (!strcmp(key, "integer_scale")) v2_options.integer_scale = val != 0;
            // (square_pixels — the step-3 ASPECT toggle — is gone, 2026-09-06: the
            // canvas is always the 320x240 raster; an old cfg's key is ignored here)
            else if (!strcmp(key, "border")) v2_options.border = (val >= 0 && val <= 1) ? val : 0;
            else if (!strcmp(key, "snes_sound")) { if (val != 0) v2_options.sound_mode = 1; }   // the pre-UX11 key
            else if (!strcmp(key, "sound")) v2_options.sound_mode = (val >= 0 && val <= 3) ? val : 0;
            else if (!strcmp(key, "wide")) v2_options.wide = (val >= 0 && val <= 2) ? val : 0;
            else if (!strcmp(key, "audio_buffer")) v2_options.audio_buffer = (val == 256 || val == 512 || val == 1024) ? val : 512;
            else if (!strcmp(key, "pacing")) v2_options.pacing = (val >= 0 && val <= 1) ? val : 0;
            else if (!strcmp(key, "stats")) v2_options.stats = val != 0;
            else if (!strcmp(key, "music_volume")) v2_options.music_volume = (val >= 0 && val <= 100) ? val : 100;
            else if (!strcmp(key, "sfx_volume")) v2_options.sfx_volume = (val >= 0 && val <= 100) ? val : 100;
            else if (!strcmp(key, "ui_language")) v2_options.ui_language = (val == 0) ? 0 : 1;
            else if (!strcmp(key, "ui_high_contrast")) v2_options.ui_high_contrast = val != 0;
            else if (!strcmp(key, "menu_opacity")) v2_options.menu_opacity = (val >= 40 && val <= 100) ? val : 80;
            else if (!strcmp(key, "inventory_mouse")) v2_options.inventory_mouse = val != 0;   // inventory cursor: ORIGINAL / MOUSE
            else if (!strcmp(key, "cursor_viking")) v2_options.cursor_viking = (val >= 0 && val <= 5) ? val : 0;   // AUTO / the 5 characters
            else if (!strcmp(key, "menu_pause")) v2_options.menu_pause = val != 0;   // pause the game while the quick menu is open
        }
    }
    fclose(f);
}
// UX9 step 4: the WIDE option's view width. The DOS raster is 320x240 Mode X —
// 4:3 with SQUARE pixels — so a picture of R:1 keeping the 240-row height and
// square pixels is W = 240 * R columns: 16:10 -> 384, 16:9 -> 426.
int v2_wide_view_width() {
    switch (v2_options.wide.load()) {
        case 1: return 384;   // 16:10 = 240 * 16/10
        case 2: return 426;   // 16:9  = 240 * 16/9
        default: return 320;
    }
}
void v2_options_save() {
    FILE* f = v2_options_open("w");
    if (!f) {
#ifdef LOST_VIKINGS_SWITCH
        fprintf(stderr, "V2-OPTIONS: cannot write sdmc:/switch/lost-vikings-nx/v2_options.cfg or %s\n", OPT_PATH);
#else
        fprintf(stderr, "V2-OPTIONS: cannot write %s\n", OPT_PATH);
#endif
        return;
    }
    fprintf(f, "parallax=%d\nscenes=%d\nsnes_balance=%d\nlanguage=%s\nsmooth=%d\nconsole_finale=%d\n", (int)v2_options.parallax.load(), (int)v2_options.scenes.load(), (int)v2_options.snes_balance.load(), v2_locale_code_at(v2_options.language.load()), (int)v2_options.smooth.load(), (int)v2_options.console_finale.load());
    fprintf(f, "filter=%d\ninteger_scale=%d\nborder=%d\nsound=%d\nwide=%d\n", v2_options.filter.load(), (int)v2_options.integer_scale.load(), v2_options.border.load(), v2_options.sound_mode.load(), v2_options.wide.load());
    fprintf(f, "audio_buffer=%d\npacing=%d\nstats=%d\n", v2_options.audio_buffer.load(), v2_options.pacing.load(), (int)v2_options.stats.load());
    fprintf(f, "music_volume=%d\nsfx_volume=%d\n", v2_options.music_volume.load(), v2_options.sfx_volume.load());
    fprintf(f, "ui_language=%d\nui_high_contrast=%d\n", v2_options.ui_language.load(), (int)v2_options.ui_high_contrast.load());
    fprintf(f, "menu_opacity=%d\n", v2_options.menu_opacity.load());
    fprintf(f, "inventory_mouse=%d\n", (int)v2_options.inventory_mouse.load());
    fprintf(f, "cursor_viking=%d\n", v2_options.cursor_viking.load());
    fprintf(f, "menu_pause=%d\n", (int)v2_options.menu_pause.load());
    fprintf(f, "subpixel=%d\nmotion=%d\ncamera=%d\nframe_delay=%d\n", (int)v2_options.subpixel.load(), v2_options.motion.load(), v2_options.camera.load(), (int)v2_options.frame_delay.load());
    fprintf(f, "split_screen=%d\n", v2_options.split_screen.load());
    fprintf(f, "viking_keys=%d\n", (int)v2_options.viking_keys.load());
    if (v2_options_sc55_roms[0]) fprintf(f, "sc55_roms=%s\n", v2_options_sc55_roms);
    if (v2_options_mt32_roms[0]) fprintf(f, "mt32_roms=%s\n", v2_options_mt32_roms);
    fclose(f);
}

// ------------------------------------------------------------------- font --
// 5x7 glyphs, one string per row, '#' = pixel.
struct Glyph { char ch; const char* rows[7]; };
static const Glyph FONT[] = {
    {'A', {" ### ", "#   #", "#   #", "#####", "#   #", "#   #", "#   #"}},
    {'B', {"#### ", "#   #", "#   #", "#### ", "#   #", "#   #", "#### "}},
    {'C', {" ####", "#    ", "#    ", "#    ", "#    ", "#    ", " ####"}},
    {'D', {"#### ", "#   #", "#   #", "#   #", "#   #", "#   #", "#### "}},
    {'E', {"#####", "#    ", "#    ", "#### ", "#    ", "#    ", "#####"}},
    {'F', {"#####", "#    ", "#    ", "#### ", "#    ", "#    ", "#    "}},
    {'G', {" ####", "#    ", "#    ", "# ###", "#   #", "#   #", " ####"}},
    {'H', {"#   #", "#   #", "#   #", "#####", "#   #", "#   #", "#   #"}},
    {'I', {"#####", "  #  ", "  #  ", "  #  ", "  #  ", "  #  ", "#####"}},
    {'J', {"    #", "    #", "    #", "    #", "    #", "#   #", " ### "}},
    {'K', {"#   #", "#  # ", "# #  ", "##   ", "# #  ", "#  # ", "#   #"}},
    {'L', {"#    ", "#    ", "#    ", "#    ", "#    ", "#    ", "#####"}},
    {'M', {"#   #", "## ##", "# # #", "# # #", "#   #", "#   #", "#   #"}},
    {'N', {"#   #", "##  #", "# # #", "#  ##", "#   #", "#   #", "#   #"}},
    {'O', {" ### ", "#   #", "#   #", "#   #", "#   #", "#   #", " ### "}},
    {'P', {"#### ", "#   #", "#   #", "#### ", "#    ", "#    ", "#    "}},
    {'Q', {" ### ", "#   #", "#   #", "#   #", "# # #", "#  # ", " ## #"}},
    {'R', {"#### ", "#   #", "#   #", "#### ", "# #  ", "#  # ", "#   #"}},
    {'S', {" ####", "#    ", "#    ", " ### ", "    #", "    #", "#### "}},
    {'T', {"#####", "  #  ", "  #  ", "  #  ", "  #  ", "  #  ", "  #  "}},
    {'U', {"#   #", "#   #", "#   #", "#   #", "#   #", "#   #", " ### "}},
    {'V', {"#   #", "#   #", "#   #", "#   #", "#   #", " # # ", "  #  "}},
    {'W', {"#   #", "#   #", "#   #", "# # #", "# # #", "## ##", "#   #"}},
    {'X', {"#   #", "#   #", " # # ", "  #  ", " # # ", "#   #", "#   #"}},
    {'Y', {"#   #", "#   #", " # # ", "  #  ", "  #  ", "  #  ", "  #  "}},
    {'Z', {"#####", "    #", "   # ", "  #  ", " #   ", "#    ", "#####"}},
    {'0', {" ### ", "#   #", "#  ##", "# # #", "##  #", "#   #", " ### "}},
    {'1', {"  #  ", " ##  ", "  #  ", "  #  ", "  #  ", "  #  ", " ### "}},
    {'2', {" ### ", "#   #", "    #", "   # ", "  #  ", " #   ", "#####"}},
    {'3', {"#####", "   # ", "  #  ", "   # ", "    #", "#   #", " ### "}},
    {'4', {"   # ", "  ## ", " # # ", "#  # ", "#####", "   # ", "   # "}},
    {'5', {"#####", "#    ", "#### ", "    #", "    #", "#   #", " ### "}},
    {'6', {"  ## ", " #   ", "#    ", "#### ", "#   #", "#   #", " ### "}},
    {'7', {"#####", "    #", "   # ", "  #  ", " #   ", " #   ", " #   "}},
    {'8', {" ### ", "#   #", "#   #", " ### ", "#   #", "#   #", " ### "}},
    {'9', {" ### ", "#   #", "#   #", " ####", "    #", "   # ", " ##  "}},
    {' ', {"     ", "     ", "     ", "     ", "     ", "     ", "     "}},
    {':', {"     ", "  #  ", "  #  ", "     ", "  #  ", "  #  ", "     "}},
    {'-', {"     ", "     ", "     ", "#####", "     ", "     ", "     "}},
    {'[', {" ### ", " #   ", " #   ", " #   ", " #   ", " #   ", " ### "}},
    {']', {" ### ", "   # ", "   # ", "   # ", "   # ", "   # ", " ### "}},
    {'<', {"   # ", "  #  ", " #   ", "#    ", " #   ", "  #  ", "   # "}},
    {'>', {" #   ", "  #  ", "   # ", "    #", "   # ", "  #  ", " #   "}},
    {'=', {"     ", "     ", "#####", "     ", "#####", "     ", "     "}},
    {'+', {"     ", "  #  ", "  #  ", "#####", "  #  ", "  #  ", "     "}},
    {'%', {"##  #", "#   #", "   # ", "  #  ", " #   ", "#   #", "##  #"}},
    {'(', {"   # ", "  #  ", " #   ", " #   ", " #   ", "  #  ", "   # "}},
    {')', {" #   ", "  #  ", "   # ", "   # ", "   # ", "  #  ", " #   "}},
    {'.', {"     ", "     ", "     ", "     ", "     ", " ##  ", " ##  "}},
    {'/', {"    #", "    #", "   # ", "  #  ", " #   ", "#    ", "#    "}},
};
static const Glyph* glyph(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (const Glyph& g : FONT) if (g.ch == c) return &g;
    return nullptr;
}
static uint32_t utf8_next(const char*& s) {
    const uint8_t c = (uint8_t)*s++;
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0) {
        const uint8_t b = (uint8_t)*s;
        if (!b) return '?';
        s++;
        return ((uint32_t)(c & 0x1F) << 6) | (b & 0x3F);
    }
    if ((c & 0xF0) == 0xE0) {
        const uint8_t b = (uint8_t)s[0], d = (uint8_t)s[1];
        if (!b || !d) { while (*s) s++; return '?'; }
        s += 2;
        return ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(b & 0x3F) << 6) | (d & 0x3F);
    }
    return '?';
}
static int utf8_length(const char* s) {
    if (!s) return 0;
    int n = 0;
    while (*s) { utf8_next(s); ++n; }
    return n;
}
static char ui_glyph_base(uint32_t cp, int* mark) {
    *mark = 0;
    if (cp < 0x80) return (char)cp;
    switch (cp) {
    case 0x00C0: case 0x00E0: *mark = 2; return 'A';
    case 0x00C1: case 0x00E1: *mark = 1; return 'A';
    case 0x00C2: case 0x00E2: *mark = 3; return 'A';
    case 0x00C3: case 0x00E3: *mark = 4; return 'A';
    case 0x00C4: case 0x00E4: *mark = 5; return 'A';
    case 0x00C7: case 0x00E7: *mark = 6; return 'C';
    case 0x00C8: case 0x00E8: *mark = 2; return 'E';
    case 0x00C9: case 0x00E9: *mark = 1; return 'E';
    case 0x00CA: case 0x00EA: *mark = 3; return 'E';
    case 0x00CB: case 0x00EB: *mark = 5; return 'E';
    case 0x00CC: case 0x00EC: *mark = 2; return 'I';
    case 0x00CD: case 0x00ED: *mark = 1; return 'I';
    case 0x00CE: case 0x00EE: *mark = 3; return 'I';
    case 0x00CF: case 0x00EF: *mark = 5; return 'I';
    case 0x00D1: case 0x00F1: *mark = 4; return 'N';
    case 0x00D2: case 0x00F2: *mark = 2; return 'O';
    case 0x00D3: case 0x00F3: *mark = 1; return 'O';
    case 0x00D4: case 0x00F4: *mark = 3; return 'O';
    case 0x00D5: case 0x00F5: *mark = 4; return 'O';
    case 0x00D6: case 0x00F6: *mark = 5; return 'O';
    case 0x00D9: case 0x00F9: *mark = 2; return 'U';
    case 0x00DA: case 0x00FA: *mark = 1; return 'U';
    case 0x00DB: case 0x00FB: *mark = 3; return 'U';
    case 0x00DC: case 0x00FC: *mark = 5; return 'U';
    case 0x00DD: case 0x00FD: *mark = 1; return 'Y';
    case 0x2013: case 0x2014: return '-';
    case 0x2018: case 0x2019: return '\'';
    case 0x201C: case 0x201D: return '"';
    case 0x2026: return '.';
    default: return '?';
    }
}
static void put_text(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt, int x, int y, const char* s, uint32_t color) {
    (void)fmt;
    if (!rgba || !s) return;
    while (*s) {
        int mark = 0;
        const char base = ui_glyph_base(utf8_next(s), &mark);
        const Glyph* g = glyph(base);
        if (g) {
            for (int r = 0; r < 7; r++)
                for (int c = 0; c < 5; c++)
                    if (g->rows[r][c] == '#') {
                        const int px = x + c, py = y + r;
                        if (px >= 0 && px < w && py >= 0 && py < h) rgba[py * w + px] = color;
                    }
        }
        auto dot = [&](int dx, int dy) {
            const int px = x + dx, py = y + dy;
            if (px >= 0 && px < w && py >= 0 && py < h) rgba[py * w + px] = color;
        };
        switch (mark) {
        case 1: dot(3,-1); dot(2,0); break;
        case 2: dot(1,-1); dot(2,0); break;
        case 3: dot(1,0); dot(2,-1); dot(3,0); break;
        case 4: dot(1,-1); dot(2,0); dot(3,-1); break;
        case 5: dot(1,-1); dot(3,-1); break;
        case 6: dot(3,7); dot(2,8); break;
        default: break;
        }
        x += 6;
    }
}
// The title menu's viking-head cursors (lvnx_title_marker.h): the original
// marker art of the three vikings, blinking like the game's own menu. The
// head shown is the one of the player driving the menu.
static std::atomic<int> g_title_cursor_player{0};
static std::atomic<int> g_quick_slot{1};   // save/load state slot of the quick menu
static void put_viking_head(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt, int x, int y, int who, int step = 1) {
    if (!rgba) return;
    if (who < 0 || who > kTitleMarkerN - 1) who = 0;
    const int mw = *kTitleMarkerW[who], mh = *kTitleMarkerH[who];
    const uint32_t* pal = kTitleMarkerPal[who];
    const uint8_t* pix = kTitleMarkerPix[who];
    for (int r = 0; r < mh; r += step)
        for (int c = 0; c < mw; c += step) {
            const uint8_t idx = pix[r * mw + c];
            if (!idx) continue;
            const uint32_t rgb = pal[idx];
            const int px = x + c / step, py = y + r / step;
            if (px < 0 || px >= w || py < 0 || py >= h) continue;
            rgba[py * w + px] = SDL_MapRGBA(fmt, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 255);
        }
}
static int viking_cursor_index() {
    const int v = v2_options.cursor_viking.load();
    return (v >= 0 && v < kTitleMarkerN) ? v : 0;   // 0 = AUTO = the game's original marker
}
static void put_title_marker(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt, int x, int y) {
    put_viking_head(rgba, w, h, fmt, x, y, viking_cursor_index());
}

static bool g_ui_transparent = false; // v2_ui_draw(transparent): the buffer is an overlay blended over the picture on the GPU
// The original DOS 8x8 UI font (lvnx_native_font.h, generated from the game's
// own renderer): 2 bits per pixel, 0 empty, 1 shadow, 2 body, 3 background.
// Used by the title layout so the menu under the logo reads exactly like the
// game's own menu.
static void put_text_native(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt, int x, int y, const char* s, uint32_t body) {
    if (!rgba || !s) return;
    const uint32_t shadow = SDL_MapRGBA(fmt, 0, 0, 0, 255);
    for (; *s; ++s, x += 8) {
        unsigned ch = (unsigned char)*s;
        if (ch < 0x20 || ch > 0x7F) ch = '?';
        const uint8_t* g = kNativeFont[ch - 0x20];
        for (int row = 0; row < 8; ++row) {
            const uint16_t bits = (uint16_t)(g[row * 2] | (g[row * 2 + 1] << 8));
            for (int col = 0; col < 8; ++col) {
                const int v = (bits >> (col * 2)) & 3;
                if (v == 0 || v == 3) continue;
                const int px = x + col, py = y + row;
                if (px < 0 || px >= w || py < 0 || py >= h) continue;
                rgba[py * w + px] = v == 2 ? body : shadow;
            }
        }
    }
}
static void darken_box(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt, int x0, int y0, int bw, int bh) {
    const uint32_t veil = SDL_MapRGBA(fmt, 0, 0, 0, v2_options.ui_high_contrast.load() ? 255 : 192);
    for (int y = y0; y < y0 + bh && y < h; y++)
        for (int x = x0; x < x0 + bw && x < w; x++) {
            if (x < 0 || y < 0) continue;
            if (g_ui_transparent) { rgba[y * w + x] = veil; continue; }
            Uint8 r, g, b, a;
            SDL_GetRGBA(rgba[y * w + x], fmt, &r, &g, &b, &a);
            const int dim=v2_options.ui_high_contrast.load()?8:4;
            rgba[y*w+x]=SDL_MapRGBA(fmt,r/dim,g/dim,b/dim,255);
        }
}

// Pixel-art phone chassis for the transient in-game overlay. The screen content
// remains the existing menu, so navigation/actions are unchanged by this visual pass.
static void draw_phone_chassis(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt,
                               int sx, int sy, int sw, int sh) {
    const int x = sx - 10, y = sy - 17, cw = sw + 20, ch = sh + 36;
    const uint32_t shell = SDL_MapRGBA(fmt, 13, 21, 34, 255);
    const uint32_t edge  = SDL_MapRGBA(fmt, 105, 143, 169, 255);
    const uint32_t inner = SDL_MapRGBA(fmt, 39, 62, 82, 255);
    const uint32_t screen = SDL_MapRGBA(fmt, 5, 12, 22, 255);
    const uint32_t accent = SDL_MapRGBA(fmt, 75, 190, 188, 255);
    auto fill = [&](int rx, int ry, int rw, int rh, uint32_t color) {
        const int x0 = rx < 0 ? 0 : rx;
        const int y0 = ry < 0 ? 0 : ry;
        const int x1 = rx + rw > w ? w : rx + rw;
        const int y1 = ry + rh > h ? h : ry + rh;
        for (int py = y0; py < y1; ++py)
            for (int px = x0; px < x1; ++px) rgba[py * w + px] = color;
    };
    auto outline = [&](int rx, int ry, int rw, int rh, uint32_t color) {
        fill(rx, ry, rw, 2, color);
        fill(rx, ry + rh - 2, rw, 2, color);
        fill(rx, ry, 2, rh, color);
        fill(rx + rw - 2, ry, 2, rh, color);
    };
    fill(x, y, cw, ch, shell);
    outline(x, y, cw, ch, edge);
    outline(x + 3, y + 3, cw - 6, ch - 6, inner);
    fill(sx - 2, sy - 2, sw + 4, sh + 4, screen);
    // Earpiece, front camera, side keys and the small home/gesture mark.
    fill(x + cw / 2 - 11, y + 6, 20, 2, edge);
    fill(x + cw / 2 + 14, y + 5, 3, 3, accent);
    fill(x - 2, y + 31, 2, 13, edge);
    fill(x + cw, y + 48, 2, 16, edge);
    fill(x + cw / 2 - 6, y + ch - 7, 12, 2, accent);
}
// Compact 3x4 pixel text for the small in-game phone display.
static void put_text_compact(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt,
                             int x, int y, const char* text, uint32_t color) {
    // Full 5x7 glyph (6 px advance): the old 2:1 downsample to 3x4 dropped
    // strokes. A 1 px black shadow keeps thin strokes readable over game art.
    put_text(rgba, w, h, fmt, x + 1, y + 1, text, SDL_MapRGBA(fmt, 0, 0, 0, 255));
    put_text(rgba, w, h, fmt, x, y, text, color);
}
// ------------------------------------------------------------------- menu --
enum Item {
    IT_CONTINUE, IT_PAUSE, IT_RESTART, IT_PASSWORD_EXIT, IT_PARALLAX, IT_SCENES, IT_BALANCE,
            IT_VIKKEYS, IT_CHARACTERS,                                     // original three-viking selection
            IT_LV2_PREVIEW,                                               // visual-only Fang / Scorch atlas preview
            IT_LANG, IT_SMOOTH, IT_FINALE, IT_FILTER,
            IT_SUBPIXEL,                                                   // layers on the GPU at 1/k
            IT_MOTION, IT_CAMERA, IT_SPLIT_SCREEN,
            IT_INTEGER, IT_BORDER, IT_WIDE, IT_SOUND,
            IT_MUSICVOL, IT_SFXVOL, IT_AUDIOBUF, IT_PACING, IT_FRAMEDLY,
            IT_STATS, IT_SAVE, IT_LOAD, IT_LEVEL,
            IT_NET_PLAYERS, IT_NET_DELAY, IT_NET_HOST, IT_NET_JOIN,
            IT_NEW_GAME, IT_QUIT_HOME, IT_OPTIONS_MENU, IT_MULTI_MENU,
            IT_GAME_MENU, IT_AUDIO_MENU, IT_VIDEO_MENU, IT_CONTROLS_MENU,
            IT_ACCESS_MENU, IT_DATA_MENU, IT_ABOUT_MENU, IT_SAVE_MENU,
            IT_LOAD_MENU, IT_UI_LANGUAGE, IT_HIGH_CONTRAST,
            IT_ABOUT_GAME, IT_ABOUT_PORT, IT_ABOUT_DATA, IT_NATIVE_PASSWORD, IT_BACK, IT_COUNT };
// cfg codes: 0 NEAREST, 1 SHARP, 2 LINEAR (stage 9), 3 XBRZ, 4 HQX, 5 NONE (stage 11 tail); the menu walks NONE..HQX
static const char* const FILTER_NAMES[6] = { "NEAREST", "SHARP  ", "LINEAR ", "XBRZ   ", "HQX    ", "NONE   " };
static const int FILTER_ORDER[6] = { 5, 0, 1, 2, 3, 4 };
static int filter_step(int code, int d) {
    int i = 0; for (int k = 0; k < 6; k++) if (FILTER_ORDER[k] == code) i = k;
    return FILTER_ORDER[(i + d + 6) % 6];
}
static const char* const BORDER_NAMES[2] = { "BLACK", "GLOW " };
static int cursor = 0, sel_slot = 1, sel_level_idx = 0, net_port = 7420;
static bool character_screen = false;
static int character_choice = 0;
static bool lv2_preview_screen = false;
static int lv2_preview_focus = 0, lv2_preview_row = 0;
static bool editing_addr = false;           // the JOIN line takes the address from the keyboard
static std::string toast_text; static uint32_t toast_until = 0;
static const char* ui_text(const char* en, const char* pt);
void v2_ui_toast(const char* text) {
    if (!text) return;
    const char* shown = text;
    if (v2_options.ui_language.load()) {
        static const struct { const char* en; const char* pt; } T[] = {
            {"STATE SAVED","JOGO SALVO"}, {"SAVE FAILED","FALHA AO SALVAR"},
            {"STATE LOADED","JOGO CARREGADO"}, {"LOAD FAILED","FALHA AO CARREGAR"},
            {"STATE SENT TO ALL","ESTADO ENVIADO A TODOS"}, {"ONLY THE HOST LOADS","SOMENTE O ANFITRIÃO CARREGA"},
            {"HOSTING - PLAYERS MAY JOIN","PARTIDA CRIADA - AGUARDANDO"},
            {"HOST FAILED","FALHA AO CRIAR PARTIDA"}, {"CONNECTING...","CONECTANDO..."},
            {"JOIN FAILED","FALHA AO ENTRAR"}, {"LEVEL JUMP","MUDANÇA DE FASE"},
            {"REWIND: EMPTY","RETROCESSO VAZIO"}, {"SCENE SKIPPED","CENA IGNORADA"},
            {"RESTARTING LEVEL","REINICIANDO FASE"}, {"VIKING NOT AVAILABLE HERE","VIKING INDISPONÍVEL"},
            {"VIKING IN USE BY ANOTHER PLAYER","VIKING EM USO POR OUTRO JOGADOR"},
            {"NOT IN A NETWORK GAME","INDISPONÍVEL EM JOGO EM REDE"},
            {"NOT WHILE RECORDING","INDISPONÍVEL DURANTE GRAVAÇÃO"},
            {"NOT WHILE REPLAYING","INDISPONÍVEL DURANTE REPRODUÇÃO"},
            {"CANNOT PAUSE NETWORK GAME","NÃO É POSSÍVEL PAUSAR JOGO EM REDE"},
            {"ALREADY IN A NETWORK GAME","JÁ ESTÁ EM JOGO EM REDE"}
        };
        for (const auto& e : T) if (!strcmp(text, e.en)) { shown = e.pt; break; }
    }
    toast_text = shown;
    toast_until = SDL_GetTicks() + 1800;
}

enum UiPage {
    PAGE_HOME, PAGE_GAME, PAGE_OPTIONS, PAGE_GAME_OPTIONS, PAGE_AUDIO, PAGE_VIDEO,
    PAGE_CONTROLS, PAGE_ACCESSIBILITY, PAGE_DATA, PAGE_ABOUT, PAGE_MULTIPLAYER,
    PAGE_SAVE_SLOT, PAGE_LOAD_SLOT
};
static UiPage ui_page = PAGE_HOME;
static UiPage ui_stack[8];
static int ui_depth = 0;
static bool ui_started = false;
static std::atomic<bool> title_options_mode{false};
static const Item HOME_ITEMS[] = { IT_NEW_GAME, IT_LOAD_MENU, IT_MULTI_MENU, IT_OPTIONS_MENU, IT_PASSWORD_EXIT, IT_QUIT_HOME };
static const Item GAME_ITEMS[] = { IT_CONTINUE, IT_PAUSE, IT_RESTART, IT_SAVE_MENU, IT_LOAD_MENU, IT_CHARACTERS, IT_MULTI_MENU, IT_OPTIONS_MENU, IT_PASSWORD_EXIT, IT_QUIT_HOME };
static const Item OPTIONS_ITEMS[] = { IT_GAME_MENU, IT_AUDIO_MENU, IT_VIDEO_MENU, IT_CONTROLS_MENU, IT_ACCESS_MENU, IT_DATA_MENU, IT_ABOUT_MENU, IT_BACK };
static const Item TITLE_OPTIONS_ITEMS[] = { IT_NATIVE_PASSWORD, IT_BACK };
static bool title_options_config_page = false;
static const Item GAME_OPTION_ITEMS[] = { IT_PARALLAX, IT_SCENES, IT_BALANCE, IT_LANG, IT_FINALE, IT_BACK };
static const Item AUDIO_ITEMS[] = { IT_SOUND, IT_MUSICVOL, IT_SFXVOL, IT_AUDIOBUF, IT_BACK };
static const Item VIDEO_ITEMS[] = { IT_SMOOTH, IT_FILTER, IT_SUBPIXEL, IT_MOTION, IT_CAMERA, IT_SPLIT_SCREEN, IT_INTEGER, IT_BORDER, IT_WIDE, IT_PACING, IT_FRAMEDLY, IT_STATS, IT_BACK };
static const Item CONTROL_ITEMS[] = { IT_VIKKEYS, IT_CHARACTERS, IT_BACK };
static const Item ACCESS_ITEMS[] = { IT_UI_LANGUAGE, IT_HIGH_CONTRAST, IT_BACK };
static const Item DATA_ITEMS[] = { IT_SAVE_MENU, IT_LOAD_MENU, IT_STATS, IT_BACK };
static const Item DEBUG_DATA_ITEMS[] = { IT_SAVE_MENU, IT_LOAD_MENU, IT_STATS, IT_LEVEL, IT_BACK };
static const Item ABOUT_ITEMS[] = { IT_ABOUT_GAME, IT_ABOUT_PORT, IT_ABOUT_DATA, IT_LV2_PREVIEW, IT_BACK };
static const Item MULTI_ITEMS[] = { IT_NET_PLAYERS, IT_NET_DELAY, IT_NET_HOST, IT_NET_JOIN, IT_CHARACTERS, IT_BACK };
static const Item SAVE_ITEMS[] = { IT_SAVE, IT_BACK };
static const Item LOAD_ITEMS[] = { IT_LOAD, IT_BACK };

static const char* ui_text(const char* en, const char* pt) {
    return v2_options.ui_language.load() ? pt : en;
}
static const Item* page_items(int* count) {
    const Item* p = nullptr; int n = 0;
    switch (ui_page) {
    case PAGE_HOME: p=HOME_ITEMS; n=(int)(sizeof HOME_ITEMS/sizeof HOME_ITEMS[0]); break;
    case PAGE_GAME: p=GAME_ITEMS; n=(int)(sizeof GAME_ITEMS/sizeof GAME_ITEMS[0]); break;
    case PAGE_OPTIONS:
        if (title_options_mode.load(std::memory_order_acquire)) {
            if (title_options_config_page) {
                p=OPTIONS_ITEMS; n=(int)(sizeof OPTIONS_ITEMS/sizeof OPTIONS_ITEMS[0]);
            } else {
                p=TITLE_OPTIONS_ITEMS; n=(int)(sizeof TITLE_OPTIONS_ITEMS/sizeof TITLE_OPTIONS_ITEMS[0]);
            }
        } else {
            p=OPTIONS_ITEMS; n=(int)(sizeof OPTIONS_ITEMS/sizeof OPTIONS_ITEMS[0]);
        }
        break;
    case PAGE_GAME_OPTIONS: p=GAME_OPTION_ITEMS; n=(int)(sizeof GAME_OPTION_ITEMS/sizeof GAME_OPTION_ITEMS[0]); break;
    case PAGE_AUDIO: p=AUDIO_ITEMS; n=(int)(sizeof AUDIO_ITEMS/sizeof AUDIO_ITEMS[0]); break;
    case PAGE_VIDEO: p=VIDEO_ITEMS; n=(int)(sizeof VIDEO_ITEMS/sizeof VIDEO_ITEMS[0]); break;
    case PAGE_CONTROLS: p=CONTROL_ITEMS; n=(int)(sizeof CONTROL_ITEMS/sizeof CONTROL_ITEMS[0]); break;
    case PAGE_ACCESSIBILITY: p=ACCESS_ITEMS; n=(int)(sizeof ACCESS_ITEMS/sizeof ACCESS_ITEMS[0]); break;
    case PAGE_DATA:
        if (g_debug_mode) { p=DEBUG_DATA_ITEMS; n=(int)(sizeof DEBUG_DATA_ITEMS/sizeof DEBUG_DATA_ITEMS[0]); }
        else { p=DATA_ITEMS; n=(int)(sizeof DATA_ITEMS/sizeof DATA_ITEMS[0]); }
        break;
    case PAGE_ABOUT: p=ABOUT_ITEMS; n=(int)(sizeof ABOUT_ITEMS/sizeof ABOUT_ITEMS[0]); break;
    case PAGE_MULTIPLAYER: p=MULTI_ITEMS; n=(int)(sizeof MULTI_ITEMS/sizeof MULTI_ITEMS[0]); break;
    case PAGE_SAVE_SLOT: p=SAVE_ITEMS; n=(int)(sizeof SAVE_ITEMS/sizeof SAVE_ITEMS[0]); break;
    case PAGE_LOAD_SLOT: p=LOAD_ITEMS; n=(int)(sizeof LOAD_ITEMS/sizeof LOAD_ITEMS[0]); break;
    }
    if (count) *count=n;
    return p;
}
static Item menu_item_at(int index) {
    int n=0; const Item* items=page_items(&n);
    return (items && index>=0 && index<n) ? items[index] : IT_BACK;
}
static int n_items() { int n=0; page_items(&n); return n; }

// Open the existing options tree as a child page of the original DOS title menu.
// The native 1C6 script remains responsible for the MainMenu and its return path.
void v2_ui_request_title_options() {
#if LVNX_MENU_OVERLAY_PATCH
    v2_ui_title_password_request.store(false, std::memory_order_release);
    v2_ui_title_options_done.store(false, std::memory_order_release);
    v2_ui_title_options_opened.store(false, std::memory_order_release);
    v2_ui_title_options_request.store(true, std::memory_order_release);
    v2_boot_trace("TITLE_OPTIONS: REQUEST_PUBLISHED");
    v2_ui_game_paused.store(false, std::memory_order_release);
#else
    v2_ui_title_password_request.store(false, std::memory_order_release);
    v2_ui_title_options_request.store(false, std::memory_order_release);
    v2_ui_title_options_opened.store(false, std::memory_order_release);
    v2_ui_game_paused.store(false, std::memory_order_release);
    v2_ui_title_options_done.store(true, std::memory_order_release);
#endif
}

void v2_ui_cancel_title_options_request() {
    v2_ui_title_password_request.store(false, std::memory_order_release);
    v2_ui_title_options_request.store(false, std::memory_order_release);
    v2_ui_title_options_opened.store(false, std::memory_order_release);
}
static const char* page_title() {
    switch (ui_page) {
    case PAGE_HOME: return ui_text("MAIN MENU","MENU PRINCIPAL");
    case PAGE_GAME: return ui_text("GAME MENU","MENU DO JOGO");
    case PAGE_OPTIONS: if (title_options_mode.load(std::memory_order_acquire) && !title_options_config_page) return ui_text("TITLE MENU","MENU INICIAL"); return ui_text("OPTIONS","CONFIGURAÇÕES");
    case PAGE_GAME_OPTIONS: return ui_text("GAME","JOGO");
    case PAGE_AUDIO: return ui_text("AUDIO","ÁUDIO");
    case PAGE_VIDEO: return ui_text("VIDEO","VÍDEO");
    case PAGE_CONTROLS: return ui_text("CONTROLS","CONTROLES");
    case PAGE_ACCESSIBILITY: return ui_text("ACCESSIBILITY","ACESSIBILIDADE");
    case PAGE_DATA: return ui_text("DATA","DADOS");
    case PAGE_ABOUT: return ui_text("ABOUT","SOBRE");
    case PAGE_MULTIPLAYER: return ui_text("MULTIPLAYER","MULTIJOGADOR");
    case PAGE_SAVE_SLOT: return ui_text("SAVE STATE","SALVAR ESTADO");
    case PAGE_LOAD_SLOT: return ui_text("LOAD STATE","CARREGAR ESTADO");
    }
    return "LOST VIKINGS";
}
static void push_page(UiPage next) {
    if (ui_depth < (int)(sizeof ui_stack/sizeof ui_stack[0])) ui_stack[ui_depth++] = ui_page;
    ui_page=next; cursor=0;
}
static void reset_pad_navigation();
static void back_page() {
    reset_pad_navigation();
    if (editing_addr) { editing_addr = false; return; }
    if (lv2_preview_screen) { lv2_preview_screen = false; return; }
    if (character_screen) { character_screen = false; return; }

    if (title_options_mode.load(std::memory_order_acquire) &&
        title_options_config_page && ui_depth == 0) {
        title_options_config_page = false;
        ui_page = PAGE_OPTIONS;
        cursor = 0;
        v2_boot_trace("TITLE_OPTIONS: RETURN_TO_OPTIONS_ROOT");
        return;
    }
    if (ui_depth > 0) {
        ui_page = ui_stack[--ui_depth];
        cursor = 0;
    } else if (title_options_mode.exchange(false)) {
        title_options_config_page = false;
        v2_ui_menu_open.store(false, std::memory_order_release);
        v2_ui_game_paused.store(false, std::memory_order_release);
        v2_ui_title_options_opened.store(false, std::memory_order_release);
        v2_ui_title_options_done.store(true, std::memory_order_release);
        v2_boot_trace("TITLE_OPTIONS: PRESENTER_RETURN_SIGNALLED");
    } else {
        title_options_mode.store(false, std::memory_order_release);
        v2_ui_menu_open.store(false, std::memory_order_release);
        v2_ui_game_paused.store(false, std::memory_order_release);
    }
}
static void push_game_key(SDL_Keycode key) {
    SDL_Event ev; SDL_zero(ev);
    ev.type=SDL_KEYDOWN; ev.key.type=SDL_KEYDOWN; ev.key.state=SDL_PRESSED; ev.key.keysym.sym=key;
    SDL_PushEvent(&ev);
    ev.type=SDL_KEYUP; ev.key.type=SDL_KEYUP; ev.key.state=SDL_RELEASED;
    SDL_PushEvent(&ev);
}
static void format_menu_item(Item item, char* out, size_t n) {
    const char* on=ui_text("ON","LIGADO"), *off=ui_text("OFF","DESLIGADO");
    switch (item) {
    case IT_NEW_GAME: snprintf(out,n,"%s",ui_text("NEW GAME","NOVO JOGO")); break;
    case IT_CONTINUE: snprintf(out,n,"%s",ui_text("CONTINUE","CONTINUAR")); break;
    case IT_PAUSE: snprintf(out,n,"%s [%s]",ui_text("PAUSE GAME","PAUSAR JOGO"),v2_ui_game_paused.load()?on:off); break;
    case IT_RESTART: snprintf(out,n,"%s",ui_text("RESTART LEVEL","REINICIAR FASE")); break;
    case IT_PASSWORD_EXIT: snprintf(out,n,"%s",ui_text("PASSWORD / ORIGINAL MENU","SENHA / MENU ORIGINAL")); break;
    case IT_NATIVE_PASSWORD: snprintf(out,n,"%s",ui_text("OPTIONS","CONFIGURAÇÕES")); break;
    case IT_QUIT_HOME: snprintf(out,n,"%s",ui_text("QUIT TO HOME","SAIR PARA HOME")); break;
    case IT_OPTIONS_MENU: snprintf(out,n,"%s",ui_text("OPTIONS","CONFIGURAÇÕES")); break;
    case IT_MULTI_MENU: snprintf(out,n,"%s",ui_text("MULTIPLAYER","MULTIJOGADOR")); break;
    case IT_GAME_MENU: snprintf(out,n,"%s",ui_text("GAME","JOGO")); break;
    case IT_AUDIO_MENU: snprintf(out,n,"%s",ui_text("AUDIO","ÁUDIO")); break;
    case IT_VIDEO_MENU: snprintf(out,n,"%s",ui_text("VIDEO","VÍDEO")); break;
    case IT_CONTROLS_MENU: snprintf(out,n,"%s",ui_text("CONTROLS","CONTROLES")); break;
    case IT_ACCESS_MENU: snprintf(out,n,"%s",ui_text("ACCESSIBILITY","ACESSIBILIDADE")); break;
    case IT_DATA_MENU: snprintf(out,n,"%s",ui_text("DATA","DADOS")); break;
    case IT_ABOUT_MENU: snprintf(out,n,"%s",ui_text("ABOUT","SOBRE")); break;
    case IT_ABOUT_GAME: snprintf(out,n,"%s","THE LOST VIKINGS"); break;
    case IT_ABOUT_PORT: snprintf(out,n,"%s",ui_text("COMMUNITY PORT V2","PORT DA COMUNIDADE V2")); break;
    case IT_ABOUT_DATA: snprintf(out,n,"%s",ui_text("ORIGINAL DATA.DAT REQUIRED","REQUER DATA.DAT ORIGINAL")); break;
    case IT_SAVE_MENU: snprintf(out,n,"%s",ui_text("SAVE STATE","SALVAR ESTADO")); break;
    case IT_LOAD_MENU: snprintf(out,n,"%s",ui_text("LOAD STATE","CARREGAR ESTADO")); break;
    case IT_PARALLAX: snprintf(out,n,"%s [%s]",ui_text("PARALLAX","PARALAXE"),v2_options.parallax.load()?on:off); break;
    case IT_SCENES: snprintf(out,n,"%s [%s]",ui_text("SCENES","CENAS"),v2_options.scenes.load()?on:off); break;
    case IT_BALANCE: snprintf(out,n,"%s [%s]",ui_text("SNES BALANCE","BALANCEAMENTO SNES"),v2_options.snes_balance.load()?on:off); break;
    case IT_VIKKEYS: snprintf(out,n,"%s [%s]",ui_text("KEYS 1/2/3","TECLAS 1/2/3"),v2_options.viking_keys.load()?on:off); break;
    case IT_CHARACTERS: snprintf(out,n,"%s",ui_text("CHOOSE VIKING","ESCOLHER VIKING")); break;
    case IT_LANG: {
        char lc[8]; snprintf(lc,sizeof lc,"%s",v2_locale_code_at(v2_options.language.load()));
        for(char* c=lc;*c;c++) if(*c>='a'&&*c<='z') *c-=32;
        snprintf(out,n,"%s < %s >",ui_text("GAME LANGUAGE","IDIOMA DO JOGO"),lc); break;
    }
    case IT_FINALE: snprintf(out,n,"%s [%s]",ui_text("FINALE","FINAL"),v2_options.console_finale.load()?"SNES":"PC"); break;
    case IT_SOUND: {
        static const char* const names[4]={"PC","SNES","SC55","MT32"};
        snprintf(out,n,"%s < %s >",ui_text("SOUND","SOM"),names[v2_options.sound_mode.load()%4]); break;
    }
    case IT_MUSICVOL: snprintf(out,n,"%s < %d%% >",ui_text("MUSIC VOLUME","VOLUME DA MÚSICA"),v2_options.music_volume.load()); break;
    case IT_SFXVOL: snprintf(out,n,"%s < %d%% >",ui_text("SFX VOLUME","VOLUME DOS EFEITOS"),v2_options.sfx_volume.load()); break;
    case IT_AUDIOBUF: snprintf(out,n,"%s < %d >",ui_text("AUDIO BUFFER","BUFFER DE ÁUDIO"),v2_options.audio_buffer.load()); break;
    case IT_SMOOTH: {
        static const char* const en[3]={"NONE","AUTO","ON"};
        static const char* const pt[3]={"NENHUM","AUTO","LIGADO"};
        const int v=v2_options.smooth.load()%3; snprintf(out,n,"%s < %s >",ui_text("SMOOTH","SUAVIZAÇÃO"),v2_options.ui_language.load()?pt[v]:en[v]); break;
    }
    case IT_FILTER: snprintf(out,n,"%s < %s >",ui_text("FILTER","FILTRO"),FILTER_NAMES[v2_options.filter.load()%6]); break;
    case IT_SUBPIXEL: snprintf(out,n,"SUBPIXEL [%s]",v2_options.subpixel.load()?on:off); break;
    case IT_MOTION: snprintf(out,n,"%s < %s >",ui_text("MOTION","MOVIMENTO"),v2_options.motion.load()?"EXACT":"ORIGINAL"); break;
    case IT_CAMERA: snprintf(out,n,"%s < %s >",ui_text("CAMERA","CÂMERA"),v2_options.camera.load()?"SMOOTH":"ORIGINAL"); break;
    case IT_SPLIT_SCREEN: {
        static const char* const en[4]={"SHARED","AUTO","VERTICAL","HORIZONTAL"};
        static const char* const pt[4]={"COMPARTILHADA","AUTO","VERTICAL","HORIZONTAL"};
        const int v=v2_options.split_screen.load()%4; snprintf(out,n,"%s < %s >",ui_text("SPLIT SCREEN","TELA DIVIDIDA"),v2_options.ui_language.load()?pt[v]:en[v]); break;
    }
    case IT_INTEGER: snprintf(out,n,"%s [%s]",ui_text("INTEGER SCALE","ESCALA INTEIRA"),v2_options.integer_scale.load()?on:off); break;
    case IT_BORDER: snprintf(out,n,"%s < %s >",ui_text("BORDER","BORDA"),v2_options.border.load()?ui_text("GLOW","BRILHO"):ui_text("BLACK","PRETA")); break;
    case IT_WIDE: snprintf(out,n,"%s < %s >",ui_text("WIDE SCREEN","TELA AMPLA"),v2_options.wide.load()==1?"16:10":v2_options.wide.load()==2?"16:9":"OFF"); break;
    case IT_PACING: snprintf(out,n,"%s < %s >",ui_text("PACING","SINCRONIA"),v2_options.pacing.load()?"VRR":"VSYNC"); break;
    case IT_FRAMEDLY: snprintf(out,n,"%s [%s]",ui_text("FRAME DELAY","ATRASO DE QUADRO"),v2_options.frame_delay.load()?on:off); break;
    case IT_STATS: snprintf(out,n,"%s [%s]",ui_text("STATS","ESTATÍSTICAS"),v2_options.stats.load()?on:off); break;
    case IT_SAVE: snprintf(out,n,"%s < %d >",ui_text("SAVE SLOT","SLOT DE GRAVAÇÃO"),sel_slot); break;
    case IT_LOAD: snprintf(out,n,"%s < %d >",ui_text("LOAD SLOT","SLOT DE CARREGAMENTO"),sel_slot); break;
    case IT_NET_PLAYERS: snprintf(out,n,"%s < %d >",ui_text("NETWORK PLAYERS","JOGADORES NA REDE"),v2_ui_net_players.load()); break;
    case IT_NET_DELAY: snprintf(out,n,"%s < %d >",ui_text("INPUT DELAY","ATRASO DE ENTRADA"),v2_ui_net_delay.load()); break;
    case IT_NET_HOST: snprintf(out,n,"%s < %d >",ui_text("HOST GAME","CRIAR PARTIDA"),net_port); break;
    case IT_NET_JOIN: snprintf(out,n,"%s",ui_text("JOIN GAME","ENTRAR EM PARTIDA")); break;
    case IT_UI_LANGUAGE: snprintf(out,n,"%s < %s >",ui_text("INTERFACE LANGUAGE","IDIOMA DA INTERFACE"),v2_options.ui_language.load()?"PORTUGUÊS":"ENGLISH"); break;
    case IT_HIGH_CONTRAST: snprintf(out,n,"%s [%s]",ui_text("HIGH CONTRAST","ALTO CONTRASTE"),v2_options.ui_high_contrast.load()?on:off); break;
    case IT_LEVEL: {
        const int nl=v2_ui_nlevels.load();
        if(nl>0&&sel_level_idx<nl) snprintf(out,n,"LEVEL < %02d %s >",v2_ui_levels[sel_level_idx].slot,v2_ui_levels[sel_level_idx].pw);
        else snprintf(out,n,"%s",ui_text("LEVEL NOT READY","FASE INDISPONÍVEL"));
        break;
    }
    case IT_BACK: snprintf(out,n,"%s",ui_text("BACK","VOLTAR")); break;
    default: snprintf(out,n,""); break;
    }
}
// UX stage 8 tails: in a network game the options that shape the simulation
// are the host's for everybody (they came with HELLO); changing one here would
// split the worlds at the next level
static bool net_locked() {
    if (!v2_net_active() || v2_net_peer_count() == 0) return false;
    v2_ui_toast("NOT IN A NETWORK GAME");
    return true;
}
// 2026-10-06: the same options are fixed while a recording or a replay runs — a recording
// carries them in its header once, at its start, and a replay plays the recorded world
extern "C" int v2_input_recorder_mode(void);   // v2_input_recorder.cpp (file scope: the block-scope extern trap)
static bool sim_locked() {
    if (net_locked()) return true;
    const int m = v2_input_recorder_mode();
    if (m) { v2_ui_toast(m == 1 ? "NOT WHILE RECORDING" : "NOT WHILE REPLAYING"); return true; }
    return false;
}

// the simulation-shaping options as one line, and back (v2_ui.h)
void v2_options_sim_string(char* buf, size_t n) {
    v2_options_ensure_loaded();
    snprintf(buf, n, "snes_balance=%d scenes=%d console_finale=%d wide=%d language=%s viking_keys=%d",
             (int)v2_options.snes_balance.load(), (int)v2_options.scenes.load(),
             (int)v2_options.console_finale.load(), v2_options.wide.load(), v2_options_lang_code,
             (int)v2_options.viking_keys.load());
}
void v2_options_sim_apply(const char* opts) {
    v2_options_ensure_loaded();      // the cfg first, the given values over it
    int v; char lang[16];
    const char* c = opts;
    while (*c) {
        while (*c == ' ') c++;
        if (sscanf(c, "snes_balance=%d", &v) == 1) v2_options.snes_balance = v != 0;
        else if (sscanf(c, "scenes=%d", &v) == 1) v2_options.scenes = v != 0;
        else if (sscanf(c, "console_finale=%d", &v) == 1) v2_options.console_finale = v != 0;
        else if (sscanf(c, "wide=%d", &v) == 1) v2_options.wide = (v >= 0 && v <= 2) ? v : 0;
        else if (sscanf(c, "viking_keys=%d", &v) == 1) v2_options.viking_keys = v != 0;
        else if (sscanf(c, "language=%15[A-Za-z-]", lang) == 1) { strncpy(v2_options_lang_code, lang, 7); v2_options_lang_code[7] = 0; }
        while (*c && *c != ' ') c++;
    }
}
#if defined(LOST_VIKINGS_SWITCH) && defined(LVNX_ENABLE_EMULATORS)
static SameBoyEmulator g_sameboy_emu;
static bool g_sameboy_active = false;
static MGBAGameBoyAdvance g_mgba_emu;
static bool g_mgba_browser_active = false;
static bool g_mgba_active = false;
static int g_mgba_browser_axis = 0;

static void set_emulator_session_active(bool active) {
    if (active) v2_emu_audio_reset();
    v2_ui_emulator_active.store(active, std::memory_order_release);
    if (!active) v2_emu_audio_reset();
}

static void close_sameboy_emu();
static void close_mgba_session();

static bool sameboy_is_mario_rom(const char* name) {
    static const char target[] = "mario.gb";
    if (!name) return false;
    for (std::size_t i = 0; i < sizeof target; ++i) {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if (c != target[i]) return false;
    }
    return true;
}

static void launch_sameboy_if_ready() {
    if (!v2_ui_title_screen_active.load(std::memory_order_acquire)) return;
    if (g_sameboy_active && g_sameboy_emu.active()) return;

    // Enforce a single active emulator even when this launch path is reached
    // from a browser/selection callback instead of the title hotkey toggle.
    if (g_mgba_browser_active || g_mgba_active || g_mgba_emu.active())
        close_mgba_session();

    // Match mGBA's default-ROM convention: /roms/default.gb is loaded directly.
    if (g_sameboy_emu.load_default()) {
        g_sameboy_active = true;
        set_emulator_session_active(true);
        v2_ui_menu_open.store(false, std::memory_order_release);
        v2_ui_game_paused.store(true, std::memory_order_release);
        v2_ui_toast("DEFAULT.GB");
        return;
    }

    // Backward compatibility with the existing Mario GB easter egg when no
    // default.gb is installed.
    if (!g_sameboy_emu.scan_roms() || g_sameboy_emu.rom_count() == 0) {
        v2_ui_toast(ui_text("NO GB ROM IN /roms", "SEM ROM GB EM /roms"));
        return;
    }
    std::size_t mario_index = g_sameboy_emu.rom_count();
    for (std::size_t i = 0; i < g_sameboy_emu.rom_count(); ++i) {
        if (sameboy_is_mario_rom(g_sameboy_emu.rom_name(i))) {
            mario_index = i;
            break;
        }
    }
    if (mario_index >= g_sameboy_emu.rom_count()) {
        v2_ui_toast(ui_text("ADD DEFAULT.GB OR MARIO.GB TO /roms", "COLOQUE DEFAULT.GB OU MARIO.GB EM /roms"));
        return;
    }
    if (!g_sameboy_emu.load_rom(mario_index)) {
        v2_ui_toast(ui_text("FAILED TO LOAD MARIO.GB", "FALHA AO CARREGAR MARIO.GB"));
        return;
    }

    g_sameboy_active = true;
    set_emulator_session_active(true);
    v2_ui_menu_open.store(false, std::memory_order_release);
    v2_ui_game_paused.store(true, std::memory_order_release);
    v2_ui_toast(g_sameboy_emu.rom_name(mario_index));
}

static void close_sameboy_emu() {
    set_emulator_session_active(false);
    g_sameboy_emu.close();
    g_sameboy_active = false;
    v2_ui_menu_open.store(false, std::memory_order_release);
    v2_ui_game_paused.store(false, std::memory_order_release);
}

static void close_mgba_session() {
    set_emulator_session_active(false);
    g_mgba_emu.close();
    g_mgba_browser_active = false;
    g_mgba_active = false;
    g_mgba_browser_axis = 0;
    v2_ui_menu_open.store(false, std::memory_order_release);
    v2_ui_game_paused.store(false, std::memory_order_release);
}

static void open_mgba_browser() {
    if (!v2_ui_title_screen_active.load(std::memory_order_acquire)) return;
    if (g_sameboy_active || g_sameboy_emu.active()) close_sameboy_emu();
    // R3 inicia a ROM padrao diretamente, quando disponivel.
    if (g_mgba_emu.load_default()) {
        g_mgba_browser_active = false;
        g_mgba_active = true;
        g_mgba_browser_axis = 0;
        set_emulator_session_active(true);
        v2_ui_menu_open.store(false, std::memory_order_release);
        v2_ui_game_paused.store(true, std::memory_order_release);
        return;
    }

    // Sem default.gba (ou se ela falhar), manter o navegador atual.
    if (g_mgba_emu.rom_count() == 0 && !g_mgba_emu.scan_roms()) {
        v2_ui_toast(ui_text("FAILED TO OPEN /roms", "FALHA AO ABRIR /roms"));
        return;
    }
    g_mgba_browser_active = true;
    g_mgba_active = false;
    set_emulator_session_active(true);
    g_mgba_browser_axis = 0;
    v2_ui_menu_open.store(false, std::memory_order_release);
    v2_ui_game_paused.store(true, std::memory_order_release);
}

static bool title_emulator_hotkeys_allowed() {
    const bool gameplay = v2_ui_gameplay_active.load(std::memory_order_acquire);
    const bool overlay = v2_ui_menu_open.load(std::memory_order_acquire);
    const bool options = title_options_mode.load(std::memory_order_acquire) ||
                         v2_ui_title_options_request.load(std::memory_order_acquire) ||
                         v2_ui_title_options_opened.load(std::memory_order_acquire);
    const bool password = v2_ui_password_screen_active.load(std::memory_order_acquire) ||
                          v2_ui_title_password_request.load(std::memory_order_acquire);
    const bool allowed = !gameplay && !overlay && !options && !password;

    char trace[192];
    snprintf(trace, sizeof(trace),
             "EMU_HOTKEY: allowed=%d gameplay=%d overlay=%d options=%d password=%d",
             allowed ? 1 : 0, gameplay ? 1 : 0, overlay ? 1 : 0,
             options ? 1 : 0, password ? 1 : 0);
    v2_boot_trace(trace);
    return allowed;
}

static void toggle_sameboy_from_title() {
    if (!title_emulator_hotkeys_allowed()) return;
    if (g_sameboy_active || g_sameboy_emu.active()) {
        close_sameboy_emu();
        return;
    }
    if (g_mgba_browser_active || g_mgba_active || g_mgba_emu.active()) {
        close_mgba_session();
    }
    launch_sameboy_if_ready();
}

static void toggle_mgba_from_title() {
    if (!title_emulator_hotkeys_allowed()) return;
    if (g_mgba_browser_active || g_mgba_active || g_mgba_emu.active()) {
        close_mgba_session();
        return;
    }
    if (g_sameboy_active || g_sameboy_emu.active()) {
        close_sameboy_emu();
    }
    open_mgba_browser();
}

static void launch_mgba_selected_rom() {
    if (g_sameboy_active || g_sameboy_emu.active()) close_sameboy_emu();
    if (!g_mgba_emu.load_selected()) {
        v2_ui_toast(ui_text("FAILED TO LOAD GBA ROM", "FALHA AO CARREGAR ROM GBA"));
        return;
    }
    g_mgba_browser_active = false;
    g_mgba_active = true;
    g_mgba_browser_axis = 0;
    v2_ui_menu_open.store(false, std::memory_order_release);
    v2_ui_game_paused.store(true, std::memory_order_release);
}
#endif

void v2_ui_shutdown() {
    v2_ui_inventory_open.store(false, std::memory_order_release);
    v2_ui_inventory_nav_edges.store(0, std::memory_order_release);
#if defined(LOST_VIKINGS_SWITCH) && defined(LVNX_ENABLE_EMULATORS)
    if (g_sameboy_active || g_sameboy_emu.active()) close_sameboy_emu();
    else g_sameboy_emu.close();
    if (g_mgba_browser_active || g_mgba_active || g_mgba_emu.active()) close_mgba_session();
    else g_mgba_emu.close();
#endif
}

static void activate() {
    if (lv2_preview_screen) { lv2_preview_screen = false; return; }
    if (character_screen) {
        if (v2_net_active()) { v2_ui_toast(ui_text("NOT IN A NETWORK GAME","INDISPONÍVEL EM JOGO EM REDE")); return; }
        v2_ui_req_character = character_choice * 2;
        character_screen = false;
        ui_started = true;
        v2_ui_menu_open = false;
        return;
    }
    const Item action = menu_item_at(cursor);
    if (title_options_mode.load(std::memory_order_acquire)) {
        char activate_trace[192];
        snprintf(activate_trace, sizeof(activate_trace),
                 "TITLE_OPTIONS: ACTIVATE_DIAG page=%d depth=%d cursor=%d item=%d is_password=%d",
                 (int)ui_page, ui_depth, cursor, (int)action,
                 action == IT_NATIVE_PASSWORD ? 1 : 0);
        v2_boot_trace(activate_trace);
    }
    switch (action) {
    case IT_NEW_GAME:
        ui_started=true; ui_depth=0; ui_page=PAGE_GAME;
        v2_ui_game_paused=false; v2_ui_menu_open=false;
        push_game_key(SDLK_RETURN);
        break;
    case IT_QUIT_HOME: {
        extern bool need_quit;
        v2_net_shutdown();
#ifdef LOST_VIKINGS_SWITCH
        // The general channel is available to LibraryApplet (homebrew applet mode).
        // For Application mode, use the ordinary orderly shutdown path below.
        if (appletGetAppletType() == AppletType_LibraryApplet) {
            const Result rc = libappletRequestHomeMenu();
            if (R_FAILED(rc))
                fprintf(stderr, "V2-UI: HOME menu request failed: 0x%08X\\n", (unsigned)rc);
        }
#endif
        need_quit=true;
        v2_ui_menu_open=false;
        break;
    }
    case IT_OPTIONS_MENU: push_page(PAGE_OPTIONS); break;
    case IT_MULTI_MENU: push_page(PAGE_MULTIPLAYER); break;
    case IT_GAME_MENU: push_page(PAGE_GAME_OPTIONS); break;
    case IT_AUDIO_MENU: push_page(PAGE_AUDIO); break;
    case IT_VIDEO_MENU: push_page(PAGE_VIDEO); break;
    case IT_CONTROLS_MENU: push_page(PAGE_CONTROLS); break;
    case IT_ACCESS_MENU: push_page(PAGE_ACCESSIBILITY); break;
    case IT_DATA_MENU: push_page(PAGE_DATA); break;
    case IT_ABOUT_MENU: push_page(PAGE_ABOUT); break;
    case IT_SAVE_MENU: push_page(PAGE_SAVE_SLOT); break;
    case IT_LOAD_MENU: push_page(PAGE_LOAD_SLOT); break;
    case IT_BACK: back_page(); break;
    case IT_UI_LANGUAGE: v2_options.ui_language=!v2_options.ui_language.load(); v2_options_save(); break;
    case IT_HIGH_CONTRAST: v2_options.ui_high_contrast=!v2_options.ui_high_contrast.load(); v2_options_save(); break;
    case IT_CONTINUE: ui_started=true; v2_ui_game_paused=false; v2_ui_menu_open=false; break;
    case IT_PAUSE:
        if(v2_net_active()) v2_ui_toast(ui_text("CANNOT PAUSE NETWORK GAME","NÃO É POSSÍVEL PAUSAR JOGO EM REDE"));
        else v2_ui_game_paused=!v2_ui_game_paused.load();
        break;
    case IT_RESTART:
        if(v2_net_active()) v2_ui_toast(ui_text("NOT IN A NETWORK GAME","INDISPONÍVEL EM JOGO EM REDE"));
        else { v2_ui_req_restart=true; v2_ui_game_paused=false; v2_ui_menu_open=false; }
        break;
    case IT_NATIVE_PASSWORD:
        v2_boot_trace("TITLE_OPTIONS: NATIVE_PASSWORD_SELECTED");
        v2_ui_title_password_request.store(true, std::memory_order_release);
        ui_depth = 0;
        back_page();
        v2_boot_trace("TITLE_OPTIONS: NATIVE_PASSWORD_HANDOFF_QUEUED");
        break;
    case IT_PASSWORD_EXIT:
        if(v2_net_active()) v2_ui_toast(ui_text("NOT IN A NETWORK GAME","INDISPONÍVEL EM JOGO EM REDE"));
        else { ui_started=true; v2_ui_game_paused=false; v2_ui_menu_open=false; push_game_key(SDLK_ESCAPE); }
        break;
    case IT_PARALLAX: v2_options.parallax=!v2_options.parallax.load(); v2_options_save(); break;
    case IT_SCENES: if(sim_locked()) break; v2_options.scenes=!v2_options.scenes.load(); v2_options_save(); break;
    case IT_BALANCE: if(sim_locked()) break; v2_options.snes_balance=!v2_options.snes_balance.load(); v2_options_save(); v2_ui_toast(ui_text("SNES BALANCE: NEXT LEVEL","BALANCEAMENTO SNES: PRÓXIMA FASE")); break;
    case IT_VIKKEYS: if(sim_locked()) break; v2_options.viking_keys=!v2_options.viking_keys.load(); v2_options_save(); break;
    case IT_CHARACTERS: character_screen=true; character_choice=0; break;
    case IT_LV2_PREVIEW: lv2_preview_screen=true; lv2_preview_focus=0; lv2_preview_row=0; break;
    case IT_LANG: {
        if(sim_locked()) break;
        const int n=v2_locale_count();
        if(n>1) { v2_options.language=(v2_options.language.load()+1)%n; v2_options_save(); }
        else v2_ui_toast(ui_text("NO GAME LANGUAGE BANKS FOUND","NENHUM BANCO DE IDIOMA DO JOGO"));
        break;
    }
    case IT_SMOOTH: v2_options.smooth=(v2_options.smooth.load()+1)%3; v2_options_save(); break;
    case IT_FINALE: if(sim_locked()) break; v2_options.console_finale=!v2_options.console_finale.load(); v2_options_save(); v2_ui_toast(ui_text("FINALE: NEXT LOAD","FINAL: PRÓXIMO CARREGAMENTO")); break;
    case IT_FILTER: v2_options.filter=filter_step(v2_options.filter.load(),1); v2_options_save(); break;
    case IT_SUBPIXEL: v2_options.subpixel=!v2_options.subpixel.load(); v2_options_save(); break;
    case IT_MOTION: v2_options.motion=v2_options.motion.load()?0:1; v2_options_save(); break;
    case IT_CAMERA: v2_options.camera=v2_options.camera.load()?0:1; v2_options_save(); break;
    case IT_SPLIT_SCREEN: v2_options.split_screen=(v2_options.split_screen.load()+1)%4; v2_options_save(); break;
    case IT_INTEGER: v2_options.integer_scale=!v2_options.integer_scale.load(); v2_options_save(); break;
    case IT_BORDER: v2_options.border=(v2_options.border.load()+1)%2; v2_options_save(); break;
    case IT_WIDE: if(sim_locked()) break; v2_options.wide=(v2_options.wide.load()+1)%3; v2_options_save(); v2_ui_toast(ui_text("WIDE: NEXT LEVEL","TELA AMPLA: PRÓXIMA FASE")); break;
    case IT_SOUND: v2_options.sound_mode=(v2_options.sound_mode.load()+1)%4; v2_options_save(); v2_ui_toast(ui_text("SOUND MODE UPDATED","MODO DE SOM ATUALIZADO")); break;
    case IT_MUSICVOL: v2_options.music_volume=(v2_options.music_volume.load()+10)%110; v2_options_save(); break;
    case IT_SFXVOL: v2_options.sfx_volume=(v2_options.sfx_volume.load()+10)%110; v2_options_save(); break;
    case IT_AUDIOBUF: {
        const int b=v2_options.audio_buffer.load();
        v2_options.audio_buffer=(b==256)?512:(b==512)?1024:256;
        v2_options_save(); v2_ui_toast(ui_text("AUDIO BUFFER: NEXT START","BUFFER DE ÁUDIO: PRÓXIMA INICIALIZAÇÃO")); break;
    }
    case IT_PACING: v2_options.pacing=(v2_options.pacing.load()+1)%2; v2_options_save(); break;
    case IT_FRAMEDLY: v2_options.frame_delay=!v2_options.frame_delay.load(); v2_options_save(); break;
    case IT_STATS: v2_options.stats=!v2_options.stats.load(); v2_options_save(); break;
    case IT_NET_PLAYERS: v2_ui_net_players=(v2_ui_net_players.load()==3)?2:3; break;
    case IT_NET_DELAY: v2_ui_net_delay=v2_ui_net_delay.load()%8+1; break;
    case IT_NET_HOST:
        if(v2_net_active()) { v2_ui_toast(ui_text("ALREADY IN A NETWORK GAME","JÁ ESTÁ EM UM JOGO EM REDE")); break; }
        ui_started=true; v2_ui_req_net_host=net_port; v2_ui_menu_open=false; break;
    case IT_NET_JOIN:
        if(v2_net_active()) { v2_ui_toast(ui_text("ALREADY IN A NETWORK GAME","JÁ ESTÁ EM UM JOGO EM REDE")); break; }
        editing_addr=true; break;
    case IT_LEVEL:
        if(v2_ui_nlevels.load()>0) { v2_ui_req_level=v2_ui_levels[sel_level_idx].slot; v2_ui_menu_open=false; }
        break;
    case IT_SAVE:
        v2_ui_game_paused=false; v2_ui_req_save=sel_slot;
        v2_ui_toast(ui_text("SAVING STATE...","SALVANDO ESTADO...")); break;
    case IT_LOAD:
        ui_started=true; v2_ui_game_paused=false; v2_ui_req_load=sel_slot;
        v2_ui_toast(ui_text("LOADING STATE...","CARREGANDO ESTADO...")); break;
    default: break;
    }
}
static void adjust(int d) {
    const Item action=menu_item_at(cursor);
    if(lv2_preview_screen) { lv2_preview_focus=(lv2_preview_focus+d+2)%2; return; }
    if(character_screen) { character_choice=(character_choice+d+3)%3; return; }
    switch(action) {
    case IT_PARALLAX: case IT_SCENES: case IT_BALANCE: case IT_VIKKEYS: case IT_FINALE:
    case IT_SUBPIXEL: case IT_MOTION: case IT_CAMERA: case IT_INTEGER:
    case IT_PACING: case IT_FRAMEDLY: case IT_STATS: case IT_HIGH_CONTRAST: case IT_UI_LANGUAGE:
        activate(); break;
    case IT_SMOOTH: v2_options.smooth=(v2_options.smooth.load()+d+3)%3; v2_options_save(); break;
    case IT_SOUND: v2_options.sound_mode=(v2_options.sound_mode.load()+d+4)%4; v2_options_save(); break;
    case IT_FILTER: v2_options.filter=filter_step(v2_options.filter.load(),d); v2_options_save(); break;
    case IT_BORDER: v2_options.border=(v2_options.border.load()+d+2)%2; v2_options_save(); break;
    case IT_WIDE: if(sim_locked()) break; v2_options.wide=(v2_options.wide.load()+d+3)%3; v2_options_save(); v2_ui_toast(ui_text("WIDE: NEXT LEVEL","TELA AMPLA: PRÓXIMA FASE")); break;
    case IT_SPLIT_SCREEN: v2_options.split_screen=(v2_options.split_screen.load()+d+4)%4; v2_options_save(); break;
    case IT_LANG: {
        if(sim_locked()) break;
        const int n=v2_locale_count();
        if(n>1) { v2_options.language=(v2_options.language.load()+d+n)%n; v2_options_save(); }
        break;
    }
    case IT_MUSICVOL: {
        const int v=v2_options.music_volume.load()+10*d;
        v2_options.music_volume=v<0?0:v>100?100:v; v2_options_save(); break;
    }
    case IT_SFXVOL: {
        const int v=v2_options.sfx_volume.load()+10*d;
        v2_options.sfx_volume=v<0?0:v>100?100:v; v2_options_save(); break;
    }
    case IT_AUDIOBUF: {
        const int b=v2_options.audio_buffer.load();
        v2_options.audio_buffer=d>0?((b==256)?512:(b==512)?1024:256):((b==1024)?512:(b==512)?256:1024);
        v2_options_save(); v2_ui_toast(ui_text("AUDIO BUFFER: NEXT START","BUFFER DE ÁUDIO: PRÓXIMA INICIALIZAÇÃO")); break;
    }
    case IT_NET_PLAYERS: activate(); break;
    case IT_NET_DELAY: v2_ui_net_delay=(v2_ui_net_delay.load()-1+d+8)%8+1; break;
    case IT_NET_HOST: net_port=(net_port+d<1024)?1024:(net_port+d>65535)?65535:net_port+d; break;
    case IT_SAVE: case IT_LOAD: sel_slot=(sel_slot-1+d+9)%9+1; break;
    case IT_LEVEL: { const int n=v2_ui_nlevels.load(); if(n>0) sel_level_idx=(sel_level_idx+d+n)%n; break; }
    default: break;
    }
}
// the JOIN line's address editor: letters, digits, '.', ':', '-', BACKSPACE; RETURN connects, ESC cancels
static bool edit_addr_key(SDL_Keycode k) {
    std::string a = v2_ui_net_addr;
    if (k == SDLK_ESCAPE) { editing_addr = false; return true; }
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
        editing_addr = false;
        if (!a.empty()) { ui_started = true; ui_page = PAGE_GAME; ui_depth = 0; v2_ui_req_net_join = true; v2_ui_menu_open = false; }
        return true;
    }
    if (k == SDLK_BACKSPACE) { if (!a.empty()) a.pop_back(); }
    else if ((k >= 'a' && k <= 'z') || (k >= '0' && k <= '9') || k == '.' || k == ':' || k == '-') { if (a.size() < 60) a.push_back((char)k); }
    else if (k >= SDLK_KP_1 && k <= SDLK_KP_9) { if (a.size() < 60) a.push_back((char)('1' + (k - SDLK_KP_1))); }
    else if (k == SDLK_KP_0) { if (a.size() < 60) a.push_back('0'); }
    else if (k == SDLK_KP_PERIOD) { if (a.size() < 60) a.push_back('.'); }
    else return true;
    snprintf(v2_ui_net_addr, sizeof v2_ui_net_addr, "%s", a.c_str());
    return true;
}

// Overlay toggle: controller START (+) or keyboard Q+E; opening it does not pause the game.
static void menu_toggle(bool joycon_source = false) {
    if (title_options_mode.load()) return;
    if (!v2_ui_gameplay_active.load(std::memory_order_acquire)) return;

    reset_pad_navigation();

    if (v2_ui_menu_open.load()) {
        v2_ui_menu_open.store(false, std::memory_order_release);
        v2_ui_game_paused.store(false, std::memory_order_release);
        character_screen = false;
        lv2_preview_screen = false;
        editing_addr = false;
    } else {
        ui_depth = 0;
        ui_page = PAGE_GAME;
        cursor = 0;
        character_screen = false;
        lv2_preview_screen = false;
        editing_addr = false;
        v2_ui_menu_open.store(true, std::memory_order_release);

        // Joy-Con separado pausa porque não sobra controle para movimentação.
        // A opção PAUSA NO MENU congela o jogo enquanto o menu rápido está aberto.
        v2_ui_game_paused.store(joycon_source || v2_options.menu_pause.load(), std::memory_order_release);
    }
#if LVNX_RUST_MENU_PATCH
    lvnx_rust_menu_set_open(v2_ui_menu_open.load(std::memory_order_acquire) ? 1u : 0u, SDL_GetTicks());
#endif
}
#if LVNX_RUST_MENU_PATCH
static void lvnx_rust_menu_close_from_ui() {
    v2_ui_menu_open.store(false, std::memory_order_release);
    v2_ui_game_paused.store(false, std::memory_order_release);
    v2_ui_title_options_opened.store(false, std::memory_order_release);
    lvnx_rust_menu_set_open(0u, SDL_GetTicks());
}
static void lvnx_rust_menu_adjust_option(uint32_t id, int dir) {
    v2_options_ensure_loaded();
    const int up = dir >= 0 ? 1 : -1;   // left/right step; toggles ignore it
    switch (id) {
    case 1: v2_options.parallax = !v2_options.parallax.load(); break;
    case 2: if (sim_locked()) return; v2_options.scenes = !v2_options.scenes.load(); break;
    case 3: if (sim_locked()) return; v2_options.snes_balance = !v2_options.snes_balance.load(); v2_ui_toast("SNES BALANCE: NEXT LEVEL"); break;
    case 4: if (sim_locked()) return; v2_options.viking_keys = !v2_options.viking_keys.load(); break;
    case 5: {
        if (sim_locked()) return;
        const int n = v2_locale_count();
        if (n > 1) v2_options.language = (v2_options.language.load() + up + n) % n;
        else { v2_ui_toast("NO LANGUAGE BANKS FOUND"); return; }
        break;
    }
    case 6: if (sim_locked()) return; v2_options.console_finale = !v2_options.console_finale.load(); v2_ui_toast("FINALE: NEXT LOAD"); break;
    case 7: v2_options.smooth = (v2_options.smooth.load() + up + 3) % 3; break;
    case 8: v2_options.filter = filter_step(v2_options.filter.load(), up); break;
    case 9: v2_options.integer_scale = !v2_options.integer_scale.load(); break;
    case 10: v2_options.border = (v2_options.border.load() + up + 2) % 2; break;
    case 11: if (sim_locked()) return; v2_options.wide = (v2_options.wide.load() + up + 3) % 3; v2_ui_toast("WIDE: NEXT LEVEL"); break;
    case 12: {
        v2_options.sound_mode = (v2_options.sound_mode.load() + up + 4) % 4;
        const int m = v2_options.sound_mode.load();
        v2_ui_toast(m == 1 ? "SOUND: SNES (NEXT LEVEL)" : m == 2 ? "SOUND: SC-55" : m == 3 ? "SOUND: MT-32" : "SOUND: PC");
        break;
    }
    case 13: v2_options.music_volume = (v2_options.music_volume.load() + 10 * up + 110) % 110; break;
    case 14: v2_options.sfx_volume = (v2_options.sfx_volume.load() + 10 * up + 110) % 110; break;
    case 15: {
        const int b = v2_options.audio_buffer.load();
        v2_options.audio_buffer = up > 0 ? ((b == 256) ? 512 : (b == 512) ? 1024 : 256)
                                        : ((b == 1024) ? 512 : (b == 512) ? 256 : 1024);
        v2_ui_toast("AUDIO BUFFER: NEXT START");
        break;
    }
    case 16: v2_options.pacing = (v2_options.pacing.load() + up + 2) % 2; break;
    case 17: v2_options.frame_delay = !v2_options.frame_delay.load(); break;
    case 18: v2_options.stats = !v2_options.stats.load(); break;
    case 19: v2_options.ui_language = !v2_options.ui_language.load(); break;
    case 20: v2_options.ui_high_contrast = !v2_options.ui_high_contrast.load(); break;
    case 21: v2_options.subpixel = !v2_options.subpixel.load(); break;
    case 24: v2_options.split_screen = (v2_options.split_screen.load() + up + 4) % 4; break;
    case 25: v2_options.menu_opacity = v2_options.menu_opacity.load() + 10 * up < 40 ? 40
                                    : v2_options.menu_opacity.load() + 10 * up > 100 ? 100
                                    : v2_options.menu_opacity.load() + 10 * up; break;
    case 26: v2_options.inventory_mouse = !v2_options.inventory_mouse.load(); break;
    case 27: v2_options.cursor_viking = (v2_options.cursor_viking.load() + up + 6) % 6; break;
    case 28: v2_options.menu_pause = !v2_options.menu_pause.load(); break;
    case 29: g_quick_slot = (g_quick_slot.load() % 9) + 1; break;
    default: return;
    }
    v2_options_save();
}
extern "C" uint32_t lvnx_rust_menu_option_text(uint32_t id, uint32_t english, char* output, uint32_t capacity) {
    if (!output || capacity == 0) return 0;
    v2_options_ensure_loaded();
    output[0] = 0;
    const char* on = english ? "ON" : "SIM";
    const char* off = english ? "OFF" : "NAO";
    static const char* const SMOOTH[3] = { "NONE", "AUTO", "ON" };
    static const char* const FILTER[6] = { "NEAREST", "SHARP", "LINEAR", "XBRZ", "HQX", "NONE" };
    static const char* const WIDE[3] = { "OFF", "16:10", "16:9" };
    static const char* const SOUND[4] = { "PC", "SNES", "SC55", "MT32" };
    switch (id) {
    case 1: snprintf(output, capacity, "%s [%s]", english ? "PARALLAX" : "PARALAXE", v2_options.parallax.load() ? on : off); break;
    case 2: snprintf(output, capacity, "%s [%s]", english ? "SCENES" : "CENAS", v2_options.scenes.load() ? on : off); break;
    case 3: snprintf(output, capacity, "SNES BALANCE [%s]", v2_options.snes_balance.load() ? on : off); break;
    case 4: snprintf(output, capacity, "%s 1/2/3 [%s]", english ? "VIKING KEYS" : "TECLAS VIKING", v2_options.viking_keys.load() ? on : off); break;
    case 5: {
        const int n = v2_locale_count();
        const int idx = n > 0 ? (v2_options.language.load() % n) : 0;
        const char* code = n > 0 ? v2_locale_code_at(idx) : "EN";
        snprintf(output, capacity, "%s < %.12s >", english ? "GAME LANGUAGE" : "IDIOMA JOGO", code ? code : "EN");
        break;
    }
    case 6: snprintf(output, capacity, "%s < %s >", english ? "CONSOLE FINALE" : "FINAL CONSOLE", v2_options.console_finale.load() ? "SNES" : "PC"); break;
    case 7: snprintf(output, capacity, "%s < %s >", english ? "SMOOTH" : "SUAVIZACAO", SMOOTH[v2_options.smooth.load() % 3]); break;
    case 8: snprintf(output, capacity, "%s < %s >", english ? "FILTER" : "FILTRO", FILTER[v2_options.filter.load() % 6]); break;
    case 9: snprintf(output, capacity, "%s [%s]", english ? "INTEGER SCALE" : "ESCALA INTEIRA", v2_options.integer_scale.load() ? on : off); break;
    case 10: snprintf(output, capacity, "%s < %s >", english ? "BORDER" : "BORDA", v2_options.border.load() ? (english ? "GLOW" : "BRILHO") : (english ? "BLACK" : "PRETA")); break;
    case 11: snprintf(output, capacity, "%s < %s >", english ? "WIDE SCREEN" : "TELA AMPLA", WIDE[v2_options.wide.load() % 3]); break;
    case 12: snprintf(output, capacity, "%s < %s >", english ? "SOUND" : "SOM", SOUND[v2_options.sound_mode.load() % 4]); break;
    case 13: snprintf(output, capacity, "%s < %3d%% >", english ? "MUSIC VOL" : "VOL MUSICA", v2_options.music_volume.load()); break;
    case 14: snprintf(output, capacity, "%s < %3d%% >", english ? "SFX VOL" : "VOL EFEITOS", v2_options.sfx_volume.load()); break;
    case 15: snprintf(output, capacity, "%s < %d >", english ? "AUDIO BUFFER" : "BUFFER AUDIO", v2_options.audio_buffer.load()); break;
    case 16: snprintf(output, capacity, "PACING < %s >", v2_options.pacing.load() ? "VRR" : "VSYNC"); break;
    case 17: snprintf(output, capacity, "FRAME DELAY [%s]", v2_options.frame_delay.load() ? on : off); break;
    case 18: snprintf(output, capacity, "STATS [%s]", v2_options.stats.load() ? on : off); break;
    case 19: snprintf(output, capacity, "%s < %s >", english ? "UI LANGUAGE" : "IDIOMA MENU", v2_options.ui_language.load() ? "PT-BR" : "EN"); break;
    case 20: snprintf(output, capacity, "%s [%s]", english ? "HIGH CONTRAST" : "ALTO CONTRASTE", v2_options.ui_high_contrast.load() ? on : off); break;
    case 21: snprintf(output, capacity, "%s [%s]", "SUBPIXEL", v2_options.subpixel.load() ? on : off); break;
    case 22: snprintf(output, capacity, "%s", english ? "MOTION - NOT AVAILABLE" : "MOVIMENTO - INDISPONIVEL"); break;
    case 23: snprintf(output, capacity, "%s", english ? "CAMERA - REQUIRES SUBPIXEL" : "CAMERA - REQUER SUBPIXEL"); break;
    case 24: {
        static const char* const SPLIT[4] = { "SHARED", "AUTO", "VERTICAL", "HORIZONTAL" };
        static const char* const SPLIT_PT[4] = { "COMPARTILHADA", "AUTO", "VERTICAL", "HORIZONTAL" };
        const int mode = v2_options.split_screen.load() % 4;
        snprintf(output, capacity, "%s < %s >", english ? "SPLIT SCREEN" : "TELA DIVIDIDA", english ? SPLIT[mode] : SPLIT_PT[mode]);
        break;
    }
    case 25: snprintf(output, capacity, "%s < %d%% >", english ? "MENU OPACITY" : "OPACIDADE MENU", v2_options.menu_opacity.load()); break;
    case 26: snprintf(output, capacity, "%s < %s >", english ? "INVENTORY CURSOR" : "CURSOR INVENTARIO",
                      v2_options.inventory_mouse.load() ? "MOUSE" : (english ? "ORIGINAL" : "ORIGINAL")); break;
    case 27: {
        static const char* const NAMES[6] = { "AUTO", "ERIK", "BALEOG", "OLAF", "FANG", "SCORCH" };
        snprintf(output, capacity, "%s < %s >", english ? "VIKING CURSOR" : "CURSOR VIKING", NAMES[v2_options.cursor_viking.load() % 6]);
        break;
    }
    case 28: snprintf(output, capacity, "%s [%s]", english ? "PAUSE IN MENU" : "PAUSA NO MENU", v2_options.menu_pause.load() ? on : off); break;
    case 29: snprintf(output, capacity, "%s < %d >", english ? "STATE SLOT" : "SLOT DE ESTADO", g_quick_slot.load()); break;
    default: snprintf(output, capacity, "OPTION UNAVAILABLE"); break;
    }
    return (uint32_t)strlen(output);
}
static void lvnx_rust_menu_run_action(int action) {
    if (action >= 101 && action <= 129) {
        lvnx_rust_menu_adjust_option((uint32_t)(action - 100), +1);
        return;
    }
    switch (action) {
    case 1: // CONTINUAR
        lvnx_rust_menu_close_from_ui();
        break;
    case 2: // REINICIAR FASE
        if (v2_net_active()) {
            v2_ui_toast("INDISPONIVEL EM JOGO EM REDE");
        } else {
            v2_ui_req_restart.store(true, std::memory_order_release);
            lvnx_rust_menu_close_from_ui();
        }
        break;
    case 3: // SALVAR ESTADO
        v2_ui_game_paused.store(false, std::memory_order_release);
        v2_ui_req_save.store(g_quick_slot.load(), std::memory_order_release);
        v2_ui_toast("SALVANDO ESTADO...");
        lvnx_rust_menu_close_from_ui();
        break;
    case 4: // CARREGAR ESTADO
        v2_ui_game_paused.store(false, std::memory_order_release);
        v2_ui_req_load.store(g_quick_slot.load(), std::memory_order_release);
        v2_ui_toast("CARREGANDO ESTADO...");
        lvnx_rust_menu_close_from_ui();
        break;
    case 20: // EMULADORES
        v2_ui_toast("STATUS DO PATCH EMULADORES");
        break;
    case 21: // MULTIPLAYER
        v2_ui_toast("PATCH MULTIPLAYER INDEPENDENTE");
        break;
    default:
        break;
    }
}
static bool lvnx_rust_menu_is_open() {
    if (!v2_ui_menu_open.load(std::memory_order_acquire)) {
        lvnx_rust_menu_set_open(0u, SDL_GetTicks());
        return false;
    }
    return true;
}
static void lvnx_rust_menu_go_back() {
    if (!lvnx_rust_menu_is_open()) return;
    if (lvnx_rust_menu_back() != 0) lvnx_rust_menu_close_from_ui();
}
static void lvnx_rust_menu_confirm() {
    if (!lvnx_rust_menu_is_open()) return;
    const int action = lvnx_rust_menu_activate();
    if (action != 0) lvnx_rust_menu_run_action(action);
}
// L2/R2 on the port menu: change the highlighted option by one step; R2 on a
// non-adjustable item activates it (a plain click).
static void lvnx_rust_menu_trigger(int dir) {
    if (!lvnx_rust_menu_is_open()) return;
    const int action = lvnx_rust_menu_activate();
    const uint32_t id = (action >= 101 && action <= 129) ? (uint32_t)(action - 100) : 0u;
    if (id != 0) lvnx_rust_menu_adjust_option(id, dir);
    else if (dir > 0) lvnx_rust_menu_confirm();
}
#endif



// L3 toggles SameBoy and R3 toggles mGBA only on the title screen; neither is a gameplay/menu action.
namespace {
enum PadNav { NAV_NONE = 0, NAV_UP, NAV_DOWN, NAV_LEFT, NAV_RIGHT };
int      g_nav_held = NAV_NONE;        // the direction currently held (d-pad or stick), for the repeat
uint32_t g_nav_next_ms = 0;            // when the held direction fires again
int16_t  g_nav_ax = 0, g_nav_ay = 0;   // menu navigation axes
int16_t  g_inventory_nav_ax = 0, g_inventory_nav_ay = 0;
int      g_inventory_stick_nav = NAV_NONE;
uint32_t g_inventory_nav_next_ms = 0;
// MOUSE inventory cursor (option CURSOR INVENTARIO): a free pointer on the
// right stick; the game's slot selection chases it through the same nav-edge
// channel the d-pad uses.
static float   g_inv_ptr_x = 160.0f, g_inv_ptr_y = 208.0f;
static int16_t g_inv_ptr_ax = 0, g_inv_ptr_ay = 0;
static bool    g_inv_ptr_seeded = false;
bool g_l2_pressed = false, g_r2_pressed = false; // L2/R2 adjust the highlighted option
const int NAV_DEADZONE = 16000;        // the pads' dead zone (v2_coop.cpp dir_bits)
const uint32_t NAV_REPEAT_DELAY_MS = 400, NAV_REPEAT_MS = 100;

// V2_UI_TRACE=1: one line per menu action taken from a controller (the stands)
void ui_trace(const char* what) {
    static int on = -1; if (on < 0) on = getenv("V2_UI_TRACE") ? 1 : 0;
    if (on) fprintf(stderr, "V2-UI-PAD: %s -> menu=%d cursor=%d parallax=%d scenes=%d snes_balance=%d\n", what,
                    v2_ui_menu_open.load() ? 1 : 0, cursor, (int)v2_options.parallax.load(), (int)v2_options.scenes.load(), (int)v2_options.snes_balance.load());
}
void nav_fire(int nav) {
#if LVNX_RUST_MENU_PATCH
    if (v2_ui_menu_open.load(std::memory_order_acquire) && !title_options_mode.load(std::memory_order_acquire)) {
        uint32_t direction = 0xFFFFFFFFu;
        switch (nav) {
        case NAV_UP: direction = 0; break;
        case NAV_DOWN: direction = 1; break;
        case NAV_LEFT: direction = 2; break;
        case NAV_RIGHT: direction = 3; break;
        default: break;
        }
        if (direction != 0xFFFFFFFFu) lvnx_rust_menu_navigate(direction);
        return;
    }
#endif
    if (lv2_preview_screen) {
        if (nav == NAV_LEFT || nav == NAV_RIGHT) lv2_preview_focus = 1 - lv2_preview_focus;
        if (nav == NAV_UP) lv2_preview_row = (lv2_preview_row + 8) % 9;
        if (nav == NAV_DOWN) lv2_preview_row = (lv2_preview_row + 1) % 9;
        return;
    }
    if (character_screen) {
        if (nav == NAV_LEFT || nav == NAV_UP) character_choice = (character_choice + 2) % 3;
        if (nav == NAV_RIGHT || nav == NAV_DOWN) character_choice = (character_choice + 1) % 3;
        return;
    }
    if (editing_addr) { if (nav == NAV_LEFT || nav == NAV_RIGHT) return; }   // the address line takes letters only
    switch (nav) {
    case NAV_UP:    cursor = (cursor - 1 + n_items()) % n_items(); break;
    case NAV_DOWN:  cursor = (cursor + 1) % n_items(); break;
    case NAV_LEFT:  adjust(-1); break;
    case NAV_RIGHT: adjust(+1); break;
    default: break;
    }
    ui_trace(nav == NAV_UP ? "up" : nav == NAV_DOWN ? "down" : nav == NAV_LEFT ? "left" : "right");
}
void nav_press(int nav) {
    nav_fire(nav);
    g_nav_held = nav; g_nav_next_ms = SDL_GetTicks() + NAV_REPEAT_DELAY_MS;
}
void nav_release(int nav) { if (g_nav_held == nav) g_nav_held = NAV_NONE; }
uint16_t inventory_nav_bit(int nav) {
    switch (nav) {
    case NAV_UP: return 0x0800;
    case NAV_DOWN: return 0x0400;
    case NAV_LEFT: return 0x0200;
    case NAV_RIGHT: return 0x0100;
    default: return 0;
    }
}
int inventory_nav_of_stick() {
    const int ax = g_inventory_nav_ax, ay = g_inventory_nav_ay;
    if (ax > -NAV_DEADZONE && ax < NAV_DEADZONE &&
        ay > -NAV_DEADZONE && ay < NAV_DEADZONE) return NAV_NONE;
    if ((ax < 0 ? -ax : ax) >= (ay < 0 ? -ay : ay))
        return ax < 0 ? NAV_LEFT : NAV_RIGHT;
    return ay < 0 ? NAV_UP : NAV_DOWN;
}
void inventory_nav_press(int nav) {
    if (g_inventory_stick_nav == nav) return;
    g_inventory_stick_nav = nav;
    if (nav == NAV_NONE) {
        g_inventory_nav_next_ms = 0;
        return;
    }
    v2_ui_inventory_nav_edges.fetch_or(inventory_nav_bit(nav), std::memory_order_release);
    g_inventory_nav_next_ms = SDL_GetTicks() + NAV_REPEAT_DELAY_MS;
}
int nav_of_button(Uint8 b) {
    switch (b) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP:    return NAV_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  return NAV_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  return NAV_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return NAV_RIGHT;
    default: return NAV_NONE;
    }
}
// the stick as a d-pad: one direction at a time, the larger axis wins, edges on crossing the dead zone
int nav_of_stick() {
    const int ax = g_nav_ax, ay = g_nav_ay;
    if (ax > -NAV_DEADZONE && ax < NAV_DEADZONE && ay > -NAV_DEADZONE && ay < NAV_DEADZONE) return NAV_NONE;
    if ((ax < 0 ? -ax : ax) >= (ay < 0 ? -ay : ay)) return ax < 0 ? NAV_LEFT : NAV_RIGHT;
    return ay < 0 ? NAV_UP : NAV_DOWN;
}
int g_stick_nav = NAV_NONE;            // the stick's current direction (edge detection)
} // namespace

static void reset_pad_navigation() {
    g_nav_held = NAV_NONE;
    g_nav_next_ms = 0;
    g_nav_ax = 0;
    g_nav_ay = 0;
    g_inventory_nav_ax = 0;
    g_inventory_nav_ay = 0;
    g_inventory_stick_nav = NAV_NONE;
    g_inventory_nav_next_ms = 0;
    v2_ui_inventory_nav_edges.store(0, std::memory_order_release);
    g_l2_pressed = false;
    g_r2_pressed = false;
    g_stick_nav = NAV_NONE;
}


extern int v2_coop_pad_joycon_side(int instance_id);

bool v2_ui_handle_pad(const SDL_Event* e) {
    if (!e) return false;
    v2_options_ensure_loaded();

    // L2/R2 have exactly two UI meanings: BACK/OK in the gameplay overlay
    // and BACK/OK in the shared native inventory. Consume them everywhere
    // else so they cannot become emulator or gameplay shortcuts.
    if (e->type == SDL_CONTROLLERAXISMOTION) {
        const Uint8 axis = e->caxis.axis;
        const bool left_trigger = axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT;
        const bool right_trigger = axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
        if (left_trigger || right_trigger) {
            bool& held = left_trigger ? g_l2_pressed : g_r2_pressed;
            const bool title_options = title_options_mode.load(std::memory_order_acquire);
            const bool overlay = v2_ui_menu_open.load(std::memory_order_acquire) && !title_options;
            const bool inventory = v2_ui_inventory_open.load(std::memory_order_acquire) &&
                                   !overlay && !title_options;
            const bool pressed = e->caxis.value > 16000;

            if ((!overlay && !inventory) ||
                v2_coop_pad_joycon_side((int)e->caxis.which) != 0 ||
                v2_coop_pad_player_index((int)e->caxis.which) != 0) {
                held = false;
                return true;
            }
            if (pressed && !held) {
                if (overlay) {
#if LVNX_RUST_MENU_PATCH
                    if (title_options_mode.load(std::memory_order_acquire)) {
                        if (left_trigger) { if (editing_addr) edit_addr_key(SDLK_ESCAPE); else back_page(); }
                        else { if (editing_addr) edit_addr_key(SDLK_RETURN); else activate(); }
                    } else {
                        // L2/R2 change the highlighted option (R2 clicks a
                        // non-adjustable item); A is the plain click, B back.
                        lvnx_rust_menu_trigger(left_trigger ? -1 : +1);
                    }
                    ui_trace(left_trigger ? "L2/LEFT" : "R2/RIGHT");
#else
                    if (left_trigger) {
                        if (editing_addr) edit_addr_key(SDLK_ESCAPE);
                        else back_page();
                        ui_trace("L2/BACK");
                    } else {
                        if (editing_addr) edit_addr_key(SDLK_RETURN);
                        else activate();
                        ui_trace("R2/OK");
                    }
#endif
                } else {
                    v2_ui_inventory_nav_edges.fetch_or(
                        left_trigger ? 0x1000u : 0x8000u, std::memory_order_release);
                }
            }
            held = pressed;
            return true;
        }
    }
#if defined(LOST_VIKINGS_SWITCH) && defined(LVNX_ENABLE_EMULATORS)
    // L3/R3 are reserved globally for the title-screen emulator toggles.
    // Consume both edges in every context so they can never reach gameplay,
    // native title options, or either emulated console as ordinary buttons.
    if (e->type == SDL_CONTROLLERBUTTONDOWN || e->type == SDL_CONTROLLERBUTTONUP) {
        const Uint8 button = e->cbutton.button;
        if (e->type == SDL_CONTROLLERBUTTONDOWN && v2_ui_password_screen_active.load(std::memory_order_acquire))
            v2_ui_password_error.store(false, std::memory_order_release);
        if (button == SDL_CONTROLLER_BUTTON_LEFTSTICK ||
            button == SDL_CONTROLLER_BUTTON_RIGHTSTICK) {
            if (e->type == SDL_CONTROLLERBUTTONDOWN && title_emulator_hotkeys_allowed()) {
                if (button == SDL_CONTROLLER_BUTTON_LEFTSTICK) toggle_sameboy_from_title();
                else toggle_mgba_from_title();
            }
            return true;
        }
        if (v2_ui_password_screen_active.load(std::memory_order_acquire) &&
            button == SDL_CONTROLLER_BUTTON_BACK) {
            if (e->type == SDL_CONTROLLERBUTTONDOWN) {
                push_game_key(SDLK_ESCAPE);
                v2_ui_password_screen_active.store(false, std::memory_order_release);
                v2_ui_password_error.store(false, std::memory_order_release);
                v2_ui_title_password_request.store(false, std::memory_order_release);
            }
            return true;
        }
        if (v2_ui_inventory_open.load(std::memory_order_acquire) &&
            !v2_ui_menu_open.load(std::memory_order_acquire) &&
            v2_coop_pad_player_index((int)e->cbutton.which) == 0) {
            const int nav = nav_of_button(button);
            if (nav != NAV_NONE) {
                if (e->type == SDL_CONTROLLERBUTTONDOWN)
                    v2_ui_inventory_nav_edges.fetch_or(inventory_nav_bit(nav), std::memory_order_release);
                return true;
            }
        }
    }
    if (g_mgba_browser_active) {
        if (e->type == SDL_CONTROLLERDEVICEREMOVED) {
            g_mgba_browser_axis = 0;
            return true;
        }
        if (e->type == SDL_CONTROLLERBUTTONDOWN || e->type == SDL_CONTROLLERBUTTONUP) {
            const bool down = e->type == SDL_CONTROLLERBUTTONDOWN;
            const Uint8 b = e->cbutton.button;
            const int side = v2_coop_pad_joycon_side((int)e->cbutton.which);
            const bool sl = ((side < 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE2) ||
                            ((side > 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE3);
            const bool sr = ((side < 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE4) ||
                            ((side > 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE1);
            if (sl || b == SDL_CONTROLLER_BUTTON_B || b == SDL_CONTROLLER_BUTTON_BACK) {
                if (down) {
                    g_mgba_browser_active = false;
                    g_mgba_browser_axis = 0;
                    set_emulator_session_active(false);
                    v2_ui_game_paused.store(false, std::memory_order_release);
                }
                return true;
            }
            if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) {
                if (down) g_mgba_emu.move_selection(-1);
                return true;
            }
            if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
                if (down) g_mgba_emu.move_selection(1);
                return true;
            }
            if (sr || b == SDL_CONTROLLER_BUTTON_A) {
                if (down && g_mgba_emu.rom_count() > 0) launch_mgba_selected_rom();
                return true;
            }
            return true;
        }
        if (e->type == SDL_CONTROLLERAXISMOTION) {
            if (e->caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                const int direction = e->caxis.value < -16000 ? -1 : (e->caxis.value > 16000 ? 1 : 0);
                if (direction != 0 && direction != g_mgba_browser_axis) g_mgba_emu.move_selection(direction);
                g_mgba_browser_axis = direction;
            }
            return true;
        }
        return false;
    }
    if (g_mgba_active && g_mgba_emu.active()) {
        if (e->type == SDL_CONTROLLERDEVICEREMOVED) {
            g_mgba_emu.release_all_keys();
            return true;
        }
        if (e->type == SDL_CONTROLLERBUTTONDOWN || e->type == SDL_CONTROLLERBUTTONUP) {
            const bool down = e->type == SDL_CONTROLLERBUTTONDOWN;
            const Uint8 b = e->cbutton.button;
            const int side = v2_coop_pad_joycon_side((int)e->cbutton.which);
            const bool sl = ((side < 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE2) ||
                            ((side > 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE3);
            const bool sr = ((side < 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE4) ||
                            ((side > 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE1);
            if (sl) g_mgba_emu.handle_pad(SDL_CONTROLLER_BUTTON_BACK, down);
            else if (sr) g_mgba_emu.handle_pad(SDL_CONTROLLER_BUTTON_START, down);
            else g_mgba_emu.handle_pad(b, down);
            return true;
        }
        if (e->type == SDL_CONTROLLERAXISMOTION) {
            g_mgba_emu.handle_axis(e->caxis.axis, e->caxis.value);
            return true;
        }
        return false;
    }
    if (g_sameboy_active) {
        if (e->type == SDL_CONTROLLERBUTTONDOWN || e->type == SDL_CONTROLLERBUTTONUP) {
            const bool down = e->type == SDL_CONTROLLERBUTTONDOWN;
            const Uint8 b = e->cbutton.button;
            const int side = v2_coop_pad_joycon_side((int)e->cbutton.which);
            const bool sl = ((side < 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE2) ||
                            ((side > 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE3);
            const bool sr = ((side < 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE4) ||
                            ((side > 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE1);

            // Detached Joy-Con SL/SR use the same mapping as mGBA:
            // SL=SELECT, SR=START. L3/R3 were consumed above.
            if (sl) g_sameboy_emu.set_key(GB_KEY_SELECT, down);
            else if (sr) g_sameboy_emu.set_key(GB_KEY_START, down);
            else g_sameboy_emu.handle_pad(b, down);
            return true;
        }
        if (e->type == SDL_CONTROLLERAXISMOTION) {
            g_sameboy_emu.handle_axis(e->caxis.axis, e->caxis.value);
            return true;
        }
        return false; // allow SDL_QUIT and non-controller events to reach the main dispatcher
    }
#endif

#if !LVNX_MENU_OVERLAY_PATCH && !LVNX_RUST_MENU_PATCH
    return false;
#endif
    if (e->type == SDL_CONTROLLERDEVICEREMOVED) {
        reset_pad_navigation();
        return false;
    }

    if (e->type == SDL_CONTROLLERBUTTONDOWN || e->type == SDL_CONTROLLERBUTTONUP) {
        const bool down = e->type == SDL_CONTROLLERBUTTONDOWN;
        const Uint8 b = e->cbutton.button;
#if LVNX_RUST_MENU_PATCH
        // the title cursor shows the head of the player driving the menu
        if (down && v2_ui_menu_open.load(std::memory_order_acquire)) {
            const int pl = v2_coop_pad_player_index((int)e->cbutton.which);
            if (pl >= 0 && pl < 3) g_title_cursor_player.store(pl);
        }
#endif
        if (title_options_mode.load(std::memory_order_acquire) && down) {
            const Item selected = menu_item_at(cursor);
            char pad_trace[192];
            snprintf(pad_trace, sizeof(pad_trace),
                     "TITLE_OPTIONS: PAD_INPUT_DIAG button=%u page=%d depth=%d cursor=%d item=%d is_password=%d",
                     (unsigned)b, (int)ui_page, ui_depth, cursor, (int)selected,
                     selected == IT_NATIVE_PASSWORD ? 1 : 0);
            v2_boot_trace(pad_trace);
        }
        if ((v2_ui_title_password_request.load(std::memory_order_acquire) ||
             v2_ui_password_screen_active.load(std::memory_order_acquire) ||
             v2_ui_title_options_done.load(std::memory_order_acquire)) &&
            b == SDL_CONTROLLER_BUTTON_START) return true;        const int side = v2_coop_pad_joycon_side(e->cbutton.which);
        const bool joycon = side != 0;

        const bool sl = ((side < 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE2) ||
                        ((side > 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE3);
        const bool sr = ((side < 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE4) ||
                        ((side > 0 || side == 0) && b == SDL_CONTROLLER_BUTTON_PADDLE1);

        if (b == SDL_CONTROLLER_BUTTON_PADDLE1 ||
            b == SDL_CONTROLLER_BUTTON_PADDLE2 ||
            b == SDL_CONTROLLER_BUTTON_PADDLE3 ||
            b == SDL_CONTROLLER_BUTTON_PADDLE4) {
            char pad_trace[192];
            snprintf(pad_trace, sizeof(pad_trace),
                     "VIKING_PAD: button=%u side=%d sl=%d sr=%d character=%d choice=%d down=%d",
                     (unsigned)b, side, sl ? 1 : 0, sr ? 1 : 0,
                     character_screen ? 1 : 0, character_choice, down ? 1 : 0);
            v2_boot_trace(pad_trace);
        }

        if (character_screen && (sl || sr)) {
            if (down) {
                character_choice = (character_choice + (sl ? 2 : 1)) % 3;
                char choice_trace[128];
                snprintf(choice_trace, sizeof(choice_trace),
                         "VIKING_SELECT: source=%s choice=%d",
                         sl ? "SL" : "SR", character_choice);
                v2_boot_trace(choice_trace);
            }
            return true;
        }

        if (b == SDL_CONTROLLER_BUTTON_PADDLE1 ||
            b == SDL_CONTROLLER_BUTTON_PADDLE2 ||
            b == SDL_CONTROLLER_BUTTON_PADDLE3 ||
            b == SDL_CONTROLLER_BUTTON_PADDLE4) {
            char pad_diag[192];
            snprintf(pad_diag, sizeof(pad_diag),
                     "VIKING_PAD_DIAG: button=%u side=%d sl=%d sr=%d selection=%d choice=%d down=%d",
                     (unsigned)b, side, sl ? 1 : 0, sr ? 1 : 0,
                     character_screen ? 1 : 0, character_choice,
                     down ? 1 : 0);
            v2_boot_trace(pad_diag);
        }
        // OPTIONS nativo continua independente do overlay de gameplay.
        if (title_options_mode.load()) {
            if (b == SDL_CONTROLLER_BUTTON_START) return true;

            if (b == SDL_CONTROLLER_BUTTON_BACK || b == SDL_CONTROLLER_BUTTON_B) {
                if (down) back_page();
                return true;
            }

            if (sl) { if (down) back_page(); return true; }
            if (sr) {
                if (down) {
#if LVNX_RUST_MENU_PATCH
                        if (title_options_mode.load(std::memory_order_acquire)) {
                            if (editing_addr) edit_addr_key(SDLK_RETURN);
                            else activate();
                        } else {
                            lvnx_rust_menu_confirm();
                        }
#else
                        if (editing_addr) edit_addr_key(SDLK_RETURN);
                        else activate();
#endif
                }
                return true;
            }

            const int nav = nav_of_button(b);
            if (nav != NAV_NONE) {
                if (down) nav_press(nav); else nav_release(nav);
                return true;
            }

            if (b == SDL_CONTROLLER_BUTTON_A) {
                if (down) {
#if LVNX_RUST_MENU_PATCH
                        if (title_options_mode.load(std::memory_order_acquire)) {
                            if (editing_addr) edit_addr_key(SDLK_RETURN);
                            else activate();
                        } else {
                            lvnx_rust_menu_confirm();
                        }
#else
                        if (editing_addr) edit_addr_key(SDLK_RETURN);
                        else activate();
#endif
                }
                return true;
            }
            if (b == SDL_CONTROLLER_BUTTON_X ||
                b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) {
                if (down) adjust(-1);
                return true;
            }
            if (b == SDL_CONTROLLER_BUTTON_Y ||
                b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) {
                if (down) adjust(+1);
                return true;
            }
            return true;
        }

        // + e - alternam o overlay; são equivalentes.
        if (b == SDL_CONTROLLER_BUTTON_START || b == SDL_CONTROLLER_BUTTON_BACK) {
            if (down) menu_toggle(joycon);
            return true;
        }
        if (!v2_ui_menu_open.load()) return false;

        const int nav = nav_of_button(b);
        if (nav != NAV_NONE) {
            if (down) nav_press(nav); else nav_release(nav);
            return true;
        }

        // Joy-Con separado: SL volta, SR confirma.
        if (sl) {
            if (down) {
#if LVNX_RUST_MENU_PATCH
                lvnx_rust_menu_go_back();
#else
                back_page();
#endif
            }
            return true;
        }
        if (sr) {
            if (down) {
#if LVNX_RUST_MENU_PATCH
                        if (title_options_mode.load(std::memory_order_acquire)) {
                            if (editing_addr) edit_addr_key(SDLK_RETURN);
                            else activate();
                        } else {
                            lvnx_rust_menu_confirm();
                        }
#else
                        if (editing_addr) edit_addr_key(SDLK_RETURN);
                        else activate();
#endif
            }
            return true;
        }

        // A/B/X/Y seguem sendo gameplay no overlay do controle completo.
        // No título, B fecha o menu do port e A confirma (não há gameplay
        // atrás); durante o jogo só D-pad, L2 e R2 pertencem ao menu.
#if LVNX_RUST_MENU_PATCH
        // No menu do título (sem gameplay atrás): B confirma e A volta, como o
        // usuário sente os botões no controle dele. O R2 também confirma.
        if (b == SDL_CONTROLLER_BUTTON_A && v2_ui_title_options_opened.load(std::memory_order_acquire)) {
            if (down) lvnx_rust_menu_go_back();
            return true;
        }
        if (b == SDL_CONTROLLER_BUTTON_B && v2_ui_title_options_opened.load(std::memory_order_acquire)) {
            if (down) lvnx_rust_menu_confirm();
            return true;
        }
#endif
        if (b == SDL_CONTROLLER_BUTTON_A || b == SDL_CONTROLLER_BUTTON_B ||
            b == SDL_CONTROLLER_BUTTON_X || b == SDL_CONTROLLER_BUTTON_Y) {
            return false;
        }

        // L/R do controle completo continuam sendo gameplay.
        if (!joycon && (b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER ||
                        b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) {
            return false;
        }

        // L/R físicos do Joy-Con e L3/R3 não têm ação no overlay.
        return true;
    }

    if (e->type == SDL_CONTROLLERAXISMOTION) {
        const int side = v2_coop_pad_joycon_side(e->caxis.which);
        const bool joycon = side != 0;
        const Uint8 axis = e->caxis.axis;
        const bool title_options = title_options_mode.load();

        const bool lx = axis == SDL_CONTROLLER_AXIS_LEFTX;
        const bool ly = axis == SDL_CONTROLLER_AXIS_LEFTY;
        const bool rx = axis == SDL_CONTROLLER_AXIS_RIGHTX;
        const bool ry = axis == SDL_CONTROLLER_AXIS_RIGHTY;

        if (!lx && !ly && !rx && !ry) return false;
        if (joycon && (rx || ry)) return false;

        // During the native inventory the right stick is a dedicated cursor.
        // Its synthetic direction edges never enter gameplay movement.
        if (v2_ui_inventory_open.load(std::memory_order_acquire) &&
            !v2_ui_menu_open.load(std::memory_order_acquire)) {
            if (v2_coop_pad_player_index((int)e->caxis.which) != 0)
                return false; // only P1 owns the shared inventory cursor
            if (rx || ry) {
                if (v2_options.inventory_mouse.load()) {
                    // MOUSE mode: the stick moves the free pointer, no step edges
                    if (rx) g_inv_ptr_ax = e->caxis.value;
                    else g_inv_ptr_ay = e->caxis.value;
                    return true;
                }
                if (rx) g_inventory_nav_ax = e->caxis.value;
                else g_inventory_nav_ay = e->caxis.value;
                inventory_nav_press(inventory_nav_of_stick());
                return true;
            }
            // Left stick belongs to the live player while the right stick
            // keeps its independent inventory cursor/repeat state.
            return false;
        }

        // The overlay uses the D-pad. Analog sticks remain available to the
        // gameplay layer; in particular the left stick keeps moving the Viking.
        if (v2_ui_menu_open.load(std::memory_order_acquire) || title_options)
            return false;

        reset_pad_navigation();
        return false;
    }

    return false;
}

void v2_ui_pad_tick() {
    const uint32_t now = SDL_GetTicks();
    const bool inv_open = v2_ui_inventory_open.load(std::memory_order_acquire) &&
                          !v2_ui_menu_open.load(std::memory_order_acquire);
    if (inv_open && v2_options.inventory_mouse.load()) {
        // MOUSE cursor: move the free pointer and let the game selection
        // chase it (one nav edge per tick, the same channel as the d-pad).
        // With the stick idle the pointer sits on the selection, so it never
        // drags the selection by itself.
        const int adx = g_inv_ptr_ax < 0 ? -g_inv_ptr_ax : g_inv_ptr_ax;
        const int ady = g_inv_ptr_ay < 0 ? -g_inv_ptr_ay : g_inv_ptr_ay;
        const bool stick_active = adx > NAV_DEADZONE || ady > NAV_DEADZONE;
        if (!g_inv_ptr_seeded && g_inv_sel_active.load(std::memory_order_acquire)) {
            g_inv_ptr_x = (float)g_inv_sel_x.load();
            g_inv_ptr_y = (float)g_inv_sel_y.load();
            g_inv_ptr_seeded = true;
        }
        if (stick_active) {
            g_inv_ptr_x += (float)g_inv_ptr_ax * (4.0f / 32768.0f);
            g_inv_ptr_y += (float)g_inv_ptr_ay * (4.0f / 32768.0f);
            if (g_inv_ptr_x < 6.0f) g_inv_ptr_x = 6.0f;
            if (g_inv_ptr_x > 314.0f) g_inv_ptr_x = 314.0f;
            if (g_inv_ptr_y < 178.0f) g_inv_ptr_y = 178.0f;
            if (g_inv_ptr_y > 234.0f) g_inv_ptr_y = 234.0f;
            if (g_inv_sel_active.load(std::memory_order_acquire)) {
                const int dx = (int)g_inv_ptr_x - g_inv_sel_x.load();
                const int dy = (int)g_inv_ptr_y - g_inv_sel_y.load();
                uint16_t edge = 0;
                if (dx * dx + dy * dy > 64) {
                    const int x2 = dx < 0 ? -dx : dx, y2 = dy < 0 ? -dy : dy;
                    if (x2 >= y2) edge = dx > 0 ? 0x0100 : 0x0200;   // right / left
                    else          edge = dy > 0 ? 0x0400 : 0x0800;   // down / up
                }
                if (edge) v2_ui_inventory_nav_edges.fetch_or(edge, std::memory_order_release);
            }
        } else if (g_inv_sel_active.load(std::memory_order_acquire)) {
            g_inv_ptr_x = (float)g_inv_sel_x.load();
            g_inv_ptr_y = (float)g_inv_sel_y.load();
        }
    } else if (!inv_open) {
        g_inv_ptr_seeded = false;
        g_inv_ptr_ax = g_inv_ptr_ay = 0;
    }
    if (v2_ui_inventory_open.load(std::memory_order_acquire) &&
        !v2_ui_menu_open.load(std::memory_order_acquire)) {
        if (g_inventory_stick_nav != NAV_NONE &&
            g_inventory_nav_next_ms != 0 &&
            (int32_t)(now - g_inventory_nav_next_ms) >= 0) {
            v2_ui_inventory_nav_edges.fetch_or(
                inventory_nav_bit(g_inventory_stick_nav), std::memory_order_release);
            g_inventory_nav_next_ms = now + NAV_REPEAT_MS;
        }
    } else if (g_inventory_stick_nav != NAV_NONE) {
        g_inventory_nav_ax = g_inventory_nav_ay = 0;
        g_inventory_stick_nav = NAV_NONE;
        g_inventory_nav_next_ms = 0;
        v2_ui_inventory_nav_edges.store(0, std::memory_order_release);
    }

    if (!v2_ui_menu_open.load()) {
        g_nav_held = NAV_NONE;
        g_nav_ax = g_nav_ay = 0;
        g_stick_nav = NAV_NONE;
        return;
    }
    if (g_nav_held == NAV_NONE) return;
    if ((int32_t)(now - g_nav_next_ms) < 0) return;
    nav_fire(g_nav_held);
    g_nav_next_ms = now + NAV_REPEAT_MS;
}

// Keyboard only: the controller events go through the event loop's controller case, which
// calls v2_ui_handle_pad AND the pads' state machine for every event (an early dispatch here
// starved the state machine of the events taken by the menu — a d-pad direction released
// inside the menu stayed "held" and its next press after the menu produced no edge).
bool v2_ui_handle_event(const SDL_Event* e) {
    if (e->type != SDL_KEYDOWN && e->type != SDL_KEYUP) return false;
    if (e->type == SDL_KEYDOWN && v2_ui_password_screen_active.load(std::memory_order_acquire))
        v2_ui_password_error.store(false, std::memory_order_release);
    v2_options_ensure_loaded();
    const SDL_Keycode k = e->key.keysym.sym;
    const bool down = e->type == SDL_KEYDOWN, rep = e->key.repeat != 0;
    if (v2_ui_inventory_open.load(std::memory_order_acquire) &&
        !v2_ui_menu_open.load(std::memory_order_acquire) && down && !rep) {
        uint16_t nav = 0;
        switch (k) {
        case SDLK_UP: case SDLK_KP_8: nav = 0x0800; break;
        case SDLK_DOWN: case SDLK_KP_2: nav = 0x0400; break;
        case SDLK_LEFT: case SDLK_KP_4: nav = 0x0200; break;
        case SDLK_RIGHT: case SDLK_KP_6: nav = 0x0100; break;
        default: break;
        }
        if (nav) v2_ui_inventory_nav_edges.fetch_or(nav, std::memory_order_release);
    }
    if (down && k == SDLK_ESCAPE &&
        v2_ui_password_screen_active.load(std::memory_order_acquire)) {
        v2_ui_password_screen_active.store(false, std::memory_order_release);
        v2_ui_password_error.store(false, std::memory_order_release);
        v2_ui_title_password_request.store(false, std::memory_order_release);
    }
    if (g_debug_mode) {                          // debug tools outside the menu
        if (k == SDLK_F8) { v2_ui_rewind_hold = down; return true; }
        if (k == SDLK_F2) { if (down && !rep) v2_ui_req_save = sel_slot; return true; }
        if (k == SDLK_F3) { if (down && !rep) v2_ui_req_load = sel_slot; return true; }
    }
#if LVNX_RUST_MENU_PATCH
    // The port menu also takes the keyboard (Eden or any keyboard setup):
    // arrows navigate, Enter/Space confirm, Esc backs out.
    if (v2_ui_menu_open.load(std::memory_order_acquire) &&
        !title_options_mode.load(std::memory_order_acquire)) {
        if (!down) return true;
        switch (k) {
        case SDLK_UP: lvnx_rust_menu_navigate(0); return true;
        case SDLK_DOWN: lvnx_rust_menu_navigate(1); return true;
        case SDLK_LEFT: lvnx_rust_menu_navigate(2); return true;
        case SDLK_RIGHT: lvnx_rust_menu_navigate(3); return true;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: lvnx_rust_menu_confirm(); return true;
        case SDLK_ESCAPE: lvnx_rust_menu_go_back(); return true;
        default: break;
        }
    }
#endif
#if LVNX_MENU_OVERLAY_PATCH
    // Keyboard M mirrors controller START (+): open/close the overlay.
    if (k == SDLK_m) {
        if (down && !rep) {
            menu_toggle();
            ui_trace("M/START");
        }
        return true;
    }
    if (!v2_ui_menu_open.load()) return false;
    if (editing_addr) return down ? edit_addr_key(k) : false;
    if (!down) return false; // always forward KEYUP to release any gameplay key held before opening the overlay
    switch (k) {
    case SDLK_ESCAPE: back_page(); break;
    case SDLK_UP:     if (lv2_preview_screen) lv2_preview_row = (lv2_preview_row + 8) % 9; else if (character_screen) character_choice = (character_choice + 2) % 3; else cursor = (cursor - 1 + n_items()) % n_items(); break;
    case SDLK_DOWN:   if (lv2_preview_screen) lv2_preview_row = (lv2_preview_row + 1) % 9; else if (character_screen) character_choice = (character_choice + 1) % 3; else cursor = (cursor + 1) % n_items(); break;
    case SDLK_LEFT:   adjust(-1); break;
    case SDLK_RIGHT:  adjust(+1); break;
    case SDLK_RETURN: case SDLK_SPACE: case SDLK_KP_ENTER: activate(); break;
        default: return false;
    }
    return true;
#else
    return false;
#endif
}

static void draw_lv2_preview_sprite(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt,
                                    int x0, int y0, int scale, bool scorch, int row) {
    const uint8_t count = scorch ? LV2_SCORCH_COUNTS[row] : LV2_FANG_COUNTS[row];
    if (!count) return;
    const unsigned frame = (SDL_GetTicks() / 115u) % count;
    const unsigned char* bank = scorch ? LV2_SCORCH_RGBA4444 : LV2_FANG_RGBA4444;
    const size_t frame_off = ((size_t)row * 10u + frame) * 32u * 32u * 2u;
    const unsigned char* src = bank + frame_off;
    for (int sy = 0; sy < 32; ++sy) {
        for (int sx = 0; sx < 32; ++sx) {
            const size_t p = ((size_t)sy * 32u + (unsigned)sx) * 2u;
            const uint16_t q = (uint16_t)((src[p] << 8) | src[p + 1]);
            const unsigned a = q & 0x0Fu;
            if (!a) continue;
            const uint8_t r = (uint8_t)(((q >> 12) & 0x0Fu) * 17u);
            const uint8_t g = (uint8_t)(((q >> 8) & 0x0Fu) * 17u);
            const uint8_t b = (uint8_t)(((q >> 4) & 0x0Fu) * 17u);
            const uint32_t color = SDL_MapRGBA(fmt, r, g, b, (uint8_t)(a * 17u));
            for (int dy = 0; dy < scale; ++dy) {
                const int py = y0 + sy * scale + dy;
                if (py < 0 || py >= h) continue;
                for (int dx = 0; dx < scale; ++dx) {
                    const int px = x0 + sx * scale + dx;
                    if (px >= 0 && px < w) rgba[py * w + px] = color;
                }
            }
        }
    }
}
bool v2_ui_draw(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt, bool transparent) {
    g_ui_transparent = transparent;
    bool drew = false;
#if LVNX_RUST_MENU_PATCH
    if (v2_ui_menu_open.load(std::memory_order_acquire) && !title_options_mode.load(std::memory_order_acquire)) {
        v2_options_ensure_loaded();
        uint32_t patch_features = 0;
#if defined(LVNX_ENABLE_EMULATORS)
        patch_features |= 1u;
#endif
#if defined(LVNX_ENABLE_MULTIPLAYER_PATCH)
        patch_features |= 2u;
#endif
        if (v2_options.ui_language.load(std::memory_order_acquire) == 0) patch_features |= 4u;
        if (v2_options.ui_high_contrast.load(std::memory_order_acquire)) patch_features |= 8u;
        const bool title_layout = v2_ui_title_options_opened.load(std::memory_order_acquire);
        if (title_layout) {
            patch_features |= 16u;
            // fullscreen black stage with the original logo: the game behind
            // (attract demo) never shows through, only its sound is heard
            const uint32_t black = SDL_MapRGBA(fmt, 0, 0, 0, 255);
            for (int yy = 0; yy < h; ++yy)
                for (int xx = 0; xx < w; ++xx) rgba[yy * w + xx] = black;
            for (int ly = 0; ly < kTitleLogoH; ++ly)
                for (int lx = 0; lx < kTitleLogoW; ++lx) {
                    const uint8_t idx = kTitleLogo[ly][lx];
                    if (!idx) continue;
                    const uint32_t rgb = kTitleLogoPalette[idx];
                    const int px = 47 + lx, py = 31 + ly;
                    if (px < 0 || px >= w || py < 0 || py >= h) continue;
                    rgba[py * w + px] = SDL_MapRGBA(fmt, (rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 255);
                }
        }
        patch_features |= ((uint32_t)(v2_options.menu_opacity.load(std::memory_order_acquire) & 0xFF) << 8);
        lvnx_rust_menu_set_features(patch_features);
        LvnxRustMenuDrawCommand commands[64] = {};
        const uint32_t count = lvnx_rust_menu_render(w, h, SDL_GetTicks(), commands, 64u);
        for (uint32_t i = 0; i < count && i < 64u; ++i) {
            const LvnxRustMenuDrawCommand& command = commands[i];
            if (command.kind == 0u) {
                const uint32_t color = SDL_MapRGBA(fmt, command.r, command.g, command.b, command.a);
                const int x0 = command.x < 0 ? 0 : command.x;
                const int y0 = command.y < 0 ? 0 : command.y;
                const int x1 = command.x + command.w > w ? w : command.x + command.w;
                const int y1 = command.y + command.h > h ? h : command.y + command.h;
                for (int py = y0; py < y1; ++py)
                    for (int px = x0; px < x1; ++px) {
                        uint32_t& dst = rgba[py * w + px];
                        if (g_ui_transparent || command.a == 255u) { dst = color; continue; }
                        // Flat path: the buffer already holds the game frame and the
                        // final copy has no blend, so composite the overlay alpha here.
                        Uint8 dr, dg, db, da;
                        SDL_GetRGBA(dst, fmt, &dr, &dg, &db, &da);
                        const uint32_t a = command.a, ia = 255u - a;
                        dst = SDL_MapRGBA(fmt,
                            (Uint8)((command.r * a + dr * ia + 127u) / 255u),
                            (Uint8)((command.g * a + dg * ia + 127u) / 255u),
                            (Uint8)((command.b * a + db * ia + 127u) / 255u), 255u);
                    }
            } else if (command.kind == 1u) {
                const uint32_t color = SDL_MapRGBA(fmt, command.r, command.g, command.b, command.a);
                if (title_layout) put_text_native(rgba, w, h, fmt, command.x, command.y, command.text, color);
                else put_text_compact(rgba, w, h, fmt, command.x, command.y, command.text, color);
            } else if (command.kind == 2u) {
                put_title_marker(rgba, w, h, fmt, command.x, command.y);
            }
        }
        drew = count != 0;
    }
#if LVNX_RUST_MENU_PATCH
    // MOUSE inventory cursor: the viking head on the free pointer (right stick).
    if (v2_ui_inventory_open.load(std::memory_order_acquire) && v2_options.inventory_mouse.load()) {
        put_viking_head(rgba, w, h, fmt, (int)g_inv_ptr_x - 4, (int)g_inv_ptr_y - 4, viking_cursor_index(), 2);
        drew = true;
    }
#endif
    const bool stats_hc = v2_options.ui_high_contrast.load();
    const uint32_t stats_white = SDL_MapRGBA(fmt, 255, 255, 255, 255);
    const uint32_t stats_yellow = stats_hc ? SDL_MapRGBA(fmt, 80, 255, 255, 255) : SDL_MapRGBA(fmt, 255, 230, 80, 255);
    // STATS overlay (2026-09-11): the pacing, the sub-frame delivery and the audio health, top
    // right — painted first, so the options menu below draws over it when both are up
    if (v2_options.stats.load()) {
        extern bool v2_smooth_effective(void);
        char st[8][48]; int m = 0;
        static const char* const SMOOTH_NAMES[3] = { "NONE", "AUTO", "ON" };
        // MEAS = the refresh measured over the long window (render_v2.cpp; -- until it settles)
        if (v2_stats.vsync_locked.load()) {
            const int mh = v2_stats.measured_hz_x100.load();
            if (mh) snprintf(st[m++], 48, "LOCK ON %.2f HZ  MEAS %.2f HZ  PRESENT %.2f MS", v2_stats.display_hz_x100.load() / 100.0, mh / 100.0, v2_stats.present_ms_x100.load() / 100.0);
            else snprintf(st[m++], 48, "LOCK ON %.2f HZ  MEAS --  PRESENT %.2f MS", v2_stats.display_hz_x100.load() / 100.0, v2_stats.present_ms_x100.load() / 100.0);
        }
        else snprintf(st[m++], 48, "NO VSYNC LOCK  TIMER 60 HZ  PRESENT %.2f MS", v2_stats.present_ms_x100.load() / 100.0);
        snprintf(st[m++], 48, "PACING %s  SMOOTH %s %s  KX %d", v2_options.pacing.load() ? "VRR" : "VSYNC", SMOOTH_NAMES[v2_options.smooth.load() % 3], v2_smooth_effective() ? "ON" : "OFF", v2_stats.kx.load());   // KX = the sub-pixel presentation's k (0 = the flat frame)
        snprintf(st[m++], 48, "SUBFRAMES %d/FRAME  DROPS %u  DOUBLES %u  LATE %u", v2_stats.subframes_per_frame.load(), (unsigned)v2_stats.flip_drops.load(), (unsigned)v2_stats.flip_doubles.load(), (unsigned)v2_stats.present_late.load());
        snprintf(st[m++], 48, "FRAME %.1f MS  WORK %.1f MS  SLOW %u", v2_stats.frame_ms_x100.load() / 100.0, v2_stats.work_ms_x100.load() / 100.0, (unsigned)v2_stats.slow_frames.load());
        snprintf(st[m++], 48, "PRESENTER %.2f MS AFTER LATCH", v2_stats.presenter_ms_x100.load() / 100.0);   // its own work before the present (sizes the latch margin)
        if (v2_options.frame_delay.load()) snprintf(st[m++], 48, "FRAME DELAY %.1f MS  LATE %u", v2_stats.frame_delay_ms_x100.load() / 100.0, (unsigned)v2_stats.frame_delay_late.load());   // the game's late frame start (v2_timing.h)
        snprintf(st[m++], 48, "AUDIO %d @ %d  UNDERRUNS %u  CLIP %u  CB OVER %u", v2_stats.audio_samples.load(), v2_stats.audio_rate.load(), (unsigned)v2_stats.audio_underruns.load(), (unsigned)v2_stats.audio_clips.load(), (unsigned)v2_stats.audio_cb_overruns.load());
        extern int v2_present_w;   // render_v2_test.cpp: the frame's width (w is the buffer's stride)
        int maxlen = 0; for (int i = 0; i < m; i++) maxlen = maxlen > (int)strlen(st[i]) ? maxlen : (int)strlen(st[i]);
        const int bw = maxlen * 6 + 10, bh = m * 9 + 6, y0 = 4;
        int x0 = v2_present_w - bw - 4; if (x0 < 0) x0 = 0;
        darken_box(rgba, w, h, fmt, x0, y0, bw, bh);
        for (int i = 0; i < m; i++) put_text(rgba, w, h, fmt, x0 + 5, y0 + 3 + i * 9, st[i], i == 0 ? stats_yellow : stats_white);
        drew = true;
    }
#endif
#if LVNX_MENU_OVERLAY_PATCH
#ifdef LOST_VIKINGS_SWITCH
    static bool options_loaded_once = false;
    if (!options_loaded_once) {
        options_loaded_once = true;
        v2_options_ensure_loaded();
    }
#endif
    if (v2_ui_title_options_request.exchange(false, std::memory_order_acq_rel) && v2_ui_title_screen_active.load(std::memory_order_acquire)) {
            v2_options_ensure_loaded();
            title_options_config_page = false;
            ui_depth = 0;
            ui_page = PAGE_OPTIONS;
            cursor = 0;
            character_screen = false;
            lv2_preview_screen = false;
            editing_addr = false;
            title_options_mode.store(true, std::memory_order_release);
            v2_ui_game_paused.store(false, std::memory_order_release);
            v2_ui_menu_open.store(true, std::memory_order_release);
            v2_ui_title_options_opened.store(true, std::memory_order_release);
            {
                char trace[192];
                snprintf(trace, sizeof(trace),
                    "TITLE_OPTIONS: PRESENTER_OPENED page=%d depth=%d menu=%d paused=%d",
                    (int)ui_page, ui_depth,
                    (int)v2_ui_menu_open.load(std::memory_order_acquire),
                    (int)v2_ui_game_paused.load(std::memory_order_acquire));
                v2_boot_trace(trace);
            }
            fprintf(stderr, "V2-TITLE-OPTIONS: interface aberta no presenter\n");
        }

    if (title_options_mode.load(std::memory_order_acquire)) {
        static uint32_t title_options_presenter_trace_tick = 0;
        const uint32_t trace_now = SDL_GetTicks();
        if ((uint32_t)(trace_now - title_options_presenter_trace_tick) >= 2000) {
            title_options_presenter_trace_tick = trace_now;
            char trace[192];
            snprintf(trace, sizeof(trace),
                "TITLE_OPTIONS: PRESENTER_HEARTBEAT menu=%d paused=%d opened=%d done=%d page=%d depth=%d",
                (int)v2_ui_menu_open.load(std::memory_order_acquire),
                (int)v2_ui_game_paused.load(std::memory_order_acquire),
                (int)v2_ui_title_options_opened.load(std::memory_order_acquire),
                (int)v2_ui_title_options_done.load(std::memory_order_acquire),
                (int)ui_page, ui_depth);
            v2_boot_trace(trace);
        }
    }
    // debug: V2_UI_TEST=<frame> opens the menu by itself after that many
    // presented frames (headless/dummy-video review of the overlay)
    { static int test = -2, frames = 0; frames++;
      if (test == -2) { const char* e = getenv("V2_UI_TEST"); test = (e && *e) ? atoi(e) : -1; }
      if (test > 0 && frames == test && v2_ui_gameplay_active.load(std::memory_order_acquire)) v2_ui_menu_open = true; }
    const bool hc=v2_options.ui_high_contrast.load();
    const uint32_t WHITE=SDL_MapRGBA(fmt,255,255,255,255);
    const uint32_t YELLOW=hc?SDL_MapRGBA(fmt,80,255,255,255):SDL_MapRGBA(fmt,255,230,80,255);
    const uint32_t GREY=hc?WHITE:SDL_MapRGBA(fmt,160,160,160,255);
    if (v2_ui_menu_open.load() && lv2_preview_screen) {
        const int bw = (w < 312) ? w - 8 : 304;
        const int bh = (h < 232) ? h - 8 : 224;
        const int x0 = (w - bw) / 2, y0 = (h - bh) / 2;
        darken_box(rgba, w, h, fmt, x0, y0, bw, bh);
        darken_box(rgba, w, h, fmt, x0 + 3, y0 + 3, bw - 6, 13);
        put_text(rgba, w, h, fmt, x0 + 10, y0 + 7, ui_text("LOST VIKINGS 2 - SPRITE PREVIEW", "LOST VIKINGS 2 - PRÉVIA DE SPRITES"), YELLOW);
        put_text(rgba, w, h, fmt, x0 + 18, y0 + 30, "FANG", lv2_preview_focus == 0 ? YELLOW : WHITE);
        put_text(rgba, w, h, fmt, x0 + bw - 62, y0 + 30, "SCORCH", lv2_preview_focus == 1 ? YELLOW : WHITE);
        const int scale = 2;
        const int sw = 32 * scale;
        const int left_x = x0 + (bw / 2 - sw - 14) / 2;
        const int right_x = x0 + bw / 2 + (bw / 2 - sw) / 2;
        const int sprite_y = y0 + 49;
        draw_lv2_preview_sprite(rgba, w, h, fmt, left_x, sprite_y, scale, false, lv2_preview_row);
        draw_lv2_preview_sprite(rgba, w, h, fmt, right_x, sprite_y, scale, true, lv2_preview_row);
        char info[48];
        snprintf(info, sizeof info, "ANIM ROW %d/8  FANG %d  SCORCH %d", lv2_preview_row, (int)LV2_FANG_COUNTS[lv2_preview_row], (int)LV2_SCORCH_COUNTS[lv2_preview_row]);
        put_text(rgba, w, h, fmt, x0 + 10, y0 + bh - 32, info, WHITE);
        put_text(rgba, w, h, fmt, x0 + 10, y0 + bh - 17, "UP/DOWN ROW  LEFT/RIGHT FOCUS  L3/ESC BACK", GREY);
        drew = true;
    } else if (v2_ui_menu_open.load() && character_screen) {
        const int bw = 176, bh = 92, x0 = (w - bw) / 2, y0 = (h - bh) / 2;
        darken_box(rgba, w, h, fmt, x0, y0, bw, bh);
        put_text(rgba, w, h, fmt, x0 + 12, y0 + 10, ui_text("CHOOSE YOUR VIKING", "ESCOLHA SEU VIKING"), YELLOW);
        for (int i = 0; i < 3; ++i) {
            const int x = x0 + 12 + i * 52;
            const uint32_t color = i == character_choice ? YELLOW : WHITE;
            put_text(rgba, w, h, fmt, x, y0 + 34, i == 0 ? "ERIK" : i == 1 ? "BALEOG" : "OLAF", color);
            if (i == character_choice) put_text(rgba, w, h, fmt, x, y0 + 47, "SELECT", color);
        }
        put_text(rgba, w, h, fmt, x0 + 12, y0 + 72, ui_text("A/L3 SELECT  B BACK", "A/L3 ESCOLHE  B VOLTA"), WHITE);
        drew = true;
    } else if (v2_ui_menu_open.load()) {
        const int total_items=n_items();
        char rows[IT_COUNT][80];
        int maxlen=0;
        for(int i=0;i<total_items&&i<IT_COUNT;i++) {
            format_menu_item(menu_item_at(i),rows[i],sizeof rows[i]);
            const int len=utf8_length(rows[i]); if(len>maxlen) maxlen=len;
        }
        if(cursor<0) cursor=0;
        if(cursor>=total_items) cursor=total_items-1;
        const int max_vis=14, vis_rows=total_items>max_vis?max_vis:total_items;
        int scroll=0;
        if(total_items>max_vis) {
            scroll=cursor-max_vis/2;
            if(scroll<0) scroll=0;
            if(scroll>total_items-max_vis) scroll=total_items-max_vis;
        }
        char hdr[80];
        snprintf(hdr,sizeof hdr,"%s  [%d/%d]",page_title(),total_items?cursor+1:0,total_items);
        const int hdr_len=utf8_length(hdr); if(hdr_len>maxlen) maxlen=hdr_len;
        const char* footer=ui_text("A/L3 SELECT  B BACK  START CLOSE","A/L3 SELECIONA  B VOLTA  + FECHA");
        const int footer_len=utf8_length(footer); if(footer_len>maxlen) maxlen=footer_len;
        const int bar_w=total_items>max_vis?6:0;
        const bool title_fullscreen = title_options_mode.load(std::memory_order_acquire);
        const int bw = title_fullscreen ? w : maxlen*6+18+bar_w;
        const int bh = title_fullscreen ? h : (vis_rows+2)*9+12;
        const int x0 = title_fullscreen ? 0 : (w>bw?(w-bw)/2:4);
        const int y0 = title_fullscreen ? 0 : (h>bh?(h-bh)/2:4);
        darken_box(rgba,w,h,fmt,x0,y0,bw,bh);
        darken_box(rgba,w,h,fmt,x0+2,y0+2,bw-4,10);
        put_text(rgba,w,h,fmt,x0+6,y0+3,hdr,YELLOW);
        for(int r=0;r<vis_rows;r++) {
            const int idx=scroll+r, ry=y0+14+r*9;
            const bool cur=idx==cursor;
            if(cur) {
                darken_box(rgba,w,h,fmt,x0+3,ry-1,bw-6-bar_w,9);
                put_text(rgba,w,h,fmt,x0+5,ry,">",YELLOW);
            }
            put_text(rgba,w,h,fmt,x0+13,ry,rows[idx],cur?YELLOW:WHITE);
        }
        const int foot_y=y0+14+vis_rows*9+1;
        put_text(rgba,w,h,fmt,x0+5,foot_y,footer,GREY);
        if(total_items>max_vis) {
            const int track_x=x0+bw-7, track_y=y0+14, track_h=vis_rows*9;
            darken_box(rgba,w,h,fmt,track_x,track_y,4,track_h);
            int thumb_h=(track_h*max_vis)/total_items;
            if(thumb_h<8) thumb_h=8; if(thumb_h>track_h) thumb_h=track_h;
            const int max_scroll=total_items-max_vis;
            int thumb_y=track_y;
            if(max_scroll>0&&track_h>thumb_h) thumb_y+=((track_h-thumb_h)*scroll)/max_scroll;
            put_text(rgba,w,h,fmt,track_x-1,track_y-2,"^",scroll>0?YELLOW:GREY);
            for(int ty=thumb_y;ty<thumb_y+thumb_h;ty+=3) put_text(rgba,w,h,fmt,track_x-1,ty,"|",YELLOW);
            put_text(rgba,w,h,fmt,track_x-1,track_y+track_h-4,"v",scroll<max_scroll?YELLOW:GREY);
        }
        drew=true;
    }
    if (v2_ui_password_screen_active.load(std::memory_order_acquire) &&
        !v2_ui_menu_open.load(std::memory_order_acquire) && w > 40 && h > 28) {
        // Keep the native DOS password text/glyphs untouched; this thin chrome
        // only labels the page and explains the existing controls.
        darken_box(rgba, w, h, fmt, 0, 0, w, 13);
        put_text(rgba, w, h, fmt, 7, 3,
                 ui_text("PASSWORD", "SENHA"), YELLOW);
        const char* help = v2_ui_password_error.load(std::memory_order_acquire)
            ? ui_text("CODE NOT FOUND - TRY AGAIN", "CODIGO NAO ENCONTRADO - TENTE NOVAMENTE")
            : ui_text("4-LETTER LEVEL CODE", "CODIGO DE FASE COM 4 LETRAS");
        put_text(rgba, w, h, fmt, w - utf8_length(help) * 6 - 8, 3, help,
                 v2_ui_password_error.load(std::memory_order_relaxed) ? YELLOW : GREY);
        darken_box(rgba, w, h, fmt, 0, h - 12, w, 12);
        put_text(rgba, w, h, fmt, 7, h - 9,
                 ui_text("USE THE ORIGINAL PASSWORD CONTROLS",
                         "USE OS CONTROLES NATIVOS DA SENHA"), WHITE);
        drew = true;
    }
#endif
    // the toast (save/load state, option feedback) draws in every build
    if (!toast_text.empty() && SDL_GetTicks() < toast_until) {
        int len = utf8_length(toast_text.c_str());
        darken_box(rgba, w, h, fmt, 8, h - 20, len * 6 + 8, 13);
        put_text(rgba, w, h, fmt, 12, h - 17, toast_text.c_str(), SDL_MapRGBA(fmt, 255, 230, 80, 255));
        drew = true;
    }
#if defined(LOST_VIKINGS_SWITCH) && defined(LVNX_ENABLE_EMULATORS)
    if (g_sameboy_active && g_sameboy_emu.active() && rgba && fmt && w > 0 && h > 0) {
        const uint32_t black = SDL_MapRGBA(fmt, 0, 0, 0, 255);
        const uint32_t white = SDL_MapRGBA(fmt, 255, 255, 255, 255);
        const std::size_t count = (std::size_t)w * (std::size_t)h;
        for (std::size_t i = 0; i < count; ++i) rgba[i] = black;
        g_sameboy_emu.step();
        g_sameboy_emu.draw(rgba, w, h, fmt);
        put_text(rgba, w, h, fmt, 8, h - 12,
                 ui_text("L3 TO RETURN", "L3 PARA VOLTAR"), white);
        return true;
    }
    if (g_mgba_browser_active && rgba && fmt && w > 0 && h > 0) {
        const uint32_t background = SDL_MapRGBA(fmt, 5, 9, 18, 255);
        const uint32_t yellow = SDL_MapRGBA(fmt, 255, 220, 96, 255);
        const uint32_t white = SDL_MapRGBA(fmt, 235, 240, 248, 255);
        const uint32_t dim = SDL_MapRGBA(fmt, 140, 154, 176, 255);
        const std::size_t pixels = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
        for (std::size_t i = 0; i < pixels; ++i) rgba[i] = background;

        const int box_x = 8;
        const int box_y = 7;
        const int box_w = w - 16;
        const int box_h = h - 14;
        darken_box(rgba, w, h, fmt, box_x, box_y, box_w, box_h);
        put_text(rgba, w, h, fmt, box_x + 10, box_y + 7, "mGBA  /  GAME BOY ADVANCE", yellow);

        const std::size_t count = g_mgba_emu.rom_count();
        char count_text[64];
        snprintf(count_text, sizeof count_text, ui_text("%lu GBA ROM(S) FOUND", "%lu ROM(S) GBA ENCONTRADA(S)"), static_cast<unsigned long>(count));
        put_text(rgba, w, h, fmt, box_x + 10, box_y + 18, count_text, dim);

        const int row_top = box_y + 34;
        int visible_rows = (box_h - 58) / 12;
        if (visible_rows < 1) visible_rows = 1;
        const std::size_t selected = g_mgba_emu.selected_index();
        const std::size_t first = count > 0 ? (selected / static_cast<std::size_t>(visible_rows)) * static_cast<std::size_t>(visible_rows) : 0;
        if (count == 0) {
            put_text(rgba, w, h, fmt, box_x + 12, row_top + 8,
                     ui_text("NO .GBA OR .AGB FILES FOUND", "NENHUMA ROM .GBA OU .AGB ENCONTRADA"), white);
            put_text(rgba, w, h, fmt, box_x + 12, row_top + 22,
                     ui_text("COPY GBA ROMS INTO /roms", "COPIE AS ROMS GBA PARA /roms"), dim);
        } else {
            for (int row = 0; row < visible_rows; ++row) {
                const std::size_t index = first + static_cast<std::size_t>(row);
                if (index >= count) break;
                const int y = row_top + row * 12;
                const bool is_selected = index == selected;
                if (is_selected) darken_box(rgba, w, h, fmt, box_x + 6, y - 1, box_w - 12, 11);
                char name[160];
                snprintf(name, sizeof name, "%c %s", is_selected ? '>' : ' ', g_mgba_emu.rom_name(index));
                const int max_chars = (box_w - 26) / 6;
                if (max_chars > 0 && static_cast<int>(std::strlen(name)) > max_chars) name[max_chars] = '\0';
                put_text(rgba, w, h, fmt, box_x + 12, y, name, is_selected ? yellow : white);
            }
        }
        put_text(rgba, w, h, fmt, box_x + 10, h - 17,
                 ui_text("D-PAD/STICK NAV   A OPEN   B/R3 BACK", "DIRECIONAL/ANALOGICO   A ABRIR   B/R3 VOLTAR"), white);
        return true;
    }
    if (g_mgba_active && g_mgba_emu.active() && rgba && fmt && w > 0 && h > 0) {
        const uint32_t black = SDL_MapRGBA(fmt, 0, 0, 0, 255);
        const uint32_t white = SDL_MapRGBA(fmt, 255, 255, 255, 255);
        const std::size_t count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
        for (std::size_t i = 0; i < count; ++i) rgba[i] = black;
        g_mgba_emu.step();
        g_mgba_emu.draw(rgba, w, h, fmt);
        put_text(rgba, w, h, fmt, 8, h - 12, ui_text("R3 TO RETURN", "R3 PARA VOLTAR"), white);
        return true;
    }
#endif
    return drew;
}
