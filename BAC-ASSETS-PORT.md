# Plano - assets da Blizzard Arcade Collection no port NX

Instalação: `E:\Games\Blizzard Arcade Collection` (cliente + `assets/`).
Objetivo: trazer para o port o que a collection gerou (bordas/molduras, fontes,
shaders, arte do museu, minimapa, idiomas, ROMs) sem quebrar o jogo original.

## Inventário (22/12)

| ext | arquivos | bytes | uso no port |
|---|---|---|---|
| .mpg | 21 | 2,33 GB | FMVs - candidato a "vídeos" no menu SOBRE |
| .png | 1324 | 634 MB | arte (museu, minimapa, níveis do RnR) |
| .jpg | 105 | 534 MB | arte do museu (capas, manuais, anúncios) |
| .rpl | 6 | 317 MB | replays - fora do escopo |
| .pie | 1 | 199 MB | música da collection - fora do escopo |
| .sprite | 9 | 94 MB | **atlases de UI/bordas/retratos** |
| .font | 13 | 43 MB | **fontes da UI** |
| .waves | 3 | 42 MB | áudio da UI |
| .ogg | 2 | 15 MB | áudio |
| .bin | 11 | 12 MB | ROMs SNES/Sega (LV, LV2, DE, Blackthorne, RnR, RPM) |
| .strings | 1 | 1,9 MB | **traduções** (já usadas nos bancos de idioma) |
| .shader | 6 | 161 KB | **shaders GLSL (CRT/efeitos)** |
| .sfc | 1 | 1 MB | ROM SNES |
| .json | 4 | 177 KB | tabelas de texto por jogo |
| .xbd / .state / .srt | - | - | legendas/estados |

## Classes e caminho no port

1. **ROMs (`.bin`, `.sfc`)** - já localizadas (`assets/roms/SNES/LostVikings.bin`,
   `LostVikings2.bin`, `LostVikingsDE.bin`, Genesis, 32X). Servem para extração
   de arte/dados do LV2 (ver `PLAN-lv2-vikings.md`).

2. **Strings/traduções (`.strings`)** - já em uso: `tools/assets/bac_strings.py`
   alimenta os bancos de idioma (`LVLB`) via `build_locale.py` (12 idiomas).

3. **Atlases de UI (`.sprite`)** - extraídos com `bac_sprite_extract.py`
   (RIFF → IMG → LZ4; 97 imagens, dimensões no manifest).
   - `ui.sprite`: 13 imagens, incluindo 1920x1080 e três 2048x2048 - é onde
     ficam bordas/moldura da "TV" da collection.
   - **Pendente**: a codificação de pixel (4 bytes/pixel, canais com índices
     pequenos; provavelmente índice de paleta + alpha). Sem decodificar, não
     dá para desenhar.

4. **Fontes (`.font`)** - 13 arquivos (header-medium/large, pixel, notosans,
   NorSteMik). Formato proprietário; precisa de RE (comparar com o header
   nativo 8x8 já usado no menu do título, ou com o Unifont do port).

5. **Shaders (`.shader`)** - 6 arquivos GLSL (efeitos CRT/scanline provavelmente).
   O port usa SDL2 (sem pipeline GLSL próprio); só faria sentido como efeito
   pós-processamento software ou via shader do renderer - projeto separado.

6. **Museu (`.jpg`/`.png`)** - 595 arquivos de arte: capas, manuais, anúncios,
   artes dos personagens. O port tem a página SOBRE; daria uma galeria nova
   (ler o JPG/PNG e desenhar no framebuffer - o port já compila xbrz/hqx mas não
   tem decoder de JPEG; PNG pode ser decodificado com o miniz/xxx embutido).

7. **Minimapa (`minimap.sprite`)** - 1 atlas 2048x128 extraído; mesma pendência
   de codificação.

8. **Texturas (`.png`)** - `lcd_mask.png`, `monitor_aperture_mask.png`:
   máscaras para o efeito de CRT/TV.

## Marcos

- **M0 (feito)**: ROMs localizadas; atlases `.sprite` extraídos com ferramenta
  no catálogo (`bac_sprite_extract.py`); strings já integradas aos idiomas.
- **M1 (feito)**: a codificação dos atlases de arte é **RGBA direto** (4 bytes por
  pixel). Renderizados em `%LOCALAPPDATA%\Temp\lvnx-bac\sprites\png`:
  - `ui_10/11/12` (2048x2048): capas dos jogos, logos (Blizzard, Lost Vikings 2, RPM Racing...).
  - `ui_1/2` (1418x930): moldura/máscara de tela (o bezel em branco com o quadrilátero escuro).
  - `ui_5/6` (1920x1080): gradiente pontilhado/textura de fundo.
  - `ui_0`: cor sólida (referência); `minimap_0`: minimapa 2048x128.
  - Os atlases do `lost_vikings_2.sprite` (DOS) carregam dados indexados, não arte,
    e seguem sem uso.
- **M2 (próximo)**: identificar a borda final da "TV" da collection e integrá-la
  na opção BORDA do port (hoje PRETA/BRILHO), escalando para 320x240.
- **M3 (em andamento)**: as `.font` também são RIFF `FONT`: chunk `chrs`
  (cabeçalho de 20 bytes `[u32 0x4000 códigos][u32 0][u32 0x1022 glifos]
  [u32 célula w=12][u32 célula h=10]`) + `LIST IMGS` com o atlas LZ4/RGBA
  (branco sobre alpha).
  O `chrs` fecha exatamente: 20 + 131.072 (cmap: 16.384 códigos × 8 bytes) +
  82.600 (4.130 glifos × 20 bytes) = 213.692 bytes.
  Tabela de glifos decodificada (20 B):
  `[u32 id][u16 atlas_x][u16 atlas_y][u16 largura][u16 altura][i16 dx][i16 dy][u16 avanço][u16]`.
  O `pixel.font` rendeu um atlas 1024x512 com milhares de glifos (latim,
  cirílico, CJK...).
  **Descoberta**: renderizando os glifos a partir de (atlas_x, atlas_y) eles
  aparecem na ordem dos códigos ASCII e, mais que isso, o índice do glifo É o
  code point Unicode para toda a faixa coberta (0..4129: ASCII, Latin-1 com
  acentos, grego, cirílico, ...; verificado até 0xFF). O cmap de 16.384 x 8
  bytes serve só para os códigos acima dessa faixa (CJK etc.).
  **Falta**: a semântica do cmap - ele é esparso (6.740 entradas não nulas) com
  valores empacotados (ex.: `0xD243800A`, `0x19F88011`) que parecem uma tabela
  de hash (chave/valor com bit de flag no valor). Sem o hash exato (no
  `client.exe`) os glifos CJK do atlas não são alcançáveis por código.
- **M4**: galeria do museu no menu SOBRE (precisa decoder de JPG; começar
  pelos PNGs).
- **M5**: shaders/CRT - avaliar se faz sentido no renderizador SDL2.

## Restrições

- Usar cópias em `%LOCALAPPDATA%\Temp\lvnx-bac`; nada de modificar a instalação.
- Cada patch continua independente e aplicável à origem-base.
- Testar em Eden/Switch antes de declarar pronto.
