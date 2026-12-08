#include "daisy_seed.h"
#include "midi_ui.h"

// Device name shown in a DAW or MIDI monitor (Synthux libDaisy fork).
const char* USBD_MANUFACTURER_STRING = "Synthux";
const char* USBD_PRODUCT_STRING_HS = "TouchMIDI";
const char* USBD_PRODUCT_STRING_FS = "TouchMIDI";

using namespace daisy;
using namespace synthux;

DaisySeed hw;
MIDIUI ui;

int main(void)
{
	hw.Init();
	ui.Init(hw);

	while(1) {
		ui.Process(hw);
		// Each scan reads the MPR121; Note On can wait up to 4 scans for the touch peak.
		System::Delay(2);
	}
}
