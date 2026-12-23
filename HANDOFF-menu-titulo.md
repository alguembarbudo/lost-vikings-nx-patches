# Handoff — tela do menu do título (Lost Vikings NX)

Data: 18/12/2026. Objetivo: substituir o menu nativo do título por uma tela própria 1:1
(logo original + fonte nativa) com os itens `NEW GAME / SETTINGS / QUIT TO DOS`, onde
`SETTINGS` abre o menu de configurações do port.

## Estado do que foi descoberto

- O menu após START é o menu nativo do título, script **1C6**, nível **0x27**. Itens:
  `NEW GAME / PASSWORD / QUIT TO DOS` (visto no Eden e no screenshot DOS 320x240).
- Os textos ficam num blob do seg001 em `exe_static.bin` offset **0xBFF8**:
  `NEW GAME\0PASSWORD\0...`. O `docs2/smd_texts.json` cataloga (índice 255 = PASSWORD),
  mas os `ptr` dele **não** são relativos à tabela `v2_m2c_base + 0x9480` (essa tabela não
  aponta para esses textos).
- A tela de senha é a **`sub_1041c`**, com o gate `v2_pw_gate_1041c` (viking ativo, sem bits
  de transição, edge de ESC, cmd buffer vazio). Ela é o ponto de entrada real, não a
  `op_D2` (password setup).
- O port tem a ponte do menu de título (`v2_ui_request_title_options`,
  `title_options_mode`, retorno por `last_char = 0x7FFE`), mas:
  - `kNativeTitlePresenterAutoOpen = false` (não abre sozinho);
  - o desenho da página nativa está dentro de `#if LVNX_MENU_OVERLAY_PATCH`, desligado
    quando o menu Rust está ativo.
- O rótulo `SETTINGS` **funciona** (patch `title-menu-settings` 1.0.2/1.0.3): substituição
  em memória de `PASSWORD` por `SETTINGS` (mesmos 8 bytes).
- O **redirecionamento não funcionou** em teste: a tela de senha ainda abre. Tentativas:
  retorno na `op_D2` (1.0.1) e branch no gate da `sub_1041c` (1.0.3). O boot trace não
  mostrou linhas `TITLE_MENU:` no run testado, então não se sabe se o código rodou.
- O log do Eden NÃO captura o stderr do jogo. O trace do jogo vai para
  `sdmc:/switch/lost-vikings-nx/boot_trace.txt` (append).

## Arte e layout (1:1, do screenshot DOS 320x240)

- Logo recortada: `%LOCALAPPDATA%\Temp\title-logo.png` (224x56), a partir de
  `md-title.png` (320x240).
- Logo: y 31..86, x 47..270.
- Menu: três linhas em y≈108, 128, 144, começando em x=113.
- Marcador do viking: x 92..110, y 108..123.
- Fonte nativa: glifos 8x8 no DS, acessíveis por `v2_glyph_bytes` (DS:0x687D + idx*72).
- A fonte 5x7 do port está em `v2_ui.cpp` (`FONT[]`, `put_text`).

## Plano da tela própria (não implementado)

1. Embutir a logo (bitmap indexado/RGB) num patch de `v2_ui.cpp`.
2. No presenter, desenhar a logo em (48,31) e os itens em (113,108/128/144).
3. Texto 1:1: reimplementar no presenter o renderizador de glifos 8x8 do jogo
   (precisa de acesso ao DS/sombra e à tabela de glifos).
4. Input: assumir o menu via `v2_ui_handle_pad`, mantendo o script nativo parado em
   `last_char = 0x7FFF`; A confirma:
   - `NEW GAME` → injetar RETURN no VM;
   - `SETTINGS` → abrir a página de opções;
   - `QUIT TO DOS` → `need_quit`.
5. Empacotar no patch do título (nova versão), mantendo a 1.0.3 como fallback.

## Ambiente e comandos

- Origem unificada: `%LOCALAPPDATA%\LostVikingsNXBuilder\source-package-menu-overlay-base-20261217-103757-675`
  (manifesto `9FDA289176AD3A88BF0335D16C7DE40E0B518DDED2DCEA68EF1052095C567FE8`).
- Catálogo: `C:\Users\dias\lost-vikings-nx-patches` (`registry.json`, `patches/*`).
- Pasta do Builder: `%LOCALAPPDATA%\LostVikingsNXBuilder\patches` (manter sempre as
  versões mais recentes dos patches ativos).
