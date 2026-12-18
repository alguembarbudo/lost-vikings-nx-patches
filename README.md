# Catálogo de patches — Lost Vikings NX

Este repositório mantém fontes, manifests, versões e histórico dos patches do port. O ZIP importável é um artefato gerado; não substitui os fontes versionados.

## Patch: Menu Rust (top-bar)

- ID: `rust-topbar-menu`
- Versão do payload: `1.1.0`
- Versão do gerador recebido: `v7.2`
- Projeto-alvo: `alguembarbudo/lost-vikings-nx`
- Variante: `unified`
- Manifesto-base SHA-256: `9FDA289176AD3A88BF0335D16C7DE40E0B518DDED2DCEA68EF1052095C567FE8`

### Conteúdo armazenado nesta versão

`generator/New-LostVikingsNXRustMenuPatch-v7.2.ps1` é o arquivo original recebido, preservado sem alterações. `patch.json` registra identidade, compatibilidade, hashes conhecidos e limitações verificadas no script.

**Importante:** o arquivo recebido é o gerador PowerShell, não o ZIP gerado por ele. O script declara que gera um payload com seis arquivos, compila a `staticlib` Rust em diretório temporário e valida a saída, mas não inclui `liblvnx_rust_menu.a` no ZIP e não altera `Makefile.switch`. Portanto, a integração/linkagem da biblioteca no NRO continua pendente de comprovação. O overlay C antigo é desativado por macro, não removido. Nenhuma compilação completa do NRO ou validação no Eden é afirmada aqui.

Consulte `patch.json` antes de tentar aplicar. Não aplique em uma origem cujo manifesto e arquivos-base não correspondam aos hashes registrados.

## Convenções

- Uma pasta por `patch_id` e uma subpasta por versão do payload.
- Preservar geradores e fontes originais; não substituir por ZIP opaco.
- Registrar SHA-256 de arquivos e origem-base.
- Distinguir compilação de componentes, linkagem do NRO e teste em hardware/emulador.
- Não marcar um patch como validado em runtime sem evidência de teste.
