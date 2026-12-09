#pragma once
// SPDX-License-Identifier: MIT
//
// ULANA's voice lines, played by the plugin itself (XAudio2, part of Windows): the clip is heard from the
// speaker's head, panned and attenuated from where the player stands and looks, at the game's voice volume, and
// held while the game is paused. The mod owns each voice, so it knows exactly when it starts and ends.

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "core/Space.h"

namespace game::Voices
{
	using Id = std::uint64_t;  // 0 = none
	using PositionOf = std::function<std::optional<core::Vec3>(std::uint32_t)>;

	// a_actor: whose head the voice comes from. 0 when the clip cannot play (a_why says why).
	Id Play(std::uint32_t a_actor, const std::string& a_clipUtf8, std::string& a_why);
	bool Playing(Id a_id);
	void Release(Id a_id);
	// The game paused (a menu, ULANA's pause): every voice holds, then goes on where it stopped.
	void Hold(bool a_on);
	// Per frame: where the listener is (the player's head, the camera's heading) and the speakers' heads; the
	// game's volumes (0..1).
	void Update(const core::Vec3& a_listener, double a_heading, const PositionOf& a_positionOf, float a_volume);
	// Every voice stops (a load, the main menu).
	void StopAll();
	void Shutdown();
}
