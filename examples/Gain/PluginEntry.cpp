// Gain example entry point.
//
// The DSP lives in GainProcessor.h; this file only declares the plugin
// identity and wires the processor into CLAP/VST3 via the shared scaffolding
// in ../common/AeExampleEntry.h. To make your own plugin: copy this folder,
// replace GainProcessor.h, adjust the macros below (name, IDs, channel
// counts), and build - see ../README.md.

#include "GainProcessor.h"

#define AE_EX_PROCESSOR_TYPE ae::examples::GainProcessor
#define AE_EX_NAME "Gain"
#define AE_EX_VENDOR "audioEngine"
#define AE_EX_URL "https://audioengine.local"
#define AE_EX_EMAIL ""
#define AE_EX_VERSION "1.0.0"
#define AE_EX_DESCRIPTION "Example gain plugin built with the audioEngine DSP module"
#define AE_EX_CLAP_ID "com.audioengine.examples.gain"
#define AE_EX_VST3_UID 0xAE6A0101, 0xAE6A0102, 0xAE6A0103, 0xAE6A0104
#define AE_EX_VST3_CATEGORY "Fx"
#define AE_EX_NUM_INPUTS 2
#define AE_EX_NUM_OUTPUTS 2
#define AE_EX_IS_SYNTH 0
#define AE_EX_CLAP_FEATURES "audio-effect"

#include "../common/AeExampleEntry.h"
