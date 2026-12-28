#include "Playback.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <variant>

#include "BattleGround.h"
#include "BattleSession.h"
#include "BattleShow.h"
#include "BattleStage.h"
#include "BattleWords.h"
#include "Figure.h"
#include "Kombat/Faults.h"
#include "Kombat/Kinds.h"
#include "Kombat/Kit.h"
#include "Kombat/Map.h"
#include "Templates/Function.h"
#include "Templates/UniquePtr.h"

// The times and speeds are those of pc/test-battle/playback.js.

namespace
{
	constexpr float FastPace = 3.f;

	// Metres a second: faster than life, so that nobody has to wait.
	constexpr double OnFoot = 17.0;
	constexpr double ByVehicle = 26.0;
	constexpr double ByAir = 60.0;
	constexpr double RocketSpeed = 170.0;

	constexpr double TurnsIntoLegWithin = 4.0; // metres of a leg after which a figure looks along it
	constexpr double UnseenMuzzle = 300.0;     // cm above the land where the round of somebody starts who is not seen

	const FLinearColor PlayersTracer(0.98f, 0.85f, 0.54f);
	const FLinearColor EnemysTracer(0.62f, 1.f, 0.63f);
	const FLinearColor BigRoundTracer(1.f, 0.71f, 0.36f);

	constexpr kombat::WeaponId Rockets[] = { kombat::WeaponId::Nlaw, kombat::WeaponId::Law, kombat::WeaponId::Rpg, kombat::WeaponId::Arkan, kombat::WeaponId::Tow };

	/** The place that lies this share of the way from one place to another. */
	kombat::Point PartWay(kombat::Point From, kombat::Point To, double Share)
	{
		return { FMath::Lerp(From.x, To.x, Share), FMath::Lerp(From.z, To.z, Share) };
	}

	/** A place within so many metres of another, to the east and to the south: rounds do not all land on one spot. Only the picture: the rules have said where they land. */
	kombat::Point Scattered(kombat::Point At, double Within)
	{
		return { At.x + FMath::FRandRange(-Within, Within), At.z + FMath::FRandRange(-Within, Within) };
	}

	/** The streak of a round from a rifle or a machine gun, in the colour of its side. Somebody the session does not know fires in the player's colour. */
	FTracer BulletTracer(const kombat::Unit* By)
	{
		FTracer Tracer;
		Tracer.Colour = By && FBattleSession::SideOf(*By) == EBattleSide::Enemy ? EnemysTracer : PlayersTracer;
		Tracer.Width = 2.f;
		Tracer.Seconds = 0.12f;
		return Tracer;
	}

	/** The streak of anything bigger. Half way it is `Arc` cm above the straight line: for what is thrown or lobbed. */
	FTracer ShellTracer(float Seconds, float Arc = 0.f)
	{
		FTracer Tracer;
		Tracer.Colour = BigRoundTracer;
		Tracer.Width = 3.f;
		Tracer.Arc = Arc;
		Tracer.Seconds = Seconds;
		return Tracer;
	}

	/** The tone of a word about a figure, from what it means for that figure's own side: what is bad for the enemy is good for the player. Allies count as his own. */
	EBattleTone ToneFor(const AFigure& Figure, EBattleTone ForItsSide)
	{
		if (Figure.Side() != EBattleSide::Enemy || ForItsSide == EBattleTone::Plain) return ForItsSide;
		return ForItsSide == EBattleTone::Good ? EBattleTone::Bad : EBattleTone::Good;
	}

	/** Writes a word over the figure of a unit. False if it has none: then nothing is said, and there is nothing to wait for. */
	bool SayOver(ABattleStage& Stage, int32 Id, const FString& Words, EBattleTone ForItsSide)
	{
		const AFigure* Figure = Stage.FigureOf(Id);
		if (Figure) Stage.Say(Figure->Top(), Words, ToneFor(*Figure, ForItsSide));
		return Figure != nullptr;
	}

