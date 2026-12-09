// SPDX-License-Identifier: MIT
#include "features/Commands.h"

#include <algorithm>

#include "core/Address.h"
#include "core/Keys.h"
#include "core/Messages.h"

namespace features
{
	using core::json;
	namespace id = core::manifest::id;
	using game::Command;

	void Commands::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		RefreshKeys();
		Settings().OnChanged([this](const std::vector<std::string>& a_changed) {
			for (const auto& c : a_changed) {
				if (c == id::kAddKey || c == id::kRemoveKey || c == id::kEndKey || c == id::kAddCompanionsKey) {
					RefreshKeys();
					break;
				}
			}
			for (const auto& c : a_changed) {
				if (c == id::kGivePowers) {
					RefreshEntryPoints();
					break;
				}
			}
		});
		Game().SubscribeKeys([this](const core::KeyChord& a_chord) { OnKey(a_chord); });
		Game().SubscribeCommands([this](Command a_command, game::ActorId a_actor) { Run(a_command, a_actor); });
	}

	void Commands::RefreshKeys()
	{
		_bindings.clear();
		const std::pair<const char*, Command> keys[] = {
			{ id::kAddKey, Command::kAdd },
			{ id::kRemoveKey, Command::kRemove },
			{ id::kEndKey, Command::kEnd },
			{ id::kAddCompanionsKey, Command::kAddCompanions },
		};
		for (const auto& [setting, command] : keys) {
			const auto& name = Settings().Text(setting);
			if (name.empty()) continue;  // unbound
			if (auto chord = core::ParseKey(name)) {
				_bindings.emplace_back(*chord, command);
				core::log::Info("{}: bound to {} (scan code 0x{:02X}, shift {} ctrl {} alt {} altgr {})", setting, name,
					chord->code, chord->shift, chord->ctrl, chord->alt, chord->altGr);
			} else {
				core::log::Warn("{}: unknown key name '{}', that key is not bound", setting, name);
			}
		}
	}

	void Commands::OnKey(const core::KeyChord& a_chord)
	{
		// The most specific binding the chord fires (Shift+L over L when Shift is held); bindings as specific
		// as it all run.
		int best = -1;
		for (const auto& [chord, command] : _bindings) best = std::max(best, core::MatchScore(chord, a_chord));
		if (best < 0) return;
		if (const auto blocker = Game().InputBlocker(); !blocker.empty()) {
			core::log::Debug("key 0x{:02X}: not run ({})", a_chord.code, blocker);
			return;
		}
		for (const auto& [chord, command] : _bindings) {
			if (core::MatchScore(chord, a_chord) != best) continue;
			core::log::Debug("key 0x{:02X}: running its command", a_chord.code);
			Run(command);
		}
	}

	void Commands::RefreshEntryPoints()
	{
		_entryPointsPending = !Game().GiveEntryPoints(Settings().Bool(id::kGivePowers));
	}

	void Commands::Tick(core::GameClock::time_point)
	{
		if (_entryPointsPending) RefreshEntryPoints();
	}

	void Commands::NotifyOnce(const std::string& a_text)
	{
		const auto now = core::GameClock::clock::now();
		auto& last = _notified[a_text];
		if (last != core::GameClock::time_point{} && now - last < std::chrono::seconds(5)) return;
		last = now;
		Game().Notify(a_text);
	}

	void Commands::Add(const std::vector<game::ActorId>& a_actors)
	{
		std::vector<core::Facts> facts;
		for (auto a : a_actors) {
			auto f = _characters.FactsOf(a);
			if (f.name.empty()) continue;
			Roster().RememberName(core::Who(f), f.name);
			facts.push_back(std::move(f));
		}
		if (facts.empty()) {
			Game().Notify(core::texts::CannotTalk(""));
			return;
		}
		_characters.SendNow();  // the player's facts are current before the request
		Link().Request("add_character", core::msg::AddCharacter(facts), [](const json& r) {
			core::log::Debug("add_character: {}", r.value("code", "?"));
		});
	}

	void Commands::Run(Command a_command, game::ActorId a_actor)
	{
		if (!Link().Connected()) {
			NotifyOnce(core::texts::NotRunning());  // no request is sent: ULANA cannot say it
			return;
		}
		const bool dialogueFirst = Settings().Text(id::kTargetMode) != core::manifest::kTargetCrosshairOnly;
		auto target = [&] { return a_actor != game::kNoActor ? a_actor : Game().Target(dialogueFirst); };
		switch (a_command) {
		case Command::kAdd:
			{
				const auto t = target();
				if (t == game::kNoActor) {
					Game().Notify(core::texts::NobodyTargeted());
				} else if (!Game().CanTalk(t)) {
					Game().Notify(core::texts::CannotTalk(Game().NameOf(t)));
				} else {
					Add({ t });
				}
				break;
			}
		case Command::kRemove:
			{
				// Only a participant target is removed; otherwise nothing is sent (End ends a conversation).
				const auto t = target();
				const auto who = t == game::kNoActor ? std::vector<std::string>{} : Roster().AddressesOf(Game().FactsOf(t));
				if (who.empty()) {
					core::log::Debug("remove: no participant targeted, nothing sent");
					break;
				}
				Link().Request("remove_character", core::msg::RemoveCharacter({ who.front() }, ""), [](const json& r) {
					core::log::Debug("remove_character: {}", r.value("code", "?"));
				});
				break;
			}
		case Command::kEnd:
			Link().Request("end_conversation", core::msg::EndConversation(""), [](const json& r) {
				core::log::Debug("end_conversation: {}", r.value("code", "?"));
			});
			break;
		case Command::kAddCompanions:
			AddFollowers(false);
			break;
		}
	}

	bool Commands::AddFollowers(bool a_quiet)
	{
		const double radius = Settings().Float(id::kAddCompanionsRadiusM);
		const auto host = Game().Host();
		std::vector<game::ActorId> add;
		bool any = false;
		for (auto a : Game().Followers()) {
			const double d = Game().DistanceM(host, a);
			if (d < 0 || d > radius) continue;
			any = true;
			if (!Roster().Contains(Game().FactsOf(a))) add.push_back(a);
		}
		if (add.empty()) {
			if (!a_quiet) Game().Notify(any ? core::texts::CompanionsAlreadyIn(Ctx().terms) : core::texts::NoCompanionNearby(Ctx().terms));
			return false;
		}
		Add(add);
		return true;
	}
}
