# Definitive Engine requests

## Semantic text from an indexed game (resolved)

`portable/client/text.cpp` uses `def::SceneText` in the pinned engine. The client supplies glyph IDs, the Unicode label and a reveal boundary in UTF-8 bytes beside the classic picture.

## Byte payload storage

`portable/client/storage.cpp` imports and replaces two legacy 270-byte payloads through `def::read_text_file` and `def::write_text_file_atomic`. Both calls are binary-safe on desktop. The client creates the parent directory and works with byte arrays at its session boundary. A byte-oriented storage API would describe that use directly. Packing related payloads into a transaction would allow both records to survive an interrupted save together while preserving individual legacy imports.

## MSVC build warning and touch header include order (resolved)

The pinned engine handles UTF-8 filesystem paths through the C++20 constructor and avoids the Windows `far` macro in the touch stick renderer. The original patch against `1c9f4b4` remains in `docs/patches/definitive-engine-msvc.patch`.

## Android game window insets (resolved)

The shared activity kept the status bar's padding after import on Android 8.1. Engine revision `8b8cc38` fixes the activity. The Ancient Empires APK uses that activity and has no separate fullscreen shim.

## Desktop folder selection

`portable/client/startup.cpp` uses SDL's folder picker and pumps SDL events until its callback completes. Candidate order and DAT admission belong to the game. A second game that needs the same desktop picker can share the callback and cancellation handling through the engine.

## Test pack image budget

The shared test exporter can generate a 4× pack that the loader rejects if the catalog exceeds the decoded image budget. Empires now stores one image per bitmap and carries opaque or transparent coverage at each use. A budget diagnostic during export would help clients with larger catalogs.