	/**
	 * One thing that is shown: a walk, a round in the air, a word, a wait. This one only waits.
	 * A clip knows the unit it is about by its id and asks the stage for the figure when its turn comes: a unit that has no figure then is not seen,
	 * and the clip shows nothing and takes no time.
	 */
	struct FClip
	{
		virtual ~FClip() = default;

		/** Its turn has come. It can still change here how long it takes. `Pace` tells how many times faster than usual everything goes. */
		virtual void Begin(ABattleStage& Stage, float Pace) {}
		/** Shows the moment at which this share of its time is over. The last call has 1. */
		virtual void Show(ABattleStage& Stage, float Share) {}

		/** Writes what the log says about the event that begins with this clip. */
		void WriteLine() const
		{
			if (!Line.IsEmpty()) UE_LOG(LogKombatWar, Log, TEXT("%s"), *Line);
		}

		FString Line;               // about the event that begins with this clip, for the log. Empty for a clip in the middle of an event
		float Seconds = 0.f;        // how long it takes, at the usual pace
		float Played = 0.f;         // how much of that is over
		float InAir = 0.f;          // for so long a round that it has sent off is in the air, at the usual pace
		bool bAfterLanding = false; // it does not begin before every round in the air has landed
		bool bBegun = false;
	};

	/** Something that happens in a moment: a word, a look of the camera, a figure that falls. */
	struct FDeed : FClip
	{
		TFunction<float(ABattleStage&)> Do; // gives the seconds to wait afterwards: none if it had nothing to show

		virtual void Begin(ABattleStage& Stage, float Pace) override
		{
			Seconds = Do(Stage);
		}
	};

	/** Somebody comes into sight: he gets a figure, unless he has one. */
	struct FAppear : FClip
	{
		kombat::Unit Unit; // as he is to be shown

		virtual void Begin(ABattleStage& Stage, float Pace) override
		{
			if (!Stage.FigureOf(Unit.id)) Stage.Reveal(Unit);
		}
	};

	/** A figure goes one leg of its way, and turns into it as it sets off. */
	struct FWalk : FClip
	{
		int32 Id = 0;
		kombat::Point From, To;
		double Face = 0.0, Turn = 0.0; // where it looks when it sets off, and how far it turns from there: radians

		virtual void Begin(ABattleStage& Stage, float Pace) override
		{
			const AFigure* Figure = Stage.FigureOf(Id);
			if (!Figure) return;
			const double Speed = Figure->IsAircraft() ? ByAir : !Figure->IsSoldier() ? ByVehicle : Figure->Posture() == kombat::Posture::Prone ? OnFoot / 2 : OnFoot;
			Seconds = static_cast<float>(kombat::gap(From, To) / Speed);
			Face = Figure->Face();
			Turn = BattleGround::TurnBetween(Face, BattleGround::Bearing(From, To));
		}

		virtual void Show(ABattleStage& Stage, float Share) override
		{
			AFigure* Figure = Stage.FigureOf(Id);
			if (!Figure) return;
			const double Heading = Face + Turn * FMath::Min(1.0, Share * kombat::gap(From, To) / TurnsIntoLegWithin);
			Figure->MoveTo(PartWay(From, To, Share));
			Figure->TurnTo(Heading);
			Figure->AimAt(Heading); // a turret looks ahead on the way
		}
	};

	/** Somebody turns his weapon, or his turret, to a place. */
	struct FTurn : FClip
	{
		int32 Id = 0;
		kombat::Point To;
		double Aim = 0.0, Turn = 0.0; // where the weapon points at first, and how far it turns from there: radians

		virtual void Begin(ABattleStage& Stage, float Pace) override
		{
			const AFigure* Figure = Stage.FigureOf(Id);
			if (!Figure) return;
			Aim = Figure->Aim();
			Turn = BattleGround::TurnBetween(Aim, BattleGround::Bearing(Figure->Place(), To));
			if (FMath::Abs(Turn) >= 0.03) Seconds = static_cast<float>(FMath::Clamp(FMath::Abs(Turn) * 0.26, 0.06, 0.5));
		}

