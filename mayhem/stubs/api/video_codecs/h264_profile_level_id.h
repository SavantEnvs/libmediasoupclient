// Minimal stand-in for libwebrtc's api/video_codecs/h264_profile_level_id.h, which pulls in the whole
// libwebrtc tree (not buildable here). src/ortc.cpp uses only these three names to match H264 codecs.
// Semantics are a simplified version of libwebrtc's: the profile is the first byte (profile_idc) of the
// 6-hex-digit profile-level-id, the level the last byte; the answer takes the lower level.
#pragma once
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>

namespace webrtc
{
	using CodecParameterMap = std::map<std::string, std::string>;

	namespace stub
	{
		inline bool parseId(const CodecParameterMap& p, unsigned& profile, unsigned& level)
		{
			auto it = p.find("profile-level-id");
			if (it == p.end() || it->second.size() != 6)
				return false;
			for (char c : it->second)
				if (!std::isxdigit(static_cast<unsigned char>(c)))
					return false;
			const unsigned v = static_cast<unsigned>(std::strtoul(it->second.c_str(), nullptr, 16));
			profile          = (v >> 16) & 0xff;
			level            = v & 0xff;
			return true;
		}
	} // namespace stub

	inline bool H264IsSameProfile(const CodecParameterMap& a, const CodecParameterMap& b)
	{
		unsigned pa, la, pb, lb;
		if (!stub::parseId(a, pa, la) || !stub::parseId(b, pb, lb))
			return false;
		return pa == pb;
	}

	inline void H264GenerateProfileLevelIdForAnswer(
	  const CodecParameterMap& local, const CodecParameterMap& remote, CodecParameterMap* answer)
	{
		unsigned pl, ll, pr, lr;
		if (!stub::parseId(local, pl, ll) || !stub::parseId(remote, pr, lr))
			throw std::runtime_error("invalid profile-level-id");
		const unsigned level = ll < lr ? ll : lr;
		char buf[8];
		std::snprintf(buf, sizeof buf, "%02x00%02x", pl, level);
		(*answer)["profile-level-id"] = buf;
	}
} // namespace webrtc
