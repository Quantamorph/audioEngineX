#pragma once

// AeExampleEntry.h - shared CLAP + VST3 entry scaffolding for examples/.
//
// Each example's PluginEntry.cpp includes its processor header, defines the
// AE_EX_* macros below, then includes this header. The processor class
// (AE_EX_PROCESSOR_TYPE) must provide:
//
//   Prepare(const ae::ProcessSpec&) / Process(ae::AudioBufferF&) / Reset()
//   SetParameter(i32, f32) / GetParameter(i32) / NumParameters()
//   Parameters() -> const std::vector<ae::plugin::PluginParameter>&
//   NoteOn(int note, float velocity) / NoteOff(int note)   (no-op for effects)
//   ProcessBlock(const float* const* inputs, float* const* outputs,
//                u32 numChannels, u32 frames)              (zero-copy core;
//                inputs may be nullptr for synths)
//
// This header is the hand-written equivalent of the entry code the Designer
// generates into exported bundles (engine/Project/src/ExportBundle.cpp):
// CLAP with params + state + note-ports, VST3 single-component effect with
// RangeParameters, note events and getState/setState. AAX/AU entries are not
// included here - use the Designer export for those formats.

#include <ae/audio/AudioBuffer.h>
#include <ae/core/Types.h>
#include <ae/plugin/PluginParameter.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifndef AE_EX_PROCESSOR_TYPE
#error "Define AE_EX_PROCESSOR_TYPE before including AeExampleEntry.h"
#endif
#ifndef AE_EX_NAME
#define AE_EX_NAME "Example"
#endif
#ifndef AE_EX_VENDOR
#define AE_EX_VENDOR "audioEngine"
#endif
#ifndef AE_EX_URL
#define AE_EX_URL "https://audioengine.local"
#endif
#ifndef AE_EX_EMAIL
#define AE_EX_EMAIL ""
#endif
#ifndef AE_EX_VERSION
#define AE_EX_VERSION "1.0.0"
#endif
#ifndef AE_EX_DESCRIPTION
#define AE_EX_DESCRIPTION ""
#endif
#ifndef AE_EX_CLAP_ID
#define AE_EX_CLAP_ID "com.audioengine.examples.example"
#endif
#ifndef AE_EX_VST3_UID
#define AE_EX_VST3_UID 0xAE6A0001, 0xAE6A0002, 0xAE6A0003, 0xAE6A0004
#endif
#ifndef AE_EX_VST3_CATEGORY
#define AE_EX_VST3_CATEGORY "Fx"
#endif
#ifndef AE_EX_NUM_INPUTS
#define AE_EX_NUM_INPUTS 2
#endif
#ifndef AE_EX_NUM_OUTPUTS
#define AE_EX_NUM_OUTPUTS 2
#endif
#ifndef AE_EX_IS_SYNTH
#define AE_EX_IS_SYNTH 0
#endif
#ifndef AE_EX_CLAP_FEATURES
#define AE_EX_CLAP_FEATURES "audio-effect"
#endif

namespace ae::examples::detail {

// Channel count the processor is prepared for (max of in/out, at least 1).
constexpr int kChannels = (AE_EX_NUM_INPUTS > AE_EX_NUM_OUTPUTS ? AE_EX_NUM_INPUTS
																 : AE_EX_NUM_OUTPUTS) < 1
							  ? 1
							  : (AE_EX_NUM_INPUTS > AE_EX_NUM_OUTPUTS ? AE_EX_NUM_INPUTS
																	   : AE_EX_NUM_OUTPUTS);

// Hard cap on channels gathered per block (examples are stereo; 16 is ample).
constexpr uint32_t kMaxChannels = 16;

} // namespace ae::examples::detail

#if defined(AE_FORMAT_CLAP)
// ---------------------------------------------------------------------------
// CLAP entry point
// ---------------------------------------------------------------------------

#include <clap/clap.h>
#include <clap/entry.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/note-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <clap/factory/plugin-factory.h>