		virtual void Show(ABattleStage& Stage, float Share) override
		{
			if (AFigure* Figure = Stage.FigureOf(Id)) Figure->AimAt(Aim + Turn * Share);
		}
	};

	/** A round leaves somebody's weapon and flies to a place. `Seconds` is the time until the next thing is shown: less than the flight if nobody waits for it. */
	struct FRound : FClip
	{
		int32 Id = 0;                        // who fires
		std::optional<kombat::Point> Unseen; // where the round starts, high above the land, if he has no figure. Without it nothing flies then
		kombat::Point At;                    // where it lands
		double Lift = 0.0;                   // cm above the land there
		FTracer Tracer;                      // its colour, width and arc, and its time in the air at the usual pace

		virtual void Begin(ABattleStage& Stage, float Pace) override
		{
			const AFigure* Figure = Stage.FigureOf(Id);
			if (!Figure && !Unseen)
			{
				Seconds = 0.f;
				return;
			}
			InAir = Tracer.Seconds;
			Tracer.From = Figure ? Figure->Muzzle() : BattleGround::OnLand(Stage.GetWorld(), *Unseen, UnseenMuzzle);
			Tracer.To = BattleGround::OnLand(Stage.GetWorld(), At, Lift);
			Tracer.Seconds /= Pace; // the stage counts its flight by the clock
			Stage.Fly(Tracer);
		}
	};

	/** A drone flies into its target, and comes down as it goes. */
	struct FDive : FClip
	{
		int32 Id = 0;
		kombat::Point From, To;

		virtual void Begin(ABattleStage& Stage, float Pace) override
		{
			const AFigure* Figure = Stage.FigureOf(Id);
			if (!Figure) return;
			From = Figure->Place();
			Seconds = static_cast<float>(FMath::Clamp(kombat::gap(From, To) * 0.007, 0.45, 1.4));
		}

		virtual void Show(ABattleStage& Stage, float Share) override
		{
			AFigure* Figure = Stage.FigureOf(Id);
			if (!Figure) return;
			Figure->MoveTo(PartWay(From, To, Share));
			Figure->SetHeight(1.0 - 0.95 * Share * Share * Share);
		}
	};

	/** A drone that has been launched rises to its height. */
	struct FRise : FClip
	{
		int32 Id = 0;

		virtual void Begin(ABattleStage& Stage, float Pace) override
		{
			if (!Stage.FigureOf(Id)) Seconds = 0.f;
		}

		virtual void Show(ABattleStage& Stage, float Share) override
		{
			if (AFigure* Figure = Stage.FigureOf(Id)) Figure->SetHeight(Share);
		}
	};

	/** Puts a new clip of a kind behind the others. */
	template <class FKind> FKind& AddClip(TArray<TUniquePtr<FClip>>& Clips)
	{
		TUniquePtr<FKind> Clip = MakeUnique<FKind>();
		FKind& Added = *Clip;
		Clips.Emplace(MoveTemp(Clip));
		return Added;
	}

	/**
	 * Makes the clips of an outcome, one event after another. Whatever a clip needs of the session it takes here: who is seen where, who had a sector,
	 * what a weapon is. The session has moved on when the clip is played.
	 */
	class FClipWriter
	{
	public:
		FClipWriter(const FBattleSession& Fought, TArray<TUniquePtr<FClip>>& Into) : Session(Fought), Clips(Into) {}

		/** The clips of one event. The first of them carries its line for the log; an event that shows nothing gets a clip for that alone. */
		void Write(const kombat::Event& Event)
		{
			const int32 First = Clips.Num();
			std::visit(*this, Event);
			if (Clips.Num() == First) Add<FClip>();
			Clips[First]->Line = BattleWords::EventLine(Session, Event);
		}

