// SPDX-License-Identifier: MIT
#include "core/Log.h"

namespace core::log
{
	namespace
	{
		Sink& TheSink()
		{
			static Sink sink;
			return sink;
		}
	}

	void SetSink(Sink a_sink) { TheSink() = std::move(a_sink); }

	void Write(Level a_level, std::string_view a_text)
	{
		if (auto& sink = TheSink()) {
			try {
				sink(a_level, a_text);
			} catch (...) {
				// a log line is never worth a crash
			}
		}
	}
}
