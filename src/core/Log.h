#pragma once
// SPDX-License-Identifier: MIT
//
// Logging for the code that has no game API (core, link, features). The plugin routes it to its SKSE log, the
// tests to the console. Never throws: a bad format string logs the raw pattern.

#include <format>
#include <functional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

namespace core
{
	using json = nlohmann::json;

	// json -> one line of text (invalid UTF-8 replaced, never throws).
	inline std::string Dump(const json& a_j) { return a_j.dump(-1, ' ', false, json::error_handler_t::replace); }
}

namespace core::log
{
	enum class Level
	{
		kDebug,
		kInfo,
		kWarn,
		kError,
	};

	using Sink = std::function<void(Level, std::string_view)>;
	// Where the lines go (default: nowhere).
	void SetSink(Sink a_sink);
	void Write(Level a_level, std::string_view a_text);

	template <class... Args>
	void Out(Level a_level, std::format_string<Args...> a_fmt, Args&&... a_args)
	{
		std::string text;
		try {
			text = std::format(a_fmt, std::forward<Args>(a_args)...);
		} catch (...) {
			text = std::string(a_fmt.get());
		}
		Write(a_level, text);
	}

	template <class... Args>
	void Debug(std::format_string<Args...> a_fmt, Args&&... a_args) { Out(Level::kDebug, a_fmt, std::forward<Args>(a_args)...); }
	template <class... Args>
	void Info(std::format_string<Args...> a_fmt, Args&&... a_args) { Out(Level::kInfo, a_fmt, std::forward<Args>(a_args)...); }
	template <class... Args>
	void Warn(std::format_string<Args...> a_fmt, Args&&... a_args) { Out(Level::kWarn, a_fmt, std::forward<Args>(a_args)...); }
	template <class... Args>
	void Error(std::format_string<Args...> a_fmt, Args&&... a_args) { Out(Level::kError, a_fmt, std::forward<Args>(a_args)...); }
}
