# Papyrus (macOS)

macOS port of the **Papyrus Plugin for Notepad++** by Tschilkroete and
blu3mania (GPL-3, https://github.com/blu3mania/npp-papyrus) for Nextpad++:
syntax highlighting, folding and property recognition for **Papyrus
Script** (`.psc`), the scripting language of Bethesda's Creation Engine
games (Skyrim, Fallout 4, …), as a real external lexer.

Requires **Nextpad++ 1.1.5 or newer** (external-lexer support is
host-driven; there is no degraded mode on older versions).

## What's in the port

- The ILexer ports verbatim: case-insensitive tokenizer (wide-char aware),
  keyword/type/flow-control/operator classification from the config XML's
  keyword classes, `;` comments, `;/ … /;` multi-line comments, `{ … }`
  doc comments, strings with escape handling, decimal/negative/hex
  numbers, function-name detection, and per-document property tracking
  (definitions AND uses style as Property, kept in sync across edits via
  SCN_MODIFIED, routed per buffer with NPPN_EXTERNALLEXERBUFFER).
- Folding: Function/If/While/Struct/Property/Group/Event/State blocks,
  with Else/ElseIf as fold-middle headers (the upstream default).
- All 17 styles are editable in Style Configurator → Papyrus Script; the
  keyword lists live in `plugins/Config/Papyrus.xml` (copied from the
  plugin's `resources/` only when missing, so style edits survive).

## Deliberate v1.0.0 scope (lexer subset)

The Windows plugin's headline extras are bound to the Windows-only
Creation Kit toolchain and are **not ported**:

- compiler integration (`PapyrusCompiler.exe`), the error list panel and
  inline error indicators;
- class-name resolution against game import directories — so the Class
  style (15) is never assigned automatically (unknown identifiers stay
  Default), and class-link hotspots don't exist (the host doesn't forward
  hotspot clicks to plugins anyway);
- hover call tips (dwell is a shared fleet resource; the property call-tip
  can return later);
- `.pex` anonymization and the settings dialog (no settings to manage in
  the lexer subset).

## Build

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
cmake --install build
```

The install zip must ship `Config/Papyrus.xml` as a TOP-LEVEL entry beside
the `Papyrus/` folder (Plugins Admin extracts the whole zip into
`plugins/`; the host refuses a lexer plugin whose Config XML is missing).
