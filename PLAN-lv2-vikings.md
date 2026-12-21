# Plano — vikings do Lost Vikings 2 no port NX

Pedido: dois patches.
1. **Fang e Scorch jogáveis** (o lobo e o dragão do LV2).
2. **Novas skins dos vikings antigos** (Erik, Baleog e Olaf com os visuais do LV2).

Status: **projeto**, não um patch de uma rodada. Este documento fecha o escopo e a
ordem de execução para uma sessão dedicada.

## O que já existe no port

- Motor do LV1 rodando por cima dos dados originais (`DATA.DAT`): níveis,
  templates 0x1C1..0x1C6, anim VM, sub-scripts, sprite banks, HUD.
- Arte do LV2 **parcial**: `src/sdl/lv2_sprite_preview_data.h` traz Fang e
  Scorch como 9 linhas de animação 32x32 RGBA4444 (contagens em
  `LV2_FANG_COUNTS` / `LV2_SCORCH_COUNTS`), usadas só na tela de preview do
  menu (ABOUT → LV2 PREVIEW, `draw_lv2_preview_sprite` em `v2_ui.cpp`).
- HUD com retratos dos 3 vikings e o menu do título/menus do port.
- Co-op local por patch (`local-multiplayer`), com posse de viking por jogador.

## O que falta (bloqueadores)

- **Arte completa do LV2**: as 9 linhas de preview não cobrem andar, pular,
  atacar, morrer etc. É preciso um importador dos bancos de sprite do LV2.
- **Fonte da arte**: a versão DOS usa modelos pré-renderizados 3D (os sprites
  extraídos dos `.LVL` são renders) - o usuário prefere a arte 2D do **SNES**.
  Há a ROM SNES em `C:\Users\dias\Downloads\Lost Vikings II, The (U) [!].smc`
  (LoROM, 1 MB, título "The Lost Vikings II") e sheets prontos no Spriters
  Resource (Erik 345x653, Fang, Scorch, Olaf, Baleog; o site bloqueia download
  automático com 403 - baixar pelo navegador e deixar os PNGs numa pasta).
  Preferir a ROM SNES (extração local com o tooling SNES que o port já tem do
  trabalho de SNES DE) e usar os sheets só como referência de layout.

  **Progresso SNES (20/12):** a ROM é LoROM de 1 MB (header em 0x7FC0). A
  varredura por gráficos 4bpp não comprimidos não achou bancos de sprite
  limpos (só janelas ruidosas) → os gráficos do LV2 SNES também estão
  comprimidos ou em formato próprio. O port já tem tooling SNES em
  `tools/assets/`: `snes2pc.py`, `integrate_snes.py`, `parallax_snes.py` e
  `snes_stand/` (scripts Lua de probe em BizHawk). O BizHawk não está
  instalado nesta máquina; o próximo passo é instalá-lo (ou outro emulador
  SNES com Lua) e rodar um probe que despeje VRAM/CGRAM na tela de escolha de
  personagem, onde os 5 vikings aparecem.

  **Progresso SNES (21/12):** o Mesen 2.1.1 foi baixado, mas o sandbox de Lua
  dele não expõe `io` (confirmado por código de saída), então não dá para
  despejar arquivos. O BizHawk 2.11.1 (Lua completo) funcionou: o probe
  `lv2_snes_probe.lua` (no catálogo) roda a ROM e grava VRAM 64 KB, CGRAM,
  OAM e screenshots a cada 300 frames. O screenshot do frame 1800 mostra a
  tela de título com os 5 personagens em 2D (Erik, Baleog, Olaf, Fang e
  Scorch). Falta mapear tiles do VRAM → tilemaps/OAM para isolar cada
  personagem (a decodificação crua de tiles já é possível; o casamento com a
  tela ainda não fecha por causa das paletas por scanline/HDMA).
