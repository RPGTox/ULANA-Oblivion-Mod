#pragma once
// SPDX-License-Identifier: MIT
//
// World context: the three reserved block keys of a context_update without a character (location, time,
// weather), which fill the prompts' {location}, {time} / {time_group} and {weather}. Kept with a conversation's
// lifetime ("ttl": "conversation") and high priorities, so the prompt budget does not cut them first.

#include <cstdint>
#include <string>
#include <vector>

#include "core/Facts.h"

namespace core
{
	inline constexpr const char* kLocationKey = "location";
	inline constexpr const char* kTimeKey = "time";
	inline constexpr const char* kWeatherKey = "weather";

	inline constexpr const char* kWorldKeys[] = { kLocationKey, kTimeKey, kWeatherKey };

	// "21:15" (minutes rounded down); "" when the hour is unknown.
	std::string TimeText(double a_hour);
	// The whole hour, -1 when unknown.
	int WholeHour(double a_hour);

	// One sentence for an Oblivion weather (WTHR DATA): its classification flags (0x01 pleasant, 0x02 cloudy,
	// 0x04 rainy, 0x08 snow; none for the Oblivion planes' storms), its lightning frequency (255 = none) and
	// its daytime far fog distance (game units). "" when the weather says nothing to tell.
	std::string WeatherText(std::uint8_t a_classification, std::uint8_t a_lightningFrequency, float a_fogDayFar);

	// capabilities.context.world: the three keys, each with what this game sends for it.
	json WorldDeclaration();

	// A world block: its key's priority (location 90, time 80, weather 60), "ttl": "conversation". An empty text
	// removes the block ULANA holds.
	ContextBlock WorldBlock(const std::string& a_key, std::string a_text);
}
