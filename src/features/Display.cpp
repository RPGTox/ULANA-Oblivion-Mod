// SPDX-License-Identifier: MIT
#include "features/Display.h"

#include "core/Messages.h"

namespace features
{
	void Display::Schedule()
	{
		_due = true;
		_at = core::GameClock::clock::now() + std::chrono::seconds(3);
	}

	void Display::Tick(core::GameClock::time_point a_now)
	{
		if (!_due || a_now < _at || !Link().Connected() || !Game().HostReady()) return;
		_due = false;
		const bool exclusive = Game().ExclusiveFullscreen();
		Link().Request("display_mode", core::msg::DisplayMode(exclusive));
		if (exclusive && !_warned) {
			_warned = true;
			Game().ShowMessageBox(core::texts::ExclusiveFullscreen());
		}
	}
}
