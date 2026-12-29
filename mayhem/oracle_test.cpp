// Known-answer functional tests for the libwebrtc-free layers of libmediasoupclient that mayhem/build.sh
// compiles (the upstream Catch2 suite needs libwebrtc and a live PeerConnection, so it cannot run here).
// Built with the project's NORMAL flags; run by mayhem/test.sh from the repo root. Prints
// `ORACLE passed=<n> failed=<m>`.
#include "MediaSoupClientErrors.hpp"
#include "ortc.hpp"
#include "scalabilityMode.hpp"
#include "sdp/RemoteSdp.hpp"
#include "sdp/Utils.hpp"
#include <fstream>
#include <iostream>
#include <sdptransform.hpp>
#include <sstream>

using nlohmann::json;
namespace ortc     = mediasoupclient::ortc;
namespace SdpUtils = mediasoupclient::Sdp::Utils;

static int passed = 0, failed = 0;

#define CHECK(cond)                                                                                \
	do                                                                                             \
	{                                                                                              \
		if (cond)                                                                                  \
			++passed;                                                                              \
		else                                                                                       \
		{                                                                                          \
			++failed;                                                                              \
			std::cerr << "FAILED " << __FILE__ << ":" << __LINE__ << ": " #cond "\n";              \
		}                                                                                          \
	} while (0)

static std::string readFile(const char* path)
{
	std::ifstream f(path);
	if (!f)
	{
		std::cerr << "cannot read " << path << "\n";
		++failed;
	}
	std::stringstream ss;
	ss << f.rdbuf();
	return ss.str();
}

static const char* RouterCaps = R"({
  "codecs": [
    { "mimeType": "audio/opus", "kind": "audio", "clockRate": 48000, "preferredPayloadType": 100,
      "channels": 2, "rtcpFeedback": [], "parameters": { "useinbandfec": 1 } },
    { "mimeType": "video/VP8", "kind": "video", "clockRate": 90000, "preferredPayloadType": 101,
      "rtcpFeedback": [ { "type": "nack" }, { "type": "nack", "parameter": "pli" } ], "parameters": {} },
    { "mimeType": "video/rtx", "kind": "video", "clockRate": 90000, "preferredPayloadType": 102,
      "rtcpFeedback": [], "parameters": { "apt": 101 } }
  ],
  "headerExtensions": [
    { "kind": "audio", "uri": "urn:ietf:params:rtp-hdrext:sdes:mid", "preferredId": 1,
      "preferredEncrypt": false, "direction": "sendrecv" }
  ]
})";

static const char* LocalCaps = R"({
  "codecs": [
    { "mimeType": "audio/opus", "kind": "audio", "clockRate": 48000, "preferredPayloadType": 111,
      "channels": 2, "rtcpFeedback": [], "parameters": { "minptime": 10 } },
    { "mimeType": "video/VP8", "kind": "video", "clockRate": 90000, "preferredPayloadType": 96,
      "rtcpFeedback": [ { "type": "nack" } ], "parameters": {} },
    { "mimeType": "video/rtx", "kind": "video", "clockRate": 90000, "preferredPayloadType": 97,
      "rtcpFeedback": [], "parameters": { "apt": 96 } }
  ],
  "headerExtensions": [
    { "kind": "audio", "uri": "urn:ietf:params:rtp-hdrext:sdes:mid", "preferredId": 4,
      "direction": "sendrecv" }
  ]
})";

static void testScalabilityMode()
{
	auto m = mediasoupclient::parseScalabilityMode("L3T2");
	CHECK(m["spatialLayers"].get<uint32_t>() == 3);
	CHECK(m["temporalLayers"].get<uint32_t>() == 2);
	m = mediasoupclient::parseScalabilityMode("S2T3_KEY");
	CHECK(m["spatialLayers"].get<uint32_t>() == 2);
	CHECK(m["temporalLayers"].get<uint32_t>() == 3);
	m = mediasoupclient::parseScalabilityMode("1T3");
	CHECK(m["spatialLayers"].get<uint32_t>() == 1);
	CHECK(m["temporalLayers"].get<uint32_t>() == 1);
	m = mediasoupclient::parseScalabilityMode("L30T3");
	CHECK(m["spatialLayers"].get<uint32_t>() == 30);
}

