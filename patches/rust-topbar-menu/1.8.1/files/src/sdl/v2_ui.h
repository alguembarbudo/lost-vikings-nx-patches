// UX stage 3: the options menu (every mode) and the debug tools (--debug only:
// state save/load slots, rewind, level jump). Render-thread side = input +
// overlay drawing; game-thread side = v2_ui_service in v2_vm.cpp, driven by the
// atomics below. Nothing here touches the DS except through the game thread.
#pragma once
#include <cstdint>
#include <atomic>
#include <SDL2/SDL.h>

struct V2Options {
    std::atomic<bool> parallax{true};   // the SNES parallax layer (mod levels)
    std::atomic<bool> scenes{true};     // play the Genesis interludes (slots 53-57)
    std::atomic<bool> snes_balance{false};   // the SNES 1993 level variants (13 levels), takes effect at the next level load
    std::atomic<int> language{0};            // UX6: index into the language banks (0 = the English original)
    std::atomic<int>  smooth{1};             // UX9 (reworked 2026-09-11): 0 NONE, 1 AUTO (interpolate between the sub-frames only on a display whose refresh is no multiple of 60 Hz), 2 ON
    std::atomic<bool> console_finale{true};  // UX9: the SNES finale's BG2 dragon layer + crowd on the concert (next load)
    // UX9 step 3 â€” the presenter's picture (render thread only, no game state):
    std::atomic<int>  filter{1};             // 0 NEAREST, 1 SHARP (integer pre-scale + linear; the default since 2026-09-10), 2 LINEAR, 3 XBRZ, 4 HQX, 5 NONE
    std::atomic<bool> integer_scale{false};  // whole multiples of the 320x240 (or 320xH) canvas only
    std::atomic<int>  border{0};             // 0 BLACK, 1 GLOW (the frame blurred and dimmed behind the picture)
    std::atomic<int>  wide{0};               // UX9 step 4: 0 OFF (the 320-px raster), 1 16:10, 2 16:9 â€” the view width of the next level (v2_wide_view_width)
    std::atomic<int>  music_volume{100};     // 2026-09-11: MUSIC VOL 0..100 % â€” the AIL sequence volume (fnB1) of the music, the SNES track volume
    std::atomic<int>  sfx_volume{100};       // 2026-09-11: SFX VOL 0..100 % â€” the same for the effects; 100 = the original's call stream untouched
    // 2026-09-11: the SDL audio device buffer in frames (256 / 512 / 1024), applied
    // at the next start. Default 1024 on the Switch: 512 underran on real hardware.
#ifdef LOST_VIKINGS_SWITCH
    std::atomic<int>  audio_buffer{1024};
#else
    std::atomic<int>  audio_buffer{512};
#endif
    std::atomic<int>  pacing{0};             // 2026-09-11: 0 VSYNC (the game's vsync = the display's, render_v2.cpp), 1 VRR (no vsync wait, one present per flip, the display follows the game)
    std::atomic<int>  stats{0};              // 2026-09-11: the STATS overlay (v2_stats.h)
    std::atomic<int>  sound_mode{0};         // 0 PC (OPL3, the original), 1 SNES (UX10: the SNES DE music/effects, next level), 2 SC55 (UX11: Nuked-SC55 on the driver's MIDI events), 3 MT32 (UX11: the game's MT-32 driver on Munt)
    std::atomic<bool> subpixel{true};        // 2026-09-15: SUBPIXEL â€” a tile frame composed as layers on the GPU at the window's integer scale k, every layer at 1/k of a game pixel (render_v2.h V2PresentLayers); off = the flat frame
    std::atomic<int>  motion{1};             // 2026-09-15: MOTION â€” 0 ORIGINAL (the engine's whole-pixel sub-frame steps), 1 EXACT (the sprites on the exact 16.8 trajectories of their objects; render_v2.h)
    std::atomic<int>  camera{1};             // 2026-09-15: CAMERA â€” 0 ORIGINAL (the engine's stepped viewport), 1 SMOOTH (the presenter's own camera on a leash around the exact logical one; needs SUBPIXEL; render_v2.h)
    std::atomic<int>  split_screen{0};       // 0 SHARED, 1 AUTO, 2 VERTICAL (left/right), 3 HORIZONTAL (top/bottom); presenter layout
    std::atomic<bool> frame_delay{false};    // 2026-09-15: FRAME DLY â€” the frame's input read and VM moved close to render1's vsync (v2_timing.h); off by default until proven on the user's display
    std::atomic<bool> viking_keys{false}; // KEYS 1/2/3: direct Erik / Baleog / Olaf selection
    std::atomic<int> ui_language{1};          // UI-only locale: 0 English, 1 Brazilian Portuguese (default)
    std::atomic<bool> ui_high_contrast{false}; // stronger overlay contrast for readability
    std::atomic<int> menu_opacity{80}; // Rust menu opacity, 40..100 percent
    std::atomic<bool> inventory_mouse{false}; // inventory cursor: false ORIGINAL (d-pad steps), true MOUSE (free pointer on the right stick)
    std::atomic<int> cursor_viking{0};        // viking cursor: 0 AUTO (the player driving the menu), 1 ERIK, 2 BALEOG, 3 OLAF, 4 FANG, 5 SCORCH
    std::atomic<bool> menu_pause{false};      // pause the game while the quick menu is open
};
extern V2Options v2_options;
void v2_options_ensure_loaded();        // cwd/v2_options.cfg, once
void v2_options_save();
// The options that shape the simulation (a different world at the next level or read): one
// "k=v k=v ..." line â€” the host's go to the clients in HELLO (v2_net.cpp), a recording's go
// into its '# options' header (v2_input_recorder.cpp) and are applied over the replayer's cfg.
void v2_options_sim_string(char* buf, size_t n);
void v2_options_sim_apply(const char* s);
extern char v2_options_lang_code[8];   // the cfg's language code until the banks are scanned
extern char v2_options_sc55_roms[256]; // the cfg's sc55_roms=<dir> (empty = roms/sc55)
extern char v2_options_mt32_roms[256]; // the cfg's mt32_roms=<dir> (empty = roms/mt32)
int v2_locale_count();                 // v2_vm.cpp: 1 + the banks found
const char* v2_locale_code_at(int i);

