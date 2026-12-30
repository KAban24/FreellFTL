#pragma once

// FTL OSDev toolkit — full freestanding bare-metal / kernel foundation.
// Zero syscalls, zero CRT, zero exceptions, zero RTTI, zero heap dependencies.
// Compiles cleanly with -ffreestanding -fno-exceptions -fno-rtti -nostdlib.

#include "config.hpp"
#include "math.hpp"
#include "allocator.hpp"
#include "sync.hpp"
#include "timer.hpp"
#include "random.hpp"
#include "scheduler.hpp"
#include "ramfs.hpp"
#include "backend.hpp"
#include "net.hpp"
#include "net_facade.hpp"

#if defined(__STDC_HOSTED__) && (__STDC_HOSTED__ == 1)
#include "host_backend.hpp"
#endif

namespace ftl::osdev {

inline constexpr bool kExperimental = true;
inline constexpr const char* kVersion = "0.5.2-osdev";

} // namespace ftl::osdev
