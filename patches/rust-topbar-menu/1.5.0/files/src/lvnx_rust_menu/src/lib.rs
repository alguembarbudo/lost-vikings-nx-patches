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
const KIND_RECT: u32 = 0;
const KIND_TEXT: u32 = 1;        // 2x text (panel items, title)
const KIND_TEXT_SMALL: u32 = 2;  // 1x text (tabs, footer, hints)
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

fn item_count(tab: u32, features: u32) -> u32 {
    match tab {
        0 => 8, // Continue, restart, and six game settings.
        1 => 9, // Six video settings plus three explicit Switch limitations.
        2 => 4, // Sound mode, music/SFX volume, audio buffer.
        3 => 6, // Pacing, frame delay, stats, UI language, contrast, menu opacity.
        4 => {
            let mut count = 1;
            if features & FEATURE_EMULATORS != 0 { count += 1; }
            if features & FEATURE_MULTIPLAYER != 0 { count += 1; }
            count
        }
        _ => 1,
    }
}

fn option_id(tab: u32, row: u32) -> u32 {
    match (tab, row) {
        (0, 2) => 1,  // Parallax
        (0, 3) => 2,  // Scenes
        (0, 4) => 3,  // SNES balance
        (0, 5) => 4,  // Viking keys
        (0, 6) => 5,  // Game language
        (0, 7) => 6,  // Console finale
        (1, 0) => 7,  // Smooth
        (1, 1) => 8,  // Filter
        (1, 2) => 9,  // Integer scale
        (1, 3) => 10, // Border
        (1, 4) => 11, // Wide
        (1, 5) => 24, // Split screen
        (1, 6) => 21, // Subpixel: disabled on Switch
        (1, 7) => 22, // Motion: disabled with Switch subpixel path
        (1, 8) => 23, // Camera: requires subpixel
        (2, 0) => 12, // Sound
        (2, 1) => 13, // Music volume
        (2, 2) => 14, // SFX volume
        (2, 3) => 15, // Audio buffer
        (3, 0) => 16, // Pacing
        (3, 1) => 17, // Frame delay
        (3, 2) => 18, // Stats
        (3, 3) => 19, // UI language
        (3, 4) => 20, // High contrast
        (3, 5) => 25, // Menu opacity
        _ => 0,
    }
}

