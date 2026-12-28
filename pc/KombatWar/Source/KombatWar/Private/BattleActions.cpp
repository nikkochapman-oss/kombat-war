#include "BattleActions.h"

#include <algorithm>

#include "BattleSession.h"
#include "BattleWords.h"

// The helpers are inside BattleActions and not at the top of the file: Unreal compiles several files as one, and there they would meet the helpers of the others.
namespace BattleActions
{
	namespace
	{
		constexpr double HandOverWithin = 12.0; // metres within which a button offers to hand somebody something
		constexpr double AidWithin = 30.0;      // metres within which a casualty has his buttons
		constexpr double CalledWithin = 12.0;   // metres of the ring round the place that the allies are called to
		constexpr double ToEnemysEnd = 200.0;   // metres up the map: fire is taken to come from there while no enemy is in sight

		/** The ways to fire a rifle or a machine gun, in the order of their buttons. */
		constexpr kombat::FireMode WaysToFire[] = { kombat::FireMode::Snap, kombat::FireMode::Burst, kombat::FireMode::Aimed };

		/** Why something is not allowed, in the rules' words. Empty if it is allowed. The weapon is for the one reason that tells a number of it. */
		FString WhyNot(kombat::Refusal Why, const kombat::Weapon* Weapon = nullptr)
		{
			return BattleWords::Text(kombat::describe(Why, Weapon));
		}

		/** The first name of whoever leads a unit, or the name of its kind if nobody in it has a name. */
		FString FirstNameOf(const kombat::Unit& Unit)
		{
			return Unit.crew.empty() ? BattleWords::Text(kombat::kindOf(Unit).name) : BattleWords::FirstName(Unit.crew.front());
		}

		/** A button that says no more than what it does. */
		FBattleAction Button(EBattleDeed Deed, const FString& Cost = FString(), kombat::Refusal Why = kombat::Refusal::Allowed)
		{
			return {.Deed = Deed, .Title = BattleWords::Title(Deed), .Cost = Cost, .WhyNot = WhyNot(Why)};
		}

		EBattleAim AimOf(const kombat::Weapon& Weapon)
		{
			if (Weapon.arc || Weapon.clouds > 0) return EBattleAim::Ground;
			return Weapon.area ? EBattleAim::UnitOrGround : EBattleAim::Unit;
		}

		kombat::Call::Kind CallOf(EBattleDeed Deed)
		{
			return Deed == EBattleDeed::AlliesPush ? kombat::Call::Push : kombat::Call::Hold;
		}

		// The buttons

		/** A soldier's rifle or machine gun has a button for each way to fire it. Every other weapon has one. */
		void AddFire(TArray<FBattleAction>& Actions, const kombat::Unit& Unit, const kombat::Weapon& Weapon)
		{
			const auto Add = [&](kombat::FireMode Way, std::string_view Name, const FString& Price, std::string_view Use, kombat::Refusal Why)
			{
				Actions.Add(FBattleAction{.Deed = EBattleDeed::Fire, .Aim = AimOf(Weapon), .Title = BattleWords::Text(Name), .Cost = Price, .Tip = BattleWords::Text(Use), .WhyNot = WhyNot(Why, &Weapon), .Weapon = Weapon.id, .Mode = Way});
			};
			const auto HasWay = [&](kombat::FireMode Way) { return kombat::hasMode(Weapon, Way); };
			if (kombat::isSoldier(Unit) && std::ranges::count_if(WaysToFire, HasWay) > 1)
			{
				for (const kombat::FireMode Mode : WaysToFire)
				{
					if (!HasWay(Mode)) continue;
					const kombat::Weapon Fired = kombat::inMode(Weapon, Mode);
					const kombat::FireModeText& Words = kombat::detailsOf(Mode);
					Add(Mode, Words.name, BattleWords::Price(Fired.points), Words.tip, kombat::whyNoWeapon(Unit, Fired));
				}
				return;
			}
			FString Cost;
			if (Weapon.suicide) Cost = BattleWords::Say(EBattlePhrase::DivesIntoIt);
			else if (kombat::usesPoints(Unit)) Cost = Weapon.ammo != 0 ? BattleWords::PriceAndLeft(Weapon.points, Unit.ammo[Weapon.id]) : BattleWords::Price(Weapon.points);
			Add(kombat::FireMode::Burst, Weapon.shortName, Cost, Weapon.tip, kombat::whyNoWeapon(Unit, Weapon));
		}

