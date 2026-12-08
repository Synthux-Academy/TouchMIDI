#pragma once

#include <stdint.h>

///////////////////////////////////////////////////////////////////////////////
// MIDI TRANSPORTS ////////////////////////////////////////////////////////////
// USB: the Daisy Seed's own micro-USB port. No extra hardware.
// UART (TRS / DIN): USART1, TX on S14 (D13), RX on S15 (D14).
//   Needs a MIDI circuit or breakout, see README.
//   A disabled direction leaves its pin free for other use.
// Messages are sent to every enabled output.
static constexpr bool midi_usb_enabled      = true;
static constexpr bool midi_uart_out_enabled = false;
static constexpr bool midi_uart_in_enabled  = false;

// 1 to 16, as shown in a DAW.
static constexpr uint8_t midi_channel = 1;

///////////////////////////////////////////////////////////////////////////////
// PADS //////////////////////////////////////////////////////////////////////
// Notes for P03 to P09.
static const uint8_t scale[7] = { 60, 62, 64, 65, 67, 69, 71 };

// What the note pads send:
// Fixed          -> velocity 127, no pressure
// Velocity       -> velocity from touch strength, no pressure
// PolyAftertouch -> velocity + Polyphonic Key Pressure while held
// Mpe            -> velocity + MPE: each pad on its own channel (P03 = ch 2 ...
//                   P09 = ch 8) with Channel Pressure. Knobs and switches use
//                   the MPE master channel 1, midi_channel is ignored.
enum class PadExpression { Fixed, Velocity, PolyAftertouch, Mpe };
static constexpr PadExpression pad_expression = PadExpression::PolyAftertouch;

///////////////////////////////////////////////////////////////////////////////
// SWITCHES ///////////////////////////////////////////////////////////////////
// Up = 127, center = 64, down = 0. Sent on change and once at startup.
static const uint8_t SWITCH_A_NR = 29; // right switch (S07/S08)
static const uint8_t SWITCH_B_NR = 30; // left switch (S09/S10)

///////////////////////////////////////////////////////////////////////////////
// KNOBS & FADERS /////////////////////////////////////////////////////////////
// SXX_NR    -> CC number with no modifier held
// SXX_TO_NR -> CC number while TO (P10) is held
// SXX_CH_NR -> CC number while CH (P11) is held
//    |-| (*)   (*)   (*)    (*) |-|
//    | | S31   S32   S33    S34 | |
//    |||                        |||
//    |_| (*)                (*) |_|
//    S36 S30                S35 S37
//
//      S10 o o S09    o S07
//                   o S08

static const uint8_t S30_NR = 5;
static const uint8_t S30_TO_NR = 6;
static const uint8_t S30_CH_NR = 7;

static const uint8_t S31_NR = 8;
static const uint8_t S31_TO_NR = 9;
static const uint8_t S31_CH_NR = 10;

static const uint8_t S32_NR = 11;
static const uint8_t S32_TO_NR = 12;
static const uint8_t S32_CH_NR = 13;

static const uint8_t S33_NR = 14;
static const uint8_t S33_TO_NR = 15;
static const uint8_t S33_CH_NR = 16;

static const uint8_t S34_NR = 17;
static const uint8_t S34_TO_NR = 18;
static const uint8_t S34_CH_NR = 19;

static const uint8_t S35_NR = 20;
static const uint8_t S35_TO_NR = 21;
static const uint8_t S35_CH_NR = 22;

static const uint8_t S36_NR = 23;
static const uint8_t S36_TO_NR = 24;
static const uint8_t S36_CH_NR = 25;

static const uint8_t S37_NR = 26;
static const uint8_t S37_TO_NR = 27;
static const uint8_t S37_CH_NR = 28;