		/** What follows waits until every round in the air has landed. */
		void Land()
		{
			Add<FClip>().bAfterLanding = true;
		}

		void operator()(const kombat::event::Moved& Moved)
		{
			const kombat::Unit* Unit = Session.Known(Moved.unit);
			if (!Unit) return;
			TArray<bool> Seen;
			for (const kombat::Point At : Moved.path) Seen.Add(Session.ShowsAt(*Unit, At));
			const int32 First = Seen.Find(true);
			if (First == INDEX_NONE) return;

			// Whoever had no figure comes into sight where the player first sees him on his way, not where he ends.
			kombat::Unit& There = Add<FAppear>().Unit;
			There = *Unit;
			There.x = Moved.path[First].x;
			There.z = Moved.path[First].z;
			LookAt(Moved.unit);
			for (int32 Leg = 1; Leg < Seen.Num(); Leg++)
			{
				const kombat::Point From = Moved.path[Leg - 1], To = Moved.path[Leg];
				if (kombat::gap(From, To) < 0.01 || (!Seen[Leg - 1] && !Seen[Leg])) continue;
				FWalk& Walk = Add<FWalk>();
				Walk.Id = Moved.unit;
				Walk.From = From;
				Walk.To = To;
			}
			if (FBattleSession::SideOf(*Unit) == EBattleSide::Players) LookAt(Moved.unit);
		}

		void operator()(const kombat::event::Shot& Shot)
		{
			const kombat::Unit* Shooter = Session.Known(Shot.unit);
			const bool bOpens = !LastShot || LastShot->unit != Shot.unit || LastShot->weapon != Shot.weapon || LastShot->reaction != Shot.reaction;
			LastShot = &Shot;
			// A one-way drone that the player sees is its own round. One that he does not see is shown as any round of somebody unseen.
			if (Appear(Shot.unit) && Shot.suicide) return Dive(Shot);

			if (bOpens)
			{
				Frame(Shot.unit, Shot.at, true);
				if (Shot.reaction) Word(Shot.unit, HadSector(Shot.unit) ? EBattlePhrase::SectorOfFire : EBattlePhrase::SnapShot, EBattleTone::Good);
				Turn(Shot.unit, Shot.at);
				Pause(Shot.unit, 0.12f);
			}

			FTracer Tracer;
			float Next = 0.f; // seconds until the next thing is shown: the whole flight if the round is waited for
			if (Shot.icon == kombat::WeaponIcon::Mg)
			{
				Tracer = BulletTracer(Shooter);
				Next = 0.08f;
			}
			else if (Shot.arc)
			{
				Wait(0.4f);
				Tracer = ShellTracer(0.7f, 900.f);
				Next = Tracer.Seconds;
			}
			else if (std::ranges::find(Rockets, Shot.weapon) != std::end(Rockets))
			{
				// The unit's own weapon first: it knows what he carries besides the weapons of his kind.
				const kombat::Weapon* Weapon = Shooter ? kombat::weaponOf(*Shooter, Shot.weapon) : kombat::weaponOf(kombat::kindOf(Shot.kind), Shot.weapon);
				const double Flight = FMath::Clamp(kombat::gap(Shot.from, Shot.at) / RocketSpeed, 0.3, 1.2);
				Tracer = ShellTracer(static_cast<float>(Flight), Weapon && Weapon->top ? 1000.f : 0.f);
				Next = Tracer.Seconds;
			}
			else
			{
				Tracer = ShellTracer(0.15f);
				Next = Shot.quick ? 0.13f : Tracer.Seconds;
			}
			const double Lift = Shot.atDrone ? AFigure::DroneHeight : Shot.hit ? 100.0 : FMath::FRandRange(0.0, 150.0);
			Fly(Shot.unit, Scattered(Shot.at, Shot.hit ? 0.15 : 1.2), Lift, Tracer, Next).Unseen = Shot.from;
		}

