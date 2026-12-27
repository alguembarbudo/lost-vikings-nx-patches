# Catálogo de patches — Lost Vikings NX

Este repositório mantém fontes, manifestos, versões, hashes e histórico dos patches do port.

Os arquivos ZIP são artefatos de distribuição. Seus hashes e metadados são registrados no catálogo; os ZIPs locais não são automaticamente publicados pelo Git.

## Patches registrados

### Menu Rust — top bar

- ID: `rust-topbar-menu`
- Versão: `1.1.0`
- Projeto: `alguembarbudo/lost-vikings-nx`
- Variante: `unified`
- Base SHA-256: `9FDA289176AD3A88BF0335D16C7DE40E0B518DDED2DCEA68EF1052095C567FE8`
- ZIP local: `lost-vikings-rust-topbar-1.1.0-20261218-085156.zip`
- ZIP SHA-256: `15E703206EE666D920ED13BCDA4EBA58DBA4A26F5B6264C395BE122D8FA8BA0B`

Inclui as abas Jogo, Vídeo, Áudio, Sistema e Patches. Co-op e depuração ficam para uma etapa posterior.

O gerador PowerShell v7.2 original permanece preservado em `generator/`.

**Limitação importante:** a biblioteca Rust é compilada em diretório temporário pelo gerador, mas não é incluída no ZIP. `Makefile.switch` não é modificado. A integração/linkagem no NRO ainda precisa ser comprovada. O overlay C antigo é desativado por macro, não removido.

### Menu Rust 1.8.1 (atual) — layout de título com a fonte original

- ID: `rust-topbar-menu`
- Versão: `1.8.1`
- ZIP anterior: `lost-vikings-rust-topbar-1.8.1-20261219.zip`
- Estado do ZIP: regeneração pendente; o SHA antigo não corresponde ao manifesto v2 com `base_sha256`.

Quando o menu é aberto no menu do título, ele desenha o layout de título: a logo original continua sendo desenhada pelo jogo, o fundo fica preto abaixo dela, o cabeçalho mostra só a aba aberta como `< JOGO >` (L/R troca) e as opções aparecem embaixo com a fonte 8x8 original do jogo (`src/sdl/lvnx_native_font.h`, gerada do chunk 2 do DATA.DAT por `generator/gen_native_font.py`). O cursor é a cabeça do viking original, com três variantes (Erik, Baleog e Olaf em `src/sdl/lvnx_title_marker.h`): a cabeça mostrada é a do jogador que está usando o menu. Esquerda/direita alteram a opção selecionada quando ela é ajustável (itens só clicáveis continuam trocando de aba). A aba JOGO no modo título mostra só as 6 opções (sem CONTINUAR/REINICIAR FASE) e B/L2 fecha em um toque. O layout é decidido por `v2_ui_title_screen_active` (nível 0x26 do título), então não aparece sobre uma fase. Traz também a opção `CURSOR INVENTARIO < ORIGINAL | MOUSE >` (aba SISTEMA): no modo MOUSE o analógico direito move um ponteiro livre no inventário, desenhado com a cabeça do viking, e a seleção do jogo persegue o ponteiro. Sem o `title-menu-settings` o menu é idêntico à 1.7.0. Compilada e linkada com `title-menu-settings` 1.1.2 (NRO `60699315…021EA35`, 8.921.901 bytes).

### Menu Rust 1.8.0 — primeiro layout de título

- ID: `rust-topbar-menu`
- Versão: `1.8.0`
- ZIP local: `lost-vikings-rust-topbar-1.8.0-20261219.zip`
- ZIP SHA-256: `BEADA0042009435485F91571F5C21C68C36D7294018C81BFA9375A6AD5577578`

Primeiro layout de título (tela preta abaixo da logo, fileira com as 5 abas e lista na fonte 8x8 nativa), ativado pelo flag `v2_ui_title_options_opened`. Testado no Eden: o layout podia ficar preso e aparecer sobre uma fase; substituído pela 1.8.1.

