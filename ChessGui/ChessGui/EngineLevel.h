#pragma once
#include <algorithm>
#include <chrono>
#include <iterator>
#include <string>
#include "PlayStyle.h"

namespace Chess {

	// The robot's level, and how it plays at that level with its engine.
	// Three ways (BL-06): the weak-move picker (the engine lists its best moves at full strength and
	// PickWeakMove() chooses among them), the engine's own strength limit (UCI_Elo), or full strength for a
	// time. The levels' names, Elo and rating are Stockfish's (the bundled engine): EngineLevel(level).
	// An engine without UCI_Elo (Lc0) gets EngineLevel(level, false): the picker for levels 1-4, its full
	// strength at 5.
	class EngineLevel {
	public:
		static constexpr int Count = 5;

		explicit EngineLevel(int level = 3, bool engineHasElo = true)
			: _level(std::clamp(level, 1, Count)), _engineHasElo(engineHasElo) {}

		int Level() const { return _level; }

		// Stockfish's weakest UCI_Elo (1320) is calibrated against engines, not people: it
		// never hangs a piece and beats beginners easily. Levels 1-2 therefore don't limit the
		// engine; it lists its best moves at full strength and PickWeakMove() chooses among
		// them at random, so bigger mistakes come up regularly. Levels 3-5 use UCI_Elo; on an engine
		// without it the style plays as EngineLevel(level, false) (PlayStyle::For). No level has a varied
		// opening or a taste (BL-54): those are the characters'.
		PlayStyle Style() const
		{
			const LevelProfile& p = Profile();
			const std::string name = "level " + std::to_string(_level);
			if (p.elo > 0)
				return PlayStyle::EngineElo(p.elo, std::chrono::milliseconds(p.moveTimeMs)).Named(name)
					.WithoutElo(EngineLevel(_level, false).Style());
			if (p.candidates > 0)
				return PlayStyle::Picker(p.candidates, p.depth, p.temperatureCp, std::chrono::milliseconds(p.searchCapMs)).Named(name);
			return PlayStyle::FullStrength(std::chrono::milliseconds(p.moveTimeMs)).Named(name);
		}

		bool UsesEngineElo() const { return Profile().elo > 0; }

		// Shown in the level picker, the help screen and the robot avatar's tooltip.
		// Levels 1-2 have no engine Elo, so their rating is a rough human estimate; an engine without
		// UCI_Elo has none for levels 3-5 (0).
		const char* Name() const { return Profile().name; }
		int DisplayElo() const { return Profile().elo > 0 ? Profile().elo : Profile().estimatedElo; }
		const char* Hint() const { return Profile().hint; }

	private:
		struct LevelProfile {
			int elo;            // > 0: UCI_Elo
			int moveTimeMs;     // UCI_Elo and full strength: the time per move
			int candidates;     // > 0: the weak-move picker
			int depth;
			int temperatureCp;  // higher → worse moves are picked more often
			int searchCapMs;    // the picker's longest search
			int estimatedElo;   // picker levels only (0: not known)
			const char* name;
			const char* hint;
		};

		const LevelProfile& Profile() const
		{
			static constexpr LevelProfile Profiles[] = {
				{    0,    0, 12,  6, 250, 1500,  600, "Beginner",
				  "Often leaves pieces undefended and can miss a checkmate. Great for learning how the pieces move." },
				{    0,    0,  8,  8, 100, 1500, 1000, "Novice",
				  "Plays sensible moves but blunders now and then. Punish its mistakes to win." },
				{ 1320,  500,  0,  0,   0,    0,    0, "Club Player",
				  "Stockfish's weakest built-in setting. Rarely gives material away for free." },
				{ 2000, 1500,  0,  0,   0,    0,    0, "Expert",
				  "Strong, solid play. Expect to be punished for every inaccuracy." },
				{ 3190, 2500,  0,  0,   0,    0,    0, "Grandmaster",
				  "Stockfish at full strength. Stronger than any human player." },
			};
			// An engine without a strength limit: the picker, choosing ever closer to the best move, then
			// its full strength.
			static constexpr LevelProfile WithoutEloProfiles[] = {
				{    0,    0, 12,  6, 250, 1500,  600, "Beginner",
				  "Often leaves pieces undefended and can miss a checkmate. Great for learning how the pieces move." },
				{    0,    0,  8,  8, 100, 1500, 1000, "Novice",
				  "Plays sensible moves but blunders now and then. Punish its mistakes to win." },
				{    0,    0,  6, 10,  50, 1500,    0, "Club Player",
				  "Picks among the engine's best moves, now and then a weaker one." },
				{    0,    0,  4, 12,  20, 2000,    0, "Expert",
				  "Nearly always plays one of the engine's best moves. Expect to be punished for every inaccuracy." },
				{    0, 2500,  0,  0,   0,    0,    0, "Grandmaster",
				  "The engine at full strength." },
			};
			static_assert(std::size(Profiles) == Count, "one profile per level");
			static_assert(std::size(WithoutEloProfiles) == Count, "one profile per level");
			return (_engineHasElo ? Profiles : WithoutEloProfiles)[_level - 1];
		}

		int _level; // 1–Count
		bool _engineHasElo;
	};
}
