#include "midi_ui.h"

using namespace synthux;
using namespace daisy;

static_assert(midi_channel >= 1 && midi_channel <= 16, "midi_channel must be 1 to 16");

static constexpr bool kMpe = pad_expression == PadExpression::Mpe;

// Status bytes carry the channel as 0 to 15.
// MPE lower zone: master channel 1, member channels 2 to 8 (one per note pad).
static constexpr uint8_t kChannelBits = kMpe ? 0 : (midi_channel - 1) & 0x0F;

static uint8_t to_midi(float v) {
    if (v <= 0.f) return 0;
    if (v >= 1.f) return 127;
    return static_cast<uint8_t>(v * 127.f + 0.5f);
}

MIDIUI::MIDIUI():
_switch_a_value { 0xff },
_switch_b_value { 0xff }
{
    auto& knobs = _touch.knobs();
    _knob[0] = &(knobs.s30());
    _knob[1] = &(knobs.s31());
    _knob[2] = &(knobs.s32());
    _knob[3] = &(knobs.s33());
    _knob[4] = &(knobs.s34());
    _knob[5] = &(knobs.s35());
    _knob[6] = &(knobs.s36());
    _knob[7] = &(knobs.s37());
};

void MIDIUI::Init(daisy::DaisySeed& hw) {
    _touch.Init(hw);

    // Assign callbacks ////////////////////////////////////////
    ////////////////////////////////////////////////////////////
    using namespace std::placeholders;
    auto on_touch = std::bind(&MIDIUI::_on_pad_touch, this, _1);
    auto on_release = std::bind(&MIDIUI::_on_pad_release, this, _1);
    _touch.pads().SetOnTouch(on_touch);
    _touch.pads().SetOnRelease(on_release);

    // MIDI transports /////////////////////////////////////////
    ////////////////////////////////////////////////////////////
    if constexpr (midi_usb_enabled) {
        MidiUsbHandler::Config cfg;
        cfg.transport_config.periph = MidiUsbTransport::Config::INTERNAL;
        _midi_usb.Init(cfg);
        _midi_usb.StartReceive();
    }

    if constexpr (midi_uart_out_enabled || midi_uart_in_enabled) {
        // Defaults: USART1, TX = D13 (S14), RX = D14 (S15).
        // An empty Pin() is skipped by the UART driver, so that pin stays free.
        MidiUartHandler::Config cfg;
        if constexpr (!midi_uart_out_enabled) cfg.transport_config.tx = Pin();
        if constexpr (!midi_uart_in_enabled)  cfg.transport_config.rx = Pin();
        _midi_uart.Init(cfg);
        if constexpr (midi_uart_in_enabled) {
            // libDaisy leaves RX floating. Pull it up to MIDI's idle level, so an
            // unplugged jack reads as silence instead of noise (D14 = PB7). Noise on
            // RX trips libDaisy's UART error handling and starves the main loop.
            // Same fix as TouchSpore.
            GPIOB->PUPDR = (GPIOB->PUPDR & ~(3u << (7 * 2))) | (1u << (7 * 2));
            _midi_uart.StartReceive();
        }
    }

    if constexpr (kMpe) _send_mpe_config();
};

// MPE Configuration Message: RPN 6 on the master channel sets the number of
// member channels. Sent once at startup, so a receiver connected later must
// be set to an MPE lower zone with 7 channels by hand.
void MIDIUI::_send_mpe_config() {
    _send_controller(101, 0);
    _send_controller(100, 6);
    _send_controller(6, kNotesCount);
    // RPN null deselects RPN 6, so a knob on CC 6 can't change the zone size.
    _send_controller(101, 127);
    _send_controller(100, 127);
};

uint8_t MIDIUI::_note_channel_bits(uint16_t pad) const {
    if constexpr (kMpe) return static_cast<uint8_t>(1 + pad - kFirstNotePad);
    return kChannelBits;
};

void MIDIUI::_send(uint8_t* data, size_t size) {
    if constexpr (midi_usb_enabled)      _midi_usb.SendMessage(data, size);
    if constexpr (midi_uart_out_enabled) _midi_uart.SendMessage(data, size);
};

// Note On fires once Pads has measured the touch peak (up to 4 scans after contact).
void MIDIUI::_on_pad_touch(uint16_t pad) {
    if (pad < kFirstNotePad || pad > kFirstNotePad + kNotesCount - 1) return;
    auto i = pad - kFirstNotePad;
    uint8_t velocity = 127;
    if constexpr (pad_expression != PadExpression::Fixed) {
        // Velocity 0 would be read as Note Off.
        velocity = to_midi(_touch.pads().Velocity(pad));
        if (velocity < 1) velocity = 1;
    }
    uint8_t data[3] = { static_cast<uint8_t>(0x90 | _note_channel_bits(pad)), scale[i], velocity };
    _send(data, 3);
    _note_on[i] = true;
    _sent_pressure[i] = 0;
};

void MIDIUI::_on_pad_release(uint16_t pad) {
    if (pad < kFirstNotePad || pad > kFirstNotePad + kNotesCount - 1) return;
    auto i = pad - kFirstNotePad;
    if (!_note_on[i]) return;
    auto ch = _note_channel_bits(pad);
    // Reset MPE pressure so the member channel starts from 0 on the next note.
    if constexpr (kMpe) {
        if (_sent_pressure[i] != 0) {
            uint8_t reset[2] = { static_cast<uint8_t>(0xD0 | ch), 0 };
            _send(reset, 2);
        }
    }
    uint8_t data[3] = { static_cast<uint8_t>(0x80 | ch), scale[i], 0x00 };
    _send(data, 3);
    _note_on[i] = false;
    _sent_pressure[i] = 0;
};

