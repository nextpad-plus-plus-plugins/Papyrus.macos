# Papyrus.macos — test packages

## Offline harness (already run by the porting fork — 23/23 ALL PASS)

`probe/test_lexer.cpp` — minimal IDocument over a string; real keyword lists
from resources/Papyrus.xml; asserts style runs (keyword/type/flow/operator,
comments incl. `{doc}` and `;/ /;`, strings with escaped quotes, negative +
hex numbers, property definition AND use, function definition AND call) and
fold structure (Function/If headers, ElseIf fold-middle header, depths).
Build line in its header.

## In-app probe (orchestrator only)

1. Install the plugin: `cmake --install build` — installs
   `plugins/Papyrus/Papyrus.dylib`, `plugins/Papyrus/resources/Papyrus.xml`
   AND `plugins/Config/Papyrus.xml` (the host REFUSES an external-lexer
   plugin whose Config XML is missing at load).
2. Install `probe/PapProbe.dylib` (prebuilt universal) to
   `plugins/PapProbe/PapProbe.dylib`.
3. `mkdir -p /tmp/claude-502/cs-probe`. Launch the app WITH A KEEPER TAB
   (`open -a "Nextpad++" <some file>`) so the probe's FILE_CLOSE can't
   trigger exit-on-close-last-tab before the done marker is written.
4. Wait for `/tmp/claude-502/cs-probe/pap-probe-done` (~8 s after READY),
   read `/tmp/claude-502/cs-probe/pap-probe.log`.

Self-driving (DOOPENs its own .psc fixture; no AX driver needed).

### Expected PASS list (9)

- DOOPEN pap-test.psc
- 'ScriptName' styled Keyword (4)
- {...} styled CommentDoc (11)
- ; line styled Comment (9)
- property name styled Property (14)
- function name styled Function (16)
- string styled String (13)
- 'If' styled FlowControl (2)
- Function line is a fold header

RESULT: ALL PASS

Cleanup: remove `plugins/PapProbe/`, `/tmp/claude-502/cs-probe/pap-*`.
If you want a pristine state, also remove `plugins/Config/Papyrus.xml`
(regenerated from the plugin's resources/ on next launch) — but leave it if
the user already edited styles.

Worth a manual glance in the visual pass: Style Configurator → Papyrus
Script shows all 17 styles; folding margin works on Function/If/Event;
`.psc` files claim the lexer ahead of "Normal text".
