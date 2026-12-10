// ae_audio - module translation unit.
//
// Currently the audio foundation (Sample.h, AudioBuffer.h) is header-only.
// This TU anchors the library target so static/shared linkage and export
// machinery stay uniform across the SDK. Compiled audio components (device
// I/O, the RT callback host) are added here in later M2 sub-milestones.

namespace ae {
namespace audio_detail {
// Anchor symbol: guarantees at least one definition for the library.
void ModuleAnchor() noexcept {}
} // namespace audio_detail
} // namespace ae