		/** A sector of fire, a final line and suppression, with his first weapon. */
		void AddCovering(TArray<FBattleAction>& Actions, const kombat::Battle& Battle, const kombat::Unit& Unit, const kombat::Weapon& Main)
		{
			const auto Add = [&](EBattleDeed Deed, const FString& Price, kombat::Refusal Why)
			{
				Actions.Add(FBattleAction{.Deed = Deed, .Aim = EBattleAim::Ground, .Title = BattleWords::Title(Deed), .Cost = Price, .WhyNot = WhyNot(Why, &Main), .Weapon = Main.id});
			};
			const FString OrMore = BattleWords::PriceOrMore(Main.points);
			Add(EBattleDeed::Sector, OrMore, kombat::whyNoSector(Unit, Main, false));
			// NoMachineGun is the rules' answer for a weapon that is never used so: then there is no button, where any other reason leaves it grey.
			const kombat::Refusal Final = kombat::whyNoSector(Unit, Main, true);
			if (Final != kombat::Refusal::NoMachineGun) Add(EBattleDeed::FinalLine, OrMore, Final);
			const kombat::Refusal Suppression = kombat::whyNoSuppression(Battle, Unit, Main, Unit); // the aim is not known yet, so it asks about his own feet
			if (Suppression != kombat::Refusal::NoMachineGun) Add(EBattleDeed::Suppress, BattleWords::Price(Main.points), Suppression);
		}

		/** A leader can call back whoever is off the leash. */
		void AddCallingBack(TArray<FBattleAction>& Actions, const kombat::Battle& Battle, const kombat::Unit& Unit)
		{
			if (!Unit.leads) return;
			for (const kombat::Unit& Other : Battle.units)
			{
				if (!kombat::isOffTheLeash(Other)) continue;
				Actions.Add(FBattleAction{
					.Deed = EBattleDeed::CallBack,
					.Title = BattleWords::Title(EBattleDeed::CallBack, FirstNameOf(Other)),
					.Cost = BattleWords::Say(EBattlePhrase::HisWholeTurn),
					.WhyNot = WhyNot(kombat::whyNoCallingBack(Battle, Unit, Other)),
					.Other = Other.id});
			}
		}

		/** Every weapon whose magazine is not full can get a new one. */
		void AddReloading(TArray<FBattleAction>& Actions, const kombat::Unit& Unit, const std::vector<const kombat::Weapon*>& Weapons)
		{
			for (const kombat::Weapon* Weapon : Weapons)
			{
				// NotNow is the rules' answer for a weapon without a magazine or with a full one: no button, as in AddCovering().
				const kombat::Refusal Why = kombat::whyNoReload(Unit, *Weapon);
				if (Why == kombat::Refusal::NotNow) continue;
				Actions.Add(FBattleAction{
					.Deed = EBattleDeed::Reload,
					.Title = BattleWords::Title(EBattleDeed::Reload),
					.Cost = BattleWords::PriceOfReload(kombat::reloadCost(Unit, *Weapon), Unit.loaded[Weapon->id], Unit.ammo[Weapon->id]),
					.Tip = BattleWords::Text(Weapon->shortName),
					.WhyNot = WhyNot(Why, Weapon),
					.Weapon = Weapon->id});
			}
		}

		/** What he could give to the player's people close by who are short of it. */
		void AddHandingOver(TArray<FBattleAction>& Actions, const kombat::Battle& Battle, const kombat::Unit& Unit)
		{
			const FString Price = BattleWords::Price(kombat::costOf(Unit, kombat::Deed::HandOver));
			for (const kombat::Unit& To : Battle.units)
			{
				if (To.id == Unit.id || !kombat::isSoldier(To) || FBattleSession::SideOf(To) != EBattleSide::Players || kombat::gap(Unit, To) > HandOverWithin) continue;
				const kombat::Kit Usual = kombat::kitOf(To.kind);
				for (const kombat::Weapon& Weapon : kombat::kindOf(To).weapons)
				{
					if (Unit.ammo[Weapon.id] == 0 || To.ammo[Weapon.id] >= Usual.ammo[Weapon.id]) continue;
					Actions.Add(FBattleAction{
						.Deed = EBattleDeed::HandOver,
						.Title = BattleWords::Title(EBattleDeed::HandOver, BattleWords::Text(Weapon.shortName), FirstNameOf(To)),
						.Cost = Price,
						.WhyNot = WhyNot(kombat::whyNoHandover(Unit, To, Weapon.id), &Weapon),
						.Weapon = Weapon.id,
						.Other = To.id});
				}
			}
		}

