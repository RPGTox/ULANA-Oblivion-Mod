// SPDX-License-Identifier: MIT
#include "core/WorldContext.h"

#include <cmath>
#include <cstdio>

namespace core
{
	int WholeHour(double a_hour)
	{
		if (!(a_hour >= 0) || !std::isfinite(a_hour)) return -1;
		return static_cast<int>(std::floor(a_hour)) % 24;
	}

	std::string TimeText(double a_hour)
	{
		const int h = WholeHour(a_hour);
		if (h < 0) return {};
		int m = static_cast<int>(std::floor((a_hour - std::floor(a_hour)) * 60.0));
		if (m > 59) m = 59;
		char buf[8];
		std::snprintf(buf, sizeof buf, "%02d:%02d", h, m);
		return buf;
	}

	std::string WeatherText(std::uint8_t a_classification, std::uint8_t a_lightningFrequency, float a_fogDayFar)
	{
		const bool lightning = a_lightningFrequency != 255;
		if (a_classification & 0x08) return "It is snowing.";
		if (a_classification & 0x04) return lightning ? "A thunderstorm rages." : "It is raining.";
		// Fog and Cloudy share a class; fog is the one that closes in (Fog: 4096 units, Cloudy: 150000).
		if (a_classification & 0x02) return a_fogDayFar > 0 && a_fogDayFar <= 10000 ? "It is foggy." : "The sky is cloudy.";
		if (a_classification & 0x01) return "The sky is clear.";
		// No class: the storms of the Oblivion planes and of the gates' skies.
		return lightning ? "A red storm darkens the sky." : std::string();
	}

	json WorldDeclaration()
	{
		return json::array({
			{ { "key", kLocationKey }, { "description", "The interior or the city the player character is in (none in the wilderness)." } },
			{ { "key", kTimeKey }, { "description", "The game's clock, as 21:15." } },
			{ { "key", kWeatherKey }, { "description", "The sky over the player character, one sentence (none indoors)." } },
		});
	}

	ContextBlock WorldBlock(const std::string& a_key, std::string a_text)
	{
		const int priority = a_key == kLocationKey ? 90 : a_key == kTimeKey ? 80 : 60;
		return { a_key, std::move(a_text), priority, "conversation" };
	}
}
