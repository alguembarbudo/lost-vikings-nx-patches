# Prompt — disponibilizar a fonte 8x8 original do jogo para uso no Builder

Cole o texto abaixo em uma sessão nova (com o handoff `HANDOFF-menu-titulo.md`
como contexto).

---

## Tarefa: transformar a fonte 8x8 original do jogo em recurso reutilizável

**Contexto.** No trabalho do menu do título, a fonte 8x8 da UI do Lost Vikings
foi extraída do próprio jogo e já é usada pelo layout de título do
`rust-topbar-menu` 1.8.0. Queremos que ela fique disponível de forma
reutilizável para os demais patches/menus do port no Builder.

**Onde a fonte está.**
- A página da fonte é o **chunk 2 do `DATA.DAT`**, que o jogo descomprime em
  `DS:0x687D` (`v2_read_chunk(2, s + 0x687D, 0x10000 - 0x687D, s)` em
  `src/sdl/v2_vm.cpp`).
- Cada glifo tem 72 bytes (8 strips de 1 byte de máscara + 8 de dados); o
  mapeamento de pixels é o do `v2_draw_ui` em `src/sdl/v2_render_funcs.cpp`
  (mask bit `b` → `x = (b & 1) * 4 + plane`, `y = strip_of_half * 4 + (b >> 1)`,
  valor = índice de paleta; no menu do título: 0 vazio, 1 sombra preta,
  2 corpo branco `F8F8F8`, 3 fundo preto).
- Códigos `ch` usam glifo `ch - 0x10` (ASCII `0x20..0x7F` cobre tudo o que a UI
  do port usa; o código de idioma deve ser exibido em maiúsculas porque a fonte
  não tem minúsculas).

**O que já existe (não refazer).**
- Gerador reprodutível: `patches/rust-topbar-menu/1.8.0/generator/gen_native_font.py`
  (decodifica o chunk 2 e emite o header C com 2 bits por pixel).
- Header gerado: `patches/rust-topbar-menu/1.8.0/files/src/sdl/lvnx_native_font.h`
  (`kNativeFont[0x60][16]`).
- Renderizador: `put_text_native` em `v2_ui.cpp` (desenha uma string 8x8 com
  sombra preta e corpo na cor pedida).
- Receita de verificação visual no build host: dump do grid 40x22 com todos os
  códigos + `V2_UI_SHOT` (ver handoff).

**O que fazer.**
1. Decidir a forma de distribuição no catálogo do Builder e registrar no
   `patch.json`/README. Opções:
   - (a) um patch próprio `native-font` (só `src/sdl/lvnx_native_font.h` +
     documentação), que os outros patches declaram como dependência; ou
   - (b) manter o header dentro do `rust-topbar-menu` e expor por uma função
     `lvnx_native_text(...)` no `v2_ui.h`/FFI para outros consumidores.
   Preferir a opção que mantenha cada patch **independente** e aplicável sozinho
   à origem-base pura (manifesto `9FDA2891...`).
2. Garantir cobertura de todos os caracteres usados pela UI do port (ASCII
   imprimível) e documentar o mapeamento de valores (0/1/2/3) e as cores.
3. Validar:
   - geração determinística (rodar o gerador duas vezes → mesmo header);
   - build host headless (receita no handoff) e NRO Switch com o(s) patch(es)
     que usam a fonte;
   - regressão do menu do título (`title-menu-settings` + `rust-topbar-menu`).
4. Atualizar `registry.json`, `README.md`, o handoff e os zips em
   `%LOCALAPPDATA%\LostVikingsNXBuilder\patches` (e `patches.json`).

**Restrições.**
- Trabalhar em cópias em `%LOCALAPPDATA%\Temp`; não modificar a origem-base,
  o checkout original nem patches já publicados (criar versões novas).
- Não declarar runtime validado sem teste no Switch/Eden.
- Se dois patches passarem a tocar o mesmo arquivo grande, lembrar do
  `MAX_LCS_CELLS` do Builder.

**Critério de aceite.** Um patch (ou API) reutilizável que qualquer menu do
port possa consumir para desenhar texto na fonte 8x8 original, com gerador,
header, documentação, versões novas no catálogo e NRO Switch compilado.