		/** Treating and carrying, for every casualty close by who can still be helped. */
		void AddAid(TArray<FBattleAction>& Actions, const kombat::Battle& Battle, const kombat::Unit& Unit)
		{
			for (const kombat::Casualty& Casualty : Battle.casualties)
			{
				if (Casualty.severity == kombat::Severity::Deadly || Casualty.isSafe || kombat::gap(Casualty, Unit) > AidWithin || Casualty.id == Unit.carrying) continue;
				const FString Name = BattleWords::FirstName(Casualty.name);
				const auto Add = [&](EBattleDeed Deed, kombat::Deed Paid, kombat::Refusal Why)
				{
					Actions.Add(FBattleAction{.Deed = Deed, .Title = BattleWords::Title(Deed, Name), .Cost = BattleWords::Price(kombat::costOf(Unit, Paid)), .WhyNot = WhyNot(Why), .Other = Casualty.id});
				};
				Add(EBattleDeed::Treat, kombat::Deed::Treat, kombat::whyNoTreatment(Battle, Unit, Casualty));
				Add(EBattleDeed::Carry, kombat::Deed::Lift, kombat::whyNoLift(Battle, Unit, Casualty));
			}
		}

		/** The three postures. The one he is in is marked: there is nothing to order, and so nothing that is refused. */
		void AddPostures(TArray<FBattleAction>& Actions, const kombat::Unit& Unit)
		{
			for (const kombat::Posture Pose : { kombat::Posture::Stand, kombat::Posture::Crouch, kombat::Posture::Prone })
			{
				const kombat::PostureText& Words = kombat::detailsOf(Pose);
				const bool bNow = Unit.posture == Pose;
				Actions.Add(FBattleAction{
					.Deed = EBattleDeed::Pose,
					.Title = BattleWords::Text(Words.name),
					.Cost = bNow ? BattleWords::Say(EBattlePhrase::Now) : BattleWords::Price(kombat::costOf(Unit, kombat::Deed::Pose)),
					.Tip = BattleWords::Text(Words.tip),
					.WhyNot = bNow ? FString() : WhyNot(kombat::whyNoPosture(Unit, Pose)),
					.bNow = bNow,
					.Posture = Pose});
			}
		}

		// What an order would do

		/** "Careful: Olena and Taras would be in the blast.", for those of his own whom a shot would hit. */
		FString CarefulOf(const kombat::Forecast& Forecast)
		{
			TArray<FString> Names;
			for (const kombat::Harm& Harm : Forecast.own) Names.Add(FirstNameOf(*Harm.unit));
			return BattleWords::Careful(Names);
		}

		FBattlePreview FireAtUnit(const kombat::Battle& Battle, const kombat::Unit& Unit, const kombat::Weapon& Fired, const kombat::Unit& Aimed)
		{
			const kombat::Forecast Forecast = kombat::forecast(Battle, Unit, Fired, Aimed);
			FBattlePreview Effect;
			Effect.WhyNot = WhyNot(Forecast.why, &Fired);
			if (!Effect.WhyNot.IsEmpty()) return Effect;
			const double Cover = kombat::isSoldier(Aimed) ? kombat::coverFrom(Battle, Aimed, Unit, Aimed.posture) : 0.0;
			Effect.Words = BattleWords::Chance(Forecast, Fired, Aimed, Cover);
			Effect.bRisky = !Forecast.own.empty();
			if (Effect.bRisky) Effect.Words += TEXT(" ") + CarefulOf(Forecast);
			return Effect;
		}