- **Dados do LV2**: encontrados em `C:\Users\dias\Downloads\LV2iso\`:
  `LOSTV.EXE` (DOS) e `LOSTV95.EXE` (Win95), `DOS\*.LVL` e `WIN95\*.LVL`
  (um por fase, ~2,3 MB), `SOUND\*.SLV`, `MUSIC\*.SON`, `FMV\*.VB`,
  `SPEECH\*.WAV` e o demo `SFADEMO\DATA.DAT`.
  Primeiro teste feito: os 184.320 bytes dos bancos Fang/Scorch do preview
  (90 frames 32x32 RGBA4444) **não aparecem crus** nos `.LVL` nem nos `.EXE`
  → os sprites estão comprimidos/empacotados e o M0 exige engenharia reversa
  do formato (procurar tabelas de offsets e descompressores no `LOSTV.EXE`,
  que é o alvo mais fácil por ser DOS/16-bit).
- **Lógica de habilidades**: Fang (correr, saltar alto, morder) e Scorch (voar,
  cuspir fogo) não têm código no LV1. Fazer isso "de verdade" = portar do LV2
  os scripts/handlers equivalentes, ou reimplementar sobre a API do VM do port.
- **Animações do LV2**: formato diferente do LV1; precisa disassembler/mapear.

## Arquitetura do port que a implementação toca

| Área | Onde |
|---|---|
| Sprites dos personagens | `v2_render_funcs.cpp` (`v2_draw_sprites_impl`), tabela de sprites em DS |
| Retratos/HUD | `v2_vm.cpp` (`v2_vga_portrait_11aa4`, `v2_portrait_sync_11b0b`) |
| Seleção/troca de viking | `v2_vm.cpp` (`v2_viking_cycle_12e79`, `v2_viking_select`) |
| Co-op/posse | `v2_coop.cpp` + `v2_ui.cpp` (menus) |
| Menu do título/cursores | `rust-topbar-menu` 1.8.1 (`lvnx_title_marker.h`) |
| Preview LV2 existente | `v2_ui.cpp` (`draw_lv2_preview_sprite`) |

## Marcos

- **M0 — Assets.** Localizar o jogo LV2 na máquina (feito:
  `C:\Users\dias\Downloads\LV2iso\`). Escrever `tools/lv2_extract.py` para ler
  os bancos de sprite/animação do LV2 e gravar frames como RGBA. O primeiro
  teste mostrou que os dados não estão crus nos arquivos, então começar pelo
  `LOSTV.EXE` (DOS, 16-bit): achar a tabela de arquivos `.LVL`, o descompressor
  e o diretório de sprites. Validar contra o preview já existente (Fang/Scorch
  linha 0 deve bater com `lv2_sprite_preview_data.h`, 90 frames de 2048 bytes).

  **Progresso (20/12):** o `.LVL` começa com o magic `DATA` e os sprites estão
  em registros com tag `TRPS` (= `SPRT` como u32 little-endian):
  `[u32 "TRPS"][u32 largura][u32 altura][largura*altura bytes]`, 1 byte por
  pixel (índice de paleta), **sem compressão**. O `T1.LVL` tem 2.274 registros
  (tiles 8x8 até frames de personagem 33x32). O extrator inicial funciona e
  gera PGM por registro (`lv2_extract.py` no catálogo).
  Teste de paleta por correlação: os 147 frames do preview de Fang/Scorch
  (RGBA4444) **não** casam por máscara com nenhum registro 32x32 dos `.LVL`
  DOS - o preview veio de outra fonte/edição ou foi processado. Restam como
  caminhos: achar as paletas dentro do `LOSTV.EXE`/`.LVL` (blocos de 768 bytes
  de valores 6-bit) e validar por plausibilidade de cor nos personagens, ou
  re-extrair o preview a partir dos assets originais do LV2.
- **M1 — Skins dos antigos.** Mapear cada estado de animação do LV1
  (parado/andar/pular/atacar/dano/morte) para uma sequência do LV2 e desenhar
  a frame do LV2 no lugar das sub-sprites do objeto do viking. Primeiro patch
  testável: mesmo gameplay, visual novo. Chave de opção `SKIN VIKINGS < ORIGINAL
  | LV2 >`.
- **M2 — Fang/Scorch como skins jogáveis.** Reaproveitar o M1: escolher a skin
  Fang no lugar do Erik (mesmas habilidades) e Scorch no lugar do Olaf, como
  primeiro passo jogável de verdade.
- **M3 — Habilidades próprias.** Reimplementar as do LV2 no VM do port
  (Fang: morder, corrida, salto alto; Scorch: voo, sopro de fogo), com spawn,
  colisão e animações próprios. É o marco mais caro.
- **M4 — Seleção e co-op.** Tela de escolha por jogador com os 5 personagens,
  HUD e regras de posse.
- **M5 — Balanceamento e canons.** Verificar transições, salvar/carregar,
  gravação/replay e o canônico dos níveis.

## Validação

- Build host headless (mingw + SDL2) para iterar e ver frames
  (`V2_UI_SHOT`, `V2_DUMP_AT_FRAME`).
- NRO Switch com `make -j4 -f Makefile.switch NOGENCODE=1 switch-nogen`.
- Runtime no Eden/Switch.
- Canons de replay para garantir que o gameplay original não regride.

## Riscos

- Sem os assets do LV2, M1+ não começa.
- O formato de animação do LV2 pode exigir engenharia reversa longa.
- Habilidades novas interagem com o script dos níveis do LV1 (portas,
  placas de pressão, IA) — mudanças de estado do personagem podem quebrar
  sequências scriptadas; validar com os replays canônicos.
- Teto de merge do Builder (`MAX_LCS_CELLS`) ao combinar patches que tocam
  `v2_vm.cpp`.

## Próximo passo sugerido

Confirmar onde estão os arquivos do LV2 e começar o M0 (importador). O M1 (skins)
é o primeiro patch entregável; o M2 dá o "jogável" inicial sem tocar em
habilidades.

## Progresso 21/12 (sheets do SNES)

- O usuário baixou as sheets do Spriters Resource do LV2 SNES em
  `C:\Users\dias\Downloads`: Erik, Baleog, Olaf, Fang, Scorch, Tomator,
  Enemies, HUD, Common Animations, Backgrounds, Continue Screen, Level Objects
  and Hazards, NPCs, Tilesets e todos os níveis.
- `lv2_slice_sheets.py` (catálogo) fatia as sheets em frames por componente
  conectado sobre a cor de fundo: Erik 137, Baleog 138, Olaf 135, Fang 136,
  Scorch 125 frames, com as caixas salvas em `*_boxes.txt`.
- Cabeças extraídas para o header `lvnx_title_marker.h` do `rust-topbar-menu`:
  Erik/Baleog/Olaf dos retratos do HUD e Fang/Scorch das sheets (reduzidos à
  metade). Opção nova `CURSOR VIKING < AUTO | ERIK | BALEOG | OLAF | FANG |
  SCORCH >` (aba SISTEMA, id 27): AUTO segue o jogador que navega; os demais
  fixam a cabeça no cursor do título e no ponteiro do inventário.
- Os frames das sheets ainda não são transparentes nem agrupados por animação:
  antes das skins é preciso keyar o fundo e montar o mapa estado→frames.

## Progresso 21/12 (ROM SNES, BG)

- O BizHawk 2.11.1 funciona para despejar VRAM/CGRAM/OAM/screenshot via Lua
  (`lv2_snes_probe.lua`). A camada OBJ do título tem só ~3,5 mil pixels: os 5
  personagens são **arte de BG**.
- Casamento por partição de cor (independente de paleta): 373 de 896 células 8x8
  casam exatamente com tiles da VRAM, provando o modelo 4bpp.
- Busca do tilemap de BG: votação (base 0x800-alinhada + deslocamento) ainda não
  trava (máximo 9 votos de 373). Causa provável: a mesma partição casa com
  vários tiles e eu escolhia o primeiro; o certo é resolver consistência com
  todos os candidatos por célula.
- Captura dos registradores da PPU: `memory.registerwrite` não existe no
  BizHawk 2.11; `event.onmemorywrite`/`event.on_bus_write` instalam sem erro
  mas não reportam nenhuma escrita do core bsnes; `savestate.regions()` também
  não existe. Alternativa restante: parsear o save state do core.
- Também explorado: os arquivos `.sprite` da Blizzard Arcade Collection são
  RIFF com atlases LZ4 (4 blocos IMG, 1195x92 / 490x1080 / 491x1080) - a
  codificação de pixel (índices nos canais) ainda não foi decodificada.

