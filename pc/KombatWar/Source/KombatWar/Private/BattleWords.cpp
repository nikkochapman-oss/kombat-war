#include "BattleWords.h"

#include <algorithm>
#include <variant>

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "Kombat/Leaving.h"
#include "Math/UnrealMathUtility.h"

namespace BattleWords
{
	namespace
	{
		// Words that stand in more than one place.
		const TCHAR* const DeadWord = TEXT("Dead");
		const TCHAR* const BleedingWord = TEXT("Down, bleeding");
		const TCHAR* const CollectedWord = TEXT("At the collection point");
		const TCHAR* const WoundedWord = TEXT("wounded");
		const TCHAR* const PinnedWord = TEXT("pinned down");

		// The missions

		/** What the screen says about one mission. The last four tell why it ended, where the mission has words of its own for that. */
		struct FMissionWords
		{
			const TCHAR* Name;
			const TCHAR* Briefing;
			const TCHAR* Won;
			const TCHAR* Lost;
			const TCHAR* Goal = TEXT("");
			const TCHAR* Time = TEXT("");
			const TCHAR* Broken = TEXT("He has lost too many, and the rest of them are falling back.");
			const TCHAR* Away = TEXT("");
		};

		const FMissionWords& WordsOf(kombat::TestMission Mission)
		{
			// In the order of kombat::TestMission.
			static const kombat::EnumArray<kombat::TestMission, FMissionWords> Texts = {{{
				{
					.Name = TEXT("Hold the square"),
					.Briefing = TEXT("You are dug in. Hold for eight rounds, then you may go. ")
						TEXT("He sends untrained men first, a few at a time, to find out who shoots. The ones who follow know what they are doing. ")
						TEXT("Until you may go, he takes the village if he stands on the square alone for three rounds. ")
						TEXT("You may also stay: he has only so many people, and when three quarters of them are lost the rest give up. ")
						TEXT("A T-64 and a squad on your left are led by the computer. They stay where they are and let the enemy come close, unless you call them."),
					.Won = TEXT("The village held"),
					.Lost = TEXT("The village is lost"),
					.Goal = TEXT("He stands on the square, and you are gone from it."),
					.Away = TEXT("You held as long as you were asked to, and everybody who lives is out."),
				},
				{
					.Name = TEXT("Take the square"),
					.Briefing = TEXT("The enemy is dug in round the village square. The pictures of yesterday show his trenches as rings, but not who is in them. ")
						TEXT("You will not see most of them until they fire or you are close, so look with the drone first. ")
						TEXT("You start behind a house at the west end, where nobody sees you, with a T-64 and a squad beside you that the computer leads. ")
						TEXT("Go from house to house, and never all at once over open ground. Kill enough of them and the rest fall back. ")
						TEXT("His BTR-82A is on its way from the east, so have the NLAW ready. After round 30 brigade calls the attack off."),
					.Won = TEXT("The village is yours"),
					.Lost = TEXT("The attack has failed"),
					.Time = TEXT("It has taken too long, and brigade calls it off."),
				},
				{
					.Name = TEXT("Raid on a howitzer"),
					.Briefing = TEXT("A howitzer stands in a yard behind the houses, under a net, while its crew sleeps. A few men guard it. ")
						TEXT("Destroy it with a rocket or a drone, or end a round inside the ring round it with no enemy near, ")
						TEXT("and then get everybody out: along your own edge of the map or the near part of either side. ")
						TEXT("Better men will be here from round 12 on, and you have no tank with you."),
					.Won = TEXT("The howitzer is gone"),
					.Lost = TEXT("The raid has failed"),
					.Time = TEXT("It took too long. The village is full of them now."),
					.Away = TEXT("Everybody who lives is out."),
				},
				{
					.Name = TEXT("First contact"),
					.Briefing = TEXT("The first morning of the war. There are four of you, and none has been in a fight before. ")
						TEXT("A reconnaissance vehicle is coming down the road ahead of the column, with a few men on foot beside it. ")
						TEXT("They do not expect anybody here. The one with the launcher should watch the road."),
					.Won = TEXT("They will not report back"),
					.Lost = TEXT("The road is open"),
					.Goal = TEXT("They stand on the square, and you are gone from it."),
					.Time = TEXT("They did not get through."),
					.Broken = TEXT("Most of them are down, and the rest have turned back."),
				},
			}}};
			return Texts[Mission];
		}

		FString SquareNews(const kombat::Battle& Battle)
		{
			const int32 Held = Battle.hold[1];
			return Held > 0 ? FString::Printf(TEXT("Enemy on the square, %d of %d rounds"), Held, Battle.goal.win[1]) : TEXT("The square is clear of the enemy");
		}

		/** How many of the enemies that have come onto the field no longer fight. */
		int32 BeatenIn(const kombat::Battle& Battle)
		{
			const kombat::Side1Tally Enemies = kombat::tallyOfSide1(Battle);
			return FMath::Max(0, static_cast<int32>(Enemies.sent) - static_cast<int32>(Enemies.left));
		}

		// People

		/** The name of whoever leads the unit, or nothing for a unit without names. */
		std::string_view NameOf(const kombat::Unit& Unit)
		{
			return Unit.crew.empty() ? std::string_view() : std::string_view(Unit.crew[0]);
		}

		/** Ranks are named for whole units: "Veterans". One person is a veteran. */
		FString RankOf(const kombat::Unit& Unit)
		{
			std::string_view Name = kombat::rankAt(Unit.skill).name;
			if (Name.ends_with('s')) Name.remove_suffix(1);
			return Text(Name).ToLower();
		}

		/** Uid is the number in the mission's group, from 1. */
		const kombat::Person& PersonOf(kombat::TestMission Mission, int32 Uid)
		{
			return kombat::testGroup(Mission)[static_cast<std::size_t>(Uid - 1)];
		}

		/** "3 of 7 AP". */
		FString PointsOfPool(const kombat::Unit& Unit)
		{
			return FString::Printf(TEXT("%d of %d AP"), FMath::FloorToInt32(Unit.points + 0.05), kombat::poolOf(Unit));
		}

