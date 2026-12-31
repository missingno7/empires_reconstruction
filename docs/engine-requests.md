# Definitive Engine requests

## Semantic text from an indexed game

`portable/client/text.cpp` converts classic glyph bytes to one UTF-8 label and emits a `def::UiDraw` draw command. `portable/client/text.hpp` carries the role, original font and revealed UTF-8 byte count beside it. The indexed image carries the classic glyph pixels.

Add a semantic text publication type for clients that already draw their original font. It should carry UTF-8 text, a revealed boundary, role, logical position, bounds and ink. A consumer should be able to read those runs without drawing a second layer over the game. A pair of classic glyphs can form one key label, such as Enter. Use a boundary in the converted string so the original glyph offset never splits a UTF-8 character.

## Byte payload storage

`portable/client/storage.cpp` imports and replaces two legacy 270-byte payloads through `def::read_text_file` and `def::write_text_file_atomic`. Both calls are binary-safe on desktop. The client creates the parent directory and works with byte arrays at its session boundary. A byte-oriented storage API would describe that use directly. Packing related payloads into a transaction would allow both records to survive an interrupted save together while preserving individual legacy imports.

## Pinned MSVC build warning

The client pulls in `src/pack.cpp` through `def::engine`. The pinned engine's call to `std::filesystem::u8path` emits C4996 with MSVC in C++20 mode. Use the `std::filesystem::path` constructor for UTF-8 code units when updating the engine.

`docs/patches/definitive-engine-msvc.patch` fixes the C4996 warning and the Windows macro clash below. It applies to `1c9f4b4`.

## Touch header include order

`portable/client/main.cpp` includes `sdl_touch_metrics.hpp` after `touch_stick_draw.hpp`. The metrics header pulls in the Windows `far` macro, which collides with a local variable in the stick renderer when the headers are included in the other order. Rename that local in `touch_stick_draw.hpp` so the two engine helpers can be included together in either order.