		void operator()(const kombat::event::Suppressed& Suppressed)
		{
			Appear(Suppressed.unit);
			Frame(Suppressed.unit, Suppressed.at);
			Turn(Suppressed.unit, Suppressed.at);
			Word(Suppressed.unit, EBattlePhrase::KeepTheirHeadsDown, EBattleTone::Plain);
			const FTracer Tracer = BulletTracer(Session.Known(Suppressed.unit));
			for (int32 Burst = 0; Burst < 3; Burst++)
			{
				for (int32 Number = 0; Number < 5; Number++)
				{
					const bool bLastOfBurst = Number == 4;
					Fly(Suppressed.unit, Scattered(Suppressed.at, 10.0), 50.0, Tracer, bLastOfBurst ? 0.2f : 0.07f);
				}
			}
		}

		void operator()(const kombat::event::Smoke& Smoke)
		{
			Appear(Smoke.unit);
			Turn(Smoke.unit, Smoke.at);
			Pause(Smoke.unit, 0.4f);
			const FTracer Tracer = ShellTracer(0.6f, 900.f);
			Fly(Smoke.unit, Smoke.at, 0.0, Tracer, Tracer.Seconds);
		}

		void operator()(const kombat::event::Blast& Blast)
		{
			Land();
			Then([At = Blast.at, Radius = static_cast<float>(Blast.rings.light * 0.8 * 100.0)](ABattleStage& Stage)
			{
				Stage.Burst(FBlast{ BattleGround::OnLand(Stage.GetWorld(), At), Radius });
				return 0.3f;
			});
		}

		void operator()(const kombat::event::Hurt& Hurt)
		{
			Land();
			// Only what has a hull is hurt in this way: the rules tell of a soldier's wounds through Grazed and Down.
			if (Hurt.amount >= 1) Word(Hurt.unit, BattleWords::HullLoss(Hurt.amount), EBattleTone::Bad);
		}

		void operator()(const kombat::event::Down& Down)
		{
			Land();
			const kombat::Unit* Unit = Session.Known(Down.unit);
			const bool bNamed = Unit && FBattleSession::UidOf(*Unit) != 0; // one of the player's own people
			const FString Words = bNamed ? BattleWords::IsDown(Down.name) : BattleWords::Say(EBattlePhrase::Down);
			Then([Id = Down.unit, Words, CrewHit = BattleWords::Say(EBattlePhrase::CrewHit), After = bNamed ? 0.7f : 0.2f](ABattleStage& Stage) -> float
			{
				const AFigure* Figure = Stage.FigureOf(Id);
				if (!Figure) return 0.f;
				const bool bSoldier = Figure->IsSoldier();
				Stage.Say(Figure->Top(), bSoldier ? Words : CrewHit, ToneFor(*Figure, EBattleTone::Bad));
				if (bSoldier) Stage.Fall(Id);
				return After;
			});
		}

		void operator()(const kombat::event::Dead& Dead)
		{
			Land();
			Then([Id = Dead.unit, At = Dead.at](ABattleStage& Stage) -> float
			{
				const AFigure* Figure = Stage.FigureOf(Id);
				if (!Figure) return 0.f;
				const bool bSoldier = Figure->IsSoldier();
				const bool bAircraft = Figure->IsAircraft();
				const FVector InTheAir = Figure->Muzzle(); // of a drone: its middle, up where it flies
				const EBattleTone Tone = ToneFor(*Figure, EBattleTone::Bad);
				Stage.Fall(Id);
				if (bSoldier) return 0.f;
				if (bAircraft)
				{
					Stage.Burst(FBlast{ InTheAir, 400.f });
					return 0.f;
				}
				const FVector Place = BattleGround::OnLand(Stage.GetWorld(), At, WordAboveLand);
				Stage.Burst(FBlast{ Place, 2000.f });
				Stage.Say(Place, BattleWords::Say(EBattlePhrase::Destroyed), Tone);
				return 0.4f;
			});
		}

