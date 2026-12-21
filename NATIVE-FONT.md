# Fonte 8x8 nativa do jogo - estado e convenção

Documento técnico gerado a partir de `PROMPT-fonte-nativa.md`. Registra as
decisões e as verificações reais; não substitui teste de runtime no Switch/Eden.

## De onde vem

- Página da fonte: **chunk 2 do `DATA.DAT`**, descomprimido para `DS:0x687D`
  (`v2_read_chunk(2, s + 0x687D, 0x10000 - 0x687D, s)`).
- A página real tem **5759 bytes** (LZSS de ring 4 KiB, tamanho de 16 bits).
  Os glifos que não cabem na página ficam a zero - exatamente o que o jogo vê.
- Cada glifo: 72 bytes (8 strips de 1 byte de máscara + 8 de dados), mapeamento
  de `v2_draw_ui`. Valores de paleta no menu do título: 0 vazio, 1 sombra,
  2 corpo, 3 fundo.

## Gerador e header

- Gerador: `patches/rust-topbar-menu/1.8.1/generator/gen_native_font.py`.
- Header: `patches/rust-topbar-menu/1.8.1/files/src/sdl/lvnx_native_font.h`
  (`kNativeFont[0x60][16]`, 2 bits por pixel, bits baixos primeiro).

## Verificações executadas em 19/12/2026

- Geração determinística: duas execuções sobre o `DATA.DAT` oficial produzem o
  mesmo SHA-256 (`2EB60990...3A2DF6`).
- O header versionado no 1.8.0 bate byte a byte com a geração atual
  (nenhum drift entre o header publicado e o `DATA.DAT`).
- Cobertura efetiva: ASCII imprimível de `0x20` a `0x6F` (maiúsculas, dígitos e
  pontuação comum). `0x70`-`0x7E` vêm vazios porque caem fora da página.
  **A fonte não tem minúsculas** - textos consumidores devem ser exibidos em
  maiúsculas.

## Convenção de distribuição

- **Não** criar um patch separado só com a fonte: o Builder não tem dependência
  entre patches e um patch isolado sem consumidor não compila nada útil.
- Cada patch que usa a fonte embute `src/sdl/lvnx_native_font.h` com os
  **mesmos bytes**. O merge do Builder aceita `add` idêntico vindo de vários
  patches, então qualquer combinação funciona e cada patch continua aplicável
  sozinho à origem-base pura.
- O header deve ser sempre regenerado pelo gerador (nunca editado à mão) para
  garantir bytes idênticos entre patches.

## Pendente

- Compilar/validar um NRO Switch quando um patch consumidor novo for publicado.
- Teste de runtime no Eden/Switch.