namespace {

const char* const kFeatures[] = {AE_EX_CLAP_FEATURES, nullptr};

const clap_plugin_descriptor_t kDescriptor = {
	CLAP_VERSION,
	AE_EX_CLAP_ID,
	AE_EX_NAME,
	AE_EX_VENDOR,
	AE_EX_URL,
	"", // manual_url
	"", // support_url
	AE_EX_VERSION,
	AE_EX_DESCRIPTION,
	kFeatures,
};

struct Instance {
	AE_EX_PROCESSOR_TYPE processor;
};

Instance* GetInstance(const clap_plugin_t* plugin) {
	return static_cast<Instance*>(plugin->plugin_data);
}

bool PluginInit(const clap_plugin_t*) { return true; }

void PluginDestroy(const clap_plugin_t* plugin) {
	delete GetInstance(plugin);
	delete plugin;
}

bool PluginActivate(const clap_plugin_t* plugin, double sampleRate, uint32_t,
					uint32_t maxFrames) {
	ae::ProcessSpec spec;
	spec.sampleRate = static_cast<ae::u32>(sampleRate);
	spec.numChannels = static_cast<ae::u32>(ae::examples::detail::kChannels);
	spec.maxBlockSize = maxFrames;
	GetInstance(plugin)->processor.Prepare(spec);
	return true;
}
void PluginDeactivate(const clap_plugin_t*) {}
bool PluginStartProcessing(const clap_plugin_t*) { return true; }
void PluginStopProcessing(const clap_plugin_t*) {}
void PluginReset(const clap_plugin_t* plugin) { GetInstance(plugin)->processor.Reset(); }

void ApplyEvents(Instance* inst, const clap_input_events_t* in) {
	if (!in) return;
	const uint32_t count = in->size(in);
	for (uint32_t i = 0; i < count; ++i) {
		const clap_event_header_t* hdr = in->get(in, i);
		if (!hdr) continue;
		if (hdr->type == CLAP_EVENT_PARAM_VALUE) {
			const auto* ev = reinterpret_cast<const clap_event_param_value_t*>(hdr);
			const auto& params = inst->processor.Parameters();
			if (ev->param_id >= 1 && ev->param_id <= params.size()) {
				const auto& p = params[ev->param_id - 1];
				inst->processor.SetParameter(static_cast<ae::i32>(ev->param_id - 1),
											 static_cast<float>(p.ToNormalized(
												 static_cast<float>(ev->value))));
			}
		} else if (hdr->type == CLAP_EVENT_NOTE_ON) {
			const auto* ev = reinterpret_cast<const clap_event_note_t*>(hdr);
			inst->processor.NoteOn(ev->key, static_cast<float>(ev->velocity));
		} else if (hdr->type == CLAP_EVENT_NOTE_OFF) {
			const auto* ev = reinterpret_cast<const clap_event_note_t*>(hdr);
			inst->processor.NoteOff(ev->key);
		}
	}
}

clap_process_status PluginProcess(const clap_plugin_t* plugin,
								  const clap_process_t* process) {
	Instance* inst = GetInstance(plugin);
	ApplyEvents(inst, process->in_events);

	const float* inPtrs[ae::examples::detail::kMaxChannels] = {};
	float* outPtrs[ae::examples::detail::kMaxChannels] = {};
	uint32_t numOutCh = 0;
	for (uint32_t p = 0; p < process->audio_outputs_count; ++p) {
		clap_audio_buffer_t* out = &process->audio_outputs[p];
		if (!out->data32) return CLAP_PROCESS_ERROR; // examples are 32-bit only
		numOutCh = out->channel_count < ae::examples::detail::kMaxChannels
					   ? out->channel_count
					   : ae::examples::detail::kMaxChannels;
		for (uint32_t ch = 0; ch < numOutCh; ++ch) outPtrs[ch] = out->data32[ch];
	}
	if (AE_EX_NUM_INPUTS > 0 && process->audio_inputs_count > 0) {
		const clap_audio_buffer_t* in = &process->audio_inputs[0];
		if (in->data32) {
			const uint32_t n = in->channel_count < ae::examples::detail::kMaxChannels
								   ? in->channel_count
								   : ae::examples::detail::kMaxChannels;
			for (uint32_t ch = 0; ch < n; ++ch) inPtrs[ch] = in->data32[ch];
		}
	}
	const float* const* inputs =
		(AE_EX_NUM_INPUTS > 0) ? static_cast<const float* const*>(inPtrs) : nullptr;
	inst->processor.ProcessBlock(inputs, outPtrs, numOutCh, process->frames_count);
	return CLAP_PROCESS_CONTINUE;
}

// --- clap.audio-ports -------------------------------------------------------

uint32_t PortsCount(const clap_plugin_t*, bool is_input) {
	return (is_input ? AE_EX_NUM_INPUTS : AE_EX_NUM_OUTPUTS) > 0 ? 1 : 0;
}

bool PortsGet(const clap_plugin_t*, uint32_t index, bool is_input,
			  clap_audio_port_info_t* info) {
	if (index != 0) return false;
	const uint32_t channels =
		static_cast<uint32_t>(is_input ? AE_EX_NUM_INPUTS : AE_EX_NUM_OUTPUTS);
	if (channels == 0) return false;
	info->id = 0;
	std::snprintf(info->name, sizeof(info->name), "%s", is_input ? "Input" : "Output");
	info->flags = CLAP_AUDIO_PORT_IS_MAIN;
	info->channel_count = channels;
	info->port_type = channels == 1 ? CLAP_PORT_MONO : (channels == 2 ? CLAP_PORT_STEREO : "");
	info->in_place_pair = 0;
	return true;
}

const clap_plugin_audio_ports_t kAudioPorts = {PortsCount, PortsGet};

// --- clap.params ------------------------------------------------------------

uint32_t ParamsCount(const clap_plugin_t* plugin) {
	return static_cast<uint32_t>(GetInstance(plugin)->processor.NumParameters());
}

bool ParamsGetInfo(const clap_plugin_t* plugin, uint32_t param_index,
				   clap_param_info_t* info) {
	const auto& params = GetInstance(plugin)->processor.Parameters();
	if (param_index >= params.size()) return false;
	const auto& p = params[param_index];
	info->id = param_index + 1;
	info->flags = CLAP_PARAM_IS_AUTOMATABLE;
	info->cookie = nullptr;
	const ae::String& disp = p.label.Empty() ? p.name : p.label;
	std::snprintf(info->name, sizeof(info->name), "%s", disp.Std().c_str());
	info->module[0] = '\0';
	info->min_value = p.minValue;
	info->max_value = p.maxValue;
	info->default_value = p.ToReal(p.defaultValue);
	return true;
}

bool ParamsGetValue(const clap_plugin_t* plugin, clap_id param_id, double* out_value) {
	Instance* inst = GetInstance(plugin);
	const auto& params = inst->processor.Parameters();
	if (param_id < 1 || param_id > static_cast<clap_id>(params.size())) return false;
	const auto& p = params[param_id - 1];
	*out_value = p.ToReal(inst->processor.GetParameter(param_id - 1));
	return true;
}

bool ParamsValueToText(const clap_plugin_t* plugin, clap_id param_id, double value,
					   char* out_buffer, uint32_t out_buffer_capacity) {
	const auto& params = GetInstance(plugin)->processor.Parameters();
	if (param_id < 1 || param_id > static_cast<clap_id>(params.size())) return false;
	const auto& p = params[param_id - 1];
	if (!p.unit.Empty())
		std::snprintf(out_buffer, out_buffer_capacity, "%.3f %s", value,
					  p.unit.Std().c_str());
	else
		std::snprintf(out_buffer, out_buffer_capacity, "%.3f", value);
	return true;
}

bool ParamsTextToValue(const clap_plugin_t* plugin, clap_id param_id,
					   const char* param_value_text, double* out_value) {
	const auto& params = GetInstance(plugin)->processor.Parameters();
	if (param_id < 1 || param_id > static_cast<clap_id>(params.size())) return false;
	char* end = nullptr;
	const double v = std::strtod(param_value_text, &end);
	if (end == param_value_text) return false;
	const auto& p = params[param_id - 1];
	*out_value = p.ToNormalized(static_cast<float>(v));
	return true;
}

void ParamsFlush(const clap_plugin_t* plugin, const clap_input_events_t* in,
				 const clap_output_events_t*) {
	ApplyEvents(GetInstance(plugin), in);
}

const clap_plugin_params_t kParamsExt = {ParamsCount, ParamsGetInfo, ParamsGetValue,
										 ParamsValueToText, ParamsTextToValue, ParamsFlush};

// --- clap.state -------------------------------------------------------------
// Session recall blob: one normalized double per parameter.

bool WriteAll(const clap_ostream_t* stream, const void* data, uint64_t size) {
	const auto* bytes = static_cast<const uint8_t*>(data);
	uint64_t done = 0;
	while (done < size) {
		const int64_t n = stream->write(stream, bytes + done, size - done);
		if (n <= 0) return false;
		done += static_cast<uint64_t>(n);
	}
	return true;
}

bool ReadAll(const clap_istream_t* stream, void* data, uint64_t size) {
	auto* bytes = static_cast<uint8_t*>(data);
	uint64_t done = 0;
	while (done < size) {
		const int64_t n = stream->read(stream, bytes + done, size - done);
		if (n <= 0) return false;
		done += static_cast<uint64_t>(n);
	}
	return true;
}

bool StateSave(const clap_plugin_t* plugin, const clap_ostream_t* stream) {
	Instance* inst = GetInstance(plugin);
	const uint32_t count = static_cast<uint32_t>(inst->processor.NumParameters());
	for (uint32_t i = 0; i < count; ++i) {
		const double v = inst->processor.GetParameter(static_cast<ae::i32>(i));
		if (!WriteAll(stream, &v, sizeof(v))) return false;
	}
	return true;
}

bool StateLoad(const clap_plugin_t* plugin, const clap_istream_t* stream) {
	Instance* inst = GetInstance(plugin);
	const auto& params = inst->processor.Parameters();
	for (uint32_t i = 0; i < params.size(); ++i) {
		double v = params[i].defaultValue;
		if (!ReadAll(stream, &v, sizeof(v))) return false;
		inst->processor.SetParameter(static_cast<ae::i32>(i), static_cast<float>(v));
	}
	return true;
}

const clap_plugin_state_t kStateExt = {StateSave, StateLoad};

// --- clap.note-ports --------------------------------------------------------

uint32_t NotePortsCount(const clap_plugin_t*, bool is_input) {
	return (is_input && AE_EX_IS_SYNTH) ? 1 : 0;
}

bool NotePortsGet(const clap_plugin_t*, uint32_t index, bool is_input,
				  clap_note_port_info_t* info) {
	if (index != 0 || !is_input) return false;
	info->id = 0;
	std::snprintf(info->name, sizeof(info->name), "%s", "Note In");
	info->supported_dialects = CLAP_NOTE_DIALECT_CLAP;
	info->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
	return true;
}

const clap_plugin_note_ports_t kNotePortsExt = {NotePortsCount, NotePortsGet};

const void* PluginGetExtension(const clap_plugin_t*, const char* id) {
	if (std::strcmp(id, CLAP_EXT_AUDIO_PORTS) == 0) return &kAudioPorts;
	if (std::strcmp(id, CLAP_EXT_PARAMS) == 0) return &kParamsExt;
	if (std::strcmp(id, CLAP_EXT_STATE) == 0) return &kStateExt;
	if (std::strcmp(id, CLAP_EXT_NOTE_PORTS) == 0) return &kNotePortsExt;
	return nullptr;
}

// --- clap.plugin-factory ----------------------------------------------------

uint32_t FactoryGetPluginCount(const clap_plugin_factory_t*) { return 1; }

const clap_plugin_descriptor_t* FactoryGetPluginDescriptor(const clap_plugin_factory_t*,
														   uint32_t index) {
	return index == 0 ? &kDescriptor : nullptr;
}

const clap_plugin_t* FactoryCreatePlugin(const clap_plugin_factory_t*, const clap_host_t*,
										 const char* plugin_id) {
	if (std::strcmp(plugin_id, AE_EX_CLAP_ID) != 0) return nullptr;
	auto* plugin = new clap_plugin_t{};
	plugin->desc = &kDescriptor;
	plugin->plugin_data = new Instance();
	plugin->init = PluginInit;
	plugin->destroy = PluginDestroy;
	plugin->activate = PluginActivate;
	plugin->deactivate = PluginDeactivate;
	plugin->start_processing = PluginStartProcessing;
	plugin->stop_processing = PluginStopProcessing;
	plugin->reset = PluginReset;
	plugin->process = PluginProcess;
	plugin->get_extension = PluginGetExtension;
	plugin->on_main_thread = nullptr;
	return plugin;
}

const clap_plugin_factory_t kFactory = {
	FactoryGetPluginCount,
	FactoryGetPluginDescriptor,
	FactoryCreatePlugin,
};

bool EntryInit(const char*) { return true; }
void EntryDeinit() {}
const void* EntryGetFactory(const char* factory_id) {
	if (std::strcmp(factory_id, CLAP_PLUGIN_FACTORY_ID) == 0) return &kFactory;
	return nullptr;
}

} // namespace

