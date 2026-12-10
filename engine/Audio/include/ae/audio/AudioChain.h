#pragma once

// audioEngine Audio - a chain of IAudioProcessor nodes rendered in order.
//
// AudioChain runs a fixed sequence of processors on one AudioBuffer. It is the
// minimal building block for an audio graph: still RT-safe (no allocation in
// Process), with all storage reserved in Prepare().
//
// RT CONTRACT: Prepare()/AddNode()/RemoveAll() are setup-time (may allocate).
// Process() is RT-thread-safe: noexcept, no allocation, no locks, no I/O.
//
// The chain does NOT own the nodes; the caller keeps them alive.

#include <ae/core/Types.h>
#include <ae/audio/AudioBuffer.h>
#include <ae/audio/IAudioProcessor.h>

#include <vector>

namespace ae {

class AudioChain final : public IAudioProcessor {
public:
	void Prepare(const ProcessSpec& spec) override {
		spec_ = spec;
		for (IAudioProcessor* node : nodes_)
			node->Prepare(spec);
		prepared_ = true;
	}

	void Process(AudioBufferF& buffer) noexcept override {
		if (!prepared_) return;
		for (IAudioProcessor* node : nodes_)
			node->Process(buffer);
	}

	void Reset() noexcept override {
		for (IAudioProcessor* node : nodes_)
			node->Reset();
	}

	// -- setup-time chain management (NOT RT-safe; call off the audio thread) --
	void AddNode(IAudioProcessor* node) { nodes_.push_back(node); }
	void RemoveAll() { nodes_.clear(); }
	[[nodiscard]] std::size_t NumNodes() const noexcept { return nodes_.size(); }
	[[nodiscard]] const ProcessSpec& Spec() const noexcept { return spec_; }

private:
	std::vector<IAudioProcessor*> nodes_;
	ProcessSpec spec_{};
	bool prepared_ = false;
};

} // namespace ae