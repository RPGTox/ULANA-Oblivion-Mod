// SPDX-License-Identifier: MIT
#include "features/VanillaLines.h"

#include "core/Manifest.h"
#include "core/Messages.h"

namespace features
{
	void VanillaLines::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Game().SubscribeVanillaLines([this](const game::VanillaLine& a_l) { OnLine(a_l); });
	}

	std::string VanillaLines::AddressOf(game::ActorId a_actor)
	{
		if (a_actor == game::kNoActor) return {};
		const auto f = Game().FactsOf(a_actor);
		if (a_actor == Game().Host()) return f.name;
		const auto who = Roster().AddressesOf(f);
		return who.empty() ? std::string() : who.front();
	}

	void VanillaLines::Send(const std::string& a_speaker, const std::string& a_text, const std::string& a_listener)
	{
		const auto blacklist = core::BlacklistEntries(Settings().Text(core::manifest::id::kVanillaDialogueBlacklist));
		if (core::Blacklisted(a_text, blacklist)) {
			core::log::Debug("vanilla line of {} not sent (blacklist): {}", a_speaker, a_text);
			return;
		}
		core::log::Info("vanilla line {}: {}", a_speaker, a_text);
		Link().Request("vanilla_line", core::msg::VanillaLine(a_speaker, a_text, a_listener));
	}

	void VanillaLines::OnLine(const game::VanillaLine& a_l)
	{
		if (!Link().Connected() || !Roster().Running() || !Link().GetState().Tracked(core::manifest::kind::kVanillaDialogue)) return;
		const std::string speaker = AddressOf(a_l.speaker);
		if (speaker.empty() || a_l.text.empty()) return;  // ULANA only takes a participant's or the player's lines
		const std::string listener = AddressOf(a_l.listener);
		// In the dialogue menu: the player's choice first, then the answer.
		if (!a_l.choice.empty() && !listener.empty()) Send(listener, a_l.choice, speaker);
		Send(speaker, a_l.text, listener);
	}
}
