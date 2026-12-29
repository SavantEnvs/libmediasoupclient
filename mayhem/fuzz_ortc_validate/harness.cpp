// Fuzzes the ortc validators that run on server-sent JSON (Device::Load, Transport, Consumer, Producer).
// Input: first byte selects the validator, the rest is one JSON document.
#include "common.hpp"
#include "ortc.hpp"

namespace ortc = mediasoupclient::ortc;
using nlohmann::json;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (size < 2)
		return -1;
	json doc;
	if (!fuzz::parseJson(std::string(reinterpret_cast<const char*>(data + 1), size - 1), doc))
		return -1;

	fuzz::guard(
	  [&]
	  {
		  switch (data[0] % 10)
		  {
			  case 0: ortc::validateRtpCapabilities(doc); break;
			  case 1: ortc::validateRtpParameters(doc); break;
			  case 2: ortc::validateSctpCapabilities(doc); break;
			  case 3: ortc::validateSctpParameters(doc); break;
			  case 4: ortc::validateSctpStreamParameters(doc); break;
			  case 5: ortc::validateIceParameters(doc); break;
			  case 6: ortc::validateIceCandidates(doc); break;
			  case 7: ortc::validateDtlsParameters(doc); break;
			  case 8: ortc::validateProducerCodecOptions(doc); break;
			  default: ortc::validateRtpCodecCapability(doc); break;
		  }
	  });
	return 0;
}