- Build: `make -j4 -f Makefile.switch NOGENCODE=1 switch-nogen` com
  `DEVKITPRO=/opt/devkitpro` (MSYS2: `C:\devkitPro\msys2\usr\bin\bash.exe`).
- Build de diagnóstico com dump dos frames do título:
  `%LOCALAPPDATA%\Temp\lvnx-mp-build` (código de dump em `v2_smooth.cpp`, não empacotado),
  grava `title_NN.ppm` / `title_hud_NN.ppm` em `sdmc:/switch/lost-vikings-nx/`.
- NRO de diagnóstico mais recente: SHA-256 `744B617B…645E41`.

## Versões atuais no catálogo

- `rust-topbar-menu` 1.7.0 (menu Rust, legibilidade, STATS, opacidade, SUBPIXEL, áudio 1024)
- `local-multiplayer` 1.1.0 (co-op 2-3 local, hot-join, split 2P)
- `title-menu-settings` 1.0.3 (SETTINGS no menu do título)
- `sameboy-default-gb-silent` 1.1.0 (variante private)

## Lições e restrições

- Cada patch precisa ser **independente**: a 1.0.2 foi gerada da árvore combinada e
  falhava sozinha. Gerar sempre a partir da origem-base pura.
- O Builder tem `MAX_LCS_CELLS = 50_000_000`: dois patches que tocam `v2_vm.cpp`
  (~24.600 linhas) não combinam até esse limite ser elevado (tarefa em outra janela).
- Não modificar o checkout original, a origem-base nem os patches já publicados;
  trabalho sempre em cópias em `%LOCALAPPDATA%\Temp`.

## Continuação 18/12 (mesma data, sessão nova) — interceptação resolvida: `title-menu-settings` 1.1.0

### Correções de fatos descobertos

- **O menu do título é o nível `0x26`**, não `0x27`. A sequência do attract é
  `0x27` (logo Interplay, ~60 quadros) → `0x28` (cartão sem imagem visível) →
  `0x26` (logo Lost Vikings + itens NEW GAME / SETTINGS / QUIT TO DOS + marcador do
  viking). `v2_ui_service` trata `0x27` como "native title", mas é o logo.
- **O cursor do menu nativo fica em `DS:0x794`** como Y de sprite em 8.8:
  `0x8C00` NEW GAME, `0x9C00` SETTINGS, `0xAC00` QUIT TO DOS. Antes do primeiro
  RETURN (foco) vale `0x0000`; UP/DOWN só movem depois do foco.
- Os itens são desenhados nas linhas `0x0E/0x10/0x12` do grid 40x22 em
  `DS:0x956C`; a página de senha apaga as linhas `0x0E` e `0x12`.
- O RETURN chega por **dois canais independentes**: a tabela de scancodes →
  `[28C]` (INT9, drenada no frame begin por `v2_mirror_int9_char`) e o bit
  `0x8000` de `input_keys`/edges em `v2_read_input_12352_iter`.
- **Por que a 1.0.3 falhou**: o gate `v2_pw_gate_1041c` exige edge de ESC e
  `active_vk_sel != 0`; no menu do título `sel=0` e o A/RETURN não gera ESC edge.
  O gate nunca dispara ali, então nem o intercept da 1.0.1 (op_D2) nem o da
  1.0.3 (gate) podiam rodar. O nível checado (`0x27`) também era o errado.

### Solução implementada (patch `title-menu-settings` 1.1.0)

Tudo em `src/sdl/v2_vm.cpp`, sob `#if LVNX_RUST_MENU_PATCH`:

1. `v2_title_settings_focused()`: nível `0x26` + `DS:0x794 == 0x9C00` + linhas
   `0x0E/0x12` não vazias em `DS:0x956C + row*40 + 0x0E`.
2. Em `v2_mirror_int9_char`: se o scan é RETURN (`0x1C`) e SETTINGS está
   focado, abre o menu do port (`v2_ui_menu_open=true` +
   `lvnx_rust_menu_set_open(1)`) e **não** escreve `[28C]`.
3. Em `v2_read_input_12352_iter`: na borda do bit `0x8000` com SETTINGS focado,
   limpa o bit e abre o menu; enquanto o menu do port está aberto no título,
   zera o word de input do script.
4. Relabel PASSWORD→SETTINGS mantido (busca por conteúdo em `v2_m2c_base`,
   agora em `0x26` ou `0x27`).

