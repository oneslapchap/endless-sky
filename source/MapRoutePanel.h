/* MapRoutePanel.h
Copyright (c) 2026 by the Endless Sky contributors

Endless Sky is free software: you can redistribute it and/or modify it under the
terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later version.

Endless Sky is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with
this program. If not, see <https://www.gnu.org/licenses/>.
*/

#pragma once

#include "MapPanel.h"

#include <cstddef>
#include <string>
#include <vector>



// A read-only flyover of a plotted route. A separate panel keeps the map's
// original selection, camera and zoom intact throughout playback.
class MapRoutePanel final : public MapPanel {
public:
	MapRoutePanel(PlayerInfo &player, std::vector<TravelLeg> legs);

	void Step() override;
	void Draw() override;


protected:
	bool KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress) override;
	bool Click(int x, int y, MouseButton button, int clicks) override;
	bool Drag(double dx, double dy) override;
	bool Release(int x, int y, MouseButton button) override;
	bool Scroll(double dx, double dy) override;


private:
	void DrawFlight(size_t index, double phase) const;
	std::string SystemName(const System &system) const;
	void DrawControls(size_t index);
	void Seek(double x);

	std::vector<TravelLeg> legs;
	size_t frame = 0;
	size_t duration;
	bool paused = false;
	bool seeking = false;
};