// Pressure is only sent when its 0 to 127 value changes.
void MIDIUI::_process_pressure() {
    if constexpr (pad_expression != PadExpression::PolyAftertouch && !kMpe) return;
    for (uint8_t i = 0; i < kNotesCount; i++) {
        if (!_note_on[i]) continue;
        auto pad = static_cast<uint16_t>(kFirstNotePad + i);
        auto value = to_midi(_touch.pads().Pressure(pad));
        if (value == _sent_pressure[i]) continue;
        _sent_pressure[i] = value;
        auto ch = _note_channel_bits(pad);
        if constexpr (kMpe) {
            uint8_t data[2] = { static_cast<uint8_t>(0xD0 | ch), value };
            _send(data, 2);
        } else {
            uint8_t data[3] = { static_cast<uint8_t>(0xA0 | ch), scale[i], value };
            _send(data, 3);
        }
    }
};

void MIDIUI::_send_controller(uint8_t controller_number, uint8_t value) {
    uint8_t data[3] = {
        static_cast<uint8_t>(0xB0 | kChannelBits),
        static_cast<uint8_t>(controller_number & 0x7F),
        static_cast<uint8_t>(value & 0x7F)
    };
    _send(data, 3);
};

void MIDIUI::_process_switch(uint8_t value, uint8_t controller_number) {
    uint8_t ctrl_value;
    if (value == Switch3::POS_DOWN) { ctrl_value = 0; }
    else if (value == Switch3::POS_UP) { ctrl_value = 127; }
    else { ctrl_value = 64; }
    _send_controller(controller_number, ctrl_value);
};

void MIDIUI::_process_value(MIntValue& v, uint8_t controller_number) {
    if (!v.IsTracking()) return;
    _send_controller(controller_number, v.Value());
};

// Knobs are read in the main loop (every 4 ms), not at the audio callback rate
// libDaisy's smoothing is set up for, so they are barely filtered. A knob resting
// between two values would flip between them. A new value is only taken once the
// knob is 3/4 step past the current one. The 1 % dead zone at both ends makes
// 0 and 127 reachable on pots that don't reach the rail.
uint8_t MIDIUI::_read_knob(uint8_t i) {
    auto pos = (_knob[i]->Process() - 0.01f) / 0.98f;
    pos = fminf(fmaxf(pos, 0.f), 1.f) * 127.f;
    auto& value = _knob_value[i];
    if (fabsf(pos - value) > 0.75f) value = static_cast<uint8_t>(roundf(pos));
    return value;
};

// Incoming MIDI //////////////////////////////////////////////////////////////
// Example only: the Seed LED lights while an incoming note is held.
// Replace _handle_midi_event to react to other messages.
void MIDIUI::_process_midi_in(daisy::DaisySeed& hw) {
    if constexpr (midi_usb_enabled) {
        _midi_usb.Listen();
        while (_midi_usb.HasEvents()) {
            auto event = _midi_usb.PopEvent();
            _handle_midi_event(event, hw);
        }
    }
    if constexpr (midi_uart_in_enabled) {
        // Listen() restarts reception after a UART overrun.
        _midi_uart.Listen();
        while (_midi_uart.HasEvents()) {
            auto event = _midi_uart.PopEvent();
            _handle_midi_event(event, hw);
        }
    }
};

void MIDIUI::_handle_midi_event(daisy::MidiEvent& event, daisy::DaisySeed& hw) {
    switch (event.type) {
        case NoteOn: {
            auto note = event.AsNoteOn();
            // Note On with velocity 0 is a Note Off.
            hw.SetLed(note.velocity > 0);
            break;
        }
        case NoteOff:
            hw.SetLed(false);
            break;
        default:
            break;
    }
};

void MIDIUI::Process(daisy::DaisySeed& hw) {
    _touch.Process();
    _process_pressure();
    _process_midi_in(hw);

    _is_to_touched = _touch.pads().IsTouched(10);
    _is_ch_touched = _touch.pads().IsTouched(11);
    auto is_none_touched = !_is_to_touched && !_is_ch_touched;

    for (auto i = 0; i < kKnobsCount; i++) {
        auto knob_val = _read_knob(i);
        _val[i]->Process(knob_val, is_none_touched);
        _process_value(*(_val[i]), ctrl_nr[i]);

        _val_to[i]->Process(knob_val, _is_to_touched);
        _process_value(*(_val_to[i]), ctrl_nr_to[i]);

        _val_ch[i]->Process(knob_val, _is_ch_touched);
        _process_value(*(_val_ch[i]), ctrl_nr_ch[i]);
    }

    auto switch_a_new = _touch.switches().A();
    if (switch_a_new != _switch_a_value) {
        _switch_a_value = switch_a_new;
        _process_switch(switch_a_new, SWITCH_A_NR);
    }

    auto switch_b_new = _touch.switches().B();
    if (switch_b_new != _switch_b_value) {
        _switch_b_value = switch_b_new;
        _process_switch(switch_b_new, SWITCH_B_NR);
    }
};