O script nativo fica parado no menu; fechar o menu do port (L2/CONTINUE)
devolve o controle. NEW GAME e QUIT TO DOS seguem 100% nativos.

### Validação

- Build host headless (mingw-w64 + SDL2 do MSYS2, `WIN=1 HEADLESS=1
  RELEASE=1 NOGENCODE=1`): reproduz o título, o menu e a página de senha;
  com o patch, SETTINGS abre o menu do port e a página não abre; NEW GAME vai
  para o nível `0x2B`; QUIT TO DOS mantém o fluxo nativo; sem travamento com a
  tecla segurada.
- NRO Switch (`make -j4 -f Makefile.switch NOGENCODE=1 switch-nogen`):
  **PASS**, 8.893.229 bytes,
  SHA-256 `e553dba672faf2031435cc6dbb310d1690b3d4bda7a90c8dd214be96d45f0163`
  (combinado com `rust-topbar-menu` 1.7.0).
- Compilação standalone de `v2_vm.cpp` (sem `LVNX_RUST_MENU_PATCH`): PASS.
- ZIP: `lost-vikings-title-menu-settings-1.1.0-20261218.zip`,
  SHA-256 `ECD90D1EF7D70B2171AC5CFE81F9A4E55910AE54288E18DD9475EE978507A2CA`,
  370.944 bytes; também em `%LOCALAPPDATA%\LostVikingsNXBuilder\patches\title-menu-settings-1.1.0.zip`.
- `patches.json` do Builder agora habilita 1.1.0 (o zip 1.0.3 continua na pasta
  como fallback). Ainda **sem teste de runtime** no Switch/Eden.

### Ambiente de teste host (novo, útil para repetir)

- Cópia em `%LOCALAPPDATA%\Temp\lvnx-host` (origem + rust-menu 1.7.0 +
  title-menu-settings + stub C do menu Rust em `src/sdl/lvnx_rust_menu_stub.cpp`).
- Build: MSYS2 `C:\devkitPro\msys2\usr\bin\bash.exe`, com
  `PATH=/mingw64/bin:$PATH`, `PKG_CONFIG_PATH=/mingw64/lib/pkgconfig`,
  `SDL='-I/mingw64/include/SDL2 -L/mingw64/lib -lSDL2 -mconsole'` e
  `make -j12 WIN=1 HEADLESS=1 RELEASE=1 NOGENCODE=1`.
- Rodar: `PATH=/mingw64/bin:$PATH ./vikings_headless_nogen.exe
  --replay-input=tests/replays/<x>.inp --max-frames=N --dump-dir=./dump`.
  Precisa de `SDL2.dll` **e** `SDL3.dll` (sdl2-compat) e `libwinpthread-1.dll`.
- Replays úteis (criados): foco em f150, DOWN em f170, RETURN em f200.
  Dumps de frame em PPM (`title_<nivel>_<n>.ppm`) via v2_smooth.cpp de
  diagnóstico (só na cópia de trabalho).

### Lições

- `v2_ui_game_paused` **não** pode ser usado para congelar o script: o loop de
  pausa em `v2_ui_service` não tem saída por max-frames → run headless trava.
  Suprimir input é o caminho seguro.
- O `[28C]` é drenado no frame begin; a condição de interceptação precisa ler o
  shadow DS naquele momento (mesma thread do jogo).
- O Y do marcador é 8.8 (`0x9C00`), não `0x009C` — ler como palavra little-endian
  no offset certo engana.
- A atração auto-avança (~60 quadros no logo, ~220 no menu) até o primeiro
  RETURN focar o menu; depois disso o menu espera para sempre.

## Continuação 19/12 — layout de título com a fonte original

### O que mudou

- O usuário testou no Eden: a interceptação funciona, mas abria o menu genérico
  do jogo (barra de abas + painel) por cima do título. O pedido: "tela preta com
  a logo The Lost Vikings acima e as opções abaixo, como no menu principal",
  usando a fonte original do jogo.
- `rust-topbar-menu` **1.8.0**: novo `FEATURE_TITLE` (bit 16 do word de
  features). Quando ligado, o `lib.rs` desenha o layout de título: sem barra
  superior nem painel, retângulo preto de y=88 para baixo (a logo nativa fica
  acima), fileira de abas em y=92 com sublinhado na ativa, itens em
  x=112/y=112+12·linha, rodapé em y=altura-12. A aba JOGO no modo título tem
  só as 6 opções (sem CONTINUAR/REINICIAR FASE), `B`/L2 fecha em um toque.
