// Synth example entry point.
//
// The DSP lives in SynthProcessor.h; this file only declares the plugin
// identity and wires the processor into CLAP/VST3 via the shared scaffolding
// in ../common/AeExampleEntry.h. To make your own instrument: copy this
// folder, replace SynthProcessor.h, adjust the macros below (name, IDs,
// channel counts), and build - see ../README.md.

#include "SynthProcessor.h"

#define AE_EX_PROCESSOR_TYPE ae::examples::SynthProcessor
#define AE_EX_NAME "Synth"
#define AE_EX_VENDOR "audioEngine"
#define AE_EX_URL "https://audioengine.local"
#define AE_EX_EMAIL ""
#define AE_EX_VERSION "1.0.0"
#define AE_EX_DESCRIPTION "Example synth plugin built with the audioEngine DSP module"
#define AE_EX_CLAP_ID "com.audioengine.examples.synth"
#define AE_EX_VST3_UID 0xAE6A0201, 0xAE6A0202, 0xAE6A0203, 0xAE6A0204
#define AE_EX_VST3_CATEGORY "Instrument"
#define AE_EX_NUM_INPUTS 0
#define AE_EX_NUM_OUTPUTS 2
#define AE_EX_IS_SYNTH 1
#define AE_EX_CLAP_FEATURES "instrument"

#include "../common/AeExampleEntry.h"