		const TCHAR* PressureWord(const kombat::Unit& Unit)
		{
			if (kombat::isPinned(Unit)) return PinnedWord;
			return Unit.pressure >= 35 ? TEXT("under pressure") : Unit.pressure >= 10 ? TEXT("uneasy") : TEXT("steady");
		}

		const TCHAR* PostureWord(kombat::Posture Posture)
		{
			switch (Posture)
			{
				case kombat::Posture::Stand: return TEXT("standing");
				case kombat::Posture::Crouch: return TEXT("crouching");
				case kombat::Posture::Prone: return TEXT("lying down");
			}
			return TEXT("");
		}

		/** What a unit would do if somebody crossed its front: the word over its figure, or none, and the sentence on its card. */
		struct FAlertWords
		{
			const TCHAR* OverIt = TEXT("");
			const TCHAR* OnCard = TEXT("");
		};

		FAlertWords WordsOf(kombat::Alert Alert)
		{
			switch (Alert)
			{
				case kombat::Alert::Ready: return {TEXT(""), TEXT("Gun loaded: can fire a snap shot on the other side\u2019s turn")};
				case kombat::Alert::Covering: return {TEXT("Covering"), TEXT("Covers a sector: fires on the first who moves into it")};
				case kombat::Alert::Reloading: return {TEXT("Reloading"), TEXT("Reloading: cannot react now, a good moment to cross")};
				case kombat::Alert::HoldingFire: return {TEXT("Holding fire"), TEXT("Holds fire")};
				case kombat::Alert::Spent: return {TEXT("Has fired"), TEXT("Has already fired: cannot react until the next turn")};
			}
			return {};
		}

		const TCHAR* FateWords(kombat::Fate How)
		{
			switch (How)
			{
				case kombat::Fate::Unhurt: return TEXT("came through unhurt");
				case kombat::Fate::LightWound: return TEXT("lightly wounded, stays with the group");
				case kombat::Fate::SeriousWound: return TEXT("seriously wounded, gone for some time");
				case kombat::Fate::Crippled: return TEXT("crippled, goes home for good");
				case kombat::Fate::Dead: return TEXT("killed");
				case kombat::Fate::Missing: return TEXT("left behind on the field");
			}
			return TEXT("");
		}

		// What an order would do