### Menu Rust 1.7.0 — buffer de áudio 1024 no Switch

- ID: `rust-topbar-menu`
- Versão: `1.7.0`
- ZIP local: `lost-vikings-rust-topbar-1.7.0-20261218.zip`
- ZIP SHA-256: `4A957E2C03536265B2D3F1701FE49BEE2589F0F7991307B32449C2F992CCE0D8`

Eleva o buffer de áudio padrão do Switch de 512 para 1024 frames (o 512 sofria underrun no hardware); o menu continua oferecendo 256/512/1024, aplicado no próximo start. Só `src/sdl/v2_ui.h` mudou em relação à 1.6.0. Compilada e linkada junto do `local-multiplayer` 1.1.0 (NRO `602AB2F5…1342BA`).

### Menu Rust 1.6.0 — contraste, nitidez e STATS

- ID: `rust-topbar-menu`
- Versão: `1.6.0`
- ZIP local: `lost-vikings-rust-topbar-1.6.0-20261218.zip`
- ZIP SHA-256: `5B55FF4CDC4E9D697C3D4C37F8B2435BAF9A2A4BC8181010CF0BCCC93AB00E4D`

Texto de volta a 1x (a 1.5.0 em 2x ficou grande demais), com fonte 5x7 completa e sombra preta de 1 px. O overlay de UI é amostrado em nearest mesmo com filtro linear no jogo. O painel ficou mais opaco e o STATS voltou a aparecer (o desenho foi movido do trecho nativo excluído para o caminho sempre compilado). SUBPIXEL mostra o estado e alterna. Compilada e linkada junto do `local-multiplayer` 1.1.0 (NRO `04B8C55F…B8666`).

### Menu Rust 1.5.0 — texto 2x no painel

- ID: `rust-topbar-menu`
- Versão: `1.5.0`
- ZIP local: `lost-vikings-rust-topbar-1.5.0-20261218.zip`
- ZIP SHA-256: `231602D7AF09E2B22F47CD3F34721811E061BD8C084BFC26D9A2146A7F823F81`

Itens e título do painel em 2x (10x14), com 20 px por linha; abas, rodapé e dicas seguem em 1x. O texto 2x sobrevive ao upscale bilinear/fracionário do presenter. Compilada e linkada junto do `local-multiplayer` 1.1.0 (NRO `C4458182…E865D`).

### Menu Rust 1.4.0 — legibilidade do texto

- ID: `rust-topbar-menu`
- Versão: `1.4.0`
- ZIP local: `lost-vikings-rust-topbar-1.4.0-20261218.zip`
- ZIP SHA-256: `79F0595AB5C34097B491AEBE7E3A4A16DE105ADCF72FDFA2F0C9F00FD634DF32`

O `put_text_compact` deixou de reduzir a fonte 5x7 para 3x4 (o downsampling apagava traços e deixava o texto quase ilegível). O layout do menu foi ajustado para 6 px de avanço e 7 px de altura. Compilada e linkada junto do `local-multiplayer` 1.1.0 (NRO `925B4233…C1BD`).

### Menu Rust 1.3.0 — correção da opacidade

- ID: `rust-topbar-menu`
- Versão: `1.3.0`
- ZIP local: `lost-vikings-rust-topbar-1.3.0-20261218.zip`
- ZIP SHA-256: `682AB07BA638AD7D2D1B3CF3D44051784D49BDB30673ADB39D9DFB82F2B491D7`

Derivada do payload 1.2.0: apenas `src/sdl/v2_ui.cpp` mudou. No caminho flat de render o alpha dos retângulos agora é composto em software sobre o frame do jogo (antes o pixel era sobrescrito e a opacidade não aparecia). Compilada e linkada junto do `local-multiplayer` 1.1.0 (NRO `B8CA786A…023F`); o merge dos dois payloads reproduz byte a byte os arquivos compilados.