		FBattlePreview FireAtGround(const kombat::Battle& Battle, const kombat::Unit& Unit, const kombat::Weapon& Fired, kombat::Point At)
		{
			const bool bSmoke = Fired.clouds > 0;
			FBattlePreview Effect;
			if (bSmoke) Effect.Rings = { Fired.cloudR };
			else if (Fired.blast) Effect.Rings = { Fired.blast->lethal, Fired.blast->severe, Fired.blast->light };
			Effect.Range = Fired.range;
			const kombat::Forecast Forecast = kombat::forecast(Battle, Unit, Fired, At);
			Effect.WhyNot = WhyNot(Forecast.why, &Fired);
			if (!Effect.WhyNot.IsEmpty()) return Effect;
			Effect.bRisky = !Forecast.own.empty();
			if (Effect.bRisky) Effect.Words = CarefulOf(Forecast);
			if (!bSmoke) Effect.Spot = Effect.bRisky ? BattleWords::Say(EBattlePhrase::FriendsInside) : BattleWords::InTheBlast(static_cast<int32>(Forecast.foes.size()));
			return Effect;
		}

		// The way

		/** Share of fire that is stopped for somebody at this place: fire from the nearest enemy in sight, or from the enemy's end of the map if none is seen. */
		double CoverAt(const kombat::Battle& Battle, const kombat::Unit& Unit, kombat::Point At)
		{
			const kombat::Unit* Nearest = nullptr;
			for (const kombat::Unit& Foe : Battle.units)
			{
				const bool bNearer = !Nearest || kombat::gap(Foe, At) < kombat::gap(*Nearest, At);
				if (Foe.side != Unit.side && !kombat::kindOf(Foe).air && bNearer && kombat::seen(Battle, Unit.side, Foe)) Nearest = &Foe;
			}
			return kombat::coverFrom(Battle, At, Nearest ? kombat::Point(*Nearest) : kombat::Point{At.x, At.z - ToEnemysEnd});
		}
	}
}

TArray<FBattleAction> BattleActions::ActionsOf(const kombat::Battle& Battle, const kombat::Unit& Unit)
{
	TArray<FBattleAction> Actions;
	if (!kombat::canOrder(Battle, Unit)) return Actions;
	const std::vector<const kombat::Weapon*> Weapons = kombat::weaponsOf(Unit);
	for (const kombat::Weapon* Weapon : Weapons) AddFire(Actions, Unit, *Weapon);
	if (!kombat::isSoldier(Unit))
	{
		if (Unit.pilot != 0) Actions.Add(Button(EBattleDeed::Recall, FString(), kombat::whyNoRecall(Battle, Unit)));
		return Actions;
	}
	AddCovering(Actions, Battle, Unit, *Weapons.front());
	AddCallingBack(Actions, Battle, Unit);
	AddReloading(Actions, Unit, Weapons);
	AddHandingOver(Actions, Battle, Unit);
	AddAid(Actions, Battle, Unit);
	if (Unit.carrying != 0) Actions.Add(Button(EBattleDeed::PutDown));
	// NeedsMedic means that it is not his to set one up: no button, as in AddCovering().
	const kombat::Refusal Establishing = kombat::whyNoCollectionPoint(Battle, Unit);
	if (Establishing != kombat::Refusal::NeedsMedic) Actions.Add(Button(EBattleDeed::CollectionPoint, BattleWords::Price(kombat::costOf(Unit, kombat::Deed::Establish)), Establishing));
	if (Unit.drones > 0) Actions.Add(Button(EBattleDeed::Launch, BattleWords::PriceAndLeft(kombat::costOf(Unit, kombat::Deed::Launch), Unit.drones), kombat::whyNoLaunch(Battle, Unit)));
	AddPostures(Actions, Unit);
	Actions.Add(FBattleAction{
		.Deed = EBattleDeed::DigIn,
		.Title = BattleWords::Title(EBattleDeed::DigIn),
		.Cost = BattleWords::Say(EBattlePhrase::AllHeHasLeft),
		.Tip = BattleWords::Say(EBattlePhrase::DigInTip),
		.WhyNot = WhyNot(kombat::whyNoDigging(Battle, Unit))});
	Actions.Add(Button(Unit.holdsFire ? EBattleDeed::FireAtWill : EBattleDeed::HoldFire));
	return Actions;
}

