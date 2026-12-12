// EQ example entry point.
//
// The DSP lives in EqProcessor.h; this file only declares the plugin
// identity and wires the processor into CLAP/VST3 via the shared scaffolding
// in ../common/AeExampleEntry.h. To make your own plugin: copy this folder,
// replace EqProcessor.h, adjust the macros below (name, IDs, channel
// counts), and build - see ../README.md.

#include "EqProcessor.h"

#define AE_EX_PROCESSOR_TYPE ae::examples::EqProcessor
#define AE_EX_NAME "EQ"
#define AE_EX_VENDOR "audioEngine"
#define AE_EX_URL "https://audioengine.local"
#define AE_EX_EMAIL ""
#define AE_EX_VERSION "1.0.0"
#define AE_EX_DESCRIPTION "Example lowpass EQ plugin built with the audioEngine DSP module"
#define AE_EX_CLAP_ID "com.audioengine.examples.eq"
#define AE_EX_VST3_UID 0xAE6A0301, 0xAE6A0302, 0xAE6A0303, 0xAE6A0304
#define AE_EX_VST3_CATEGORY "Fx, EQ"
#define AE_EX_NUM_INPUTS 2
#define AE_EX_NUM_OUTPUTS 2
#define AE_EX_IS_SYNTH 0
#define AE_EX_CLAP_FEATURES "audio-effect"
// Opt into the shared editor scaffold (knob-per-parameter window on
// Windows; see ../common/AeExampleEntry.h). The editor shows the live
// spectrum analyzer + peak/RMS meters, and (AE_EX_DRAWS_RESPONSE) the
// filter's magnitude-response curve over the spectrum.
#define AE_EX_HAS_EDITOR 1
#define AE_EX_DRAWS_RESPONSE 1

#include "../common/AeExampleEntry.h"
