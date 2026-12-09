// SPDX-License-Identifier: MIT
#include "features/WorldContext.h"

#include "core/Messages.h"

namespace features
{
	using core::json;

	void WorldContext::Install(Context& a_ctx)
	{
		Feature::Install(a_ctx);
		Link().On("conversation_started", [this](const json&, const link::Envelope&) {
			_sent.reset();
			SendAll();  // not ready yet: Tick sends them once it is
		});
		Link().On("conversation_ended", [this](const json&, const link::Envelope&) { _sent.reset(); });
		// A key switched on in a conversation is sent at once; one switched off is no longer read.
		Link().OnStateChanged([this] {
			if (_sent && Link().Connected() && Roster().Running() && Game().HostReady()) SendChanges();
		});
	}

	std::optional<WorldContext::Reading> WorldContext::Read(const std::string& a_key)
	{
		if (!Link().WorldContextEnabled(a_key)) return std::nullopt;
		if (a_key == core::kLocationKey) {
			auto place = Game().PlaceName();
			return Reading{ core::WorldBlock(a_key, place), place };
		}
		if (a_key == core::kTimeKey) {
			const double hour = Game().GameHour();
			return Reading{ core::WorldBlock(a_key, core::TimeText(hour)), std::to_string(core::WholeHour(hour)) };
		}
		auto weather = Game().WeatherText();
		return Reading{ core::WorldBlock(a_key, weather), weather };
	}

	std::vector<core::ContextBlock> WorldContext::Current()
	{
		if (!Game().HostReady()) return {};
		std::vector<core::ContextBlock> out;
		std::map<std::string, std::string> sent;
		for (const char* key : core::kWorldKeys) {
			if (auto r = Read(key)) {
				sent[key] = r->compare;
				out.push_back(std::move(r->block));
			}
		}
		_sent = std::move(sent);
		return out;
	}

	void WorldContext::SendAll()
	{
		if (!Link().Running() || !Game().HostReady()) return;
		auto blocks = Current();
		if (!blocks.empty()) Link().Fact("context_update", core::msg::ContextUpdate(blocks));
	}

	void WorldContext::SendChanges()
	{
		std::vector<core::ContextBlock> changed;
		for (const char* key : core::kWorldKeys) {
			auto r = Read(key);
			if (!r) {
				_sent->erase(key);  // off: switched on again, it is sent anew
				continue;
			}
			auto it = _sent->find(key);
			if (it != _sent->end() && it->second == r->compare) continue;
			(*_sent)[key] = r->compare;
			changed.push_back(std::move(r->block));
		}
		if (!changed.empty()) Link().Fact("context_update", core::msg::ContextUpdate(changed));
	}

	void WorldContext::Tick(core::GameClock::time_point a_now)
	{
		if (!Link().Connected() || !Roster().Running() || a_now < _next) return;
		_next = a_now + std::chrono::seconds(1);
		if (!Game().HostReady()) return;
		if (!_sent) {
			SendAll();
		} else {
			SendChanges();
		}
	}
}
