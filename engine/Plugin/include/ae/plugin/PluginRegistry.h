#pragma once

// audioEngine Plugin - plugin registry (factory + enumeration).
//
// PluginRegistry is the SDK-independent catalogue of plugin factories the host,
// Designer, and AI generator use to enumerate available plugins and create
// instances by id/index. A factory is a plain std::function returning a
// heap-allocated IPluginProcessor; registration happens on the setup/UI thread
// (never RT). The registry owns nothing but the factories - callers own the
// processors they create.
//
// This is the seam a VST3/AU/AAX/CLAP host walks: enumerate descriptions, then
// CreateById to instantiate. It stays fully testable without any plugin SDK.

#include <ae/core/Export.h>
#include <ae/core/String.h>
#include <ae/core/Types.h>
#include <ae/plugin/PluginDescription.h>
#include <ae/plugin/PluginProcessor.h>

#include <functional>
#include <memory>
#include <vector>

namespace ae::plugin {

// Builds a processor instance. Returned pointer is owned by the caller.
using PluginFactory = std::function<std::unique_ptr<IPluginProcessor>()>;

class AE_PLUGIN_API PluginRegistry {
public:
	// Register a factory under a description. Registration order is preserved
	// for enumeration. Returns false if a plugin with the same uniqueId is
	// already registered (ids must be unique within a registry).
	bool Register(PluginDescription desc, PluginFactory factory) noexcept;

	// Number of registered plugins.
	[[nodiscard]] i32 NumPlugins() const noexcept {
		return static_cast<i32>(plugins_.size());
	}

	// Description at enumeration index, or nullptr if out of range.
	[[nodiscard]] const PluginDescription* DescriptionAt(i32 index) const noexcept;

	// Find a description by its 4-char uniqueId, or nullptr.
	[[nodiscard]] const PluginDescription* FindById(const String& uniqueId) const noexcept;

	// Create an instance by enumeration index. nullptr if out of range or the
	// factory is empty.
	[[nodiscard]] std::unique_ptr<IPluginProcessor> CreateAt(i32 index) noexcept;

	// Create an instance by uniqueId. nullptr if not found.
	[[nodiscard]] std::unique_ptr<IPluginProcessor> CreateById(const String& uniqueId) noexcept;

	// Remove all registered plugins.
	void Clear() noexcept { plugins_.clear(); }

private:
	struct Entry {
		PluginDescription desc;
		PluginFactory factory;
	};

	std::vector<Entry> plugins_;
};

} // namespace ae::plugin