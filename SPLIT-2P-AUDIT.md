# Split 2P - auditoria do pipeline (passo 1)

Objetivo do marco: **provar que as duas views são geradas independentemente e que
o presenter consome os dados certos**, sem duplicar o avanço da simulação.

## Onde cada coisa acontece

**Thread do jogo (simulação + desenho nativo)**
- `v2_vm_run` / fases em `v2_vm.cpp`: atualiza entidades, animações, timers, RNG
  e estado do jogo (a SIMULAÇÃO).
- O desenho nativo escreve em paralelo:
  - `v2_vga[65536*4]`: página VGA (tiles, sprites, UI) da viewport ATIVA;
  - page lists (`v2_page_lists*` em `v2_render_funcs.cpp`): registros por célula;
  - `v2_frame_draws` / `v2_frame_strip` (draw list): sprites com posição de MUNDO;
  - plano de glifos `DS:0x956C` (texto/HUD).
- `v2_swap_render_buf()` publica a página mostrada; `v2_smooth_capture()` tira o
  snapshot (`Snap`) com DS, câmera, page lists, draw list e glifos.

**Presenter (só leitura gráfica)**
- `compose_snapshot(C, P, t, interp, local, ...)` em `v2_smooth.cpp`:
  - `compose_map` chama `v2_draw_tiles(0)`, `v2_draw_list(C.draws, ...)`,
    `v2_draw_flagged_tiles(0)`, `v2_draw_ui(0)`, tudo em modo presenter
    (`v2_tls_presenter = true`), escrevendo apenas nos buffers passados.
- Nada nesse caminho altera DS do jogo, RNG, timers ou entidades: é geração de
  imagem a partir do snapshot. (É a garantia que o plano exige para a segunda
  passada não divergir a simulação.)

## O que já é por view

| dado | estado |
|---|---|
| câmera | por view (`cam_x[local]`, com fallback para a última conhecida) |
| tiles de fundo | por view: a view 2 compõe **sem** o override da página (`s_compose_no_ovr`), lendo o tilemap do DS |
| sprites | draw list é mundial (x/y de mundo); culling da janela do 1P desligado no split |
| posição dos comandos | interpolada pela câmera de cada view (`pcam`) |

## O que ainda é compartilhado (a origem do "1P sobre o 2P")

| dado | problema |
|---|---|
| plano de texto / HUD | a lista de glifos é a do 1P; a view 2 a repinta por cima (ou fica sem HUD ao pulá-la) |
| banda do HUD | `out->hud = s_split_hud[0]` - só a do 1P é apresentada |
| override da página | a view 1 usa a página do 1P para os tiles: itens/dinâmicos do mapa ficam os do 1P |

## Primeiro corte arquitetural proposto (mínimo)

1. **Plano de texto por view**: em `compose_map`, para a view 2, em vez de pular
   `v2_draw_ui(0)` ou repetir o do 1P, desenhar a partir de uma cópia do plano de
   glifos feita no snapshot **por view**. O texto do HUD é o mesmo para os dois
   jogadores (os três retratos aparecem nos dois), então a cópia é barata: uma
   segunda lista de células no `Snap`.
2. **Banda de HUD por view**: guardar `s_split_hud[0]` e `[1]` no snapshot e
   apresentar a do view correspondente (o presenter já desenha a banda por
   viewport).
3. **Override por view**: manter o override desligado na view 2 (feito) e
   documentar que tiles dinâmicos só entram quando houver página por view.

## Prova do marco

- `SPLITHASH` (já no build): mesmo frame, câmera do 2P deslocada em 100 px →
  `h0` idêntico, `h1` diferente. Isso prova que a geração da view 2 é
  independente da 1 e reage à câmera dela.
- Próximo: com as duas listas de texto, `h1` deve mudar também quando o HUD do
  2P mudar (ex.: trocar o viking ativo) sem alterar `h0`.

## Não fazer agora

- Não separar a simulação em duas passadas: a segunda passada deve ser só de
  imagem (o presenter já é).
- Não refatorar page lists antes de o texto por view estar provado.