TArray<FBattleAction> BattleActions::CallsOf(const kombat::Battle& Battle)
{
	TArray<FBattleAction> Calls;
	if (!FBattleSession::HasAllies(Battle)) return Calls;
	for (const EBattleDeed Deed : { EBattleDeed::AlliesHold, EBattleDeed::AlliesPush })
	{
		Calls.Add(FBattleAction{.Deed = Deed, .Aim = EBattleAim::Ground, .Title = BattleWords::Title(Deed), .bNow = Battle.call && Battle.call->kind == CallOf(Deed)});
	}
	return Calls;
}

int32 BattleActions::FirstShot(const TArray<FBattleAction>& Actions)
{
	if (Actions.IsEmpty() || Actions[0].Deed != EBattleDeed::Fire) return INDEX_NONE;
	for (const kombat::FireMode Mode : { kombat::FireMode::Burst, kombat::FireMode::Snap })
	{
		const int32 Number = Actions.IndexOfByPredicate([&](const FBattleAction& Action)
		{
			return Action.Deed == EBattleDeed::Fire && Action.Weapon == Actions[0].Weapon && Action.Mode == Mode && Action.WhyNot.IsEmpty();
		});
		if (Number != INDEX_NONE) return Number;
	}
	return INDEX_NONE;
}

bool BattleActions::IsCall(const FBattleAction& Action)
{
	return Action.Deed == EBattleDeed::AlliesHold || Action.Deed == EBattleDeed::AlliesPush;
}

TOptional<FBattleTarget> BattleActions::TargetOf(const kombat::Battle& Battle, const FBattleAction& Action, const FBattleTarget& Pointed)
{
	const kombat::Unit* Unit = kombat::findUnit(Battle, Pointed.Unit);
	const bool bEnemy = Unit && FBattleSession::SideOf(*Unit) == EBattleSide::Enemy;
	if (bEnemy && Action.Aim != EBattleAim::Ground) return Pointed;
	if (Action.Aim == EBattleAim::Unit) return {};
	return FBattleTarget{0, Pointed.At};
}

kombat::Order BattleActions::OrderFor(const FBattleAction& Action, const kombat::Unit* Unit, const FBattleTarget& Target)
{
	const int32 Id = Unit ? Unit->id : 0;
	switch (Action.Deed)
	{
		case EBattleDeed::Fire:
			if (Target.Unit == 0) return kombat::order::Fire{Id, Action.Weapon, Target.At, Action.Mode};
			return kombat::order::Fire{Id, Action.Weapon, Target.Unit, Action.Mode};
		case EBattleDeed::Sector: return kombat::order::Sector{Id, Action.Weapon, Target.At, false};
		case EBattleDeed::FinalLine: return kombat::order::Sector{Id, Action.Weapon, Target.At, true};
		case EBattleDeed::Suppress: return kombat::order::Suppress{Id, Action.Weapon, Target.At};
		case EBattleDeed::CallBack: return kombat::order::CallBack{Id, Action.Other};
		case EBattleDeed::Reload: return kombat::order::Reload{Id, Action.Weapon};
		case EBattleDeed::HandOver: return kombat::order::HandOver{Id, Action.Other, Action.Weapon};
		case EBattleDeed::Treat: return kombat::order::Treat{Id, Action.Other};
		case EBattleDeed::Carry: return kombat::order::Lift{Id, Action.Other};
		case EBattleDeed::PutDown: return kombat::order::SetDown{Id};
		case EBattleDeed::CollectionPoint: return kombat::order::Establish{Id};
		case EBattleDeed::Launch: return kombat::order::Launch{Id};
		case EBattleDeed::Recall: return kombat::order::Recall{Id};
		case EBattleDeed::Pose: return kombat::order::Pose{Id, Action.Posture};
		case EBattleDeed::DigIn: return kombat::order::Dig{Id};
		case EBattleDeed::HoldFire: return kombat::order::HoldFire{Id, true};
		case EBattleDeed::FireAtWill: return kombat::order::HoldFire{Id, false};
		case EBattleDeed::AlliesHold:
		case EBattleDeed::AlliesPush:
			break;
	}
	return kombat::order::Call{{CallOf(Action.Deed), Target.At}};
}

