// v2_coop.cpp — the shared co-op state, the SDL-side input accumulators and
// the game controllers (see v2_coop.h). The game-side logic — the VM view,
// the per-player input words, cycling and death — lives in v2_vm.cpp next to
// the DOS mirrors it extends.
#include "v2_coop.h"
#include <SDL2/SDL.h>
#include <cstdio>

V2Coop g_coop;
int g_v2_coop_players = 1;
bool g_v2_coop_local = false;
int g_v2_local_player = 0;
thread_local uint16_t g_v2_exec_obj = 0xFFFF;
uint16_t v2_coop_held[V2_COOP_MAX] = {0, 0, 0};
std::atomic<uint16_t> v2_coop_press[V2_COOP_MAX];
std::atomic<bool> v2_coop_l2_press[V2_COOP_MAX];
std::atomic<bool> v2_coop_r2_press[V2_COOP_MAX];

void v2_coop_set_players(int n) {
    g_v2_coop_local = false;
    if (n < 1) n = 1;
    if (n > V2_COOP_MAX) n = V2_COOP_MAX;
    g_v2_coop_players = n;
    for (auto& p : g_coop.p) p = V2CoopPlayer{};
    for (int k = 0; k < V2_COOP_MAX; k++) {
        v2_coop_held[k] = 0;
        v2_coop_press[k].store(0, std::memory_order_relaxed);
        v2_coop_l2_press[k].store(false, std::memory_order_relaxed);
        v2_coop_r2_press[k].store(false, std::memory_order_relaxed);
    }
}

void v2_coop_set_local_players(int n) {
    if (n < 1) n = 1;
    if (n > V2_COOP_MAX) n = V2_COOP_MAX;
    v2_coop_set_players(n);
    g_v2_coop_local = n > 1;
}

int v2_coop_players() { return g_v2_coop_players; }

int v2_coop_owner(uint16_t obj) {
    if (obj >= 6) return -1;
    for (int k = 0; k < g_v2_coop_players; k++)
        if (g_coop.p[k].active == obj) return k;
    return -1;
}

void v2_coop_clear_held() {
    for (int k = 1; k < V2_COOP_MAX; k++) v2_coop_held[k] = 0;
}

void v2_coop_clear_directions() {
    const uint16_t keep = (uint16_t)~0x0F00u;
    for (int k = 0; k < V2_COOP_MAX; k++) {
        v2_coop_held[k] &= keep;
        v2_coop_press[k].fetch_and(keep, std::memory_order_relaxed);
    }
}

void v2_coop_key(int player, uint16_t bits, bool down, bool repeat) {
    if (player <= 0 || player >= V2_COOP_MAX || !bits) return;
    if (down) {
        // the tap accumulator (#81): a press shorter than one sub_12352 read still lands as an edge
        if (!repeat) v2_coop_press[player].fetch_or(bits, std::memory_order_relaxed);
        v2_coop_held[player] |= bits;
    } else {
        v2_coop_held[player] &= (uint16_t)~bits;
    }
}

// ---------------------------------------------------------- game controllers
namespace {
struct Pad {
    SDL_GameController* gc = nullptr;
    SDL_JoystickID id = -1;
    uint16_t dir = 0;
    int16_t ax = 0, ay = 0;
    int16_t rx = 0, ry = 0;
    bool dpad[4] = {false, false, false, false};
    bool l2_down = false, r2_down = false;
    bool engaged = false;   // sent real input: only then it counts as a local player
};;
Pad g_pads[V2_COOP_MAX];

uint16_t button_bits(Uint8 b, SDL_GameControllerType type) {
    const bool left = type == SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT;
    const bool right = type == SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT;
    const bool separated = left || right;

    switch (b) {
    // Inventário: A seleciona, B desmarca, X abre/fecha, Y consome.
    case SDL_CONTROLLER_BUTTON_A: return 0x4000;
    case SDL_CONTROLLER_BUTTON_B: return 0x8000;
    case SDL_CONTROLLER_BUTTON_X: return 0x2000;
    case SDL_CONTROLLER_BUTTON_Y: return 0x40;

    // Joy-Con esquerdo: SL=PADDLE2, SR=PADDLE4.
    // Joy-Con direito: SL=PADDLE3, SR=PADDLE1.
    case SDL_CONTROLLER_BUTTON_PADDLE2: return (left || !separated) ? 0x20 : 0;
    case SDL_CONTROLLER_BUTTON_PADDLE4: return (left || !separated) ? 0x10 : 0;
    case SDL_CONTROLLER_BUTTON_PADDLE3: return (right || !separated) ? 0x20 : 0;
    case SDL_CONTROLLER_BUTTON_PADDLE1: return (right || !separated) ? 0x10 : 0;

    // L/R normais só funcionam no controle completo.
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  return separated ? 0 : 0x20;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return separated ? 0 : 0x10;

    // +, -, L3/R3 não geram ações de gameplay.
    case SDL_CONTROLLER_BUTTON_BACK:
    case SDL_CONTROLLER_BUTTON_START:
    default:
        return 0;
    }
}
uint16_t dir_bits(const Pad& p, bool overlay_open) {
    // Left stick remains gameplay movement while the non-pausing overlay is open.
    // Right stick is reserved for the native inventory and never drives the Viking.
    // Overlay navigation is D-pad-only.
    const int dz = 16000;
    const int x = p.ax;
    const int y = p.ay;

    uint16_t d = 0;
    if ((!overlay_open && p.dpad[0]) || y < -dz) d |= 0x800;
    if ((!overlay_open && p.dpad[1]) || y >  dz) d |= 0x400;
    if ((!overlay_open && p.dpad[2]) || x < -dz) d |= 0x200;
    if ((!overlay_open && p.dpad[3]) || x >  dz) d |= 0x100;
    return d;
}
int pad_index(SDL_JoystickID id) {
    for (int i = 0; i < V2_COOP_MAX; i++) if (g_pads[i].gc && g_pads[i].id == id) return i;
    return -1;
}
} // namespace

