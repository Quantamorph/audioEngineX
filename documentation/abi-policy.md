# audioEngine SDK ABI Policy

Status: **Explicit project policy** (approved during M1.1).
Applies to: all `ae_*` shared-library (DLL) distributions on Windows/MSVC.

## 1. Scope

This policy governs the binary interface (ABI) of the audioEngine SDK when built
as **shared libraries** (`AE_BUILD_SHARED=ON`). Static builds (`AE_BUILD_SHARED=OFF`,
the default) do not export symbols and are not subject to the shared-ABI
constraints below, but consumers must still use a compatible toolchain.

## 2. The C4251 decision (Option A)

`ae::String` (and other exported classes) intentionally contain standard-library
members (e.g. `std::string`). MSVC emits **C4251** ("member needs dll-interface")
for such members in an exported class.

Decision: **suppress C4251 in a controlled, documented way** rather than
introducing PIMPL indirection into `ae::String`.

- The suppression (`/wd4251`) is applied **only** to audioEngine's own targets,
  **only** when `AE_BUILD_SHARED=ON`, via the `ae_build_flags` interface target.
- It is **not** a global, blanket disable for third-party code.
- Rationale: `ae::String`'s simplicity and value semantics are worth more than
  removing the warning through extra indirection.

## 3. ABI assumptions (conditions of support)

The shared-library ABI of audioEngine assumes **all** of the following:

1. **Compatible MSVC toolset** — the SDK and its consumers are built with a
   compatible MSVC compiler version.
2. **Compatible STL version** — the same (or ABI-compatible) standard library.
3. **Compatible CRT settings** — see condition 4.
4. **Consistent runtime library** — the SDK and consumers use the same
   `/MD` (dynamic CRT) or `/MT` (static CRT) setting. Mixing CRT models is
   unsupported.

## 4. What is NOT guaranteed

- audioEngine does **not** claim binary ABI compatibility across arbitrary
  compiler versions, STL versions, or CRT configurations.
- No cross-compiler (e.g. MSVC ↔ MinGW/Clang) ABI compatibility is promised.
- No PIMPL is introduced into `ae::String` at this stage; this may be revisited
  only if a future, deliberate ABI-stability requirement demands it.

## 5. Portability intent

Windows/MSVC is the first supported target. This policy does not preclude
macOS/Linux support; non-MSVC toolchains do not use the C4251 mechanism at all.