fn action_for(tab: u32, row: u32, features: u32) -> i32 {
    match (tab, row) {
        (0, 0) => 1, // Continue
        (0, 1) => 2, // Restart level
        (4, 1) if features & FEATURE_EMULATORS != 0 => 20,
        (4, 1) if features & FEATURE_MULTIPLAYER != 0 => 21,
        (4, 2) if features & FEATURE_MULTIPLAYER != 0 => 21,
        _ => {
            let id = option_id(tab, row);
            if (id >= 1 && id <= 20) || id == 24 || id == 25 { 100 + id as i32 } else { 0 }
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
        let old = TAB.load(Ordering::Relaxed);
        let next = if direction == 2 { (old + TAB_COUNT - 1) % TAB_COUNT } else { (old + 1) % TAB_COUNT };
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
             x: i32, y: i32, text: &str, color: (u8, u8, u8, u8), small: bool) {
    if *count >= MAX_COMMANDS { return; }
    let mut command = LvnxRustMenuDrawCommand {
        kind: if small { KIND_TEXT_SMALL } else { KIND_TEXT }, x, y, w: 0, h: if small { 4 } else { 8 },
        r: color.0, g: color.1, b: color.2, a: color.3,
        text: [0; TEXT_CAPACITY],
    };
    let bytes = text.as_bytes();
    let length = min(bytes.len(), TEXT_CAPACITY - 1);
    command.text[..length].copy_from_slice(&bytes[..length]);
    commands[*count] = command;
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
    let tab = TAB.load(Ordering::Relaxed).min(TAB_COUNT - 1);
    let selected = SELECTED.load(Ordering::Relaxed);
    let expanded = EXPANDED.load(Ordering::Acquire);
    let features = FEATURES.load(Ordering::Acquire);
    let english = features & FEATURE_ENGLISH != 0;
    let high_contrast = features & FEATURE_HIGH_CONTRAST != 0;
    let opacity_bits = (features >> FEATURE_OPACITY_SHIFT) & 0xFF;
    let opacity = if opacity_bits == 0 { 80 } else { opacity_bits.min(100) };

    // Barra superior colada no topo, com largura total.
    let tab_x = 0;
    let tab_y = 0;
    let tab_w = width;
    let cell_w = tab_w / TAB_COUNT as i32;

    let panel_w = min(width - 16, 304);
    let panel_x = (width - panel_w) / 2;
    let panel_y = 20;

    let bar_color = scaled_alpha(
        if high_contrast { (0, 0, 0, 250) } else { (9, 25, 43, 245) },
        opacity
    );
    let active_tab_color = scaled_alpha(
        if high_contrast { (245, 245, 245, 255) } else { (28, 82, 111, 245) },
        opacity
    );
    let selected_text_color = (255, 220, 105, 255);
    let normal_text_color = if high_contrast {
        (255, 255, 255, 255)
    } else {
        (218, 229, 237, 255)
    };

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

    for index in 1..TAB_COUNT {
        push_rect(
            &mut commands, &mut count,
            index as i32 * cell_w, tab_y + 4, 1, 10,
            scaled_alpha((91, 126, 151, 210), opacity)
        );
    }

    // Labels com fonte compacta 3x4.
    for index in 0..TAB_COUNT {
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
            if index == tab { active_color } else { normal_text_color },
            true
        );
    }

    if expanded {
        let rows = item_count(tab, features);
        let panel_h = 22 + rows as i32 * 20 + 12;

        let panel_color = scaled_alpha(
            if high_contrast { (0, 0, 0, 250) } else { (8, 18, 32, 220) },
            opacity
        );
        let selected_bg = scaled_alpha(
            if high_contrast { (245, 245, 245, 255) } else { (34, 83, 110, 235) },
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
        let title_width = title.len() as i32 * 12;
        push_text(
            &mut commands, &mut count,
            panel_x + (panel_w - title_width) / 2,
            panel_y + 2,
            title,
            (255, 211, 103, 255),
            false
        );
        push_rect(&mut commands, &mut count, panel_x + 6, panel_y + 18, panel_w - 12, 1, gold);

        for row in 0..rows {
            let y = panel_y + 22 + row as i32 * 20;

            if row == selected {
                push_rect(
                    &mut commands, &mut count,
                    panel_x + 4, y - 2, panel_w - 8, 18,
                    selected_bg
                );
                push_rect(
                    &mut commands, &mut count,
                    panel_x + 4, y - 2, 2, 18,
                    gold
                );
            }

            let color = if row == selected { selected_text_color } else { normal_text_color };
            let mut line = [0u8; TEXT_CAPACITY];
            let id = option_id(tab, row);
            let label = if id != 0 {
                option_text(id, english, &mut line)
            } else {
                static_item_text(tab, row, features)
            };

            push_text(&mut commands, &mut count, panel_x + 8, y, label, color, false);
        }

        let footer = if english {
            "D-PAD MOVE  L/R TAB  R2 SELECT  L2 BACK"
        } else {
            "D-PAD MOVE  L/R ABA  R2 OK  L2 VOLTA"
        };
        push_text(
            &mut commands, &mut count,
            panel_x + 8, panel_y + panel_h - 8, footer,
            (145, 181, 199, 255),
            true
        );
    } else {
        let collapsed = if english { "R2 OPEN  L2 CLOSE" } else { "R2 ABRIR  L2 FECHAR" };
        push_text(&mut commands, &mut count, panel_x + 8, 24, collapsed, normal_text_color, true);
    }
    let copy_count = min(count, min(capacity as usize, MAX_COMMANDS));
    unsafe { ptr::copy_nonoverlapping(commands.as_ptr(), output, copy_count); }
    copy_count as u32
}