		void operator()(const kombat::event::Grazed& Grazed)
		{
			Land();
			Word(Grazed.unit, EBattlePhrase::Wounded, EBattleTone::Bad, 0.25f);
		}

		void operator()(const kombat::event::Stopped& Stopped)
		{
			Land();
			Word(Stopped.unit, EBattlePhrase::PlateHolds, EBattleTone::Good, 0.25f);
		}

		void operator()(const kombat::event::Broken& Broken)
		{
			Land();
			Word(Broken.unit, BattleWords::Text(kombat::detailsOf(Broken.fault).name), EBattleTone::Bad, 0.35f);
		}

		void operator()(const kombat::event::Exploded& Exploded)
		{
			Land();
			Word(Exploded.unit, EBattlePhrase::AmmunitionGoesUp, EBattleTone::Bad, 0.3f);
		}

		void operator()(const kombat::event::Abandoned& Abandoned)
		{
			Word(Abandoned.unit, EBattlePhrase::CrewBailsOut, EBattleTone::Bad, 0.5f);
		}

		void operator()(const kombat::event::OffTheLeash& Wild)
		{
			Word(Wild.unit, EBattlePhrase::OffTheLeash, EBattleTone::Bad);
		}

		void operator()(const kombat::event::CalledBack& Back)
		{
			Word(Back.unit, EBattlePhrase::CalledBack, EBattleTone::Good);
		}

		void operator()(const kombat::event::Launched& Launched)
		{
			Appear(Launched.drone);
			FRise& Rise = Add<FRise>();
			Rise.Id = Launched.drone;
			Rise.Seconds = 0.7f;
		}

		void operator()(const kombat::event::Aid& Aid)
		{
			const FString Words = BattleWords::Aid(Aid.kind, Aid.name);
			if (!Words.IsEmpty()) WordAt(Aid.at, Words, BattleWords::ToneOf(Aid.kind), 0.5f);
		}

		void operator()(const kombat::event::Established& Established)
		{
			WordOverOrAt(Established.unit, Established.at, BattleWords::Say(EBattlePhrase::CollectionPointIsUp), EBattleTone::Good, 0.4f);
		}

		void operator()(const kombat::event::Overrun& Overrun)
		{
			WordAt(Overrun.at, BattleWords::Say(EBattlePhrase::CollectionPointOverrun), EBattleTone::Bad, 0.9f);
		}

		void operator()(const kombat::event::Said& Said)
		{
			Land();
			const FString Words = BattleWords::Said(Said.note);
			const float After = Said.note == kombat::event::Note::Contact ? 0.45f : 0.15f;
			// What somebody says has no place of its own. If he is not seen it is not written, and not waited for either: a pause would tell that he is there.
			if (Said.unit != 0) Word(Said.unit, Words, EBattleTone::Plain, After);
			else WordOverOrAt(0, Said.at, Words, EBattleTone::Plain, After);
		}

		/**
		 * Everything else is not played: when the outcome is through, the stage brings the picture in line with the battle, and that shows it.
		 * What somebody did by himself under fire stays out in particular: an enemy who is not seen must not give himself away.
		 */
		template <class FOther> void operator()(const FOther&) {}

	private:
		template <class FKind> FKind& Add()
		{
			return AddClip<FKind>(Clips);
		}

		void Wait(float Seconds)
		{
			Add<FClip>().Seconds = Seconds;
		}

		void Then(TFunction<float(ABattleStage&)> Do)
		{
			Add<FDeed>().Do = MoveTemp(Do);
		}

		/** A wait, but only if the unit has a figure: nothing is waited for that is not shown. */
		void Pause(int32 Id, float Seconds)
		{
			Then([Id, Seconds](ABattleStage& Stage) { return Stage.FigureOf(Id) ? Seconds : 0.f; });
		}

