// Shared helpers for the libmediasoupclient fuzz harnesses.
#pragma once
#include "MediaSoupClientErrors.hpp"
#include <json.hpp>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace fuzz
{
	// Run `f`, swallowing only the errors the library documents for malformed input: its own
	// MediaSoupClient*Error family and nlohmann::json exceptions. Anything else (std::out_of_range, a
	// sanitizer report, ...) escapes and is a finding.
	template<typename F>
	inline void guard(F&& f)
	{
		try
		{
			f();
		}
		catch (const MediaSoupClientError&)
		{
		}
		catch (const nlohmann::json::exception&)
		{
		}
	}

	// Split the input at '\n' into at most `max` parts (the last part keeps any remaining newlines).
	inline std::vector<std::string> splitLines(const uint8_t* data, size_t size, size_t max)
	{
		std::vector<std::string> parts;
		std::string cur;
		for (size_t i = 0; i < size; ++i)
		{
			if (data[i] == '\n' && parts.size() + 1 < max)
			{
				parts.push_back(cur);
				cur.clear();
			}
			else
			{
				cur.push_back(static_cast<char>(data[i]));
			}
		}
		parts.push_back(cur);
		return parts;
	}

	// Parse JSON without exceptions; discarded (invalid) -> false.
	inline bool parseJson(const std::string& s, nlohmann::json& out)
	{
		out = nlohmann::json::parse(s, nullptr, false);
		return !out.is_discarded();
	}
} // namespace fuzz
