#include "BattleSession.h"

#include <algorithm>
#include <span>
#include <variant>

#include "BattleWords.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY(LogKombatWar);

bool FBattleSession::LoadMap()
{
	const FString File = FPaths::ProjectContentDir() / TEXT("MapData/village.kmap");
	TArray<uint8> Bytes;
	Village = FFileHelper::LoadFileToArray(Bytes, *File) ? kombat::loadMap(std::as_bytes(std::span(Bytes.GetData(), static_cast<std::size_t>(Bytes.Num())))) : nullptr;
	if (!Village) UE_LOG(LogKombatWar, Error, TEXT("No village: %s is not there or not a whole map"), *File);
	return Village != nullptr;
}

bool FBattleSession::Start(kombat::TestMission Mission, uint32 Seed)
{
	if (!Village) return false;
	Played = Mission;
	Fight = kombat::newTestBattle(Village, Mission, Seed);
	Allies = kombat::Commander(kombat::Commander::Whose::Allies);
	Enemy = kombat::Commander();
	Before = Fight.units;
	Falls.clear();
	Now = EBattlePhase::Player;
	UE_LOG(LogKombatWar, Log, TEXT("Battle: %s, seed %u"), *BattleWords::MissionName(Mission), Seed);
	return true;
}

EBattleSide FBattleSession::SideOf(const kombat::Unit& Unit)
{
	if (Unit.side == 1) return EBattleSide::Enemy;
	return Unit.isAllied ? EBattleSide::Allies : EBattleSide::Players;
}

int32 FBattleSession::UidOf(const kombat::Unit& Unit)
{
	return Unit.uid.value_or(0);
}

const kombat::Unit* FBattleSession::PersonIn(const std::list<kombat::Unit>& Units, int32 Uid)
{
	const auto Person = std::ranges::find_if(Units, [Uid](const kombat::Unit& Unit) { return UidOf(Unit) == Uid; });
	return Person == Units.end() ? nullptr : &*Person;
}

bool FBattleSession::CanStillAct(const kombat::Battle& Battle, const kombat::Unit& Unit)
{
	const bool bHasTimeLeft = kombat::usesPoints(Unit) ? Unit.points >= 1 : Unit.main;
	return bHasTimeLeft && kombat::canOrder(Battle, Unit);
}

bool FBattleSession::HasAllies(const kombat::Battle& Battle)
{
	return std::ranges::any_of(Battle.units, [](const kombat::Unit& Unit) { return SideOf(Unit) == EBattleSide::Allies; });
}

bool FBattleSession::Shows(const kombat::Unit& Unit) const
{
	return Unit.side == 0 || Fight.over || kombat::seen(Fight, 0, Unit);
}

bool FBattleSession::ShowsAt(const kombat::Unit& Unit, kombat::Point At) const
{
	kombat::Unit There = Unit;
	There.x = At.x;
	There.z = At.z;
	return Shows(There);
}

const kombat::Unit* FBattleSession::Known(int32 Id) const
{
	if (const kombat::Unit* Unit = kombat::findUnit(Fight, Id)) return Unit;
	const auto Lost = std::ranges::find(Before, Id, &kombat::Unit::id);
	return Lost == Before.end() ? nullptr : &*Lost;
}

std::optional<kombat::Outcome> FBattleSession::Give(const kombat::Order& Order)
{
	std::optional<kombat::Outcome> Outcome;
	if (Now == EBattlePhase::Player) Outcome = Change([&] { return kombat::applyOrder(Fight, Order); });
	if (!Outcome) UE_LOG(LogKombatWar, Log, TEXT("Refused: %s"), *BattleWords::OrderLine(*this, Order));
	return Outcome;
}

bool FBattleSession::EndPlayerTurn()
{
	if (Now != EBattlePhase::Player) return false;
	Now = EBattlePhase::Allies;
	return true;
}

std::optional<kombat::Outcome> FBattleSession::Advance()
{
	if (Now != EBattlePhase::Allies && Now != EBattlePhase::Enemy) return std::nullopt;

	const bool bAlliesAct = Now == EBattlePhase::Allies;
	kombat::Commander& Leader = bAlliesAct ? Allies : Enemy;
	if (Fight.side == (bAlliesAct ? 0 : 1))
	{
		if (std::optional<kombat::Outcome> Step = Change([&] { return Leader.step(Fight); })) return Step;
	}

	std::optional<kombat::Outcome> Ended = Change([&] { return kombat::applyOrder(Fight, kombat::order::End{}); });
	if (!Ended)
	{
		UE_LOG(LogKombatWar, Warning, TEXT("The rules refused to end the turn: the player goes on"));
		Now = EBattlePhase::Player;
	}
	// The rules pass over a side of which nobody can act, so whose turn it is now is theirs to say: it need not be the other side's.
	else if (Now != EBattlePhase::Over) Now = Fight.side == 1 ? EBattlePhase::Enemy : EBattlePhase::Player;
	return Ended;
}

std::optional<kombat::Outcome> FBattleSession::Change(TFunctionRef<std::optional<kombat::Outcome>()> How)
{
	Before = Fight.units;
	const std::size_t Carried = Fight.orders.size();
	std::optional<kombat::Outcome> Outcome = How();
	for (std::size_t Number = Carried; Number < Fight.orders.size(); ++Number)
	{
		UE_LOG(LogKombatWar, Log, TEXT("%s"), *BattleWords::OrderLine(*this, Fight.orders[Number]));
	}
	if (Fight.over) Now = EBattlePhase::Over;
	if (Outcome) NoteFalls(*Outcome);
	return Outcome;
}

void FBattleSession::NoteFalls(const kombat::Outcome& Outcome)
{
	for (const kombat::Event& Event : Outcome.events)
	{
		// The rules call it Dead for everybody who is out of the fight and off the field.
		const kombat::event::Dead* Dead = std::get_if<kombat::event::Dead>(&Event);
		const kombat::Unit* Fallen = Dead ? Known(Dead->unit) : nullptr;
		if (!Fallen || !ShowsAt(*Fallen, Dead->at)) continue;
		kombat::Unit& Lying = Falls.emplace_back(*Fallen);
		Lying.x = Dead->at.x;
		Lying.z = Dead->at.z;
	}
}