		/** Whoever has come into sight with this outcome gets his figure before he does something. False for somebody the player may not see: he gets none. */
		bool Appear(int32 Id)
		{
			const kombat::Unit* Unit = Session.Known(Id);
			if (!Unit || !Session.Shows(*Unit)) return false;
			Add<FAppear>().Unit = *Unit;
			return true;
		}

		/** The camera turns to somebody. */
		void LookAt(int32 Id)
		{
			Then([Id](ABattleStage& Stage)
			{
				if (const AFigure* Figure = Stage.FigureOf(Id)) Stage.LookAt(BattleGround::OnLand(Stage.GetWorld(), Figure->Place()));
				return 0.f;
			});
		}

		/** The camera takes in somebody and the place that he fires at. If he is not seen it takes in that place alone, and only if his round is drawn all the same: a look at nothing would tell that he fired there. */
		void Frame(int32 Id, kombat::Point At, bool bRoundOfUnseenIsDrawn = false)
		{
			Then([Id, At, bRoundOfUnseenIsDrawn](ABattleStage& Stage)
			{
				const AFigure* Figure = Stage.FigureOf(Id);
				if (!Figure && !bRoundOfUnseenIsDrawn) return 0.f;
				const FVector Target = BattleGround::OnLand(Stage.GetWorld(), At);
				Stage.LookAtBoth(Figure ? BattleGround::OnLand(Stage.GetWorld(), Figure->Place()) : Target, Target);
				return 0.f;
			});
		}

		void Turn(int32 Id, kombat::Point To)
		{
			FTurn& Turning = Add<FTurn>();
			Turning.Id = Id;
			Turning.To = To;
		}

		/** A round from somebody to a place `Lift` cm above the land. The next thing is shown `Next` seconds later. */
		FRound& Fly(int32 Id, kombat::Point At, double Lift, const FTracer& Tracer, float Next)
		{
			FRound& Round = Add<FRound>();
			Round.Id = Id;
			Round.At = At;
			Round.Lift = Lift;
			Round.Tracer = Tracer;
			Round.Seconds = Next;
			return Round;
		}

		/** A one-way drone flies into its target and is gone. */
		void Dive(const kombat::event::Shot& Shot)
		{
			Frame(Shot.unit, Shot.at);
			Turn(Shot.unit, Shot.at);
			FDive& Flight = Add<FDive>();
			Flight.Id = Shot.unit;
			Flight.To = Shot.at;
			const FString Words = Shot.astray ? BattleWords::Say(EBattlePhrase::LostItsWay) : Shot.shotDown ? BattleWords::Say(EBattlePhrase::ShotDown) : FString();
			Then([Id = Shot.unit, At = Shot.at, Words](ABattleStage& Stage)
			{
				const AFigure* Figure = Stage.FigureOf(Id);
				if (Figure && !Words.IsEmpty()) Stage.Say(BattleGround::OnLand(Stage.GetWorld(), At, WordAboveLand), Words, ToneFor(*Figure, EBattleTone::Bad));
				Stage.Fall(Id);
				return 0.f;
			});
		}

		/** A word over a unit, and a wait if it could be said. `ForItsSide` tells whether it is good or bad news for the unit's own side. */
		void Word(int32 Id, const FString& Words, EBattleTone ForItsSide, float After = 0.f)
		{
			Then([Id, Words, ForItsSide, After](ABattleStage& Stage) { return SayOver(Stage, Id, Words, ForItsSide) ? After : 0.f; });
		}

		void Word(int32 Id, EBattlePhrase Phrase, EBattleTone ForItsSide, float After = 0.f)
		{
			Word(Id, BattleWords::Say(Phrase), ForItsSide, After);
		}

