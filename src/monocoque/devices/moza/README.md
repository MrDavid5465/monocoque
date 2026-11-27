# Moza module

Moza hardware support for monocoque, ported from
[AZOM](https://github.com/giantorth/AZOM), the Moza plugin for SimHub by
giantorth. The protocol knowledge here is AZOM's work: its captures, its
reverse engineering and its protocol docs. This module re-expresses it in C for
monocoque. AZOM is GPL-3.0, like monocoque.

Ported from AZOM commit
[`71985a0f`](https://github.com/giantorth/AZOM/tree/71985a0f4eb7e551d665df2e2676997b6b2f8eca).

## Layout

The folders and file names mirror AZOM's, so a change upstream can be found and
carried over file for file. AZOM `Protocol/MozaFoo.cs` becomes
`protocol/moza_foo.c`, and `Devices/Bar/Baz.cs` becomes `devices/bar/baz.c`.

| monocoque | AZOM source | AZOM reference doc |
|-----------|-------------|--------------------|
| `protocol/moza_protocol.c` | `Protocol/MozaProtocol.cs` | `docs/protocol/wire/frame-format.md`, `checksum.md` |
| `protocol/moza_pedal_haptics_protocol.c` | `Protocol/MozaPedalHapticsProtocol.cs` | `docs/protocol/devices/pedal-haptics.md` |
| `devices/wheel_model_info.c` | `Devices/WheelModelInfo.cs` (LED columns of `KnownModels`) | `docs/protocol/identity/known-wheel-models.md` |
| `devices/led/moza_led_device_manager.c` | `Devices/Led/MozaLedDeviceManager.cs` (frame building only) | `docs/protocol/leds/color-commands.md`, `wheel-groups-0x3F-0x40.md`, `docs/protocol/heartbeat.md` |

The code ported so far only builds frames. It does no I/O, so every frame can
be checked against AZOM's captured bytes without hardware. The tests in
`tests/devices/moza/` use the vectors from AZOM's
`tools/pedal-haptics-frame-check` and the captures its docs cite.

## Porting more

- Keep AZOM's names: enum members, constants and function names follow the C#
  ones in snake case, so the two can be read side by side.
- Keep its comments about why something is done when they matter on the wire
  (the 8-byte bitmask, no padding in colour chunks, the 0x7E stuffing).
- Add the file to the table above and to `devices/CMakeLists.txt`, and put a
  test next to the others with the bytes AZOM's docs or tools give.
