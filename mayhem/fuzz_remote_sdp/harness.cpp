// Fuzzes mediasoupclient::Sdp::RemoteSdp (src/sdp/RemoteSdp.cpp, MediaSection.cpp), which builds the remote
// SDP from the server's ICE/DTLS/SCTP/RTP JSON, then sdptransform::write via GetSdp.
// Input: 7 single-line JSON documents separated by '\n': iceParameters, iceCandidates, dtlsParameters,
// sctpParameters, offer media object, offer RtpParameters, answer RtpParameters.
#include "common.hpp"
#include "ortc.hpp"
#include "sdp/RemoteSdp.hpp"
#include <memory>

namespace ortc = mediasoupclient::ortc;
using nlohmann::json;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	const auto parts = fuzz::splitLines(data, size, 7);
	if (parts.size() != 7)
		return -1;
	json d[7];
	for (size_t i = 0; i < 7; ++i)
		if (!fuzz::parseJson(parts[i], d[i]))
			return -1;

	// Device::CreateSendTransport/CreateRecvTransport (Device.cpp) validate these before the Transport builds its RemoteSdp.
	try
	{
		ortc::validateIceParameters(d[0]);
		ortc::validateIceCandidates(d[1]);
		ortc::validateDtlsParameters(d[2]);
		if (!d[3].is_null())
			ortc::validateSctpParameters(d[3]);
	}
	catch (const MediaSoupClientError&)
	{
		return -1;
	}
	catch (const nlohmann::json::exception&)
	{
		return -1;
	}

	std::unique_ptr<mediasoupclient::Sdp::RemoteSdp> remote;
	fuzz::guard([&] { remote = std::make_unique<mediasoupclient::Sdp::RemoteSdp>(d[0], d[1], d[2], d[3]); });
	if (!remote)
		return 0;

	fuzz::guard([&] { (void)remote->GetSdp(); });
	fuzz::guard([&] { remote->SendSctpAssociation(d[4]); });
	fuzz::guard([&] { (void)remote->GetSdp(); });
	fuzz::guard([&] { remote->RecvSctpAssociation(); });
	fuzz::guard([&] { remote->Send(d[4], "", d[5], d[6], nullptr); });
	fuzz::guard([&] { (void)remote->GetSdp(); });
	fuzz::guard([&] { remote->Receive("mid-r", "video", d[5], "stream", "track"); });
	fuzz::guard([&] { remote->UpdateIceParameters(d[0]); });
	fuzz::guard([&] { remote->UpdateDtlsRole("client"); });
	fuzz::guard([&] { remote->PauseMediaSection("mid-r"); });
	fuzz::guard([&] { remote->ResumeReceivingMediaSection("mid-r"); });
	fuzz::guard([&] { remote->CloseMediaSection("mid-r"); });
	fuzz::guard([&] { (void)remote->GetSdp(); });
	return 0;
}
