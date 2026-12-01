#pragma once
#include <cstdint>

namespace ska {
	// The integers of the scripts ("int") : 64 bits everywhere, so that a script computes the same on every platform ("long" has 32 bits in
	// WebAssembly and on Windows)
	using Integer = std::int64_t;
	static_assert(sizeof(Integer) == 8);
}
