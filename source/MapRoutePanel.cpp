/* MapRoutePanel.cpp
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

#include "MapRoutePanel.h"

#include "text/Alignment.h"
#include "Angle.h"
#include "Command.h"
#include "text/DisplayText.h"
#include "shader/FillShader.h"
#include "text/Font.h"
#include "text/FontSet.h"
#include "GameData.h"
#include "Government.h"
#include "shader/LineShader.h"
#include "shader/OutlineShader.h"
#include "PlayerInfo.h"
#include "shader/PointerShader.h"
#include "shader/RingShader.h"
#include "Screen.h"
#include "Ship.h"
#include "image/Sprite.h"
#include "shader/SpriteShader.h"
#include "shader/StarField.h"
#include "System.h"
#include "text/Truncate.h"
#include "UI.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace std;

namespace {
	constexpr size_t LEG_FRAMES = 96;

	double SmoothStep(double t)
	{
		t = clamp(t, 0., 1.);
		return t * t * (3. - 2. * t);
	}

	Rectangle Timeline()
	{
		return Rectangle(Point(0., Screen::Bottom() - 58.), Point(min(800, Screen::Width() - 100), 24.));
	}

	const Color lime(.53f, 1.f, .18f);
	const Color pink(1.f, .2f, .62f);
	const Color yellow(1.f, .81f, .09f);
	const Color cyan(.2f, .9f, 1.f);
	const Color ink(.03f, .02f, .09f);
	const Color confetti[] = {lime, pink, yellow, cyan};

	void DrawInvader(const Point &pos, int kind, bool blink)
	{
		auto dot = [&](double x, double y, float radius, const Color &color) {
			RingShader::Draw(pos + Point(x, y), radius, 0.f, color);
		};
		if(kind == 2)
		{
			// A rubber duck in a space helmet.
			dot(0., 0., 34.f, cyan.Transparent(.12f));
			RingShader::Draw(pos, 34.f, 32.f, cyan);
			LineShader::Draw(pos + Point(-11., 9.), pos + Point(10., 9.), 12.f, yellow);
			dot(-7., -7., 13.f, yellow);
			dot(-10., -10., 3.f, ink);
			LineShader::Draw(pos + Point(-17., -4.), pos + Point(-24., -4.), 4.f, Color(1.f, .4f, .04f));
			dot(5., 8., 8.f, Color(1.f, .58f, .08f));
		}
		else if(kind == 3)
		{
			// The hole is also a valid target.
			RingShader::Draw(pos, 29.f, 8.f, Color(.83f, .42f, .12f));
			RingShader::Draw(pos + Point(0., -3.), 27.f, 10.f, pink);
			for(int i = 0; i < 10; ++i)
			{
				Point sprinkle = pos + Angle(36. * i).Unit() * (16. + i % 3 * 3.);
				LineShader::Draw(sprinkle, sprinkle + Angle(i * 75.).Unit() * 4., 1.6f, confetti[i % 4]);
			}
		}
		else
		{
			// Two species, one very small flying saucer.
			const Color &skin = kind ? pink : lime;
			dot(0., -5., 27.f, cyan.Transparent(.18f));
			RingShader::Draw(pos + Point(0., -5.), 27.f, 25.f, cyan);
			dot(0., -4., 19.f, skin);
			for(int side : {-1, 1})
			{
				dot(7 * side, -7., blink ? 2.f : 6.f, ink);
				if(!blink)
					dot(7 * side - 1, -9., 2.f, Color(1.f));
			}
			dot(0., 3., 3.f, ink);
			LineShader::Draw(pos + Point(-24., 14.), pos + Point(24., 14.), 10.f, Color(.38f, .29f, .78f));
			for(int i = -2; i <= 2; ++i)
				dot(i * 12, 14., 3.5f, i % 2 ? yellow : cyan);
		}
	}
}



MapRoutePanel::MapRoutePanel(PlayerInfo &player, vector<TravelLeg> legs)
	: MapPanel(player, SHOW_STARS), legs(std::move(legs)), duration(this->legs.size() * LEG_FRAMES)
{
	zoom.Set(2.75, 0);
	zoom.Step();
	UpdateCache();
}



void MapRoutePanel::Step()
{
	if(!paused && !seeking)
	{
		if(frame < duration)
			++frame;
		if(arcade)
			StepArcade();
	}
}



void MapRoutePanel::Draw()
{
	const size_t index = min(frame / LEG_FRAMES, legs.size() - 1);
	const double phase = static_cast<double>(frame - index * LEG_FRAMES) / LEG_FRAMES;
	const TravelLeg &current = legs[index];
	// Cut between wormhole mouths instead of flying through intervening space.
	double pan = current.isWormhole ? (phase >= .5) : SmoothStep(phase);
	center = -current.from->Position().Lerp(current.to->Position(), pan);

	DrawBackground();
	GameData::Background().Draw(Point());
	DrawLinks();
	FillShader::Fill(Point(), Screen::Dimensions(), Color(0.f, .46f));
	for(const TravelLeg &leg : legs)
		DrawTravelLeg(leg, false);
	DrawSystems();
	DrawFlight(index, phase);
	if(arcade)
		DrawArcade();
	DrawControls(index);
}



void MapRoutePanel::DrawFlight(size_t index, double phase)
{
	const TravelLeg &leg = legs[index];
	const Color &accent = *GameData::Colors().Get("map preview accent");
	const Point from = Zoom() * (leg.from->Position() + center);
	const Point to = Zoom() * (leg.to->Position() + center);

	// Turn at each stop before accelerating away from the star.
	const double progress = SmoothStep((phase - .16) / .76);
	Point position = from.Lerp(to, progress);
	Angle course(to - from);
	if(index && phase < .16)
	{
		Angle previous(leg.from->Position() - legs[index - 1].from->Position());
		course = previous + (course - previous).Degrees() * SmoothStep(phase / .16);
	}

	if(leg.isWormhole)
	{
		position = Point();
		const double pulse = 1. - abs(2. * phase - 1.);
		for(int i = 0; i < 4; ++i)
			RingShader::Draw(position, 30. + (i + 1) * 55. * pulse, 2.f, 1.f, accent.Additive(pulse / (i + 1)));
	}
	else
	{
		// The trail grows and fades with the ship's speed.
		double speed = 4. * progress * (1. - progress);
		if(speed > .01 && position.Distance(from) > 1.)
		{
			const Point tail = position - course.Unit() * min(115. * speed, position.Distance(from));
			LineShader::DrawGradient(tail, position, 7.f, accent.Additive(0.f), accent.Additive(.45f * speed));
			LineShader::DrawGradient(tail, position, 2.f, accent.Additive(0.f), accent.Additive(1.3f * speed));
		}
	}

	// A segmented target ring closes around the arrival system.
	const Point target = leg.isWormhole ? position : to;
	for(int i = 0; i < 4; ++i)
		RingShader::Draw(target, 39. + 10. * (1. - progress), 1.8f, .125f,
			accent.Additive(.85f), 0.f, 90. * (i + phase));

	// Label the target on the side opposite the incoming ship.
	const System &system = leg.isWormhole && phase < .5 ? *leg.from : *leg.to;
	const string &name = SystemName(system);
	const Font &font = FontSet::Get(14);
	const int width = min(180, font.Width(name) + 18);
	Point label = target + Point(0., to.Y() < from.Y() ? -65. : 65.);
	FillShader::Fill(label, Point(width, 24.), *GameData::Colors().Get("map preview background"));
	font.Draw({name, {width, Alignment::CENTER, Truncate::MIDDLE}},
		label - Point(width / 2., font.Height() / 2.), accent);

	shipPosition = position;
	const Ship &ship = *player.Flagship();
	const Sprite *sprite = ship.GetSprite();
	if(sprite && sprite->IsLoaded())
	{
		const Swizzle *swizzle = ship.CustomSwizzle() ? ship.CustomSwizzle() : GameData::PlayerGovernment()->GetSwizzle();
		const float scale = 66.f / max(sprite->Width(), sprite->Height());
		SpriteShader::Draw(sprite, position, scale, swizzle, 0.f, course.Unit());
		OutlineShader::Draw(sprite, position, scale * Point(sprite->Width(), sprite->Height()),
			accent.Additive(.85f), course.Unit());
	}
	else
		PointerShader::Draw(position, course.Unit(), 26.f, 34.f, 17.f, accent);

	if(leg.isWormhole)
		FillShader::Fill(Point(), Screen::Dimensions(), Color(0.f, SmoothStep(1. - abs(phase - .5) * 6.)));
}



string MapRoutePanel::SystemName(const System &system) const
{
	return player.KnowsName(system) ? system.DisplayName() : "Unexplored system";
}



void MapRoutePanel::DrawControls(size_t index)
{
	const TravelLeg &leg = legs[index];
	const Color &accent = *GameData::Colors().Get("map preview accent");
	const Color &background = *GameData::Colors().Get("map preview background");
	const Color &bright = *GameData::Colors().Get("bright");
	const Color &medium = *GameData::Colors().Get("medium");
	const Font &font = FontSet::Get(14);
	const Font &large = FontSet::Get(18);

	// Identify the leg being previewed independently of the selected system on the map.
	FillShader::Fill(Point(0., Screen::Top() + 32.), Point(Screen::Width(), 64.), background);
	const Point left = Screen::TopLeft() + Point(24., 12.);
	const Point right = Screen::TopRight() + Point(-204., 12.);
	font.Draw(arcade ? "ROUTE PREVIEW" : "[A] Show arcade", left, accent);
	font.Draw({player.Flagship()->GivenName(), {180, Truncate::BACK}}, left + Point(0., 20.), bright);
	string counter = "LEG " + to_string(index + 1) + " / " + to_string(legs.size());
	font.Draw({counter, {180, Alignment::RIGHT}}, right, accent);
	string mode = leg.isWormhole ? "Wormhole" : leg.isJump ? "Jump drive" : "Hyperspace link";
	if(!leg.inRange)
		mode = "Beyond fuel range";
	const Color &warning = *GameData::Colors().Get("map travel ok none");
	font.Draw({mode, {180, Alignment::RIGHT}}, right + Point(0., 20.), leg.inRange ? bright : warning.Additive(1.7f));

	const int width = Screen::Width() / 2 - 240;
	const int y = Screen::Top() + 32;
	large.Draw({SystemName(*leg.from), {width, Alignment::RIGHT, Truncate::MIDDLE}},
		Point(-width - 24., y - large.Height() / 2), bright);
	large.Draw({SystemName(*leg.to), {width, Alignment::LEFT, Truncate::MIDDLE}},
		Point(24., y - large.Height() / 2), Color(1.f));
	PointerShader::Draw(Point(0., y), Point(1., 0.), 16.f, 16.f, 8.f, accent);

	FillShader::Fill(Point(0., Screen::Bottom() - 40.), Point(Screen::Width(), 80.), background);
	const Rectangle bar = Timeline();
	const Point start(bar.Left(), bar.Center().Y());
	const Point end(bar.Right(), bar.Center().Y());
	const Point cursor = start.Lerp(end, static_cast<double>(frame) / duration);
	LineShader::Draw(start, end, 1.5f, medium.Additive(.5f));
	if(frame)
		LineShader::Draw(start, cursor, 2.f, accent);
	// Avoid overlapping ticks on unusually long routes.
	if(bar.Width() / legs.size() >= 10.)
		for(size_t i = 0; i <= legs.size(); ++i)
		{
			Point tick = start.Lerp(end, static_cast<double>(i) / legs.size());
			RingShader::Draw(tick, 4.f, 0.f, i * LEG_FRAMES <= frame ? accent : medium.Opaque());
		}
	RingShader::Draw(cursor, 10.f, 0.f, accent.Additive(.35f));
	RingShader::Draw(cursor, 6.f, 0.f, Color(1.f));

	auto button = [&](int x, const string &label, SDL_Keycode key) {
		Rectangle zone(Point(x, Screen::Bottom() - 24.), Point(140., 32.));
		font.Draw({label, {140, Alignment::CENTER}}, zone.TopLeft() + Point(0., (32 - font.Height()) / 2),
			zone.Contains(hoverPoint) ? accent : bright);
		AddZone(zone, key);
	};
	button(-210, "[Left]  Previous", SDLK_LEFT);
	button(-70, frame == duration ? "[Space]  Replay" : paused ? "[Space]  Resume" : "[Space]  Pause", SDLK_SPACE);
	button(70, "[Right]  Next", SDLK_RIGHT);
	button(210, "[Esc]  Back to map", SDLK_ESCAPE);
}



bool MapRoutePanel::KeyDown(SDL_Keycode key, Uint16 mod, const Command &command, bool isNewPress)
{
	if(isNewPress && key == 'a')
		arcade = !arcade;
	else if(isNewPress && key == 'f' && arcade)
		autoFire = !autoFire;
	else if(key == SDLK_LEFT)
		frame = frame < LEG_FRAMES ? 0 : (frame / LEG_FRAMES - 1) * LEG_FRAMES;
	else if(key == SDLK_RIGHT)
		frame = min(duration, (frame / LEG_FRAMES + 1) * LEG_FRAMES);
	else if(isNewPress && key == SDLK_SPACE)
	{
		if(frame == duration)
		{
			frame = 0;
			paused = false;
		}
		else
			paused = !paused;
	}
	else if(isNewPress && (key == SDLK_ESCAPE || key == 'r' || key == 'd' || command.Has(Command::MAP)))
		GetUI().Pop(this);
	return true;
}



void MapRoutePanel::StepArcade()
{
	++ticks;
	if(beamLife)
		--beamLife;

	// Stagger two columns on each side so the flight path stays readable.
	for(size_t i = 0; i < targets.size(); ++i)
	{
		auto &target = targets[i];
		if(target.respawn)
		{
			if(--target.respawn)
				continue;
			target.kind = arcadeRandom() % 4;
		}
		if(ticks == 1)
			target.kind = (i / 2 + i % 2) % 4;
		// Keep a pair of pilots on the radio even when the snacks take over.
		if(i == 0 || i == 5)
			target.kind %= 2;

		double side = i % 2 ? 1. : -1.;
		double wave = ticks * .022 + 13. * i;
		double x = Screen::Width() * (i / 2 % 2 ? .23 : .37) + 60. * sin(wave);
		double y = (static_cast<int>(i / 2) - 2) * (Screen::Height() - 330.) / 4.;
		target.position = Point(side * x, y + 34. * cos(wave * 1.4));
	}

	if(autoFire && ticks % 36 == 0)
		Fire(targets[(ticks / 36 * 7) % targets.size()].position);
}



void MapRoutePanel::Fire(const Point &aim)
{
	beamEnd = aim;
	beamLife = 12;
	for(auto &target : targets)
		if(!target.respawn && target.position.Distance(aim) <= 38.)
		{
			beamEnd = target.position;
			target.respawn = 60;
			score += target.kind < 2 ? 100 : 50;
			UI::PlaySound(UI::UISound::TARGET);
			return;
		}
}



void MapRoutePanel::DrawArcade() const
{
	const Font &font = FontSet::Get(14);
	const Font &large = FontSet::Get(18);
	auto caption = [&](const Point &pos, const string &text, const Color &color) {
		const int width = font.Width(text);
		FillShader::Fill(pos, Point(width + 20., 26.), ink);
		font.Draw(text, pos - Point(.5 * width, .5 * font.Height()), color);
	};

	if(beamLife && beamEnd.Distance(shipPosition) > 1.)
	{
		float glow = beamLife / 12.f;
		LineShader::Draw(shipPosition, beamEnd, 8.f, pink.Additive(.32f * glow));
		LineShader::Draw(shipPosition, beamEnd, 3.f, pink.Additive(glow));
		LineShader::Draw(shipPosition, beamEnd, 1.3f, Color(glow, 0.f));
		RingShader::Draw(beamEnd, 6.f + 35.f * (1.f - glow), 2.f, 1.f, yellow.Additive(glow));
	}

	static const string QUIPS[] = {
		"We come in peas!", "Take me to your Wi-Fi.", "Is this the drive-thru?",
		"Your planet has fleas.", "I parked on a moon.", "My other UFO is a cow."
	};
	static const string HITS[] = {"OOF! +100", "MY RENTAL! +100", "QUACK! +50", "GLAZED! +50"};
	for(size_t i = 0; i < targets.size(); ++i)
	{
		const auto &target = targets[i];
		const Point &pos = target.position;
		if(target.respawn)
		{
			double age = 1. - target.respawn / 60.;
			for(int j = 0; j < 20; ++j)
			{
				Point ray = Angle(j * 137.5).Unit();
				Point p = pos + ray * (12. + age * (60. + 20. * (j % 5))) + Point(0., 55. * age * age);
				LineShader::Draw(p, p + ray * 7., 2.f, confetti[j % 4].Transparent(1. - age));
			}
			const string &text = HITS[target.kind];
			large.Draw(text, pos - Point(large.Width(text) * .5, 15. + 38. * age), yellow);
			continue;
		}

		DrawInvader(pos, target.kind, (ticks + i * 19) % 140 < 9);
		if(hoverPoint.Distance(pos) <= 38.)
			RingShader::Draw(pos, 39.f, 2.f, 1.f, yellow, 10.f);
		if(i == 0 || i == 5)
			caption(pos - Point(0., 53.), QUIPS[(ticks / 120 + i) % size(QUIPS)], target.kind ? pink : lime);
	}

	caption(Point(0., Screen::Top() + 88.), "SAUCER SEASON    " + to_string(score) + " pts", yellow);
	caption(Point(0., Screen::Bottom() - 103.),
		string("Click to shoot     [F] Auto-fire ") + (autoFire ? "ON" : "OFF") + "     [A] Hide arcade", cyan);
}



void MapRoutePanel::Seek(double x)
{
	const Rectangle bar = Timeline();
	frame = lround(duration * clamp((x - bar.Left()) / bar.Width(), 0., 1.));
}



bool MapRoutePanel::Click(int x, int y, MouseButton button, int clicks)
{
	seeking = button == MouseButton::LEFT && Timeline().Contains(Point(x, y));
	if(seeking)
		Seek(x);
	else if(arcade && button == MouseButton::LEFT && !paused && y > Screen::Top() + 64 && y < Screen::Bottom() - 80)
	{
		autoFire = false;
		Fire(Point(x, y));
	}
	return true;
}



bool MapRoutePanel::Drag(double dx, double dy)
{
	if(seeking)
		Seek(hoverPoint.X());
	return true;
}



bool MapRoutePanel::Release(int x, int y, MouseButton button)
{
	if(seeking && button == MouseButton::LEFT)
	{
		Seek(x);
		seeking = false;
	}
	return true;
}



// The base map would also update the player's saved zoom level.
bool MapRoutePanel::Scroll(double dx, double dy)
{
	return true;
}
