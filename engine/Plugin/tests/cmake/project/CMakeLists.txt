# Minimal project to exercise ae_add_plugin at configure time (script-safe).
cmake_minimum_required(VERSION 3.20)
project(ae_plugin_packaging_test C)

include("${AE_PLUGIN_CMAKE}")

add_library(ae_plugin_packaging_dummy STATIC dummy.c)

ae_add_plugin(ae_plugin_packaging_dummy
	PLUGIN_NAME "Gain"
	FORMATS vst3 clap
	VENDOR "Aether"
	VERSION "1.2.3"
	BUNDLE_ID "com.aether.gain"
	UNIQUE_ID "Gn1234"
	DESCRIPTION "A simple gain plugin"
	COPYRIGHT "Aether All Rights Reserved"
	WEBSITE "aether.dev"
	EMAIL "dev@aether.dev"
	MANUFACTURER_CODE "Aeth"
	AU_EXPORT_PREFIX "_Gain"
	AU_MAIN_TYPE "kAudioUnitType_Effect"
	VST3_CATEGORY "Fx, EQ"
	AAX_CATEGORY "Effect, EQ"
	LV2_URI "https://aether.dev/plugins/gain"
	NUM_INPUTS 2
	NUM_OUTPUTS 2
	IS_SYNTH OFF
	MIDI_INPUT ON
	MIDI_OUTPUT OFF)