### SameBoy default.gb sem aviso

- ID: `sameboy-default-gb-silent`
- Versão: `1.1.0`
- Projeto: `alguembarbudo/lost-vikings-nx`
- Variante: `private`
- Base SHA-256: `B30ADA62CC243D542B08A02D2362580867D1A1FABCEA6E364C0FF4EA9632F8E5`
- ZIP local: `easteregg.zip`
- ZIP SHA-256: `373105E79854F48AE4EBEEBBD505F8D3B6A9D607C9BB14FC5939DF1A41BB153B`

Carrega somente `default.gb`, sem fallback Mario/toast e sem exigir o sentinel nativo de título.

Requer as capacidades `sameboy` e `mgba`.

### Multiplayer local 1.2.0 — co-op 2-3 jogadores + hot-join

- ID: `local-multiplayer`
- Versão: `1.2.0`
- Projeto: `alguembarbudo/lost-vikings-nx`
- Variante: `unified`
- Base port commit: `578ed08fb031e0ed34d59c8b2d770f51abd7f4e0`
- Base de `src/sdl/v2_ui.cpp`: `398F0F0B0667158D8302AC474B9E837E9EA982668C18099AB5C0A414BE09B12D`
- ZIP: regeneração pendente pelo script `New-LostVikingsNXPatchZips.ps1`.

Co-op local 2-3 jogadores com hot-join, split-screen de 2 jogadores e contagem ajustável durante a partida. O payload 1.2.0 foi validado em build host e NRO Switch junto do Menu Rust 1.8.1 e SETTINGS 1.1.2; oito conflitos foram resolvidos manualmente no merge integrado (sete em `v2_ui.cpp`, um em `v2_ui.h`). Runtime em Switch/Eden permanece pendente.

### Menu do título — SETTINGS abre o menu do port

- ID: `title-menu-settings`
- Versão: `1.1.2`
- Projeto: `alguembarbudo/lost-vikings-nx`
- Variante: `unified`
- Base SHA-256: `9FDA289176AD3A88BF0335D16C7DE40E0B518DDED2DCEA68EF1052095C567FE8`
- ZIP anterior: `lost-vikings-title-menu-settings-1.1.2-20261219.zip`
- Estado do ZIP: regeneração pendente; o SHA antigo não corresponde ao manifesto v2 com `base_sha256`.

Renomeia `PASSWORD` para `SETTINGS` no menu nativo do título (em memória, mesmos 8 bytes) e redireciona a seleção de `SETTINGS` para o menu do port em vez da página de senha. A interceptação é no ponto real: o menu do título é o nível `0x26`, com o cursor em `DS:0x794` (Y 8.8: `0x8C00`/`0x9C00`/`0xAC00`) e os itens nas linhas `0x0E/0x10/0x12` do grid em `DS:0x956C`. O `RETURN` sobre `SETTINGS` é retirado dos dois canais (`[28C]` e bit `0x8000`) e o menu abre; enquanto aberto, o script nativo não recebe input. A 1.1.2 marca o nível `0x26` como "tela do título" (`native_title`), o que liga o layout de título do `rust-topbar-menu` 1.8.1, e publica a posição do slot selecionado do inventário (para o cursor MOUSE). Validado no build host headless e no NRO Switch (`7B6F2F02…B15FC67D1`, 8.921.901 bytes, combinado com o menu Rust 1.8.1). A 1.0.3 fica como fallback. Runtime no Switch/Eden pendente.

Porta o co-op local 2-3 jogadores para a origem unificada e adiciona hot-join de controles: o controle entra como jogador depois do primeiro input real e recebe o primeiro viking vivo e livre; ao desconectar, o jogador é liberado e a contagem reduz. A 1.1.0 inclui split-screen de 2 jogadores (vertical/horizontal/AUTO) e permite ajustar a contagem de jogadores pelo menu durante o jogo. Requer a capacidade `local_coop_players_3`.

