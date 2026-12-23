#pragma once
#include <algorithm>
#include <chrono>
#include <memory>
#include <string>
#include <utility>
#include "MoveTaste.h"

namespace Chess {

	// The game's first plies (both sides' moves counted) picked among several good moves, so that two games
	// differ (BL-54): a search for the engine's best moves at full strength, and PickWeakMove() at this temperature.
	class OpeningVariety {
	public:
		OpeningVariety() = default; // none
		OpeningVariety(int plies, int candidates, int depth, int temperatureCp)
			: _plies(plies), _candidates(candidates), _depth(depth), _temperatureCp(temperatureCp) {}

		bool Covers(size_t pliesPlayed) const { return _plies > 0 && pliesPlayed < static_cast<size_t>(_plies); }
		int Plies() const { return _plies; }
		int CandidateCount() const { return _candidates; }
		int SearchDepth() const { return _depth; }
		int TemperatureCp() const { return _temperatureCp; }

	private:
		int _plies = 0;
		int _candidates = 0;
		int _depth = 0;
		int _temperatureCp = 0;
	};

	// How the robot picks its moves (BL-54): its strength, its time per move, its openings and its taste. A
	// level's is EngineLevel::Style(). Three strengths (BL-06): the engine's own limit (UCI_Elo), the weak-move
	// picker (the engine lists its best moves at full strength and PickWeakMove() chooses among them), or
	// the engine at full strength.
	class PlayStyle {
	public:
		using Ms = std::chrono::milliseconds;

		static PlayStyle EngineElo(int elo, Ms moveTime)
		{
			PlayStyle style(moveTime);
			style._elo = elo;
			return style;
		}
		// temperatureCp: higher, and worse moves are picked more often. The search stops at its depth or after
		// searchCap, whichever comes first: an engine whose depth is slow (Lc0) still moves in time.
		static PlayStyle Picker(int candidates, int depth, int temperatureCp, Ms searchCap)
		{
			PlayStyle style(searchCap);
			style._candidates = candidates;
			style._depth = depth;
			style._temperatureCp = temperatureCp;
			return style;
		}
		static PlayStyle FullStrength(Ms moveTime) { return PlayStyle(moveTime); }

		PlayStyle& Named(std::string name) { _name = std::move(name); return *this; }
		PlayStyle& WithOpening(const OpeningVariety& opening) { _opening = opening; return *this; }
		PlayStyle& WithTaste(const MoveTaste& taste) { _taste = taste; return *this; }
		// What plays instead of UCI_Elo on an engine without it (Lc0); none given: its full strength.
		PlayStyle& WithoutElo(const PlayStyle& other) { _withoutElo = std::make_shared<const PlayStyle>(other); return *this; }

		// The style as an engine with or without a strength limit can play it.
		PlayStyle For(bool engineHasElo) const
		{
			if (engineHasElo || !UsesEngineElo())
				return *this;
			if (_withoutElo)
				return *_withoutElo;
			return FullStrength(_thinkTime).Named(_name).WithOpening(_opening);
		}

		const std::string& Name() const { return _name; } // for the log ("level 3")
		bool UsesEngineElo() const { return _elo > 0; }
		bool UsesPicker() const { return _candidates > 0; }
		int Elo() const { return _elo; }
		// How long a move may take: the move time, or the picker's search cap (also its time when the engine
		// can't list its best moves: it then plays its own best move for that long).
		Ms ThinkTime() const { return _thinkTime; }

		// The picker's, used only when UsesPicker().
		int CandidateCount() const { return _candidates; }
		int SearchDepth() const { return _depth; }
		int TemperatureCp() const { return _temperatureCp; }

		const OpeningVariety& Opening() const { return _opening; }
		// The picker's only: another strength has none, not in its opening either.
		MoveTaste Taste() const { return UsesPicker() ? _taste : MoveTaste(); }

	private:
		explicit PlayStyle(Ms thinkTime) : _thinkTime(thinkTime) {}

		std::string _name;
		Ms _thinkTime;
		int _elo = 0;
		int _candidates = 0;
		int _depth = 0;
		int _temperatureCp = 0;
		OpeningVariety _opening;
		MoveTaste _taste;
		std::shared_ptr<const PlayStyle> _withoutElo;
	};
}