- **Fonte nativa**: `src/sdl/lvnx_native_font.h`, gerada por
  `generator/gen_native_font.py` a partir do chunk 2 do DATA.DAT (a página que
  o jogo descomprime em `DS:0x687D`). O `v2_ui.cpp` desenha o texto do modo
  título com ela (`put_text_native`), em vez da fonte 5x7.
- `title-menu-settings` **1.1.1**: ao abrir, grava
  `v2_ui_title_options_opened=true` (símbolo já existente no `v2_ui.h`); o
  `rust-topbar-menu` 1.8.0 lê o flag para ligar o `FEATURE_TITLE` e limpa-o ao
  fechar. Sem o 1.8.0 o flag não tem efeito (menu normal, como na 1.1.0).
- **Revisão 1.8.1 + 1.1.2** (depois do teste no Eden): o layout ficou preso e
  apareceu sobre uma fase. Agora ele é decidido por `v2_ui_title_screen_active`
  (nível `0x26`), e a `1.1.2` marca `native_title` para `0x26` (o menu de
  verdade; `0x27` é o logo Interplay) em vez de usar o flag. O cabeçalho virou
  `< ABA >` (só a aba aberta, setas indicam L/R) e a lista é centralizada na
  tela pela linha mais longa (x = (320 − largura)·½, marcador `>` à esquerda).

### Como a fonte foi extraída (receita reproduzível)

1. Build host com `V2_FONT_DUMP=1`: no frame escolhido o código preenche o grid
   40x22 (`DS:0x956C`) com os códigos `0x20..0x7F`, chama `v2_draw_ui` (forçando
   `v2_vm_in_frame`) e grava `v2_render_buf` cru (320x200).
2. Cada célula 8x8 do dump é o glifo do código correspondente. Valores = índices
   de paleta no menu do título: 0 vazio, 1 sombra (preto), 2 corpo (branco,
   `F8F8F8`), 3 fundo (preto).
3. O gerador definitivo (`gen_native_font.py <DATA.DAT> <out.h>`) faz o mesmo
   por decodificação do chunk 2 (LZSS próprio do jogo + mapeamento do
   `v2_draw_ui`) e reproduz o header byte a byte.

### Validação

- Host headless (mingw/SDL2): o screenshot do overlay (`V2_UI_SHOT`, só na
  cópia de trabalho) mostra logo preservada, abas e lista na fonte 8x8.
- NRO Switch (`rust-topbar-menu` 1.8.1 + `title-menu-settings` 1.1.2): PASS,
  **8.917.805 bytes**, SHA-256
  `468e5f515dbe975528be2781591d3e2dd721f609c9385dc88a4244153186333c`.
- Replays de regressão no host: SETTINGS abre o menu; NEW GAME vai ao nível
  `0x2B`; QUIT TO DOS segue nativo; tecla segurada não reabre; sem travas.
- Ainda **sem teste de runtime** no Switch/Eden com a 1.8.1.

### Detalhes de ambiente

- Para ver o overlay no host headless foi preciso um dump em `render_v2.cpp`
  (o `updateDraw_v2`, que chama `v2_ui_draw`, é compilado fora no HEADLESS) e
  `V2_UI_SHOT` (já existente no caminho de janela).
- `put_text_native` usa a paleta do título: corpo `F8F8F8`, sombra preta e
  fundo preto (índices 1/2/3 amostrados em runtime).
- Os zips atuais: `rust-topbar-menu` 1.8.1 (`3592183B…C24661D0`) e
  `title-menu-settings` 1.1.2 (`943360D2…E873E51B`); o Builder está com
  `patches.json` apontando para 1.8.1 + 1.1.2.

## Revisão final 19/12 (cursor e navegação)

- **Cursor**: as três cabeças de viking originais (Erik, Baleog, Olaf) foram
  extraídas dos retratos do HUD (`dump_hud` do nível 0, 24x22 cada) e viraram
  `src/sdl/lvnx_title_marker.h`. A cabeça mostrada é a do jogador que está
  usando o menu (`v2_coop_pad_player_index` do pad que gerou o evento), piscando
  como no jogo.
- **Cabeçalho** `< ABA >` (só a aba aberta; setas indicam L/R) e lista
  centralizada pelo item mais largo, linhas a cada 16 px, sem rodapé.
