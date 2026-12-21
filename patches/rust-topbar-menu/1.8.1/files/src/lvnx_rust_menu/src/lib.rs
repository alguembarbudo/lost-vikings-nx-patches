#![no_std]

use core::cmp::min;
use core::panic::PanicInfo;
use core::ptr;
use core::sync::atomic::{AtomicBool, AtomicU32, Ordering};

const FEATURE_EMULATORS: u32 = 1;
const FEATURE_MULTIPLAYER: u32 = 2;
const FEATURE_ENGLISH: u32 = 4;
const FEATURE_HIGH_CONTRAST: u32 = 8;
const FEATURE_OPACITY_SHIFT: u32 = 8;
const FEATURE_TITLE: u32 = 16;   // the menu opened from the title screen: logo stays, list under it
const KIND_RECT: u32 = 0;
const KIND_TEXT: u32 = 1;
const KIND_MARKER: u32 = 2;   // title cursor: the viking head, drawn by the C++ side
const MAX_COMMANDS: usize = 64;
const TEXT_CAPACITY: usize = 48;
const TAB_COUNT: u32 = 5;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct LvnxRustMenuDrawCommand {
    pub kind: u32,
    pub x: i32,
    pub y: i32,
    pub w: i32,
    pub h: i32,
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,
    pub text: [u8; TEXT_CAPACITY],
}

impl LvnxRustMenuDrawCommand {
    const EMPTY: Self = Self {
        kind: 0, x: 0, y: 0, w: 0, h: 0,
        r: 0, g: 0, b: 0, a: 0, text: [0; TEXT_CAPACITY],
    };
}

extern "C" {
    fn lvnx_rust_menu_option_text(id: u32, english: u32, output: *mut u8, capacity: u32) -> u32;
}

static OPEN: AtomicBool = AtomicBool::new(false);
static EXPANDED: AtomicBool = AtomicBool::new(true);
static TAB: AtomicU32 = AtomicU32::new(0);
static SELECTED: AtomicU32 = AtomicU32::new(0);
static FEATURES: AtomicU32 = AtomicU32::new(0);


#[panic_handler]
fn panic(_info: &PanicInfo) -> ! {
    loop { core::hint::spin_loop(); }
}

fn tab_count(_features: u32) -> u32 {
    // both menus use the five tabs: the title has the full settings, the quick
    // menu the immediate-effect subset of each tab
    TAB_COUNT
}

fn item_count(tab: u32, features: u32) -> u32 {
    let title = features & FEATURE_TITLE != 0;
    if !title {
        // quick menu: actions + immediate-effect options, spread over the tabs
        return match tab {
            0 => 8, // Continue, restart, save, load, slot, parallax, scenes, split screen
            1 => 5, // Smooth, filter, integer scale, border, subpixel
            2 => 2, // Music / SFX volume
            3 => 3, // Stats, frame delay, menu opacity
            4 => {
                let mut count = 1;
                if features & FEATURE_EMULATORS != 0 { count += 1; }
                if features & FEATURE_MULTIPLAYER != 0 { count += 1; }
                count
            }
            _ => 0,
        };
    }
    match tab {
        0 => 5, // The world options: parallax, scenes, SNES balance, game language, finale.
        1 => 8, // Video: smooth, filter, integer, border, wide, subpixel, motion, camera.
        2 => 4, // Sound mode, music/SFX volume, audio buffer.
        3 => 7, // Pacing, UI language, contrast, menu opacity, inventory cursor, viking cursor, pause in menu.
        4 => {
            let mut count = 1;
            if features & FEATURE_EMULATORS != 0 { count += 1; }
            if features & FEATURE_MULTIPLAYER != 0 { count += 1; }
            count
        }
        _ => 0,
    }
}

