# TouchMIDI

MIDI controller firmware for the Synthux Simple Touch. It makes no sound: pads, knobs, faders and switches send MIDI notes and CCs to a computer or another instrument.

TouchMIDI is meant as a template and showcase for MIDI on the Daisy Seed. The code is small (about 1000 lines) and shows how to send and receive MIDI over USB and over a TRS / DIN serial port with libDaisy. Copy the parts you need into your own firmware.

TouchMIDI replaces the firmware on the Daisy. It does not add MIDI to other Simple Touch instruments.

## Quick install

Download the [binary file](https://github.com/Synthux-Academy/TouchMIDI/raw/main/TouchMIDI.bin) and flash it with the [Daisy web programmer](https://electro-smith.github.io/Programmer/).

Plug the Daisy's USB port into a computer. It shows up as a MIDI device called **TouchMIDI**. The prebuilt binary uses USB MIDI on channel 1, with velocity and poly aftertouch. TRS / DIN needs a rebuild, see [MIDI ports](#midi-ports).

## Controls

<img src="touch.jpeg" width="300"/>

### Pads

| Pad | Action |
|---|---|
| P00, P01, P02 | Not used |
| P03 to P09 | Notes C4 D4 E4 F4 G4 A4 B4 (MIDI 60 to 71), with velocity and pressure |
| P10 (TO) | Hold: knobs and faders send their TO CC |
| P11 (CH) | Hold: knobs and faders send their CH CC |

The notes are set in `scale` in [config.h](config.h).

### Velocity and pressure

The pads measure how firmly a finger lands and how hard it presses while held. Set `pad_expression` in [config.h](config.h):

| Mode | Note velocity | While held |
|---|---|---|
| `Fixed` | 127 | Nothing |
| `Velocity` | From touch strength | Nothing |
| `PolyAftertouch` (default) | From touch strength | Polyphonic Key Pressure per note |

Velocity comes from the peak signal in the first 4 scans after contact, so Note On arrives up to about 20 ms after the touch. A flat, firm finger gives a high velocity, a fingertip a low one. Pressure is only sent when its value changes.

The pad driver in [touch/pads.cpp](touch/pads.cpp) comes from TouchString. It reads the MPR121's raw electrode data. `kDefaultMaxDeltas` in [touch/pads.h](touch/pads.h) holds the signal of a full press per pad. Builds with other pad sizes or longer wires may need other values. After an I2C error, over-current fault or brownout, the driver sets the chip up again and sends Note Off for every held pad.

### Knobs and faders

Each control sends one of three CCs, depending on which modifier pad is held.

| Control | CC | Hold TO (P10) | Hold CH (P11) |
|---|---|---|---|
| S30 knob, bottom left | 22 | 102 | 110 |
| S31 knob, top left | 23 | 103 | 111 |
| S32 knob, top | 24 | 104 | 112 |
| S33 knob, top | 25 | 105 | 113 |
| S34 knob, top right | 26 | 106 | 114 |
| S35 knob, bottom right | 27 | 107 | 115 |
| S36 fader, left | 28 | 108 | 116 |
| S37 fader, right | 29 | 109 | 117 |

Values run from 0 to 127 and are only sent when a control moves. When a layer becomes active, it starts from the control's current position and sends nothing until the control moves. A control resting between two values doesn't flicker: a new value is sent once it moves 3/4 step.

All CCs are in MIDI's undefined ranges (20 to 31, 102 to 119), so no synth reads them as volume, pan or data entry. CC 22 to 29 match TouchSpore's knob input, so the plain layer controls TouchSpore's S30 to S37 directly.

### Switches

| Switch | CC | Up | Center | Down |
|---|---|---|---|---|
| Left (S09/S10) | 119 | 127 | 64 | 0 |
| Right (S07/S08) | 118 | 127 | 64 | 0 |

Both switches also send their position once at startup.

### LED

The Seed LED lights while an incoming MIDI note is held. This is an example of handling incoming MIDI, see `_handle_midi_event` in [midi_ui.cpp](midi_ui.cpp).

## MIDI ports

Turn each port on or off at the top of [config.h](config.h), then rebuild.

```cpp
static constexpr bool midi_usb_enabled      = true;   // Daisy micro-USB port
static constexpr bool midi_uart_out_enabled = false;  // TRS / DIN out on S14
static constexpr bool midi_uart_in_enabled  = false;  // TRS / DIN in on S15
static constexpr uint8_t midi_channel = 1;            // 1 to 16
```

- Outgoing messages go to every enabled output, so USB and TRS / DIN can run together.
- Each port can also run on its own: USB only, TRS / DIN only, or only one direction of TRS / DIN.
- A disabled port is never initialised, and its pin stays free.

libDaisy handles both ports with the same API: `MidiUsbHandler` for USB and `MidiUartHandler` for TRS / DIN. Both share `SendMessage`, `StartReceive`, `Listen`, `HasEvents` and `PopEvent`.

### TRS / DIN wiring

TRS / DIN MIDI uses the Daisy's USART1 serial port at 31250 baud.

| Signal | Simple Touch | Daisy pin | Seed pin |
|---|---|---|---|
| MIDI out (TX) | S14 | D13 | 14 |
| MIDI in (RX) | S15 | D14 | 15 |
| Ground | GND | D GND | 40 |

The Daisy cannot drive a MIDI jack directly. Connect TX and RX to a MIDI circuit (optocoupler on the input) or a ready-made MIDI breakout.

**Voltage:** the Daisy's TX and RX work at 3.3 V. A MIDI circuit built for 3.3 V connects directly. Breakouts that run at 5 V, such as denkitoto's TRS MIDI boards, need a level shifter between the breakout and TX / RX.

**Floating input:** with MIDI in enabled, TouchMIDI turns on the internal pull-up on S15, so an unplugged jack reads as idle. Without it, noise on an unconnected S15 froze the controls in TouchSpore.

**TRS type:** TRS MIDI comes in Type A and Type B wiring. Check which one your gear and breakout use, or use a matching adapter cable.

### What else can S14 and S15 do?

- **TRS / DIN off:** S14 and S15 are free. They can drive an OLED over I2C4 (S14 = SCL, S15 = SDA), or be used as plain digital pins.
- **TRS / DIN in and out on:** both pins are taken by USART1. An OLED on I2C4 is not possible. Put an OLED on the I2C1 bus (S12 / S13) instead, which it shares with the MPR121.
- **Only out, or only in:** the unused pin stays free as a digital pin. I2C4 still needs both pins, so no OLED there.

## Pin usage

S numbers are the pin labels on the Simple Touch PCB. Daisy pin is the name in libDaisy (`daisy::seed::D13`), Seed pin is the physical pin number on the Daisy Seed.

| Simple Touch | Daisy pin | Seed pin | Used by TouchMIDI |
|---|---|---|---|
| S01 to S06 | D0 to D5 | 1 to 6 | Free |
| S07 / S08 | D6 / D7 | 7 / 8 | Right switch |
| S09 / S10 | D8 / D9 | 9 / 10 | Left switch |
| S11 | D10 | 11 | Free |
| S12 / S13 | D11 / D12 | 12 / 13 | I2C1 SCL / SDA: MPR121 touch chip (an OLED can share this bus) |
| S14 | D13 | 14 | MIDI out (TX) when enabled, otherwise free |
| S15 | D14 | 15 | MIDI in (RX) when enabled, otherwise free |
| S30 | D15 / A0 | 22 | Knob S30 |
| S31 | D16 / A1 | 23 | Knob S31 |
| S32 | D17 / A2 | 24 | Knob S32 |
| S33 | D18 / A3 | 25 | Knob S33 |
| S34 | D19 / A4 | 26 | Knob S34 |
| S35 | D20 / A5 | 27 | Knob S35 |
| S36 | D21 / A6 | 28 | Fader S36 |
| S37 | D22 / A7 | 29 | Fader S37 |
| S38 | D23 / A8 | 30 | Free (3.3 V only) |
| S39, S40 | D24, D25 / A9, A10 | 31, 32 | Free |
| S41, S42 | D26, D27 | 33, 34 | Free |
| S43 | D28 / A11 | 35 | Free |
| S44 / S45 | D29 / D30 | 36 / 37 | Free (second USB port D- / D+) |

USB MIDI uses the Seed's own micro-USB port and takes no pins from this list. Most pins are 5 V tolerant. D17, D18, D21, D22 and D23 (Seed pins 24, 25, 28, 29, 30) are 3.3 V only.

## Using it as a template

| File | What to change |
|---|---|
| [config.h](config.h) | MIDI ports, channel, note scale, pad expression, CC numbers |
| [midi_ui.cpp](midi_ui.cpp) | `_send` sends to all ports, `_handle_midi_event` reacts to incoming MIDI |
| [TouchMIDI.cpp](TouchMIDI.cpp) | USB device name shown in a DAW |
| [touch/](touch/) | Simple Touch wrapper: pads (with velocity and pressure), knobs, switches |

## Setup

```shell
$ git clone --recurse-submodules https://github.com/Synthux-Academy/TouchMIDI.git
$ cd TouchMIDI
$ make libs -j8
$ make clean; make -j8
```

libDaisy is the [Synthux fork](https://github.com/Synthux-Academy/libDaisy), which lets the firmware set its USB device name.

## Upload

```shell
$ make program-dfu
```

## Credits

- [Vladislav Litvinenko](https://github.com/bleeptools) set up the base of TouchMIDI.
- Brought up to date in December 2026 by [Jon Waterschoot](https://github.com/jonwaterschoot) to include velocity and pressure sensing from [vincentltm](https://github.com/vincentltm)'s pad driver for [TouchString](https://github.com/Synthux-Academy/TouchString).
- A few bug fixes found in other Simple Touch firmwares:
  - [TouchSpore](https://github.com/jonwaterschoot/TouchSpore): Makefile fix for the Daisy Toolchain, pull-up on the MIDI in pin, knob threshold against flicker.
  - [TouchString](https://github.com/Synthux-Academy/TouchString): Note Off for every held pad after a touch chip fault, longer release lockout.

## License

MIT, see [LICENSE.md](LICENSE.md).
