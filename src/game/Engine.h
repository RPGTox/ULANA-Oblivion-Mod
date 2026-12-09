#pragma once
// SPDX-License-Identifier: MIT
//
// Oblivion's own data, through xOBSE's description of the 1.2.0.416 engine. The only file besides the hooks that
// knows engine addresses; everything here runs on the main thread.

#include <optional>
#include <string>
#include <vector>

#include "core/Facts.h"
#include "core/Space.h"

class Actor;
class PlayerCharacter;
class TESObjectREFR;
struct OBSEConsoleInterface;
struct OBSEIOInterface;

namespace game::Engine
{
	constexpr double kMetersPerUnit = 0.01428;  // 1 unit = 1.428 cm

	void SetInterfaces(OBSEConsoleInterface* a_console, OBSEIOInterface* a_io);

	PlayerCharacter* Player();
	// A loaded or unloaded actor by form id (nullptr when the id is not an actor reference).
	Actor* ActorById(std::uint32_t a_formId);
	std::uint32_t IdOf(const TESObjectREFR* a_ref);

	std::string Name(Actor* a_actor);
	std::string FormNameById(std::uint32_t a_formId);  // a weapon's or spell's name, UTF-8 ("" when none)  // the name the player sees, UTF-8 ("" when unnamed)
	bool Female(Actor* a_actor);
	std::string Race(Actor* a_actor);       // "" for creatures
	std::string VoiceRace(Actor* a_actor);  // the race whose voices the character uses ("" for creatures)
	std::uint32_t BaseId(Actor* a_actor);
	bool Essential(Actor* a_actor);
	bool Creature(Actor* a_actor);

	bool Dead(Actor* a_actor);
	bool Loaded(Actor* a_actor);  // its 3D is in the scene and it is enabled
	bool InCombat(Actor* a_actor);
	Actor* CombatTarget(Actor* a_actor);
	float Health(Actor* a_actor);
	bool Follower(Actor* a_actor);
	// What the actor has equipped now (the worn entries of its inventory; empty for a creature).
	core::Equipment Equipped(Actor* a_actor);

	core::Vec3 Position(TESObjectREFR* a_ref);             // world, metres (the feet)
	std::optional<core::Vec3> HeadPosition(Actor* a_actor);  // world, metres (the head node; else from the feet)
	double Heading(TESObjectREFR* a_ref);                     // radians, 0 = north, clockwise
	bool SameSpace(TESObjectREFR* a_a, TESObjectREFR* a_b);   // positions are comparable (same worldspace or cell)
	std::optional<core::Vec3> CameraPosition();               // world, metres

	std::vector<Actor*> Followers();     // the player's followers (the engine's list)
	std::vector<Actor*> HighActors();    // the actors in high processing around the player
	Actor* CrosshairActor();
	Actor* DialogueSpeaker();           // the character in the dialogue menu with the player
	// The place the player is in: the interior's name, else the worldspace's ("" when unnamed).
	std::string PlaceName();
	// The game's clock: GameHour, [0, 24) (-1 before a game is loaded).
	double GameHour();
	// The sky over the player, one sentence ("" indoors, or when the weather tells nothing).
	std::string WeatherText();

	bool MainMenuOpen();
	bool LoadingOpen();
	bool ConsoleOpen();
	bool DialogueOpen();
	bool Quitting();

	// A key held, by DirectInput scan code: xOBSE's view of the keyboard (what the game read through DirectInput).
	bool KeyDown(std::uint32_t a_scanCode);
	// The same key in Windows' own key state. Another DirectInput wrapper in the chain (GOG's dinput8.dll input
	// wrapper, for one) can leave xOBSE's view empty while the game still gets its keys.
	bool WindowsKeyDown(std::uint32_t a_scanCode);

	// UTF-8 -> the game's own encoding (Windows-1252, its fonts' character set; "?" for what it lacks).
	std::string ToGameText(const std::string& a_utf8);
	void Notify(const std::string& a_text);
	void MessageBox(const std::string& a_text);
	// Runs a console line silently (the power commands); false when it could not run.
	// Script lines through xOBSE's console interface. The result is false when the line could not be run, but the
	// engine's compile-and-run also answers false for many lines that did run: check the effect, not the result.
	bool RunConsole(const std::string& a_line);
	// A script line run on a reference, as a script attached to it would (no console output).
	bool RunOn(TESObjectREFR* a_ref, const std::string& a_line);
	bool PlayerHasSpell(std::uint32_t a_formId);  // in the player's own spell list
	bool SetGlobal(std::uint32_t a_formId, float a_value);  // false: no such global

	// a_actor's disposition toward a_target (the value GetDisposition gives).
	std::optional<int> Disposition(Actor* a_actor, Actor* a_target);
	float Aggression(Actor* a_actor);
	std::uint32_t CurrentPackageId(Actor* a_actor);  // 0 = none

	// An INI or preference setting ("fDefaultVoiceVolume:Audio").
	std::optional<float> IniFloat(const char* a_name);
	std::optional<bool> IniBool(const char* a_name);
	// The load-order index of a plugin (nullopt when it is not active).
	std::optional<std::uint8_t> ModIndex(const char* a_plugin);
	// A form of ULANA.esp from its local id (tools/make_esp.py); 0 when ULANA.esp is not active.
	std::uint32_t UlanaFormId(std::uint32_t a_localId);
	// The form ids of the active magic effects' spells on the player.
	std::vector<std::pair<const void*, std::uint32_t>> PlayerEffects();
}