static void testSdpUtils()
{
	const auto jssip   = sdptransform::parse(readFile("test/data/jssip.sdp"));
	const auto dtls    = SdpUtils::extractDtlsParameters(jssip);
	CHECK(dtls.at("role") == "auto");
	CHECK(dtls.at("fingerprints").size() == 1);
	CHECK(dtls.at("fingerprints")[0].at("algorithm") == "sha-256");
	CHECK(
	  dtls.at("fingerprints")[0].at("value") ==
	  "79:14:AB:AB:93:7F:07:E8:91:1A:11:16:36:D0:11:66:C4:4F:31:A0:74:46:65:58:70:E5:09:95:48:F4:4B:D9");

	const auto av   = sdptransform::parse(readFile("test/data/audio_video.sdp"));
	const auto caps = SdpUtils::extractRtpCapabilities(av);
	CHECK(caps.at("codecs").size() == 28);
	CHECK(caps["codecs"][0].at("mimeType") == "audio/PCMU");
	CHECK(caps["codecs"][4].at("mimeType") == "video/VP8");
	CHECK(caps["codecs"][4].at("preferredPayloadType").get<int>() == 96);
	CHECK(caps["codecs"][6]["parameters"].at("profile-id").get<int>() == 0);
	CHECK(caps.at("headerExtensions").size() == 9);

	const auto media = R"({ "ssrcs": [
	  { "attribute": "cname", "id": 3142507807, "value": "xP/I5Utgvn9wJsho" },
	  { "attribute": "msid",  "id": 3142507807, "value": "0 audio-track-id" } ] })"_json;
	CHECK(SdpUtils::getCname(media) == "xP/I5Utgvn9wJsho");
	CHECK(SdpUtils::getCname(json::object()).empty());
	const auto enc = SdpUtils::getRtpEncodings(media);
	CHECK(enc.size() == 1);
	CHECK(enc[0].at("ssrc").get<uint32_t>() == 3142507807u);
}

static void testOrtc()
{
	auto router = json::parse(RouterCaps);
	auto local  = json::parse(LocalCaps);
	ortc::validateRtpCapabilities(router);
	ortc::validateRtpCapabilities(local);
	// validate fills in defaults.
	CHECK(router["codecs"][1].contains("parameters"));

	const auto ext = ortc::getExtendedRtpCapabilities(local, router);
	CHECK(ext.at("codecs").size() == 2); // RTX is folded into its media codec
	CHECK(ext["codecs"][0].at("mimeType") == "audio/opus");
	CHECK(ext["codecs"][0].at("localPayloadType").get<int>() == 111);
	CHECK(ext["codecs"][0].at("remotePayloadType").get<int>() == 100);
	CHECK(ext["codecs"][1].at("localPayloadType").get<int>() == 96);
	CHECK(ext["codecs"][1].at("remotePayloadType").get<int>() == 101);
	CHECK(ext["codecs"][1].at("localRtxPayloadType").get<int>() == 97);
	CHECK(ext["codecs"][1].at("remoteRtxPayloadType").get<int>() == 102);
	CHECK(ortc::canSend("audio", ext));
	CHECK(ortc::canSend("video", ext));

	const auto sending = ortc::getSendingRtpParameters("audio", ext);
	CHECK(sending.at("codecs").size() == 1);
	CHECK(sending["codecs"][0].at("payloadType").get<int>() == 111);

	const auto recv = ortc::getRecvRtpCapabilities(ext);
	CHECK(recv.at("codecs").size() == 3);
	CHECK(recv["codecs"][0].at("preferredPayloadType").get<int>() == 100);

	// An invalid capabilities object is rejected with the library's own error.
	auto bad = R"({ "codecs": 5 })"_json;
	bool threw = false;
	try { ortc::validateRtpCapabilities(bad); } catch (const MediaSoupClientError&) { threw = true; }
	CHECK(threw);
}

static void testRemoteSdp()
{
	const auto ice = R"({ "iceLite": true, "password": "yku5ej8nvfaor28lvtrabcx0wkrpkztz",
	                      "usernameFragment": "h3hk1iz6qqlnqlne" })"_json;
	const auto cands = R"([ { "family": "ipv4", "foundation": "udpcandidate", "ip": "9.9.9.9",
	                          "port": 40533, "priority": 1078862079, "protocol": "udp", "type": "host" } ])"_json;
	const auto dtls = R"({ "fingerprints": [ { "algorithm": "sha-256",
	  "value": "A9:F4:E0:D2:74:D3:0F:D9:CA:A5:2F:9F:7F:47:FA:F0:C4:72:DD:73:49:D0:3B:14:90:20:51:30:1B:90:8E:71" } ],
	  "role": "auto" })"_json;
	mediasoupclient::Sdp::RemoteSdp remote(ice, cands, dtls, json());
	const auto parsed = sdptransform::parse(remote.GetSdp());
	CHECK(parsed.at("fingerprint").at("type") == "sha-256");
	CHECK(
	  parsed.at("fingerprint").at("hash") ==
	  "A9:F4:E0:D2:74:D3:0F:D9:CA:A5:2F:9F:7F:47:FA:F0:C4:72:DD:73:49:D0:3B:14:90:20:51:30:1B:90:8E:71");
	CHECK(parsed.at("icelite") == "ice-lite");
	CHECK(parsed.at("groups")[0].at("type") == "BUNDLE");
}

int main()
{
	testScalabilityMode();
	testSdpUtils();
	testOrtc();
	testRemoteSdp();
	std::cout << "ORACLE passed=" << passed << " failed=" << failed << "\n";
	return failed == 0 ? 0 : 1;
}