// render thread
bool v2_ui_handle_event(const SDL_Event* e);            // true = consumed (keys; controller events go to v2_ui_handle_pad)
// Controle completo: dois analógicos, L2 voltar, R2 confirmar. Joy-Con separado: SL voltar, SR confirmar.
bool v2_ui_handle_pad(const SDL_Event* e);              // L3/R3 toggle SameBoy/mGBA on the title screen only; START/BACK toggle the gameplay overlay.
void v2_ui_pad_tick();                                  // once per presenter iteration: the held direction's repeat
// transparent: the buffer is a transparent overlay (the sub-pixel presentation draws it over the
// picture on the GPU) â€” the boxes darken by alpha instead of reading the pixels beneath.
// Returns true when anything was drawn (the STATS box, the menu, a toast).
bool v2_ui_draw(uint32_t* rgba, int w, int h, SDL_PixelFormat* fmt, bool transparent = false);
void v2_ui_shutdown(); // close emulator sessions/audio; mGBA battery VFile is flushed on unload
void v2_ui_toast(const char* text);                     // ~1.5 s message

// game thread <- render thread
extern std::atomic<bool> v2_ui_menu_open;               // overlay visibility only
extern std::atomic<bool> v2_ui_title_options_done;       // presenter -> native title-menu VM return
extern std::atomic<bool> v2_ui_title_options_request;    // VM -> presenter request
extern std::atomic<bool> v2_ui_title_options_opened;
extern std::atomic<bool> v2_ui_title_password_request;     // presenter acknowledgement
void v2_ui_request_title_options();
void v2_ui_cancel_title_options_request();
extern std::atomic<bool> v2_ui_game_paused;             // simulation pause, independent of overlay
extern std::atomic<bool> v2_ui_inventory_open;           // native inventory is visible while the world keeps ticking
extern std::atomic<uint16_t> v2_ui_inventory_nav_edges;  // inventory D-pad/stick/L2/R2 edges consumed by the inventory VM
// game thread -> render thread: where the selected inventory slot is on the 320x240 screen
// (the MOUSE cursor chases it). active=false when there is no inventory selection.
void v2_ui_inventory_cursor_update(bool active, int x, int y);
extern std::atomic<bool> v2_ui_password_screen_active;   // native password entry screen
extern std::atomic<bool> v2_ui_password_error;           // last submitted password was not found
extern std::atomic<bool> v2_ui_emulator_active;         // freezes game VM and game audio while an emulator runs
void v2_ui_set_native_title_active(bool active);
void v2_ui_set_gameplay_active(bool active);
extern std::atomic<bool> v2_ui_req_restart;             // restart current level on game thread
// UX9 step 4: the view width the WIDE option asks for, in game pixels: 320 when
// off; for a 16:10 / 16:9 picture 400 / 426 with the 4:3 pixel (the 320x200
// raster shown as 4:3, pixel aspect 1.2) and 320 / 356 with square pixels.
// Read by sub_113b0 at level init (clamped to the map there).
int v2_wide_view_width();
extern std::atomic<int>  v2_ui_req_save;                // slot or -1
extern std::atomic<int>  v2_ui_req_load;
extern std::atomic<int>  v2_ui_req_level;               // level slot or -1
extern std::atomic<int>  v2_ui_req_character;           // DOS object slot 0/2/4 or -1
extern std::atomic<bool> v2_ui_rewind_hold;
// UX stage 8 tails: the co-op lobby lives in the menu (v2_net.h)
extern std::atomic<int>  v2_ui_req_net_host;            // a port to host on, or -1
extern std::atomic<bool> v2_ui_req_net_join;            // connect to v2_ui_net_addr (written before the flag is raised)
extern char              v2_ui_net_addr[64];
extern std::atomic<int>  v2_ui_net_players;             // 2..3
extern std::atomic<int>  v2_ui_net_delay;               // 1..8 reads

// level list for the menu (filled by the game thread)
struct V2UiLevel { int slot; char pw[5]; };
extern V2UiLevel v2_ui_levels[64];
extern std::atomic<int> v2_ui_nlevels;

#include <atomic>
extern std::atomic<bool> v2_ui_coop_local;
