// Fuzzes the SDP layer the Handlers use on the local PeerConnection's SDP: sdptransform::parse and
// mediasoupclient::Sdp::Utils (extractRtpCapabilities, extractDtlsParameters, getCname, getRtpEncodings,
// addLegacySimulcast). Reaches upstream fixes 83923f96ef and 8c20feb145.
#include "common.hpp"
#include "sdp/Utils.hpp"
#include <sdptransform.hpp>

namespace SdpUtils = mediasoupclient::Sdp::Utils;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const std::string sdp(reinterpret_cast<const char*>(data), size);

	// sdptransform::parse is lenient: it takes any text and builds a JSON object.
	json session = sdptransform::parse(sdp);

	fuzz::guard([&] { (void)SdpUtils::extractRtpCapabilities(session); });
	fuzz::guard([&] { (void)SdpUtils::extractDtlsParameters(session); });

	if (session.contains("media") && session["media"].is_array())
	{
		for (const auto& media : session["media"])
		{
			fuzz::guard([&] { (void)SdpUtils::getCname(media); });
			fuzz::guard([&] { (void)SdpUtils::getRtpEncodings(media); });
			fuzz::guard(
			  [&]
			  {
				  auto copy = media;
				  SdpUtils::addLegacySimulcast(copy, 3);
			  });
		}
	}
	return 0;
}
