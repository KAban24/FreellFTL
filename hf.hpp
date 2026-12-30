#pragma once

// High-frequency/low-latency presets over the shared highload facade.
// Same fluent API as ftl::hl with single-worker, bounded-queue, spin defaults.

#include "hl.hpp"

namespace ftl::hf {

using serverOptions = ftl::hl::serverOptions;
using poolOptions = ftl::hl::poolOptions;
using server = ftl::hl::detail::serverBase<true>;
using pool = ftl::hl::detail::poolBase<true>;

} // namespace ftl::hf