FBattlePreview BattleActions::Preview(const kombat::Battle& Battle, const kombat::Unit* Unit, const FBattleAction& Action, const FBattleTarget& Target)
{
	FBattlePreview Effect;
	if (IsCall(Action))
	{
		Effect.Rings = { CalledWithin };
		Effect.Words = BattleWords::Say(EBattlePhrase::AlliesSetOff);
		return Effect;
	}
	const kombat::Weapon* Weapon = Unit ? kombat::weaponOf(*Unit, Action.Weapon) : nullptr;
	if (!Weapon) return Effect;
	switch (Action.Deed)
	{
		case EBattleDeed::Fire:
		{
			const kombat::Weapon Fired = kombat::inMode(*Weapon, Action.Mode);
			const kombat::Unit* Aimed = kombat::findUnit(Battle, Target.Unit);
			return Aimed ? FireAtUnit(Battle, *Unit, Fired, *Aimed) : FireAtGround(Battle, *Unit, Fired, Target.At);
		}
		case EBattleDeed::Sector:
		case EBattleDeed::FinalLine:
		{
			const bool bFinal = Action.Deed == EBattleDeed::FinalLine;
			Effect.Sector = kombat::sectorFor(*Unit, *Weapon, Target.At, bFinal);
			Effect.Words = BattleWords::SectorDoes(bFinal, Effect.Sector->shots);
			Effect.WhyNot = WhyNot(kombat::whyNoSector(*Unit, *Weapon, bFinal), Weapon);
			return Effect;
		}
		case EBattleDeed::Suppress:
			Effect.Rings = { kombat::SUPPRESSED_WITHIN };
			Effect.Words = BattleWords::Say(EBattlePhrase::SuppressionDoes);
			Effect.WhyNot = WhyNot(kombat::whyNoSuppression(Battle, *Unit, *Weapon, Target.At), Weapon);
			return Effect;
		default:
			return Effect; // nothing else is aimed
	}
}

FString BattleActions::OddsOn(const kombat::Battle& Battle, const kombat::Unit& Unit, const FBattleAction& Action, const kombat::Unit& Target)
{
	const kombat::Weapon* Weapon = kombat::weaponOf(Unit, Action.Weapon);
	if (Action.Deed != EBattleDeed::Fire || Action.Aim == EBattleAim::Ground || !Weapon) return FString();
	const kombat::Weapon Fired = kombat::inMode(*Weapon, Action.Mode);
	return BattleWords::Odds(kombat::forecast(Battle, Unit, Fired, Target), Fired);
}

FBattleWay BattleActions::WayTo(const kombat::Battle& Battle, const kombat::Unit& Unit, const kombat::Reach& Reach, kombat::Point To)
{
	FBattleWay Way;
	const bool bInside = kombat::isInArea(Battle, To);
	const std::optional<kombat::Route> Route = bInside && kombat::whyNoDriving(Unit) == kombat::Refusal::Allowed ? kombat::route(Battle, Unit, Reach, To) : std::nullopt;
	if (!Route)
	{
		const int32 Cell = kombat::cellAt(To);
		const bool bTooFar = bInside && Reach.toll[Cell] != 0.f && Reach.cost[Cell] > Unit.left; // the toll of a closed cell is 0. A place that is too near to walk to is not too far
		Way.WhyNot = BattleWords::Say(bTooFar ? EBattlePhrase::TooFarForThisTurn : EBattlePhrase::NoWayThere);
		return Way;
	}
	Way.Path = Route->points;
	for (std::size_t Leg = 1; Leg < Way.Path.size(); Leg++)
	{
		const kombat::Point From = Way.Path[Leg - 1], Next = Way.Path[Leg];
		for (const double Share : { 0.34, 0.67, 1.0 })
		{
			const kombat::Point Passed{From.x + (Next.x - From.x) * Share, From.z + (Next.z - From.z) * Share};
			for (const int32 Id : kombat::whoCovers(Battle, Unit.side, Passed)) Way.Danger.AddUnique(Id);
		}
	}
	Way.Danger.Sort();
	const double Points = kombat::pointsFor(Unit, Route->cost);
	const std::optional<double> Cover = kombat::isSoldier(Unit) ? std::optional(CoverAt(Battle, Unit, Way.Path.back())) : std::nullopt;
	Way.Words = BattleWords::Way(Route->cost, Points, Cover, Way.Danger.Num());
	return Way;
}