fn option_id(tab: u32, row: u32, features: u32) -> u32 {
    if features & FEATURE_TITLE == 0 {
        // quick menu: only options with an immediate effect
        return match (tab, row) {
            (0, 4) => 29, // State slot
            (0, 5) => 1,  // Parallax
            (0, 6) => 2,  // Scenes
            (0, 7) => 24, // Split screen
            (1, 0) => 7,  // Smooth
            (1, 1) => 8,  // Filter
            (1, 2) => 9,  // Integer scale
            (1, 3) => 10, // Border
            (1, 4) => 21, // Subpixel
            (2, 0) => 13, // Music volume
            (2, 1) => 14, // SFX volume
            (3, 0) => 18, // Stats
            (3, 1) => 17, // Frame delay
            (3, 2) => 25, // Menu opacity
            _ => 0,
        };
    }
    match (tab, row) {
        (0, 0) => 1,  // Parallax
        (0, 1) => 2,  // Scenes
        (0, 2) => 3,  // SNES balance
        (0, 3) => 5,  // Game language
        (0, 4) => 6,  // Console finale
        (1, 0) => 7,  // Smooth
        (1, 1) => 8,  // Filter
        (1, 2) => 9,  // Integer scale
        (1, 3) => 10, // Border
        (1, 4) => 11, // Wide
        (1, 5) => 21, // Subpixel
        (1, 6) => 22, // Motion
        (1, 7) => 23, // Camera
        (2, 0) => 12, // Sound
        (2, 1) => 13, // Music volume
        (2, 2) => 14, // SFX volume
        (2, 3) => 15, // Audio buffer
        (3, 0) => 16, // Pacing
        (3, 1) => 19, // UI language
        (3, 2) => 20, // High contrast
        (3, 3) => 25, // Menu opacity
        (3, 4) => 26, // Inventory cursor: mouse or original
        (3, 5) => 27, // Viking cursor: auto or one of the five characters
        (3, 6) => 28, // Pause the game while the quick menu is open
        _ => 0,
    }
}