NRO construído e linkado localmente (`make -j8 -f Makefile.switch NOGENCODE=1 switch-nogen`, SHA-256 `C94DBF88006F4B4401849AEE31D514F03ACE55CC6EBAE880C8B7A5419B19AA6D`). Merge com o payload do menu Rust 1.2.0 validado (0 conflitos). Runtime no Switch/Eden pendente.

A 1.0.0 (`3E203FE1…EA4F660`) foi compilada com sucesso junto do menu Rust 1.2.0 no Builder e é substituída pela 1.1.0.

## Compatibilidade

Os patches de distribuição atuais usam a variante `unified` do projeto `alguembarbudo/lost-vikings-nx`.

### Contrato dos manifestos

- **Schema v1:** mantém a regra legada de igualdade exata do SHA-256 de `source-manifest.json`.
- **Schema v2:** registra `base_port_commit` e um `base_sha256` para cada operação `replace`. O Builder compara o commit quando a origem o declara; quando o commit não está disponível, compara os hashes dos arquivos que serão substituídos. Uma operação `add` só é válida quando o destino ainda não existe.
- `base_source_manifest_sha256` permanece como metadado de proveniência no schema v2, mas não substitui as pré-condições por arquivo.

**Distribuição:** a atualização dos manifestos v2 ainda não atualiza automaticamente os ZIPs locais. Os registros atuais estão marcados com `archive.refresh_required: true` e `payload_manifest_verified: false`. Não importe os ZIPs antigos com o Builder que implementa as novas pré-condições; regenere-os a partir dos payloads e manifestos desta branch e atualize o SHA-256/tamanho do arquivo final.

Com PowerShell 7 na raiz deste repositório, regenere e valide os três ZIPs:

```powershell
pwsh -File .\New-LostVikingsNXPatchZips.ps1 -OutputDirectory .\dist -UpdateCatalog
```

O script confere o SHA-256 de cada payload contra `patch-manifest.json`, empacota somente o manifesto e a pasta `files/`, reabre os ZIPs para validar o conteúdo e, com `-UpdateCatalog`, atualiza o SHA-256, tamanho e estado de verificação em cada `patch.json`.

### Combinação dos patches atuais

Os três pacotes atuais foram preparados sobre a mesma família de origem-base. O catálogo registra a seguinte pré-condição para `src/sdl/v2_ui.cpp` nos patches Multiplayer 1.2.0 e Menu Rust 1.8.1:

`398F0F0B0667158D8302AC474B9E837E9EA982668C18099AB5C0A414BE09B12D`.

A origem enviada para diagnóstico nesta rodada contém outro conteúdo para esse arquivo:

`2632B4DDA46F7EDED3AD03675437AF4A5EE95D3F038655C935B59A603C2CCFAD`.

Por isso, Multiplayer 1.2.0 e Menu Rust 1.8.1 não podem ser aplicados a essa origem até que `v2_ui.cpp` seja rebased e os respectivos payloads sejam reconstruídos. O Builder deve mostrar o conflito, não ignorá-lo.

O patch SETTINGS 1.1.2 substitui `src/sdl/v2_vm.cpp`, cujo hash-base corresponde ao arquivo da origem enviada. A combinação com os demais patches continua sujeita à verificação de sobreposição feita pelo Builder.

Mesmo quando os arquivos-base coincidem, patches que alteram o mesmo arquivo só podem ser combinados se as edições puderem ser mescladas sem sobreposição. Conflitos devem ser resolvidos no payload integrado e registrados no catálogo.

## Convenções

- Uma pasta por `patch_id` e uma subpasta por versão.
- Preservar geradores e manifestos originais.
- Registrar SHA-256 dos arquivos e da origem-base.
- Distinguir compilação de componentes, linkagem do NRO e teste em runtime.
- Não declarar validação em hardware/emulador sem evidência.
- Não fazer commit ou push automaticamente.