		/** A word over a unit, or above a place if the unit has no figure or there is no unit. */
		void WordOverOrAt(int32 Id, kombat::Point At, const FString& Words, EBattleTone ForItsSide, float After)
		{
			Then([Id, At, Words, ForItsSide, After](ABattleStage& Stage)
			{
				if (!SayOver(Stage, Id, Words, ForItsSide)) Stage.Say(BattleGround::OnLand(Stage.GetWorld(), At, WordAboveLand), Words, ForItsSide);
				return After;
			});
		}

		/** The camera turns to a place, and a word rises above it. */
		void WordAt(kombat::Point At, const FString& Words, EBattleTone Tone, float After)
		{
			Then([At, Words, Tone, After](ABattleStage& Stage)
			{
				const FVector Place = BattleGround::OnLand(Stage.GetWorld(), At, WordAboveLand);
				Stage.LookAt(Place);
				Stage.Say(Place, Words, Tone);
				return After;
			});
		}

		/** Did he cover a sector of fire before this order, with shots left in it? A sector that is used up stays his until his next turn, and from it he fires snap shots. */
		bool HadSector(int32 Id) const
		{
			const auto Was = std::ranges::find(Session.UnitsBefore(), Id, &kombat::Unit::id);
			return Was != Session.UnitsBefore().end() && kombat::alertOf(Session.Battle(), *Was) == kombat::Alert::Covering;
		}

		const FBattleSession& Session;
		TArray<TUniquePtr<FClip>>& Clips;
		const kombat::event::Shot* LastShot = nullptr; // the shot before this one in the same outcome: rounds of one burst are not each announced
	};
}

struct FPlayback::FClips
{
	TArray<TUniquePtr<FClip>> InOrder; // the one being played first
	float InAir = 0.f;                 // seconds until every round in the air has landed, at the usual pace
};

FPlayback::FPlayback() : Clips(MakeUnique<FClips>())
{
}

FPlayback::~FPlayback() = default;

void FPlayback::Queue(const FBattleSession& Session, const kombat::Outcome& Outcome)
{
	FClipWriter Writer(Session, Clips->InOrder);
	for (const kombat::Event& Event : Outcome.events) Writer.Write(Event);
	Writer.Land();
}

void FPlayback::QueueWait(float Seconds)
{
	AddClip<FClip>(Clips->InOrder).Seconds = Seconds;
}

void FPlayback::Tick(ABattleStage& Stage, float Seconds)
{
	const float Pace = bIsFast ? FastPace : 1.f;
	float Left = Seconds * Pace; // of the playback's own time, which runs faster than the clock when it is fast
	const auto Pass = [this, &Left](float Time)
	{
		Left -= Time;
		Clips->InAir = FMath::Max(0.f, Clips->InAir - Time);
	};

	while (!Clips->InOrder.IsEmpty())
	{
		FClip& Clip = *Clips->InOrder[0];
		if (!Clip.bBegun)
		{
			if (Clip.bAfterLanding)
			{
				if (Clips->InAir > Left) break;
				Pass(Clips->InAir);
			}
			Clip.bBegun = true;
			Clip.WriteLine();
			Clip.Begin(Stage, Pace);
			Clips->InAir = FMath::Max(Clips->InAir, Clip.InAir);
		}
		const float Rest = Clip.Seconds - Clip.Played;
		if (Left < Rest)
		{
			Clip.Played += Left;
			Pass(Left);
			Clip.Show(Stage, Clip.Played / Clip.Seconds);
			break;
		}
		Pass(Rest);
		Clip.Show(Stage, 1.f);
		Clips->InOrder.RemoveAt(0);
	}
	Pass(Left);
}

bool FPlayback::IsPlaying() const
{
	return !Clips->InOrder.IsEmpty();
}

void FPlayback::Skip()
{
	for (const TUniquePtr<FClip>& Clip : Clips->InOrder)
	{
		if (!Clip->bBegun) Clip->WriteLine();
	}
	Clips->InOrder.Reset();
	Clips->InAir = 0.f;
}

void FPlayback::SetFast(bool bFast)
{
	bIsFast = bFast;
}
