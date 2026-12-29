// Fuzzes mediasoupclient::parseScalabilityMode (src/scalabilityMode.cpp) with an arbitrary string.
#include "scalabilityMode.hpp"
#include <cstddef>
#include <cstdint>
#include <string>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const std::string mode(reinterpret_cast<const char*>(data), size);
	const auto result = mediasoupclient::parseScalabilityMode(mode);
	// Contract: always returns both layer counts.
	if (!result.contains("spatialLayers") || !result.contains("temporalLayers"))
		__builtin_trap();
	return 0;
}