// Hot-join: SDL controller events run on the presenter thread. The count they
// imply is handed to the game thread, which applies it at the next input read
// (v2_vm.cpp) so g_v2_coop_players and the viking assignments stay game-thread
// state. -1 means "nothing pending".
static std::atomic<int> g_pad_players_request{-1};

int v2_coop_take_pad_players_request() {
    return g_pad_players_request.exchange(-1, std::memory_order_acq_rel);
}

int v2_coop_pad_player_index(int instance_id) {
    return pad_index((SDL_JoystickID)instance_id);
}

int v2_coop_pad_player(int instance_id) {
    return v2_coop_pad_player_index(instance_id);
}

int v2_coop_pad_joycon_side(int instance_id) {
    const int i = pad_index((SDL_JoystickID)instance_id);
    if (i < 0 || !g_pads[i].gc) return 0;

    const SDL_GameControllerType type = SDL_GameControllerGetType(g_pads[i].gc);
    if (type == SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT) return -1;
    if (type == SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT) return 1;
    return 0;
}

bool v2_coop_pad_uses_dpad_navigation(int instance_id) {
    return v2_coop_pad_joycon_side(instance_id) != 0;
}

void v2_coop_pad_added(int device_index) {
    if (!SDL_IsGameController(device_index)) return;
    for (int i = 0; i < V2_COOP_MAX; i++) {
        if (g_pads[i].gc) continue;
        SDL_GameController* gc = SDL_GameControllerOpen(device_index);
        if (!gc) { fprintf(stderr, "v2_coop: cannot open controller %d: %s\n", device_index, SDL_GetError()); return; }
        g_pads[i] = Pad{}; g_pads[i].gc = gc;
        g_pads[i].id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gc));
        fprintf(stderr, "v2_coop: controller '%s' -> player %d (pending input)\n", SDL_GameControllerName(gc), i + 1);
        return;
    }
    fprintf(stderr, "v2_coop: controller %d ignored (three players already have pads)\n", device_index);
}