extern "C" {

const clap_plugin_entry_t clap_entry = {
	CLAP_VERSION,
	EntryInit,
	EntryDeinit,
	EntryGetFactory,
};

} // extern "C"

#endif // AE_FORMAT_CLAP

#if defined(AE_FORMAT_VST3)
// ---------------------------------------------------------------------------
// VST3 entry point (single-component effect: processor + controller in one)
// ---------------------------------------------------------------------------

// NOTE: vstsinglecomponenteffect.h must come first - it macro-renames
// setState/getState to setEditorState/getEditorState while including the
// edit-controller headers, so those headers must not be included before it.
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "public.sdk/source/vst/vstparameters.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/base/funknownimpl.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ustring.h"

namespace Steinberg {
namespace Vst {
namespace {

static const FUID kProcessorUID(AE_EX_VST3_UID);

// Convert a UTF-8 string into a fixed-size TChar buffer (UTF-16 on Windows,
// UTF-32 elsewhere), with surrogate pairs for code points above U+FFFF.
void Utf8ToTChar(const char* utf8, TChar* out, int32 maxChars) {
	int32 written = 0;
	const auto* p = reinterpret_cast<const unsigned char*>(utf8);
	while (*p && written < maxChars - 1) {
		uint32_t cp = 0;
		const unsigned char c = *p;
		if (c < 0x80) {
			cp = c;
			++p;
		} else if ((c & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
			cp = ((c & 0x1F) << 6) | (p[1] & 0x3F);
			p += 2;
		} else if ((c & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
			cp = ((c & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
			p += 3;
		} else if ((c & 0xF8) == 0xF0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 &&
				   (p[3] & 0xC0) == 0x80) {
			cp = ((c & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) |
				 (p[3] & 0x3F);
			p += 4;
		} else {
			cp = 0xFFFD;
			++p;
		}
		if (sizeof(TChar) == 2 && cp > 0xFFFF) {
			if (written + 2 >= maxChars) break;
			cp -= 0x10000;
			out[written++] = static_cast<TChar>(0xD800 + (cp >> 10));
			out[written++] = static_cast<TChar>(0xDC00 + (cp & 0x3FF));
		} else {
			out[written++] = static_cast<TChar>(cp);
		}
	}
	out[written] = 0;
}

SpeakerArrangement ArrangementFor(int32 channels) {
	return SpeakerArrangement(channels == 1 ? SpeakerArr::kMono : SpeakerArr::kStereo);
}

} // namespace

class AeExamplePlugin final : public SingleComponentEffect {
public:
	AeExamplePlugin() = default;

	static FUnknown* createInstance(void* /*context*/) {
		return static_cast<IAudioProcessor*>(new AeExamplePlugin);
	}

	tresult PLUGIN_API initialize(FUnknown* context) SMTG_OVERRIDE {
		const tresult result = SingleComponentEffect::initialize(context);
		if (result != kResultOk) return result;
		if (AE_EX_NUM_INPUTS > 0)
			addAudioInput(STR16("Input"), ArrangementFor(AE_EX_NUM_INPUTS));
		if (AE_EX_NUM_OUTPUTS > 0)
			addAudioOutput(STR16("Output"), ArrangementFor(AE_EX_NUM_OUTPUTS));
		if (AE_EX_IS_SYNTH) addEventInput(STR16("MIDI"));
		const auto& params = processor_.Parameters();
		for (uint32_t i = 0; i < params.size(); ++i) {
			const auto& p = params[i];
			TChar titleBuf[128];
			const ae::String& disp = p.label.Empty() ? p.name : p.label;
			Utf8ToTChar(disp.Std().c_str(), titleBuf, 128);
			TChar unitsBuf[128];
			Utf8ToTChar(p.unit.Std().c_str(), unitsBuf, 128);
			parameters.addParameter(new RangeParameter(
				titleBuf, static_cast<ParamID>(i + 1), unitsBuf, p.minValue, p.maxValue,
				p.ToReal(p.defaultValue), kStepCountContinuous,
				ParameterInfo::kCanAutomate));
		}
		return result;
	}

	tresult PLUGIN_API canProcessSampleSize(int32 symbolicSampleSize) SMTG_OVERRIDE {
		// Examples process 32-bit float only.
		return symbolicSampleSize == kSample32 ? kResultTrue : kResultFalse;
	}

	tresult PLUGIN_API setupProcessing(ProcessSetup& setup) SMTG_OVERRIDE {
		ae::ProcessSpec spec;
		spec.sampleRate = static_cast<ae::u32>(setup.sampleRate);
		spec.numChannels = static_cast<ae::u32>(ae::examples::detail::kChannels);
		spec.maxBlockSize = static_cast<ae::u32>(setup.maxSamplesPerBlock);
		processor_.Prepare(spec);
		return kResultOk;
	}

	tresult PLUGIN_API setBusArrangements(SpeakerArrangement*, int32,
										  SpeakerArrangement*, int32) SMTG_OVERRIDE {
		// Accept the host arrangement; the bus layout is fixed by the example.
		return kResultOk;
	}

	tresult PLUGIN_API process(ProcessData& data) SMTG_OVERRIDE {
		if (data.numSamples == 0 || data.numOutputs == 0) return kResultOk;
		// Host parameter values -> processor (normalized).
		const auto& params = processor_.Parameters();
		for (uint32_t i = 0; i < params.size(); ++i) {
			if (auto* p = parameters.getParameter(static_cast<ParamID>(i + 1)))
				processor_.SetParameter(static_cast<ae::i32>(i),
										static_cast<float>(p->getNormalized()));
		}
		// MIDI note events -> processor voice (sample offsets ignored).
		if (data.inputEvents) {
			const int32 count = data.inputEvents->getEventCount();
			for (int32 i = 0; i < count; ++i) {
				Event ev{};
				if (data.inputEvents->getEvent(i, ev) != kResultOk) continue;
				if (ev.type == Event::kNoteOnEvent)
					processor_.NoteOn(ev.noteOn.pitch,
									  static_cast<float>(ev.noteOn.velocity));
				else if (ev.type == Event::kNoteOffEvent)
					processor_.NoteOff(ev.noteOff.pitch);
			}
		}
		const float* inPtrs[ae::examples::detail::kMaxChannels] = {};
		float* outPtrs[ae::examples::detail::kMaxChannels] = {};
		const int32 numOutCh = data.outputs[0].numChannels;
		const int32 outCount = numOutCh < static_cast<int32>(ae::examples::detail::kMaxChannels)
								   ? numOutCh
								   : static_cast<int32>(ae::examples::detail::kMaxChannels);
		for (int32 ch = 0; ch < outCount; ++ch)
			outPtrs[ch] = data.outputs[0].channelBuffers32[ch];
		if (AE_EX_NUM_INPUTS > 0 && data.numInputs > 0) {
			const int32 numInCh = data.inputs[0].numChannels;
			const int32 inCount =
				numInCh < static_cast<int32>(ae::examples::detail::kMaxChannels)
					? numInCh
					: static_cast<int32>(ae::examples::detail::kMaxChannels);
			for (int32 ch = 0; ch < inCount; ++ch)
				inPtrs[ch] = data.inputs[0].channelBuffers32[ch];
		}
		const float* const* inputs =
			(AE_EX_NUM_INPUTS > 0) ? static_cast<const float* const*>(inPtrs) : nullptr;
		processor_.ProcessBlock(inputs, outPtrs, static_cast<ae::u32>(outCount),
								static_cast<ae::u32>(data.numSamples));
		return kResultOk;
	}

	tresult PLUGIN_API setState(IBStream* state) SMTG_OVERRIDE {
		const auto& params = processor_.Parameters();
		for (uint32_t i = 0; i < params.size(); ++i) {
			double v = params[i].defaultValue;
			int32 read = 0;
			if (state->read(&v, sizeof(v), &read) != kResultOk || read != sizeof(v))
				return kResultFalse;
			processor_.SetParameter(static_cast<ae::i32>(i), static_cast<float>(v));
			if (auto* p = parameters.getParameter(static_cast<ParamID>(i + 1)))
				p->setNormalized(v);
		}
		return kResultOk;
	}

	tresult PLUGIN_API getState(IBStream* state) SMTG_OVERRIDE {
		const auto& params = processor_.Parameters();
		for (uint32_t i = 0; i < params.size(); ++i) {
			double v = params[i].defaultValue;
			if (auto* p = parameters.getParameter(static_cast<ParamID>(i + 1)))
				v = p->getNormalized();
			int32 written = 0;
			if (state->write(&v, sizeof(v), &written) != kResultOk) return kResultFalse;
		}
		return kResultOk;
	}

	OBJ_METHODS(AeExamplePlugin, SingleComponentEffect)
	REFCOUNT_METHODS(SingleComponentEffect)

private:
	AE_EX_PROCESSOR_TYPE processor_;
};

} // namespace Vst
} // namespace Steinberg

BEGIN_FACTORY_DEF(AE_EX_VENDOR, AE_EX_URL, AE_EX_EMAIL)
DEF_CLASS2(INLINE_UID_FROM_FUID(Steinberg::Vst::kProcessorUID),
		   PClassInfo::kManyInstances,
		   kVstAudioEffectClass, // macro (string literal), must stay unqualified
		   AE_EX_NAME,
		   0, // single-component effects are not distributable
		   AE_EX_VST3_CATEGORY,
		   AE_EX_VERSION,
		   kVstVersionString, // macro (string literal), must stay unqualified
		   Steinberg::Vst::AeExamplePlugin::createInstance)
END_FACTORY

#endif // AE_FORMAT_VST3

#if defined(AE_FORMAT_STANDALONE)
// ---------------------------------------------------------------------------
// Standalone console app: renders/processes WAV files without a DAW.
//   <name> [input.wav] [output.wav]
// With no input it renders a demo signal (440 Hz sine for effects, a short
// note melody for synths) through the processor at its default parameters.
// No audio device is opened.
// ---------------------------------------------------------------------------
namespace {

struct AeExWavData {
	ae::u32 sampleRate = 48000;
	ae::u32 channels = 0;
	std::vector<float> samples; // interleaved
};

ae::u32 AeExReadU32(const unsigned char* p) {
	return static_cast<ae::u32>(p[0]) | (static_cast<ae::u32>(p[1]) << 8) |
		   (static_cast<ae::u32>(p[2]) << 16) | (static_cast<ae::u32>(p[3]) << 24);
}

uint16_t AeExReadU16(const unsigned char* p) {
	return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

// Minimal WAV reader: PCM16 and float32, interleaved. Returns false on any
// unsupported/malformed file.
bool AeExReadWav(const char* path, AeExWavData& out) {
	FILE* f = std::fopen(path, "rb");
	if (!f) return false;
	std::fseek(f, 0, SEEK_END);
	const long size = std::ftell(f);
	std::fseek(f, 0, SEEK_SET);
	if (size < 44) { std::fclose(f); return false; }
	std::vector<unsigned char> bytes(static_cast<size_t>(size));
	if (std::fread(bytes.data(), 1, bytes.size(), f) != bytes.size()) {
		std::fclose(f);
		return false;
	}
	std::fclose(f);
	if (std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
		std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
		return false;
	uint16_t format = 0, channels = 0, bits = 0;
	ae::u32 sampleRate = 0;
	const unsigned char* data = nullptr;
	ae::u32 dataBytes = 0;
	for (size_t off = 12; off + 8 <= bytes.size();) {
		const unsigned char* chunk = bytes.data() + off;
		const ae::u32 chunkSize = AeExReadU32(chunk + 4);
		if (std::memcmp(chunk, "fmt ", 4) == 0 && chunkSize >= 16 &&
			off + 8 + 16 <= bytes.size()) {
			format = AeExReadU16(chunk + 8);
			channels = AeExReadU16(chunk + 10);
			sampleRate = AeExReadU32(chunk + 12);
			bits = AeExReadU16(chunk + 22);
		} else if (std::memcmp(chunk, "data", 4) == 0) {
			data = chunk + 8;
			dataBytes = chunkSize;
			if (off + 8 + dataBytes > bytes.size())
				dataBytes = static_cast<ae::u32>(bytes.size() - (off + 8));
		}
		off += 8 + chunkSize + (chunkSize & 1u);
	}
	if (!data || channels == 0 || sampleRate == 0) return false;
	const bool isPcm16 = (format == 1 && bits == 16);
	const bool isFloat = (format == 3 && bits == 32);
	if (!isPcm16 && !isFloat) return false;
	const ae::u32 frameBytes = channels * (isPcm16 ? 2u : 4u);
	const ae::u32 frames = dataBytes / frameBytes;
	out.sampleRate = sampleRate;
	out.channels = channels;
	out.samples.resize(static_cast<size_t>(frames) * channels);
	for (ae::u32 i = 0; i < frames * channels; ++i) {
		if (isPcm16) {
			const int16_t v = static_cast<int16_t>(AeExReadU16(data + i * 2));
			out.samples[i] = static_cast<float>(v) / 32768.0f;
		} else {
			float v = 0.0f;
			std::memcpy(&v, data + i * 4, 4);
			out.samples[i] = v;
		}
	}
	return true;
}

void AeExWriteU32(FILE* f, ae::u32 v) {
	const unsigned char b[4] = {static_cast<unsigned char>(v),
								static_cast<unsigned char>(v >> 8),
								static_cast<unsigned char>(v >> 16),
								static_cast<unsigned char>(v >> 24)};
	std::fwrite(b, 1, 4, f);
}

void AeExWriteU16(FILE* f, uint16_t v) {
	const unsigned char b[2] = {static_cast<unsigned char>(v),
								static_cast<unsigned char>(v >> 8)};
	std::fwrite(b, 1, 2, f);
}

// PCM16 WAV writer (interleaved float in [-1, 1]).
bool AeExWriteWav(const char* path, const AeExWavData& in) {
	FILE* f = std::fopen(path, "wb");
	if (!f) return false;
	const ae::u32 dataBytes = static_cast<ae::u32>(in.samples.size() * 2);
	const ae::u32 byteRate = in.sampleRate * in.channels * 2;
	std::fwrite("RIFF", 1, 4, f);
	AeExWriteU32(f, 36 + dataBytes);
	std::fwrite("WAVE", 1, 4, f);
	std::fwrite("fmt ", 1, 4, f);
	AeExWriteU32(f, 16);
	AeExWriteU16(f, 1); // PCM
	AeExWriteU16(f, static_cast<uint16_t>(in.channels));
	AeExWriteU32(f, in.sampleRate);
	AeExWriteU32(f, byteRate);
	AeExWriteU16(f, static_cast<uint16_t>(in.channels * 2));
	AeExWriteU16(f, 16);
	std::fwrite("data", 1, 4, f);
	AeExWriteU32(f, dataBytes);
	for (float s : in.samples) {
		if (s > 1.0f) s = 1.0f;
		if (s < -1.0f) s = -1.0f;
		AeExWriteU16(f, static_cast<uint16_t>(static_cast<int16_t>(s * 32767.0f)));
	}
	const bool ok = std::fclose(f) == 0;
	return ok;
}

} // namespace

int main(int argc, char** argv) {
	const char* inPath = argc > 1 ? argv[1] : nullptr;
	const char* outPath = argc > 2 ? argv[2] : AE_EX_NAME "_standalone.wav";

	AeExWavData in;
	const bool haveInput = inPath && AeExReadWav(inPath, in);
	if (inPath && !haveInput) {
		std::fprintf(stderr, "error: cannot read '%s' (PCM16/float32 WAV supported)\n", inPath);
		return 1;
	}
	const ae::u32 sampleRate = haveInput ? in.sampleRate : 48000;
	ae::u32 channels = haveInput ? in.channels
								 : static_cast<ae::u32>(AE_EX_NUM_OUTPUTS > 0 ? AE_EX_NUM_OUTPUTS : 2);
	if (channels == 0) channels = 2;
	if (channels > 16) channels = 16;

	// Build the input signal (planar). Synths render the demo melody into
	// zeroed buffers; effects process the input file or a demo sine.
	ae::u32 frames = 0;
	std::vector<std::vector<float>> planar;
	if (AE_EX_IS_SYNTH) {
		frames = sampleRate * 8 / 5; // 4 notes x 0.4 s
		planar.assign(channels, std::vector<float>(frames, 0.0f));
	} else if (haveInput) {
		frames = static_cast<ae::u32>(in.samples.size() / channels);
		planar.assign(channels, std::vector<float>(frames, 0.0f));
		for (ae::u32 i = 0; i < frames; ++i)
			for (ae::u32 c = 0; c < channels; ++c)
				planar[c][i] = in.samples[static_cast<size_t>(i) * channels + c];
	} else {
		frames = sampleRate; // 1 s demo sine at -6 dB
		planar.assign(channels, std::vector<float>(frames, 0.0f));
		for (ae::u32 i = 0; i < frames; ++i) {
			const float v = 0.5f * static_cast<float>(std::sin(6.283185307179586 * 440.0 *
				static_cast<double>(i) / static_cast<double>(sampleRate)));
			for (ae::u32 c = 0; c < channels; ++c) planar[c][i] = v;
		}
	}

	AE_EX_PROCESSOR_TYPE processor;
	ae::ProcessSpec spec;
	spec.sampleRate = sampleRate;
	spec.numChannels = channels;
	spec.maxBlockSize = 4096;
	processor.Prepare(spec);

	const ae::u32 blockSize = 4096;
	const ae::u32 noteLen = sampleRate * 2 / 5;
	const int notes[4] = {60, 64, 67, 72};
	int currentNote = -1;
	for (ae::u32 pos = 0; pos < frames; pos += blockSize) {
		const ae::u32 n = (frames - pos < blockSize) ? (frames - pos) : blockSize;
		if (AE_EX_IS_SYNTH) {
			const int idx = static_cast<int>(pos / noteLen);
			if (idx != currentNote) {
				if (currentNote >= 0) processor.NoteOff(notes[currentNote]);
				if (idx < 4) processor.NoteOn(notes[idx], 0.9f);
				currentNote = idx;
			}
		}
		const float* inPtrs[16] = {};
		float* outPtrs[16] = {};
		for (ae::u32 c = 0; c < channels; ++c) {
			inPtrs[c] = planar[c].data() + pos;
			outPtrs[c] = planar[c].data() + pos;
		}
		processor.ProcessBlock(AE_EX_IS_SYNTH ? nullptr : inPtrs, outPtrs, channels, n);
	}
	if (AE_EX_IS_SYNTH && currentNote >= 0 && currentNote < 4)
		processor.NoteOff(notes[currentNote]);

	AeExWavData out;
	out.sampleRate = sampleRate;
	out.channels = channels;
	out.samples.resize(static_cast<size_t>(frames) * channels);
	for (ae::u32 i = 0; i < frames; ++i)
		for (ae::u32 c = 0; c < channels; ++c)
			out.samples[static_cast<size_t>(i) * channels + c] = planar[c][i];

	if (!AeExWriteWav(outPath, out)) {
		std::fprintf(stderr, "error: cannot write '%s'\n", outPath);
		return 1;
	}
	const double seconds = channels > 0
		? static_cast<double>(frames) / static_cast<double>(sampleRate)
		: 0.0;
	std::printf("%s standalone: wrote %s (%u Hz, %u ch, %.2f s)\n",
				AE_EX_NAME, outPath, sampleRate, channels, seconds);
	return 0;
}

#endif // AE_FORMAT_STANDALONE