fn action_for(tab: u32, row: u32, features: u32) -> i32 {
    let title = features & FEATURE_TITLE != 0;
    match (tab, row) {
        (0, 0) if !title => 1, // Continue
        (0, 1) if !title => 2, // Restart level
        (0, 2) if !title => 3, // Save state
        (0, 3) if !title => 4, // Load state
        (4, 1) if features & FEATURE_EMULATORS != 0 => 20,
        (4, 1) if features & FEATURE_MULTIPLAYER != 0 => 21,
        (4, 2) if features & FEATURE_MULTIPLAYER != 0 => 21,
        _ => {
            let id = option_id(tab, row, features);
            // 22/23 stay locked; everything else with an id is adjustable
            if (id >= 1 && id <= 29 && id != 22 && id != 23) { 100 + id as i32 } else { 0 }
        }
    }
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_set_open(open: u32, _now_ms: u32) {
    let is_open = open != 0;
    OPEN.store(is_open, Ordering::Release);
    if is_open {
        TAB.store(0, Ordering::Relaxed);
        SELECTED.store(0, Ordering::Relaxed);
        EXPANDED.store(true, Ordering::Release);

    }
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_set_features(features: u32) {
    FEATURES.store(features, Ordering::Release);
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_navigate(direction: u32) {
    if !OPEN.load(Ordering::Acquire) { return; }
    if direction == 2 || direction == 3 {
        let tc = tab_count(FEATURES.load(Ordering::Acquire));
        if tc <= 1 { return; }
        let old = TAB.load(Ordering::Relaxed);
        let next = if direction == 2 { (old + tc - 1) % tc } else { (old + 1) % tc };
        TAB.store(next, Ordering::Relaxed);
        SELECTED.store(0, Ordering::Relaxed);
        return;
    }
    if !EXPANDED.load(Ordering::Acquire) { return; }
    let tab = TAB.load(Ordering::Relaxed).min(TAB_COUNT - 1);
    let features = FEATURES.load(Ordering::Acquire);
    let count = item_count(tab, features);
    let old = SELECTED.load(Ordering::Relaxed);
    let next = if direction == 0 {
        if old == 0 { count - 1 } else { old - 1 }
    } else if direction == 1 {
        (old + 1) % count
    } else { old };
    SELECTED.store(next, Ordering::Relaxed);
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_back() -> i32 {
    if !OPEN.load(Ordering::Acquire) { return 1; }
    // at the title one press leaves the menu: there is no panel to collapse
    if FEATURES.load(Ordering::Acquire) & FEATURE_TITLE != 0 { return 1; }
    if EXPANDED.swap(false, Ordering::AcqRel) { 0 } else { 1 }
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_activate() -> i32 {
    if !OPEN.load(Ordering::Acquire) { return 0; }
    if !EXPANDED.swap(true, Ordering::AcqRel) { return 0; }
    let tab = TAB.load(Ordering::Relaxed);
    let selected = SELECTED.load(Ordering::Relaxed);
    let features = FEATURES.load(Ordering::Acquire);
    action_for(tab, selected, features)
}

fn push_rect(commands: &mut [LvnxRustMenuDrawCommand; MAX_COMMANDS], count: &mut usize,
             x: i32, y: i32, w: i32, h: i32, color: (u8, u8, u8, u8)) {
    if *count >= MAX_COMMANDS { return; }
    commands[*count] = LvnxRustMenuDrawCommand {
        kind: KIND_RECT, x, y, w, h,
        r: color.0, g: color.1, b: color.2, a: color.3,
        text: [0; TEXT_CAPACITY],
    };
    *count += 1;
}

fn push_text(commands: &mut [LvnxRustMenuDrawCommand; MAX_COMMANDS], count: &mut usize,
             x: i32, y: i32, text: &str, color: (u8, u8, u8, u8)) {    if *count >= MAX_COMMANDS { return; }
    let mut command = LvnxRustMenuDrawCommand {
        kind: KIND_TEXT, x, y, w: 0, h: 4,
        r: color.0, g: color.1, b: color.2, a: color.3,
        text: [0; TEXT_CAPACITY],
    };
    let bytes = text.as_bytes();
    let length = min(bytes.len(), TEXT_CAPACITY - 1);
    command.text[..length].copy_from_slice(&bytes[..length]);
    commands[*count] = command;
    *count += 1;
}

fn push_marker(commands: &mut [LvnxRustMenuDrawCommand; MAX_COMMANDS], count: &mut usize, x: i32, y: i32) {
    if *count >= MAX_COMMANDS { return; }
    commands[*count] = LvnxRustMenuDrawCommand {
        kind: KIND_MARKER, x, y, w: 0, h: 0, r: 0, g: 0, b: 0, a: 255, text: [0; TEXT_CAPACITY],
    };
    *count += 1;
}

fn scaled_alpha(color: (u8, u8, u8, u8), opacity: u32) -> (u8, u8, u8, u8) {
    let alpha = ((color.3 as u32 * opacity.min(100) + 50) / 100) as u8;
    (color.0, color.1, color.2, alpha)
}

fn static_item_text(tab: u32, row: u32, features: u32) -> &'static str {
    let english = features & FEATURE_ENGLISH != 0;
    match (tab, row) {
        (0, 0) if english => "CONTINUE",
        (0, 0) => "CONTINUAR",
        (0, 1) if english => "RESTART LEVEL",
        (0, 1) => "REINICIAR FASE",
        (0, 2) if english => "SAVE STATE",
        (0, 2) => "SALVAR ESTADO",
        (0, 3) if english => "LOAD STATE",
        (0, 3) => "CARREGAR ESTADO",
        (4, 0) if english => "RUST MENU - ACTIVE",
        (4, 0) => "MENU RUST - ATIVO",
        (4, 1) if features & FEATURE_EMULATORS != 0 => "SAMEBOY + MGBA",
        (4, 1) if features & FEATURE_MULTIPLAYER != 0 => "MULTIPLAYER - INSTALLED",
        (4, 2) if features & FEATURE_MULTIPLAYER != 0 => "MULTIPLAYER - INSTALLED",
        _ => "OPTION",
    }
}

fn tab_text(tab: u32, features: u32) -> &'static str {
    if features & FEATURE_ENGLISH != 0 {
        match tab { 0 => "GAME", 1 => "VIDEO", 2 => "AUDIO", 3 => "SYSTEM", _ => "PATCH" }
    } else {
        match tab { 0 => "JOGO", 1 => "VIDEO", 2 => "AUDIO", 3 => "SISTEMA", _ => "PATCH" }
    }
}

fn option_text<'a>(id: u32, english: bool, buffer: &'a mut [u8; TEXT_CAPACITY]) -> &'a str {
    let len = unsafe { lvnx_rust_menu_option_text(id, if english { 1 } else { 0 }, buffer.as_mut_ptr(), TEXT_CAPACITY as u32) } as usize;
    let len = min(len, TEXT_CAPACITY - 1);
    core::str::from_utf8(&buffer[..len]).unwrap_or("OPTION")
}

#[no_mangle]
pub extern "C" fn lvnx_rust_menu_render(width: i32, height: i32, _now_ms: u32,
    output: *mut LvnxRustMenuDrawCommand, capacity: u32) -> u32 {
    if !OPEN.load(Ordering::Acquire) || output.is_null() || capacity == 0 || width < 80 || height < 60 {
        return 0;
    }
    let mut commands = [LvnxRustMenuDrawCommand::EMPTY; MAX_COMMANDS];
    let mut count = 0usize;
    let features = FEATURES.load(Ordering::Acquire);
    let tc = tab_count(features);
    let tab = TAB.load(Ordering::Relaxed).min(tc - 1);
    let selected = SELECTED.load(Ordering::Relaxed);
    let expanded = EXPANDED.load(Ordering::Acquire);
    let english = features & FEATURE_ENGLISH != 0;
    let high_contrast = features & FEATURE_HIGH_CONTRAST != 0;
    let opacity_bits = (features >> FEATURE_OPACITY_SHIFT) & 0xFF;
    let opacity = if opacity_bits == 0 { 80 } else { opacity_bits.min(100) };
    let selected_text_color = (255, 220, 105, 255);
    let normal_text_color = if high_contrast {
        (255, 255, 255, 255)
    } else {
        (218, 229, 237, 255)
    };

    // Title layout (opened from the title screen): the game keeps drawing its
    // logo above y=88, so the menu only owns the black stage below it, with the
    // tab row and the options in the native menu's place. The text is drawn by
    // the C++ side with the game's own 8x8 font (lvnx_native_font.h).
    if features & FEATURE_TITLE != 0 {
        push_rect(&mut commands, &mut count, 0, 88, width, height - 88, (0, 0, 0, 255));
        // só a aba aberta, com as setas < > para trocar (L/R)
        let label = tab_text(tab, features);
        let mut head = [0u8; TEXT_CAPACITY];
        let head_len = {
            let mut n = 0usize;
            for &b in b"< " { head[n] = b; n += 1; }
            let bytes = label.as_bytes();
            let take = min(bytes.len(), TEXT_CAPACITY - 5);
            head[n..n + take].copy_from_slice(&bytes[..take]);
            n += take;
            for &b in b" >" { head[n] = b; n += 1; }
            n
        };
        let head_str = core::str::from_utf8(&head[..head_len]).unwrap_or("< >");
        push_text(&mut commands, &mut count, (width - head_len as i32 * 8) / 2, 92, head_str, (248, 248, 248, 255));
        let rows = item_count(tab, features);
        // the list is centred on the screen: its width is the longest line
        let mut maxlen = 0usize;
        for row in 0..rows {
            let id = option_id(tab, row, features);
            let mut scratch = [0u8; TEXT_CAPACITY];
            let label = if id != 0 {
                option_text(id, english, &mut scratch)
            } else {
                static_item_text(tab, row, features)
            };
            if label.len() > maxlen { maxlen = label.len(); }
        }
        let text_x = (width - (26 + maxlen as i32 * 8)) / 2 + 26;
        for row in 0..rows {
            let y = 104 + row as i32 * 16;
            let id = option_id(tab, row, features);
            let mut line = [0u8; TEXT_CAPACITY];
            let label = if id != 0 {
                option_text(id, english, &mut line)
            } else {
                static_item_text(tab, row, features)
            };
            if row == selected {
                push_marker(&mut commands, &mut count, text_x - 26, y - 5);
            }
            push_text(&mut commands, &mut count, text_x, y, label,
                      if row == selected { (248, 248, 248, 255) } else { (200, 200, 200, 255) });
        }
        let copy_count = min(count, min(capacity as usize, MAX_COMMANDS));
        unsafe { ptr::copy_nonoverlapping(commands.as_ptr(), output, copy_count); }
        return copy_count as u32;
    }

    // Barra superior colada no topo, com largura total.
    let tab_x = 0;
    let tab_y = 0;
    let tab_w = width;
    let cell_w = tab_w / tc as i32;

    let panel_w = min(width - 16, 280);
    let panel_x = (width - panel_w) / 2;
    let panel_y = 20;

    let bar_color = scaled_alpha(
        if high_contrast { (0, 0, 0, 255) } else { (9, 25, 43, 250) },
        opacity
    );
    let active_tab_color = scaled_alpha(
        if high_contrast { (245, 245, 245, 255) } else { (28, 82, 111, 250) },
        opacity
    );

    // Barra azul-metalica e destaque dourado.
    push_rect(&mut commands, &mut count, tab_x, tab_y, tab_w, 18, bar_color);

    let active_x = tab_x + tab as i32 * cell_w;
    push_rect(
        &mut commands, &mut count,
        active_x + 2, tab_y + 2, cell_w - 4, 13,
        active_tab_color
    );
    push_rect(
        &mut commands, &mut count,
        active_x + 7, tab_y + 16, cell_w - 14, 2,
        scaled_alpha((244, 190, 67, 255), opacity)
    );

    for index in 1..tc {
        push_rect(
            &mut commands, &mut count,
            index as i32 * cell_w, tab_y + 4, 1, 10,
            scaled_alpha((91, 126, 151, 210), opacity)
        );
    }

    // Labels com fonte compacta 3x4.
    for index in 0..tc {
        let label = tab_text(index, features);
        let label_width = label.len() as i32 * 6;
        let x = tab_x + index as i32 * cell_w + (cell_w - label_width) / 2;
        let active_color = if high_contrast {
            (0, 0, 0, 255)
        } else {
            (255, 246, 220, 255)
        };

        push_text(
            &mut commands, &mut count,
            x, tab_y + 6, label,
            if index == tab { active_color } else { normal_text_color }
        );
    }

    if expanded {
        let rows = item_count(tab, features);
        let panel_h = 14 + rows as i32 * 14 + 4;

        let panel_color = scaled_alpha(
            if high_contrast { (0, 0, 0, 255) } else { (8, 18, 32, 242) },
            opacity
        );
        let selected_bg = scaled_alpha(
            if high_contrast { (245, 245, 245, 255) } else { (34, 83, 110, 248) },
            opacity
        );
        let metal = scaled_alpha((91, 145, 174, 230), opacity);
        let gold = scaled_alpha((235, 183, 75, 255), opacity);

        push_rect(&mut commands, &mut count, panel_x, panel_y, panel_w, panel_h, panel_color);

        // Moldura metalica fina.
        push_rect(&mut commands, &mut count, panel_x, panel_y, panel_w, 1, metal);
        push_rect(&mut commands, &mut count, panel_x, panel_y + panel_h - 1, panel_w, 1, metal);
        push_rect(&mut commands, &mut count, panel_x, panel_y, 1, panel_h, metal);
        push_rect(&mut commands, &mut count, panel_x + panel_w - 1, panel_y, 1, panel_h, metal);

        let title = "THE LOST VIKINGS";
        let title_width = title.len() as i32 * 6;
        push_text(
            &mut commands, &mut count,
            panel_x + (panel_w - title_width) / 2,
            panel_y + 3,
            title,
            (255, 211, 103, 255)
        );
        push_rect(&mut commands, &mut count, panel_x + 6, panel_y + 12, panel_w - 12, 1, gold);

        for row in 0..rows {
            let y = panel_y + 16 + row as i32 * 14;

            if row == selected {
                push_rect(
                    &mut commands, &mut count,
                    panel_x + 5, y - 1, panel_w - 10, 9,
                    selected_bg
                );
                push_rect(
                    &mut commands, &mut count,
                    panel_x + 5, y - 1, 2, 9,
                    gold
                );
            }

            let color = if row == selected { selected_text_color } else { normal_text_color };
            let mut line = [0u8; TEXT_CAPACITY];
            let id = option_id(tab, row, features);
            let label = if id != 0 {
                option_text(id, english, &mut line)
            } else {
                static_item_text(tab, row, features)
            };

            push_text(&mut commands, &mut count, panel_x + 12, y, label, color);
        }
    } else {
        let collapsed = if english { "R2 OPEN  L2 CLOSE" } else { "R2 ABRIR  L2 FECHAR" };
        push_text(&mut commands, &mut count, panel_x + 8, 24, collapsed, normal_text_color);
    }
    let copy_count = min(count, min(capacity as usize, MAX_COMMANDS));
    unsafe { ptr::copy_nonoverlapping(commands.as_ptr(), output, copy_count); }
    copy_count as u32
}