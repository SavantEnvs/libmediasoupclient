// Fuzzes the ortc capability negotiation Device::Load performs: validateRtpCapabilities on the local and
// the server's (remote) capabilities, getExtendedRtpCapabilities, then the derived queries.
// Input: two single-line JSON documents separated by '\n' (local caps, remote/router caps).
#include "common.hpp"
#include "ortc.hpp"

namespace ortc = mediasoupclient::ortc;
using nlohmann::json;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const auto parts = fuzz::splitLines(data, size, 2);
	json local, remote;
	if (parts.size() != 2 || !fuzz::parseJson(parts[0], local) || !fuzz::parseJson(parts[1], remote))
		return -1;

	// Device::Load validates both capability sets before negotiating; invalid ones never reach it.
	try
	{
		ortc::validateRtpCapabilities(local);
		ortc::validateRtpCapabilities(remote);
	}
	catch (const MediaSoupClientError&)
	{
		return -1;
	}
	catch (const nlohmann::json::exception&)
	{
		return -1;
	}

	json extended;
	bool ok = false;
	fuzz::guard(
	  [&]
	  {
		  extended = ortc::getExtendedRtpCapabilities(local, remote);
		  ok       = true;
	  });
	if (!ok)
		return 0;

	fuzz::guard([&] { (void)ortc::getRecvRtpCapabilities(extended); });
	for (const char* kind : { "audio", "video" })
	{
		fuzz::guard([&] { (void)ortc::getSendingRtpParameters(kind, extended); });
		fuzz::guard([&] { (void)ortc::getSendingRemoteRtpParameters(kind, extended); });
		fuzz::guard([&] { (void)ortc::canSend(kind, extended); });
	}
	fuzz::guard(
	  [&]
	  {
		  auto params = ortc::getSendingRtpParameters("video", extended);
		  (void)ortc::canReceive(params, extended);
		  (void)ortc::generateProbatorRtpParameters(params);
	  });
	return 0;
}