- **Esquerda/direita** alteram a opção selecionada (com direção: `adjust_option`
  agora recebe `dir`) quando ela é ajustável; para itens só clicáveis ou
  estáticos, continuam trocando de aba.
- **O layout usa o nível real**: `native_title` agora é `0x26` ou `0x27` e o
  `rust-topbar-menu` gateia pelo `v2_ui_title_screen_active`. Uma tentativa
  anterior com o flag `v2_ui_title_options_opened` ficou presa e desenhou o
  layout sobre uma fase (visto no Eden).
- **NRO final** (1.8.1 + 1.1.2): 8.921.901 bytes, SHA-256
  `2fe9f9df095a51d640bd19657cf992efac62cf47bc26a559e2d426edabef7ba1`.
  Zips: rust 1.8.1 `3592183B…C24661D0`, title 1.1.2 `943360D2…E873E51B`.

## Cursor MOUSE do inventário (mesma revisão)

- Nova opção **CURSOR INVENTARIO < ORIGINAL | MOUSE >** (aba SISTEMA, id 26,
  `v2_options.inventory_mouse`).
- No modo MOUSE o analógico direito move um ponteiro livre no build do
  presenter; a seleção nativa persegue o ponteiro empurrando as MESMAS bordas
  de navegação do d-pad (`v2_ui_inventory_nav_edges`), uma por tick. Com o
  analógico parado o ponteiro fica sobre a seleção (não arrasta sozinho).
- O ponteiro é desenhado com a cabeça do viking (`put_viking_head`) e a
  posição do slot selecionado é publicada pelo jogo em `v2_run_inventory_frame`
  (`v2_ui_inventory_cursor_update`, tabela `DS:0x8562`: 12 slots 16x16,
  2x2 por viking; y = 176 + linha do HUD).
- A opção exige `rust-topbar-menu` 1.8.1+ (o símbolo vem do `v2_ui.cpp`) e o
  `title-menu-settings` 1.1.2+ (a publicação). Standalone do title continua
  compilando porque tudo fica sob `LVNX_RUST_MENU_PATCH`.
- Validado no host: a opção aparece na aba SISTEMA, o ponteiro é desenhado no
  HUD quando o inventário abre (`ui_inv.png`). A perseguição em si depende do
  analógico, que o replay headless não injeta — teste de runtime pendente.

- **SUBPIXEL**: o id 21 ficava fora da faixa de ações do menu no `lib.rs`
  (`id >= 1 && id <= 20`), então A/R2 não faziam nada nele. Corrigido em 1.8.1.
  Além disso o valor explícito do cfg agora sobrevive ao boot no Switch (o
  padrão do console continua NO) e, no título, A também confirma (além de R2).
- **Cursores finais**: só a cabeça (sem mão/espada), 18x18 no título e o
  ponteiro do inventário em metade (9x9), em `lvnx_title_marker.h`.

- **Esquema de controles do menu (final)**: esquerda/direita trocam de aba;
  L2/R2 alteram a opção destacada (R2 clica quando não é ajustável); A clica;
  B volta. O SUBPIXEL só não mudava porque o id 21 estava fora da faixa de
  ações do menu no `lib.rs`.

## Split 2P (23/12)

- Corrigido no caminho do presenter:
  - a segunda view é composta **sem a sobrescrita de tiles da página** (a página
    só cobre a câmera do 1P; o tilemap do DS é a fonte correta além dela);
  - a câmera do 2P é usada como fallback quando o snapshot anterior não tem
    câmera válida (antes caía na viewport do 1P);
  - o culling da lista de sprites (`v2_strip_record`) é desligado com o split
    ativo (antes descartava tudo a mais de 64 px da janela do 1P);
  - o HUD do split foi dimensionado por `V2_FB_MAX_W` (era 320x64 fixo e
    estourava a memória com TELA AMPLA 16:9, views de 426 px, travando o jogo).
- **Aberto**:
  - a câmera do 2P ainda depende de `g_coop.p[1].cam_valid`, que o port só
    levanta quando o 2P se mexe; parado, a view volta para a câmera do 1P;
  - ao morrer, a seleção do viking ativo pode cair no mesmo viking do 2P
    (o dono não é considerado), deixando o 1P sem controle até trocar o viking
    do 2P. Ponto de partida: `v2_viking_death_scan_12e2d` e
    `v2_pause_switch_viking` sem filtro de posse (`v2_coop_free`).
