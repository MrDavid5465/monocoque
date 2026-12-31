# Moza module

Moza hardware support for monocoque, ported from
[AZOM](https://github.com/giantorth/AZOM), the Moza plugin for SimHub by
giantorth. The protocol knowledge here is AZOM's work: its captures, its
reverse engineering and its protocol docs. This module re-expresses it in C for
monocoque. AZOM is GPL-3.0, like monocoque.

Ported from AZOM commit
[`71985a0f`](https://github.com/giantorth/AZOM/tree/71985a0f4eb7e551d665df2e2676997b6b2f8eca).

## Devices

Two serial devices are built on the module. Use the `/dev/serial/by-id/` path,
because the `ttyACM` number changes with plug order.

### Wheel LEDs: `MozaWheel`

The RPM strip works as shift lights through the base's port. The first LED
lights at 75 % of max rpm, all of them by 95 %, and they flash from 98 %.
Optionally, two button backlights act as ABS and TC lights. They flash while the
wheels lock under braking (ABS) or spin under throttle (TC). Monocoque works this
out from wheel slip, because simapi has no "ABS active" or "TC active" signal.

```
{
    device    = "Serial";
    type      = "Wheel";
    subtype   = "MozaWheel";
    devpath   = "/dev/serial/by-id/usb-Gudsen_MOZA_R12_Base_XXXXXXXX-if00";
    // model  = "CS V2.1";  // optional: read from the wheel when left out
    absbutton = 1;          // optional: button LED number from 1, 0 = none
    tcbutton  = 2;
    gauge     = "fuel";     // optional: fuel level while the shift lights are dark
}
```

With neither `absbutton` nor `tcbutton` set, the button backlights are left
alone and keep the colours Pit House stored. With one set, every button is lit
white and the indicators turn amber (ABS) or blue (TC) while active.

With `gauge = "fuel"` the strip fills in blue with the fuel level whenever the
shift lights are dark. It needs a sim that gives simapi both `fuel` and
`fuelcapacity`; with others the strip stays dark.

`MozaNew` stays as it was. `MozaWheel` differs from it on the wire in two ways:
it sends the 8-byte active+window bitmask (the 2-byte form leaves a CS V2.1's
first LED stuck lit), and it doubles a `0x7E` checksum.

### S12 pedal vibration: `MozaS12`

The S12 on its own USB port. Each entry is one effect on one pedal, configured
like any other monocoque haptic effect (`effect`, `tyre`, `threshold`,
`frequency`, `frequencyMax`, `amplitude`, `amplitudeMax`, `modulation`,
`duration`). `amplitude` is a percentage of the motor's full strength, and
`frequency` is in Hz (the unit takes 10 to 100 Hz).

```
{
    device    = "Serial";
    type      = "Haptic";
    subtype   = "MozaS12";
    devpath   = "/dev/serial/by-id/usb-Gudsen_..._S12_...-if00";
    pedal     = "brake";   // throttle, brake or clutch
    effect    = "ABS";
    tyre      = "ALL";
    threshold = 0.1;
    frequency = 50;
    amplitude = 40;
}
```

Each effect drives its own one of the pedal's nine firmware slots, so several
effects on one pedal play at once: ABS (1), TYRELOCK (2), TYRESLIP (7),
ENGINE (4, frequency follows rpm), GEAR (6, one burst of `duration` per shift)
and SUSPENSION (3). An active effect is re-sent every 100 ms and stopped with an
explicit disable, as AZOM does.

`effect = "BitePoint"` (slot 5) makes the clutch bite: the pedal buzzes while it
travels through a zone around the bite point, strongest at its centre, and gives
a short pulse when it is pushed straight through. It reads the pedal itself, so
it works in every sim:

```
    pedal         = "clutch";
    effect        = "BitePoint";
    frequency     = 40;
    amplitude     = 30;
    input         = "/dev/input/by-id/usb-..._T-Pedals_...-event-joystick";
    inputaxis     = 5;      // ABS_ code, as shown by evtest
    inputreleased = 1023;   // axis value with the pedal up
    inputpressed  = 0;      // and fully down
    bitepoint     = 30;     // percent of travel
    bitewidth     = 10;     // size of the zone, percent of travel
```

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
| `protocol/moza_response_parser.c` | `Protocol/MozaResponseParser.cs` (frame extraction) | `docs/protocol/wire/checksum.md` |
| `devices/pedal_haptics/pedal_haptics_effect_scheduler.c` | `Devices/PedalHaptics/PedalHapticsEffectScheduler.cs` (per-slot rules) | `docs/protocol/devices/pedal-haptics.md` |

The monocoque drivers that use the module sit beside the other Moza drivers,
in `../serial/moza_wheel.c` and `../serial/moza_s12.c`. They hold what is
monocoque's own rather than AZOM's: the shift-light thresholds, which effect goes
to which slot, and the config.

The module itself does no I/O, so every frame can be checked against AZOM's
captured bytes without hardware. The tests in
`tests/devices/moza/` use the vectors from AZOM's
`tools/pedal-haptics-frame-check` and the captures its docs cite.

## Porting more

- Keep AZOM's names: enum members, constants and function names follow the C#
  ones in snake case, so the two can be read side by side.
- Keep its comments about why something is done when they matter on the wire
  (the 8-byte bitmask, no padding in colour chunks, the 0x7E stuffing).
- Add the file to the table above and to `devices/CMakeLists.txt`, and put a
  test next to the others with the bytes AZOM's docs or tools give.