void v2_coop_pad_removed(int instance_id) {
    int i = pad_index((SDL_JoystickID)instance_id);
    if (i < 0) return;
    SDL_GameControllerClose(g_pads[i].gc);
    v2_coop_held[i] = 0;
    v2_coop_press[i].store(0, std::memory_order_relaxed);
    v2_coop_l2_press[i].store(false, std::memory_order_relaxed);
    v2_coop_r2_press[i].store(false, std::memory_order_relaxed);
    fprintf(stderr, "v2_coop: player %d controller removed; input cleared\n", i + 1);
    g_pads[i] = Pad{};
    // Compact the higher slots down so the remaining players keep a dense order.
    for (int j = i; j < V2_COOP_MAX - 1; ++j) {
        g_pads[j] = g_pads[j + 1];
        v2_coop_held[j] = v2_coop_held[j + 1];
        v2_coop_press[j].store(v2_coop_press[j + 1].load(std::memory_order_relaxed), std::memory_order_relaxed);
        v2_coop_l2_press[j].store(v2_coop_l2_press[j + 1].load(std::memory_order_relaxed), std::memory_order_relaxed);
        v2_coop_r2_press[j].store(v2_coop_r2_press[j + 1].load(std::memory_order_relaxed), std::memory_order_relaxed);
    }
    g_pads[V2_COOP_MAX - 1] = Pad{};
    v2_coop_held[V2_COOP_MAX - 1] = 0;
    v2_coop_press[V2_COOP_MAX - 1].store(0, std::memory_order_relaxed);
    v2_coop_l2_press[V2_COOP_MAX - 1].store(false, std::memory_order_relaxed);
    v2_coop_r2_press[V2_COOP_MAX - 1].store(false, std::memory_order_relaxed);
    int want = 1;   // the keyboard still plays player 1 with no pads
    for (int j = 0; j < V2_COOP_MAX; ++j) if (g_pads[j].gc && g_pads[j].engaged) want = j + 1;
    g_pad_players_request.store(want, std::memory_order_release);
    fprintf(stderr, "v2_coop: local players -> %d\n", want);
}
int v2_coop_pad_events(const void* sdl_event, V2CoopPadEv* out, int max, bool overlay_open) {
    const SDL_Event& e = *(const SDL_Event*)sdl_event;
    int n = 0;

    auto emit = [&](int player, uint16_t bits, bool down) {
        if (bits && n < max) out[n++] = V2CoopPadEv{player, bits, down};
    };

    int i = -1;

    // A pad only becomes a local player after it sends real input: controllers
    // that SDL enumerates (an idle Joy-Con half, a virtual pad) must not hold a
    // viking. The join itself is applied on the game thread.
    auto engage = [&](int pad) {
        if (pad < 0 || g_pads[pad].engaged) return;
        g_pads[pad].engaged = true;
        if (pad + 1 > g_pad_players_request.load(std::memory_order_relaxed))
            g_pad_players_request.store(pad + 1, std::memory_order_release);
        fprintf(stderr, "v2_coop: player %d engaged\n", pad + 1);
    };

    if (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) {
        i = pad_index(e.cbutton.which);
        if (i < 0) return 0;
        engage(i);

        const bool down = e.type == SDL_CONTROLLERBUTTONDOWN;
        const Uint8 b = e.cbutton.button;

        const int dp =
            b == SDL_CONTROLLER_BUTTON_DPAD_UP ? 0 :
            b == SDL_CONTROLLER_BUTTON_DPAD_DOWN ? 1 :
            b == SDL_CONTROLLER_BUTTON_DPAD_LEFT ? 2 :
            b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT ? 3 : -1;

        if (dp >= 0) {
            g_pads[i].dpad[dp] = down;
        } else {
            const SDL_GameControllerType type = SDL_GameControllerGetType(g_pads[i].gc);
            emit(i, button_bits(b, type), down);
        }
    } else if (e.type == SDL_CONTROLLERAXISMOTION) {
        i = pad_index(e.caxis.which);
        if (i < 0) return 0;

        switch (e.caxis.axis) {
        case SDL_CONTROLLER_AXIS_LEFTX:
            g_pads[i].ax = e.caxis.value;
            if (e.caxis.value > 16000 || e.caxis.value < -16000) engage(i);
            break;
        case SDL_CONTROLLER_AXIS_LEFTY:
            g_pads[i].ay = e.caxis.value;
            if (e.caxis.value > 16000 || e.caxis.value < -16000) engage(i);
            break;
        case SDL_CONTROLLER_AXIS_RIGHTX: g_pads[i].rx = e.caxis.value; break;
        case SDL_CONTROLLER_AXIS_RIGHTY: g_pads[i].ry = e.caxis.value; break;
        case SDL_CONTROLLER_AXIS_TRIGGERLEFT: {
            const bool pressed = e.caxis.value > 16000;
            if (pressed && !g_pads[i].l2_down)
                v2_coop_l2_press[i].store(true, std::memory_order_release);
            g_pads[i].l2_down = pressed;
            break;
        }
        case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: {
            const bool pressed = e.caxis.value > 16000;
            if (pressed && !g_pads[i].r2_down)
                v2_coop_r2_press[i].store(true, std::memory_order_release);
            g_pads[i].r2_down = pressed;
            break;
        }
        default: return 0;
        }
    } else {
        return 0;
    }

    const uint16_t next = dir_bits(g_pads[i], overlay_open);
    const uint16_t prev = g_pads[i].dir;
    g_pads[i].dir = next;

    static const uint16_t kDirs[4] = {0x800, 0x400, 0x200, 0x100};
    for (uint16_t bit : kDirs) {
        if ((next & bit) && !(prev & bit)) emit(i, bit, true);
        else if (!(next & bit) && (prev & bit)) emit(i, bit, false);
    }

    return n;
}
