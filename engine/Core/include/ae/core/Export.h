#pragma once

// ---------------------------------------------------------------------------
// audioEngine SDK symbol visibility / linkage.
//
// This is the single, canonical pattern used by every ae_* module. Each module
// exposes AE_<MODULE>_API in terms of the shared AE_STATIC / AE_SHARED machinery
// below, so public headers stay identical whether the SDK is consumed as static
// libraries or as a shared library, on any platform.
//
// Build-time (compiling the SDK):
//   - Shared build defines AE_SHARED  -> symbols are exported.
//   - Static build defines AE_STATIC  -> no linkage marks.
//
// Consumer-time (using the SDK):
//   - Static SDK : AE_STATIC is defined (propagated PUBLIC by the target).
//   - Shared SDK : neither is defined -> symbols are imported.
// ---------------------------------------------------------------------------

#if defined(_WIN32) || defined(__CYGWIN__)
#  if defined(AE_STATIC)
#    define AE_SYMBOL_EXPORT
#    define AE_SYMBOL_IMPORT
#  elif defined(AE_SHARED)
#    define AE_SYMBOL_EXPORT __declspec(dllexport)
#    define AE_SYMBOL_IMPORT __declspec(dllimport)
#  else
#    define AE_SYMBOL_EXPORT
#    define AE_SYMBOL_IMPORT
#  endif
#else
#  if defined(AE_SHARED)
#    define AE_SYMBOL_EXPORT __attribute__((visibility("default")))
#    define AE_SYMBOL_IMPORT
#  else
#    define AE_SYMBOL_EXPORT
#    define AE_SYMBOL_IMPORT
#  endif
#endif

// AE_BUILDING_SDK is defined only while compiling the SDK itself.
#if defined(AE_BUILDING_SDK)
#  define AE_SYMBOL_AE_API AE_SYMBOL_EXPORT
#else
#  define AE_SYMBOL_AE_API AE_SYMBOL_IMPORT
#endif

// Per-module API macros. Add one line per module as the SDK grows.
// Usage in a public header:  class AE_CORE_API MyType { ... };
#define AE_CORE_API    AE_SYMBOL_AE_API
#define AE_AUDIO_API   AE_SYMBOL_AE_API
#define AE_DSP_API     AE_SYMBOL_AE_API
#define AE_MIDI_API    AE_SYMBOL_AE_API
#define AE_GFX_API     AE_SYMBOL_AE_API
#define AE_GUI_API     AE_SYMBOL_AE_API
#define AE_ASSETS_API  AE_SYMBOL_AE_API
#define AE_PLUGIN_API  AE_SYMBOL_AE_API
#define AE_APP_API     AE_SYMBOL_AE_API
#define AE_PROJECT_API AE_SYMBOL_AE_API
#define AE_DESIGNER_API AE_SYMBOL_AE_API
#define AE_AI_API      AE_SYMBOL_AE_API

// AE_DEPRECATED: mark legacy API for future SDK evolution.
#if defined(_MSC_VER)
#  define AE_DEPRECATED(msg) __declspec(deprecated(msg))
#elif defined(__GNUC__) || defined(__clang__)
#  define AE_DEPRECATED(msg) __attribute__((deprecated(msg)))
#else
#  define AE_DEPRECATED(msg)
#endif

// AE_PLATFORM_* : compile-time target platform detection.
#if defined(_WIN32)
#  define AE_PLATFORM_WINDOWS 1
#elif defined(__APPLE__)
#  define AE_PLATFORM_MACOS 1
#elif defined(__linux__)
#  define AE_PLATFORM_LINUX 1
#else
#  define AE_PLATFORM_UNKNOWN 1
#endif