		/** "63%". */
		FString Percent(double Share)
		{
			return FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Share * 100));
		}

		/** The chance that at least one round of the burst hits. */
		double ChanceOfAHit(const kombat::Forecast& Forecast, const kombat::Weapon& Weapon)
		{
			return 1 - FMath::Pow(1 - Forecast.p.value_or(0.0), static_cast<double>(Weapon.shots));
		}

		const TCHAR* PlateWord(kombat::Plate Plate)
		{
			switch (Plate)
			{
				case kombat::Plate::Front: return TEXT("front");
				case kombat::Plate::Side: return TEXT("side");
				case kombat::Plate::Rear: return TEXT("rear");
				case kombat::Plate::Roof: return TEXT("roof");
			}
			return TEXT("");
		}

		// What happened

		/** What is said when something happens to a casualty, in lower case because it follows his name, and whether it is good for the player. */
		struct FAidWords
		{
			const TCHAR* Words = TEXT("");
			EBattleTone Tone = EBattleTone::Plain;
		};

		FAidWords WordsOf(kombat::event::Aid::Kind Kind)
		{
			switch (Kind)
			{
				case kombat::event::Aid::Down: return {TEXT("down"), EBattleTone::Bad};
				case kombat::event::Aid::Treated: return {TEXT("bleeding stopped"), EBattleTone::Good};
				case kombat::event::Aid::Failed: return {TEXT("still bleeding"), EBattleTone::Bad};
				case kombat::event::Aid::Lifted: return {TEXT("picked up"), EBattleTone::Plain};
				case kombat::event::Aid::SetDown: return {TEXT("put down"), EBattleTone::Plain};
				case kombat::event::Aid::Collected: return {TEXT("at the collection point"), EBattleTone::Good};
				case kombat::event::Aid::Safe: return {TEXT("safe"), EBattleTone::Good};
				case kombat::event::Aid::Died: return {TEXT("died of his wounds"), EBattleTone::Bad};
			}
			return {};
		}

		// The log

		/** "372, 705": a place in whole metres. */
		FString Spot(kombat::Point At)
		{
			return FString::Printf(TEXT("%d, %d"), FMath::RoundToInt32(At.x), FMath::RoundToInt32(At.z));
		}

		/** What the lines about orders and about events both need. */
		struct FLogWords
		{
			const FBattleSession& Session;

			/** "Olena (1)": a unit, or somebody who lies on the field. The bare number of an id that the session does not know. */
			FString Named(int32 Id) const
			{
				const kombat::Unit* Unit = Session.Known(Id);
				const kombat::Casualty* Down = Unit ? nullptr : kombat::findCasualty(Session.Battle(), Id);
				if (!Unit && !Down) return FString::FromInt(Id);
				return FString::Printf(TEXT("%s (%d)"), *(Unit ? TagName(*Unit) : FirstName(Down->name)), Id);
			}

			/** The short name of a weapon that somebody has, or its key if he is not known or has none such. */
			FString Arm(int32 UnitId, kombat::WeaponId Id) const
			{
				const kombat::Unit* Unit = Session.Known(UnitId);
				const kombat::Weapon* Weapon = Unit ? kombat::weaponOf(*Unit, Id) : nullptr;
				return Text(Weapon ? Weapon->shortName : kombat::keyOf(Id));
			}
		};

		/** An order in words: who does what, at whom or where. */
		struct FOrderWords : FLogWords
		{
			FString operator()(const kombat::order::Setup&) const { return TEXT("Setting up begins"); }
			FString operator()(const kombat::order::Place& Order) const { return FString::Printf(TEXT("%s is placed at %s"), *Named(Order.unit), *Spot(Order.at)); }
			FString operator()(const kombat::order::Begin&) const { return TEXT("Setting up ends"); }
			FString operator()(const kombat::order::Move& Order) const { return FString::Printf(TEXT("%s moves to %s"), *Named(Order.unit), *Spot(Order.to)); }
			FString operator()(const kombat::order::Form& Order) const { return FString::Printf(TEXT("%s forms up: %s"), *Named(Order.unit), *Text(kombat::keyOf(Order.shape))); }
			FString operator()(const kombat::order::Board& Order) const { return FString::Printf(TEXT("%s boards %s"), *Named(Order.unit), *Named(Order.carrier)); }
			FString operator()(const kombat::order::Unload& Order) const { return FString::Printf(TEXT("%s unloads at %s"), *Named(Order.carrier), *Spot(Order.at)); }
			FString operator()(const kombat::order::Launch& Order) const { return FString::Printf(TEXT("%s launches a drone"), *Named(Order.team)); }
			FString operator()(const kombat::order::Recall& Order) const { return FString::Printf(TEXT("%s flies home"), *Named(Order.drone)); }
			FString operator()(const kombat::order::Fire& Order) const
			{
				const int* Target = std::get_if<int>(&Order.target);
				FString Line = FString::Printf(TEXT("%s fires %s at %s"), *Named(Order.unit), *Arm(Order.unit, Order.weapon), *(Target ? Named(*Target) : Spot(std::get<kombat::Point>(Order.target))));
				// A burst is the usual way, and the only one for most weapons.
				if (Order.mode != kombat::FireMode::Burst) Line += TEXT(", ") + Text(kombat::detailsOf(Order.mode).name).ToLower();
				return Line;
			}
			FString operator()(const kombat::order::Sector& Order) const
			{
				return FString::Printf(TEXT("%s %s towards %s with %s"), *Named(Order.unit), Order.isFinal ? TEXT("lays a final line") : TEXT("covers a sector"), *Spot(Order.at), *Arm(Order.unit, Order.weapon));
			}
			FString operator()(const kombat::order::HoldFire& Order) const { return FString::Printf(TEXT("%s %s"), *Named(Order.unit), Order.on ? TEXT("holds fire") : TEXT("fires at will")); }
			FString operator()(const kombat::order::Swap& Order) const
			{
				return FString::Printf(TEXT("%s: seats %d and %d change places"), *Named(Order.unit), static_cast<int32>(Order.from), static_cast<int32>(Order.to));
			}
			FString operator()(const kombat::order::Pose& Order) const { return FString::Printf(TEXT("%s changes posture: %s"), *Named(Order.unit), *Text(kombat::detailsOf(Order.posture).name).ToLower()); }
			FString operator()(const kombat::order::Suppress& Order) const { return FString::Printf(TEXT("%s suppresses %s with %s"), *Named(Order.unit), *Spot(Order.at), *Arm(Order.unit, Order.weapon)); }
			FString operator()(const kombat::order::Treat& Order) const { return FString::Printf(TEXT("%s treats %s"), *Named(Order.unit), *Named(Order.casualty)); }
			FString operator()(const kombat::order::Lift& Order) const { return FString::Printf(TEXT("%s picks up %s"), *Named(Order.unit), *Named(Order.casualty)); }
			FString operator()(const kombat::order::SetDown& Order) const { return FString::Printf(TEXT("%s puts down whom he carries"), *Named(Order.unit)); }
			FString operator()(const kombat::order::Establish& Order) const { return FString::Printf(TEXT("%s sets up a collection point"), *Named(Order.unit)); }
			FString operator()(const kombat::order::Dig& Order) const { return FString::Printf(TEXT("%s digs in"), *Named(Order.unit)); }
			FString operator()(const kombat::order::Reload& Order) const { return FString::Printf(TEXT("%s reloads %s"), *Named(Order.unit), *Arm(Order.unit, Order.weapon)); }
			// The weapon is the receiver's: the giver may carry its rounds without having one himself.
			FString operator()(const kombat::order::HandOver& Order) const { return FString::Printf(TEXT("%s hands %s to %s"), *Named(Order.unit), *Arm(Order.to, Order.weapon), *Named(Order.to)); }
			FString operator()(const kombat::order::Jam& Order) const { return FString::Printf(TEXT("%s switches his jammer %s"), *Named(Order.unit), Order.on ? TEXT("on") : TEXT("off")); }
			FString operator()(const kombat::order::CallFire& Order) const
			{
				return FString::Printf(TEXT("%s calls %s%s on %s%s"), *Named(Order.unit), *Text(kombat::detailsOf(Order.battery).name), Order.isSmoke ? TEXT(", smoke,") : TEXT(""), *Spot(Order.at), Order.isConfirmed ? TEXT(", confirmed") : TEXT(""));
			}
			FString operator()(const kombat::order::CeaseFire& Order) const { return FString::Printf(TEXT("%s ends the fire he called"), *Named(Order.unit)); }
			FString operator()(const kombat::order::CallBack& Order) const { return FString::Printf(TEXT("%s calls back %s"), *Named(Order.unit), *Named(Order.soldier)); }
			FString operator()(const kombat::order::Call& Order) const
			{
				const kombat::Call::Kind Kind = Order.call.kind;
				return FString::Printf(TEXT("The allies are called to %s %s"), Kind == kombat::Call::Hold ? TEXT("hold at") : Kind == kombat::Call::Push ? TEXT("push to") : TEXT("follow to"), *Spot(Order.call.at));
			}
			FString operator()(const kombat::order::End&) const { return TEXT("End of turn"); }
			FString operator()(const kombat::order::Retreat&) const { return TEXT("Retreat"); }
		};

		/** An event in words: its name, whom it is about, and what else it tells. Never how bad a wound is. */
		struct FEventWords : FLogWords
		{
			/** "Down: Olena (1)". */
			FString About(const TCHAR* What, int32 Id) const { return FString::Printf(TEXT("%s: %s"), What, *Named(Id)); }
			/** "Exploded: T-64BV (7) at 352, 693". */
			FString About(const TCHAR* What, int32 Id, kombat::Point At) const { return FString::Printf(TEXT("%s at %s"), *About(What, Id), *Spot(At)); }

			FString operator()(const kombat::event::Moved& Event) const
			{
				const FString Mover = About(TEXT("Moved"), Event.unit);
				return Event.path.empty() ? Mover : FString::Printf(TEXT("%s to %s"), *Mover, *Spot(Event.path.back()));
			}
			FString operator()(const kombat::event::Said& Event) const { return FString::Printf(TEXT("Said: %s, %s"), *(Event.unit ? Named(Event.unit) : Spot(Event.at)), *Said(Event.note)); }
			FString operator()(const kombat::event::Shot& Event) const
			{
				FString Line = FString::Printf(TEXT("%s with %s at %s, %s"), *About(TEXT("Shot"), Event.unit), *Arm(Event.unit, Event.weapon), *Spot(Event.at), Event.hit ? TEXT("hit") : TEXT("miss"));
				if (Event.reaction) Line += TEXT(", as a reaction");
				if (Event.shotDown) Line += TEXT(", shot down");
				if (Event.astray) Line += TEXT(", lost its way");
				return Line;
			}
			FString operator()(const kombat::event::Smoke& Event) const { return About(TEXT("Smoke"), Event.unit, Event.at); }
			FString operator()(const kombat::event::Blast& Event) const { return FString::Printf(TEXT("Blast: %s %s"), Event.air ? TEXT("in the air over") : TEXT("at"), *Spot(Event.at)); }
			// Only what has a hull is hurt in this way: the rules tell of a soldier's wounds through Grazed and Down.
			FString operator()(const kombat::event::Hurt& Event) const { return FString::Printf(TEXT("%s, %s"), *About(TEXT("Hurt"), Event.unit, Event.at), *HullLoss(Event.amount)); }
			FString operator()(const kombat::event::Down& Event) const { return About(TEXT("Down"), Event.unit); }
			FString operator()(const kombat::event::CrewHit& Event) const { return FString::Printf(TEXT("%s, %s, %s"), *About(TEXT("Crew hit"), Event.unit), *Text(Event.name), *Text(Event.job)); }
			FString operator()(const kombat::event::Broken& Event) const { return FString::Printf(TEXT("%s, %s"), *About(TEXT("Broken"), Event.unit), *Text(kombat::detailsOf(Event.fault).name)); }
			FString operator()(const kombat::event::Exploded& Event) const { return About(TEXT("Exploded"), Event.unit, Event.at); }
			FString operator()(const kombat::event::Abandoned& Event) const { return About(TEXT("Abandoned"), Event.unit, Event.at); }
			FString operator()(const kombat::event::Swapped& Event) const { return About(TEXT("Swapped"), Event.unit); }
			FString operator()(const kombat::event::Covering& Event) const { return About(TEXT("Covering"), Event.unit); }
			FString operator()(const kombat::event::Posed& Event) const { return About(TEXT("Posed"), Event.unit); }
			// The rules call it Grazed, which tells how bad it is.
			FString operator()(const kombat::event::Grazed& Event) const { return About(TEXT("Wounded"), Event.unit); }
			FString operator()(const kombat::event::Suppressed& Event) const { return FString::Printf(TEXT("%s with %s"), *About(TEXT("Suppressed"), Event.unit, Event.at), *Arm(Event.unit, Event.weapon)); }
			FString operator()(const kombat::event::Aid& Event) const
			{
				FString Line = FString::Printf(TEXT("%s, %s"), *About(TEXT("Aid"), Event.casualty, Event.at), WordsOf(Event.kind).Words);
				if (Event.by) Line += TEXT(", by ") + Named(Event.by);
				return Line;
			}
			FString operator()(const kombat::event::Established& Event) const { return About(TEXT("Established"), Event.unit, Event.at); }
			FString operator()(const kombat::event::Overrun& Event) const { return FString::Printf(TEXT("Overrun: collection point at %s"), *Spot(Event.at)); }
			// The rules call it Dead, but it only says that the unit is off the field: it also follows Down for somebody who is wounded.
			FString operator()(const kombat::event::Dead& Event) const
			{
				const FString Line = About(TEXT("Off the field"), Event.unit, Event.at);
				return Event.adrift ? Line + TEXT(", adrift") : Line;
			}
			FString operator()(const kombat::event::Crew& Event) const
			{
				return FString::Printf(TEXT("Crew: %d out, %d lost at %s"), static_cast<int32>(Event.out.size()), static_cast<int32>(Event.lost.size()), *Spot(Event.at));
			}
			FString operator()(const kombat::event::Launched& Event) const { return FString::Printf(TEXT("%s by %s"), *About(TEXT("Launched"), Event.drone), *Named(Event.team)); }
			FString operator()(const kombat::event::Recalled& Event) const { return FString::Printf(TEXT("%s by %s"), *About(TEXT("Recalled"), Event.drone), *Named(Event.team)); }
			FString operator()(const kombat::event::Formed& Event) const { return About(TEXT("Formed"), Event.unit); }
			FString operator()(const kombat::event::Boarded& Event) const { return FString::Printf(TEXT("%s into %s"), *About(TEXT("Boarded"), Event.unit), *Named(Event.carrier)); }
			FString operator()(const kombat::event::Unloaded& Event) const { return FString::Printf(TEXT("%s from %s"), *About(TEXT("Unloaded"), Event.unit, Event.at), *Named(Event.carrier)); }
			FString operator()(const kombat::event::Bailed& Event) const { return FString::Printf(TEXT("%s, %d men"), *About(TEXT("Bailed"), Event.unit, Event.at), Event.men); }
			FString operator()(const kombat::event::Surrendered& Event) const { return FString::Printf(TEXT("%s, %d men"), *About(TEXT("Surrendered"), Event.unit, Event.at), Event.men); }
			FString operator()(const kombat::event::Reacted& Event) const { return FString::Printf(TEXT("%s, %s"), *About(TEXT("Reacted"), Event.unit), *Text(kombat::keyOf(Event.instinct))); }
			FString operator()(const kombat::event::OffTheLeash& Event) const { return FString::Printf(TEXT("%s for %d turns"), *About(TEXT("Off the leash"), Event.unit), Event.turns); }
			FString operator()(const kombat::event::CalledBack& Event) const { return FString::Printf(TEXT("%s by %s, %d turns left"), *About(TEXT("Called back"), Event.unit), *Named(Event.by), Event.turns); }
			FString operator()(const kombat::event::Dug& Event) const { return FString::Printf(TEXT("%s, %s"), *About(TEXT("Dug"), Event.unit, Event.at), Event.isDone ? TEXT("finished") : TEXT("not finished")); }
			FString operator()(const kombat::event::Collapsed& Event) const { return FString::Printf(TEXT("Collapsed: dugout at %s"), *Spot(Event.at)); }
			FString operator()(const kombat::event::Reloaded& Event) const { return FString::Printf(TEXT("%s, %s"), *About(TEXT("Reloaded"), Event.unit), *Arm(Event.unit, Event.weapon)); }
			FString operator()(const kombat::event::HandedOver& Event) const { return FString::Printf(TEXT("%s, %s to %s"), *About(TEXT("Handed over"), Event.unit), *Arm(Event.to, Event.weapon), *Named(Event.to)); }
			FString operator()(const kombat::event::Stopped& Event) const { return About(TEXT("Stopped by his plate"), Event.unit); }
			FString operator()(const kombat::event::Jamming& Event) const { return FString::Printf(TEXT("%s, %s"), *About(TEXT("Jamming"), Event.unit), Event.on ? TEXT("on") : TEXT("off")); }
			FString operator()(const kombat::event::FireCalled& Event) const
			{
				return FString::Printf(TEXT("%s, %s, watched by %s, falls in %d rounds"), *About(TEXT("Fire called"), Event.unit, Event.at), *Text(kombat::detailsOf(Event.battery).name), *Named(Event.observer), Event.rounds);
			}
			FString operator()(const kombat::event::DangerClose& Event) const
			{
				return FString::Printf(TEXT("%s, %s, %d of his own too close"), *About(TEXT("Danger close"), Event.unit, Event.at), *Text(kombat::detailsOf(Event.battery).name), static_cast<int32>(Event.inside.size()));
			}
			FString operator()(const kombat::event::Incoming& Event) const { return FString::Printf(TEXT("Incoming: %s at %s"), *Text(kombat::detailsOf(Event.battery).name), *Spot(Event.at)); }
			FString operator()(const kombat::event::GaveUp& Event) const { return About(TEXT("Gave up"), Event.unit); }
			FString operator()(const kombat::event::Arrived& Event) const { return TEXT("Arrived: ") + FString::JoinBy(Event.units, TEXT(", "), [this](int32 Id) { return Named(Id); }); }
			FString operator()(const kombat::event::Round&) const { return RoundBanner(Session.Battle()); }
		};
	}

	FString Text(std::string_view Words)
	{
		return FString::ConstructFromPtrSize(reinterpret_cast<const UTF8CHAR*>(Words.data()), static_cast<int32>(Words.size()));
	}

	FString FirstName(std::string_view Name)
	{
		return Text(Name.substr(0, Name.find(' ')));
	}

	FString Say(EBattlePhrase Phrase)
	{
		switch (Phrase)
		{
			case EBattlePhrase::EndTurn: return TEXT("End turn");
			case EBattlePhrase::Fast: return TEXT("Fast");
			case EBattlePhrase::Skip: return TEXT("Skip");
			case EBattlePhrase::Briefing: return TEXT("Briefing");
			case EBattlePhrase::Close: return TEXT("Close");
			case EBattlePhrase::LookAtTheField: return TEXT("Look at the field");
			case EBattlePhrase::HowItEnded: return TEXT("How it ended");

			case EBattlePhrase::Now: return TEXT("now");
			case EBattlePhrase::HisWholeTurn: return TEXT("his whole turn");
			case EBattlePhrase::AllHeHasLeft: return TEXT("all he has left");
			case EBattlePhrase::DivesIntoIt: return TEXT("dives into it");
			case EBattlePhrase::DigInTip: return TEXT("A shallow scrape. It takes about two turns, and helps whoever lies in it.");

			case EBattlePhrase::NobodyChosen: return TEXT("Choose one of your people.");
			case EBattlePhrase::NotPossibleNow: return TEXT("That is not possible now.");
			case EBattlePhrase::TooFarForThisTurn: return TEXT("Too far for this turn");
			case EBattlePhrase::NoWayThere: return TEXT("No way there this turn");
			case EBattlePhrase::WayIsWatched: return TEXT("Somebody with a loaded gun can see part of this way. Smoke, or fire at him first, would help.");
			case EBattlePhrase::SuppressionDoes: return TEXT("Few hits, but everyone in the circle aims and moves worse.");
			case EBattlePhrase::AlliesSetOff: return TEXT("The tank and the squad set off when you end your turn.");
			case EBattlePhrase::FriendsInside: return TEXT("Friends inside");

			case EBattlePhrase::SectorOfFire: return TEXT("Sector of fire!");
			case EBattlePhrase::SnapShot: return TEXT("Snap shot!");
			case EBattlePhrase::KeepTheirHeadsDown: return TEXT("Keep their heads down!");
			case EBattlePhrase::LostItsWay: return TEXT("Lost its way");
			case EBattlePhrase::ShotDown: return TEXT("Shot down");
			case EBattlePhrase::Down: return TEXT("Down");
			case EBattlePhrase::CrewHit: return TEXT("Crew hit");
			case EBattlePhrase::Destroyed: return TEXT("Destroyed");
			case EBattlePhrase::Wounded: return TEXT("Wounded");
			case EBattlePhrase::PlateHolds: return TEXT("The plate holds");
			case EBattlePhrase::OffTheLeash: return TEXT("Off the leash");
			case EBattlePhrase::CalledBack: return TEXT("Called back");
			case EBattlePhrase::AmmunitionGoesUp: return TEXT("Ammunition goes up!");
			case EBattlePhrase::CrewBailsOut: return TEXT("Crew bails out");
			case EBattlePhrase::CollectionPointIsUp: return TEXT("Collection point is up");
			case EBattlePhrase::CollectionPointOverrun: return TEXT("Collection point overrun!");

			case EBattlePhrase::YourAllies: return TEXT("Your allies");
			case EBattlePhrase::TheEnemy: return TEXT("The enemy");

			case EBattlePhrase::CollectionPoint: return TEXT("Collection point");
			case EBattlePhrase::RearCollectionPoint: return TEXT("Rear collection point");
			case EBattlePhrase::WayOut: return TEXT("Way out");
		}
		return FString();
	}

	// The missions

	FString MissionName(kombat::TestMission Mission)
	{
		return WordsOf(Mission).Name;
	}

	FString Briefing(kombat::TestMission Mission)
	{
		return WordsOf(Mission).Briefing;
	}

	// The panel

	FString Round(const kombat::Battle& Battle)
	{
		const int32 Last = Battle.goal.limit;
		return Last < kombat::NO_LIMIT ? FString::Printf(TEXT("Round %d of %d"), FMath::Min(Battle.turn, Last), Last) : RoundBanner(Battle);
	}

	FString News(const kombat::Battle& Battle, kombat::TestMission Mission)
	{
		switch (Mission)
		{
			case kombat::TestMission::Hold: return kombat::mayLeave(Battle) ? TEXT("You have held long enough. Go, or stay and beat them") : SquareNews(Battle);
			case kombat::TestMission::Assault:
			{
				const int32 Beaten = BeatenIn(Battle);
				return Beaten > 0 ? FString::Printf(TEXT("%d of them out of the fight"), Beaten) : TEXT("Drive them out of the village");
			}
			case kombat::TestMission::Raid: return kombat::mayLeave(Battle) ? TEXT("The howitzer is gone. Get everybody out") : TEXT("Destroy the howitzer");
			case kombat::TestMission::FirstContact: return SquareNews(Battle);
			case kombat::TestMission::Drones:
			{
				if (!kombat::canHoldGoal(Battle)) return TEXT("Too few of you to hold the square. Stop their drones");
				return Battle.hold[0] > 0 ? FString::Printf(TEXT("On the square for %d of %d rounds"), Battle.hold[0], Battle.goal.win[0]) : TEXT("Get to the square, or stop their drones");
			}
		}
		return FString();
	}

	FString RoundBanner(const kombat::Battle& Battle)
	{
		return FString::Printf(TEXT("Round %d"), Battle.turn);
	}

	FString Status(const kombat::Battle& Battle, int32 Uid)
	{
		if (FBattleSession::PersonIn(Battle.away, Uid)) return TEXT("Out");
		if (const auto Down = std::ranges::find(Battle.casualties, Uid, &kombat::Casualty::uid); Down != Battle.casualties.end())
		{
			if (Down->severity == kombat::Severity::Deadly) return DeadWord;
			if (Down->isSafe) return TEXT("Safe in the rear");
			if (Down->isCollected) return CollectedWord;
			if (Down->carrier) return TEXT("Being carried");
			return Down->isStable ? TEXT("Down, bleeding stopped") : BleedingWord;
		}
		const kombat::Unit* Unit = FBattleSession::PersonIn(Battle.units, Uid);
		if (!Unit) return DeadWord;
		if (kombat::droneOf(Battle, *Unit)) return TEXT("Flying");
		if (kombat::isOffTheLeash(*Unit)) return Say(EBattlePhrase::OffTheLeash);
		if (kombat::isPinned(*Unit)) return TEXT("Pinned down");
		if (Unit->sector) return Unit->sector->isFinal ? Title(EBattleDeed::FinalLine) : TEXT("Covers a sector");
		return PointsOfPool(*Unit);
	}

	FString DroneStatus(const kombat::Unit& Drone)
	{
		return FString::Printf(TEXT("In the air \u00B7 %d m"), FMath::FloorToInt32(Drone.left));
	}

	FString Who(const kombat::Unit& Unit)
	{
		const FString Job = Text(kombat::kindOf(Unit).name);
		const int32 Metres = FMath::FloorToInt32(Unit.left);
		TArray<FString> Lines;
		if (FBattleSession::UidOf(Unit) != 0)
		{
			Lines = {Text(NameOf(Unit)), FString::Printf(TEXT("%s, %s"), *Job, *RankOf(Unit)), PointsOfPool(Unit), FString::Printf(TEXT("walks %d m, %s"), Metres, PressureWord(Unit))};
		}
		else
		{
			// Of the player's units only a drone has no name.
			Lines = {Job, TEXT("One way: gone when it hits"), FString::Printf(TEXT("%d m left"), Metres)};
		}

		TArray<FString> Troubles;
		if (kombat::isOffTheLeash(Unit)) Troubles.Add(TEXT("off the leash"));
		if (Unit.isHurt) Troubles.Add(WoundedWord);
		if (kombat::isPinned(Unit)) Troubles.Add(PinnedWord);
		if (Unit.carrying) Troubles.Add(TEXT("carrying somebody"));
		if (!Troubles.IsEmpty()) Lines.Add(FString::Join(Troubles, TEXT(", ")));
		return FString::Join(Lines, TEXT("\n"));
	}

	FString Card(const kombat::Battle& Battle, kombat::TestMission Mission, const kombat::Unit& Unit)
	{
		const kombat::UnitKind& Kind = kombat::kindOf(Unit);
		const int32 Uid = FBattleSession::UidOf(Unit);
		TArray<FString> State = {Text(Uid != 0 ? Kind.name : Kind.type), RankOf(Unit)};
		if (kombat::isSoldier(Unit))
		{
			State.Add(PostureWord(Unit.posture));
			State.Add(PressureWord(Unit));
		}
		else if (Unit.men.empty())
		{
			State.Add(FString::Printf(TEXT("hull %s"), *Percent(Unit.hp / Kind.hp)));
			for (const kombat::Fault Fault : {kombat::Fault::Drive, kombat::Fault::Sights, kombat::Fault::Gun})
			{
				if (Unit.faults[Fault]) State.Add(Text(kombat::detailsOf(Fault).name).ToLower());
			}
		}
		if (Unit.isHurt) State.Add(WoundedWord);

		TArray<FString> Lines = {Text(Uid != 0 ? NameOf(Unit) : Kind.name), FString::Join(State, TEXT(", ")), WordsOf(kombat::alertOf(Battle, Unit)).OnCard};
		if (Uid != 0) Lines.Add(Text(PersonOf(Mission, Uid).story));
		Lines.Add(Text(Kind.description));
		for (const kombat::Weapon& Weapon : Kind.weapons)
		{
			const FString Reach = FString::Printf(TEXT("%s, %d m"), *Text(Weapon.name), FMath::RoundToInt32(Weapon.range));
			Lines.Add(Weapon.tip.empty() ? Reach : FString::Printf(TEXT("%s. %s"), *Reach, *Text(Weapon.tip)));
		}
		return FString::Join(Lines, TEXT("\n"));
	}

	FString Hint(const kombat::Battle& Battle, const kombat::Unit* Chosen, const FBattleAction* Aimed)
	{
		// A call to the allies is made by nobody in particular.
		if (Aimed && BattleActions::IsCall(*Aimed)) return TEXT("Choose a place for the tank and the squad.");
		if (!Chosen) return Say(EBattlePhrase::NobodyChosen);

		const FString Name = FirstName(NameOf(*Chosen));
		if (kombat::isOffTheLeash(*Chosen)) return FString::Printf(TEXT("%s is off the leash and listens to nobody. The red line shows the way he will run."), *Name);
		if (!Aimed)
		{
			// Out of points, or a pilot who has given her turn to her drone.
			const bool bDone = FBattleSession::UidOf(*Chosen) != 0 && !FBattleSession::CanStillAct(Battle, *Chosen);
			return bDone ? FString::Printf(TEXT("%s is done for this turn."), *Name) : TEXT("Choose a spot to go to, or an enemy to fire at.");
		}
		switch (Aimed->Deed)
		{
			case EBattleDeed::Fire: return Aimed->Aim == EBattleAim::Ground ? TEXT("Choose where it should land.") : TEXT("Choose a target. The numbers are your chances to hit.");
			case EBattleDeed::Sector: return TEXT("Choose the direction to cover.");
			case EBattleDeed::FinalLine: return TEXT("Choose where the line runs.");
			case EBattleDeed::Suppress: return TEXT("Choose the ground to keep under fire.");
			default: return FString(); // nothing else is aimed
		}
	}

	// Over the figures

	FString TagName(const kombat::Unit& Unit)
	{
		return FBattleSession::UidOf(Unit) != 0 ? FirstName(NameOf(Unit)) : Text(kombat::kindOf(Unit).name);
	}

	FString TagState(const kombat::Battle& Battle, const kombat::Unit& Unit)
	{
		// What an enemy would do is always worth a word. Of the player's own people only what he has told them, and of his allies nothing.
		const kombat::Alert Alert = kombat::alertOf(Battle, Unit);
		const EBattleSide Side = FBattleSession::SideOf(Unit);
		const bool bTold = Side == EBattleSide::Enemy || (Side == EBattleSide::Players && (Alert == kombat::Alert::Covering || Alert == kombat::Alert::HoldingFire));

		TArray<FString> Words;
		if (kombat::isPinned(Unit)) Words.Add(TEXT("Pinned"));
		else if (const TCHAR* Word = WordsOf(Alert).OverIt; bTold && *Word) Words.Add(Word);
		if (Unit.isHurt) Words.Add(WoundedWord);
		return FString::Join(Words, TEXT(", "));
	}

	FString BodyState(const kombat::Casualty& Casualty)
	{
		if (Casualty.severity == kombat::Severity::Deadly) return DeadWord;
		if (Casualty.isCollected) return CollectedWord;
		return Casualty.isStable ? TEXT("Bleeding stopped") : BleedingWord;
	}

	// Buttons

	FString Title(EBattleDeed Deed, const FString& About, const FString& To)
	{
		switch (Deed)
		{
			case EBattleDeed::Sector: return TEXT("Sector of fire");
			case EBattleDeed::FinalLine: return TEXT("Final line");
			case EBattleDeed::Suppress: return TEXT("Suppress");
			case EBattleDeed::CallBack: return FString::Printf(TEXT("Call back %s"), *About);
			case EBattleDeed::Reload: return TEXT("Reload");
			case EBattleDeed::HandOver: return FString::Printf(TEXT("%s to %s"), *About, *To);
			case EBattleDeed::Treat: return FString::Printf(TEXT("Treat %s"), *About);
			case EBattleDeed::Carry: return FString::Printf(TEXT("Carry %s"), *About);
			case EBattleDeed::PutDown: return TEXT("Put down");
			case EBattleDeed::CollectionPoint: return Say(EBattlePhrase::CollectionPoint);
			case EBattleDeed::Launch: return TEXT("Launch FPV");
			case EBattleDeed::Recall: return TEXT("Bring it back");
			case EBattleDeed::DigIn: return TEXT("Dig in");
			case EBattleDeed::HoldFire: return TEXT("Hold fire");
			case EBattleDeed::FireAtWill: return TEXT("Fire at will");
			case EBattleDeed::AlliesHold: return TEXT("Allies: hold here");
			case EBattleDeed::AlliesPush: return TEXT("Allies: push here");
			case EBattleDeed::Fire:
			case EBattleDeed::Pose:
				break;
		}
		return FString();
	}

	FString Price(int32 Points)
	{
		return FString::Printf(TEXT("%d AP"), Points);
	}

	FString PriceOrMore(int32 Points)
	{
		return FString::Printf(TEXT("%s or more"), *Price(Points));
	}

	FString PriceAndLeft(int32 Points, int32 Left)
	{
		return FString::Printf(TEXT("%s, %d left"), *Price(Points), Left);
	}

	FString PriceOfReload(int32 Points, int32 Loaded, int32 Magazines)
	{
		return FString::Printf(TEXT("%s, %d in it, %d left"), *Price(Points), Loaded, Magazines);
	}

	// What an order would do

	FString Way(double Metres, double Points, std::optional<double> Cover, int32 Watchers)
	{
		TArray<FString> Words = {FString::Printf(TEXT("%d m"), FMath::RoundToInt32(Metres))};
		// Rounded up, but not for the hair over a whole number that the sum can leave.
		if (Points > 0) Words.Add(Price(FMath::Max(1, FMath::CeilToInt32(Points - 0.05))));
		if (Cover) Words.Add(*Cover >= 0.5 ? TEXT("good cover") : *Cover >= 0.1 ? TEXT("some cover") : TEXT("no cover"));
		if (Watchers > 0) Words.Add(FString::Printf(TEXT("%d can fire at you"), Watchers));
		return FString::Join(Words, TEXT(" \u00B7 "));
	}

	FString Chance(const kombat::Forecast& Forecast, const kombat::Weapon& Weapon, const kombat::Unit& Target, double Cover)
	{
		FString ToHit = FString::Printf(TEXT("%s to hit"), *Percent(ChanceOfAHit(Forecast, Weapon)));
		if (Weapon.shots > 1) ToHit += FString::Printf(TEXT(" (%d rounds, %s each)"), Weapon.shots, *Percent(Forecast.p.value_or(0.0)));

		TArray<FString> Parts = {ToHit};
		if (Cover >= 0.1) Parts.Add(TEXT("he has cover"));
		if (Forecast.plate) Parts.Add(FString::Printf(TEXT("strikes the %s"), PlateWord(*Forecast.plate)));
		if (Forecast.dmg < 1 && !kombat::isSoldier(Target)) Parts.Add(TEXT("cannot get through"));
		if (Forecast.kill >= 0.05) Parts.Add(FString::Printf(TEXT("%s that its ammunition blows"), *Percent(Forecast.kill)));
		return FString::Join(Parts, TEXT(", ")) + TEXT(".");
	}

	FString Odds(const kombat::Forecast& Forecast, const kombat::Weapon& Weapon)
	{
		const bool bCanHit = Forecast.why == kombat::Refusal::Allowed && Forecast.p;
		return bCanHit ? Percent(ChanceOfAHit(Forecast, Weapon)) : TEXT("\u2013");
	}

	FString Careful(const TArray<FString>& FirstNames)
	{
		return FirstNames.IsEmpty() ? FString() : FString::Printf(TEXT("Careful: %s would be in the blast."), *FString::Join(FirstNames, TEXT(" and ")));
	}

	FString InTheBlast(int32 Enemies)
	{
		return FString::Printf(TEXT("%d in the blast"), Enemies);
	}

	FString SectorDoes(bool bFinal, int32 Shots)
	{
		const FString Times = Shots == 1 ? TEXT("once") : Shots == 2 ? TEXT("twice") : FString::Printf(TEXT("up to %d times"), Shots);
		return FString::Printf(TEXT("%s, %s. Takes all the points he has left: the more there are, the more often he fires."),
			bFinal ? TEXT("Fires on whoever crosses this line") : TEXT("Fires on whoever moves in here on the enemy\u2019s turn"), *Times);
	}

	// What happened

	FString Said(kombat::event::Note Note)
	{
		switch (Note)
		{
			case kombat::event::Note::WayBlocked: return TEXT("Way blocked");
			case kombat::event::Note::Contact: return TEXT("Contact!");
			case kombat::event::Note::Bounced: return TEXT("Bounced");
			case kombat::event::Note::Missed: return TEXT("Missed");
			case kombat::event::Note::Strayed: return TEXT("Off course");
		}
		return FString();
	}

	FString IsDown(std::string_view Name)
	{
		return FString::Printf(TEXT("%s is down!"), *Text(Name));
	}

	FString HullLoss(double Amount)
	{
		return FString::Printf(TEXT("Hull \u2212%d"), FMath::RoundToInt32(Amount));
	}

	FString Aid(kombat::event::Aid::Kind Kind, std::string_view Name)
	{
		// That somebody went down has been said already, when it happened.
		if (Kind == kombat::event::Aid::Down) return FString();
		return FString::Printf(TEXT("%s: %s"), *FirstName(Name), WordsOf(Kind).Words);
	}

	EBattleTone ToneOf(kombat::event::Aid::Kind Kind)
	{
		return WordsOf(Kind).Tone;
	}

	FString OrderLine(const FBattleSession& Session, const kombat::Order& Order)
	{
		return std::visit(FOrderWords{{Session}}, Order);
	}

	FString EventLine(const FBattleSession& Session, const kombat::Event& Event)
	{
		return std::visit(FEventWords{{Session}}, Event);
	}

	// The end

	FString EndHeading(kombat::TestMission Mission, bool bWon)
	{
		return bWon ? WordsOf(Mission).Won : WordsOf(Mission).Lost;
	}

	FString EndReason(kombat::TestMission Mission, const kombat::Verdict& Verdict)
	{
		const FMissionWords& Words = WordsOf(Mission);
		switch (Verdict.why)
		{
			case kombat::Ending::Wiped: return Verdict.winner == 0 ? TEXT("None of them is left in the village.") : TEXT("None of your people is left standing.");
			case kombat::Ending::Goal: return Words.Goal;
			case kombat::Ending::Time:
			case kombat::Ending::Retreat: return Words.Time;
			case kombat::Ending::Broken: return Words.Broken;
			case kombat::Ending::Away: return Words.Away;
		}
		return FString();
	}

	FString Fate(const kombat::Battle& Battle, kombat::TestMission Mission, int32 Uid)
	{
		const FString Line = FString::Printf(TEXT("%s: %s"), *Text(PersonOf(Mission, Uid).name), FateWords(kombat::fateOf(Battle, Uid)));
		const kombat::Unit* Alive = FBattleSession::PersonIn(Battle.units, Uid);
		if (!Alive) Alive = FBattleSession::PersonIn(Battle.away, Uid);
		return Alive && Alive->kills > 0 ? Line + FString::Printf(TEXT(", %d put out of action"), Alive->kills) : Line;
	}
}
