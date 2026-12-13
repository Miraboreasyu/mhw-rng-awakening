#pragma once

#include "mhw_rng_api.h"

namespace awakening::cli {
void __fastcall complete(const char*, int argc, const char* const* argv, const char* prefix,
                         MhwRngCompletionSinkFn add, void* sink, void*) noexcept;
}
