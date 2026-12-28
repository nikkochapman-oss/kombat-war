#pragma once

#include <list>
#include <optional>

#include "CoreMinimal.h"
#include "Kombat/Battle.h"
#include "Kombat/TestBattle.h"

/** What happened in a battle, in plain lines: the mission, every order given, every event played, and the end. */
KOMBATWAR_API DECLARE_LOG_CATEGORY_EXTERN(LogKombatWar, Log, All);

/** Whose a unit is. The player gives the orders of his own, and that includes a drone he has launched. The computer leads the two others. */
enum class EBattleSide : uint8 { Players, Allies, Enemy };

/** Who acts now. Nobody before a mission has begun, and nobody once it is over. */
enum class EBattlePhase : uint8 { None, Player, Allies, Enemy, Over };

/**
 * One test battle of Kombat/TestBattle.h, from its start to its end. This is the only place that changes the battle: the player's orders go
 * through Give(), and the allies and the enemy act through Advance(). Everybody else reads Battle().
 */
class KOMBATWAR_API FBattleSession
{
public:
	/** Reads the village from Content/MapData/village.kmap. False, with a line in the log, if the file is not there or not a whole map. */
	bool LoadMap();

	/** Begins a mission from the start, with new commanders for the allies and the enemy. The same seed gives the same battle. False without a map. */
	bool Start(kombat::TestMission Mission, uint32 Seed);

	/** The battle as the rules have it now. That is ahead of the picture while something is played back. */
	const kombat::Battle& Battle() const { return Fight; }
	kombat::TestMission Mission() const { return Played; }
	EBattlePhase Phase() const { return Now; }

	static EBattleSide SideOf(const kombat::Unit& Unit);
	/** The number of one of the player's people in the mission's group, from 1. 0 for anybody else: that a unit has a uid says nothing, because the howitzer of the raid has one, which is 0. */
	static int32 UidOf(const kombat::Unit& Unit);
	/** One of the player's people in a list of units, by his number in the group. Null if he is not in it. */
	static const kombat::Unit* PersonIn(const std::list<kombat::Unit>& Units, int32 Uid);
	/** Can this unit of the player's still do something in this turn? Not without a point, or without its action if it has no points, and not while the rules take no orders for it: a pilot has given her turn to her drone. */
	static bool CanStillAct(const kombat::Battle& Battle, const kombat::Unit& Unit);
	/** Does the computer lead anybody on the field beside the player? */
	static bool HasAllies(const kombat::Battle& Battle);

	/** May the player see this unit? His own side always, the enemy where somebody sees him, and everybody once the battle is over. */
	bool Shows(const kombat::Unit& Unit) const;
	/** Would he see it if it stood at this place, as things are now? For a way that leads through sight and out of it again. */
	bool ShowsAt(const kombat::Unit& Unit, kombat::Point At) const;

	/** The units as they were before the last order or step: for whoever did not live through it. */
	const std::list<kombat::Unit>& UnitsBefore() const { return Before; }
	/** The unit with this id as it is now, or as it was before the last order if it has left the field. Null if it was not there then either. */
	const kombat::Unit* Known(int32 Id) const;
	/** Everybody who fell where the player could see it: as he was before the order that took him off the field, at the place where he fell. Nobody who has left the field alive or fell out of the player's sight. The rules keep no dead: nothing else tells who lies where. */
	const std::list<kombat::Unit>& WhoFell() const { return Falls; }

	/** Carries out an order of the player. Nothing, with the battle unchanged, if the rules refuse it or it is not his turn. */
	std::optional<kombat::Outcome> Give(const kombat::Order& Order);

	/** The player has done what he wanted in this round: now the others act, through Advance(). False if it is not his turn. */
	bool EndPlayerTurn();

	/**
	 * The next thing that the others do: one step of the allies or of the enemy, or the end of their turn, which may have no events at all.
	 * Nothing once it is the player's turn again or the battle is over. Look at Phase() after every call: it tells who acts next. That is
	 * not always the other side, because the rules pass over a side of which nobody can act.
	 */
	std::optional<kombat::Outcome> Advance();

private:
	/** Lets something change the battle: keeps the units as they were before it, and writes every order that was carried out into the log. */
	std::optional<kombat::Outcome> Change(TFunctionRef<std::optional<kombat::Outcome>()> How);
	/** Keeps for WhoFell() whom this outcome took off the field. Call it before the next change: it needs the units as they were before this one. */
	void NoteFalls(const kombat::Outcome& Outcome);

	kombat::MapPtr Village;
	kombat::Battle Fight;
	kombat::TestMission Played{};
	EBattlePhase Now = EBattlePhase::None;
	std::list<kombat::Unit> Before;
	std::list<kombat::Unit> Falls; // see WhoFell()
	kombat::Commander Allies{kombat::Commander::Whose::Allies};
	kombat::Commander Enemy;
};
