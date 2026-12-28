#include "BattleStage.h"

#include <algorithm>
#include <list>
#include <vector>

#include "BattleCamera.h"
#include "BattleGround.h"
#include "BattleWords.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Figure.h"
#include "GameFramework/PlayerController.h"
#include "Kombat/Leaving.h"

namespace
{
	// The first view of a battle: towards the enemy, who is in the east in the assault and in the north in the others.
	constexpr double TowardsEnemyInAssault = 1.2; // radians
	constexpr float FirstViewDistance = 4000.f;   // cm: near enough that a soldier is easy to see
	constexpr float FirstViewPerSpread = 1.7f;    // times the way across the player's group: from there all of it is in the picture

	constexpr float NoteSeconds = 1.6f;
	constexpr float RoundBannerSeconds = 1.4f;
	constexpr float WaitBeforeEnemy = 0.5f;
	constexpr float WaitBeforeEnd = 0.9f;
	constexpr double SameSpot = 0.5;         // metres that the mouse can move before the plan is made anew

	constexpr double InsideEdge = 3.0;            // metres that the marks of the ways out lie inside the edge
	constexpr double StepAlongEdge = 5.0;         // metres between two places where the edge is asked about

	// Lines on the land, in pixels.
	constexpr float ThinLine = 1.f;
	constexpr float UsualLine = 1.5f;
	constexpr float BoldLine = 2.f;
	constexpr float ThickLine = 3.f;

	constexpr FLinearColor OwnColour(0.30f, 0.61f, 1.0f);
	constexpr FLinearColor EnemyColour(1.0f, 0.35f, 0.24f);
	constexpr FLinearColor Yellow(1.0f, 0.85f, 0.3f);
	constexpr FLinearColor Orange(1.0f, 0.6f, 0.2f);
	constexpr FLinearColor WorkColour(0.85f, 0.80f, 0.65f, 0.7f);
	constexpr FLinearColor SmokeColour(0.8f, 0.8f, 0.8f, 0.8f);
	constexpr FLinearColor ChargeColour(1.0f, 0.2f, 0.15f);
	constexpr FLinearColor WayOutColour(0.4f, 0.9f, 0.4f);
	constexpr FLinearColor ReachColour(1.0f, 1.0f, 1.0f, 0.5f);
	constexpr FLinearColor RefusedColour(1.0f, 0.3f, 0.2f);
	constexpr FLinearColor BlastColours[] = { FLinearColor(1.0f, 0.25f, 0.2f), Orange, Yellow }; // from the deadly ring outwards

	/** Notes, tracers and blasts grow older, and are gone when their time is over. */
	template <class Kind>
	void Age(TArray<Kind>& Things, float Seconds)
	{
		// Only what was over before this frame goes: a round whose flight is shorter than a frame is still drawn once, at its end.
		Things.RemoveAll([](const Kind& Thing) { return Thing.Age >= Thing.Seconds; });
		for (Kind& Thing : Things) Thing.Age += Seconds;
	}

	void Draw(FGroundMarks& Marks, TArray<FVector> Points, const FLinearColor& Colour, float Width, bool bDashed = false)
	{
		Marks.Lines.Add(FGroundLine{ MoveTemp(Points), Colour, Width, bDashed });
	}

	void Write(FGroundMarks& Marks, const UWorld* World, kombat::Point At, const FString& Text, EBattleTone Tone = EBattleTone::Plain)
	{
		Marks.Words.Add(FBattleNote{ BattleGround::OnLand(World, At, WordAboveLand), Text, Tone });
	}

	TArray<FVector> Straight(const UWorld* World, kombat::Point From, kombat::Point To)
	{
		return BattleGround::Along(World, { From, To });
	}

	int32 SizeOfGroup(kombat::TestMission Mission)
	{
		return static_cast<int32>(kombat::testGroup(Mission).size());
	}

	/** The drones that the player has in the air. */
	TArray<const kombat::Unit*> DronesOf(const kombat::Battle& Battle)
	{
		TArray<const kombat::Unit*> Drones;
		for (const kombat::Unit& Unit : Battle.units)
		{
			if (FBattleSession::SideOf(Unit) == EBattleSide::Players && Unit.pilot != 0) Drones.Add(&Unit);
		}
		return Drones;
	}

	/** Is he to be seen where he fell? Not while somebody carries him, and not once he is safe in the rear. */
	bool LiesThere(const kombat::Casualty& Casualty)
	{
		return Casualty.carrier == 0 && !Casualty.isSafe;
	}

	/** The stretches along the edge of the part that is fought over, a little inside it, where the player's people can leave. */
	std::vector<std::vector<kombat::Point>> WaysOut(const kombat::Battle& Battle, const kombat::Area& Area)
	{
		const double Left = Area.left + InsideEdge, Right = Area.right - InsideEdge;
		const double FarEnd = Area.top + InsideEdge, NearEnd = Area.bottom - InsideEdge;
		// Round the edge from a far corner, so that the player's end with the near part of both sides comes in one piece.
		const kombat::Point Corners[] = { { Left, FarEnd }, { Right, FarEnd }, { Right, NearEnd }, { Left, NearEnd }, { Left, FarEnd } };
		std::vector<std::vector<kombat::Point>> Stretches(1);
		for (int32 Side = 0; Side < 4; Side++)
		{
			const kombat::Point From = Corners[Side], To = Corners[Side + 1];
			const int32 Steps = FMath::CeilToInt32(kombat::gap(From, To) / StepAlongEdge);
			for (int32 Step = 0; Step < Steps; Step++)
			{
				const double Share = static_cast<double>(Step) / Steps;
				const kombat::Point At{ FMath::Lerp(From.x, To.x, Share), FMath::Lerp(From.z, To.z, Share) };
				if (kombat::isWayOut(Battle, At)) Stretches.back().push_back(At);
				else if (!Stretches.back().empty()) Stretches.emplace_back();
			}
		}
		std::erase_if(Stretches, [](const std::vector<kombat::Point>& Stretch) { return Stretch.size() < 2; });
		return Stretches;
	}

	/** Does the mouse still point at what the plan was made for? A place counts as the same until the mouse has moved a little. */
	bool IsSame(const TOptional<FBattleTarget>& Before, const TOptional<FBattleTarget>& Now)
	{
		if (!Before || !Now) return Before.IsSet() == Now.IsSet();
		return Before->Unit == Now->Unit && (Now->Unit != 0 || kombat::gap(Before->At, Now->At) < SameSpot);
	}

	/** For Report(). */
	const TCHAR* NameOf(EBattleSide Side)
	{
		switch (Side)
		{
		case EBattleSide::Players: return TEXT("players");
		case EBattleSide::Allies: return TEXT("allies");
		default: return TEXT("enemy");
		}
	}
}

ABattleStage::ABattleStage()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ABattleStage::BeginPlay()
{
	Super::BeginPlay();
	if (Fought.LoadMap()) Start(kombat::TestMission::Assault, 0);
}

void ABattleStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Fought.Phase() == EBattlePhase::None) return;
	if (!bFirstViewGiven) GiveFirstView();

	Playing.Tick(*this, DeltaSeconds);
	Age(Drawn.Notes, DeltaSeconds);
	Age(Drawn.Tracers, DeltaSeconds);
	Age(Drawn.Blasts, DeltaSeconds);
	if (BannerSeconds > 0.f)
	{
		BannerSeconds -= DeltaSeconds;
		if (BannerSeconds <= 0.f) Told.Banner.Reset();
	}
	CatchUp();
	TellNow();
}

ABattleStage* ABattleStage::Find(const UWorld* World)
{
	if (!World) return nullptr;
	const TActorIterator<ABattleStage> Found(World);
	return Found ? *Found : nullptr;
}

// What the player does

bool ABattleStage::StartMission(const FString& Mission, int32 Seed)
{
	const std::optional<kombat::TestMission> Wanted = kombat::fromKey<kombat::TestMission>(TCHAR_TO_UTF8(*Mission));
	return Wanted && Start(*Wanted, Seed);
}

bool ABattleStage::Start(kombat::TestMission Mission, int32 Seed)
{
	Playing.Skip();
	if (!Fought.Start(Mission, static_cast<uint32>(Seed != 0 ? Seed : FMath::Rand32()))) return false;

	DestroyFigures();
	Drawn = FBattleShow();
	const int32 BattleNumber = Told.BattleNumber + 1;
	Told = FBattleScreen();
	Told.BattleNumber = BattleNumber;
	Told.Mission = BattleWords::MissionName(Mission);
	Told.Briefing = BattleWords::Briefing(Mission);

	Followed = Fought.Phase();
	bPictureBehind = false;
	BannerSeconds = 0.f;
	const kombat::Unit* Leader = FBattleSession::PersonIn(Fought.Battle().units, 1);
	ChosenId = Leader ? Leader->id : 0;
	Sync();

	bFirstViewGiven = false;
	GiveFirstView();
	return true;
}

bool ABattleStage::Choose(int32 UnitId)
{
	if (!CanOrder()) return false;
	const kombat::Unit* Unit = kombat::findUnit(Fought.Battle(), UnitId);
	if (!Unit || FBattleSession::SideOf(*Unit) != EBattleSide::Players) return false;
	ChosenId = UnitId;
	Told.Aimed = INDEX_NONE;
	LookAt(BattleGround::OnLand(GetWorld(), *Unit));
	Sync();
	return true;
}

bool ABattleStage::ChooseRow(int32 Row)
{
	if (Fought.Phase() == EBattlePhase::None || Row < 0) return false;
	const kombat::Battle& Battle = Fought.Battle();
	const int32 People = SizeOfGroup(Fought.Mission());
	if (Row >= People)
	{
		const TArray<const kombat::Unit*> Drones = DronesOf(Battle);
		return Drones.IsValidIndex(Row - People) && Choose(Drones[Row - People]->id);
	}
	const int32 Uid = Row + 1;
	if (const kombat::Unit* Unit = FBattleSession::PersonIn(Battle.units, Uid)) return Choose(Unit->id);
	const auto Casualty = std::ranges::find(Battle.casualties, Uid, &kombat::Casualty::uid);
	if (Casualty == Battle.casualties.end()) return false;
	LookAt(BattleGround::OnLand(GetWorld(), *Casualty));
	return true;
}

bool ABattleStage::ChooseNext()
{
	if (!CanOrder()) return false;
	const kombat::Battle& Battle = Fought.Battle();
	TArray<const kombat::Unit*> Mine, Waiting;
	for (const kombat::Unit& Unit : Battle.units)
	{
		if (FBattleSession::SideOf(Unit) != EBattleSide::Players) continue;
		Mine.Add(&Unit);
		if (FBattleSession::CanStillAct(Battle, Unit)) Waiting.Add(&Unit);
	}
	const TArray<const kombat::Unit*>& Line = Waiting.IsEmpty() ? Mine : Waiting;
	if (Line.IsEmpty()) return false;
	// Whoever is chosen now may not be in the line: then it begins with its first.
	const int32 Current = Line.IndexOfByPredicate([this](const kombat::Unit* Unit) { return Unit->id == ChosenId; });
	return Choose(Line[(Current + 1) % Line.Num()]->id);
}

bool ABattleStage::TakeAction(int32 Number)
{
	if (!CanOrder() || !Told.Actions.IsValidIndex(Number)) return false;
	const FBattleAction& Action = Told.Actions[Number];
	if (!Action.WhyNot.IsEmpty())
	{
		SetHint(Action.WhyNot, EBattleTone::Bad);
		return false;
	}
	if (Action.Aim != EBattleAim::Nothing)
	{
		Told.Aimed = Told.Aimed == Number ? INDEX_NONE : Number;
		Sync();
		return true;
	}
	if (!Action.bNow) return Give(BattleActions::OrderFor(Action, ChosenUnit(), FBattleTarget()));
	// It is so already, and there is nothing to order: the button only tells what it is good for.
	SetHint(Action.Tip, EBattleTone::Plain);
	return false;
}

bool ABattleStage::ClickUnit(int32 UnitId)
{
	if (!CanOrder()) return false;
	const kombat::Unit* Unit = kombat::findUnit(Fought.Battle(), UnitId);
	if (!Unit || !Fought.Shows(*Unit)) return false;
	if (const FBattleAction* Action = AimedAction()) return GiveAimed(*Action, FBattleTarget{ UnitId, *Unit });
	if (FBattleSession::SideOf(*Unit) != EBattleSide::Enemy) return Choose(UnitId);
	const int32 Shot = BattleActions::FirstShot(Told.Actions);
	if (Shot == INDEX_NONE) return false;
	Told.Aimed = Shot;
	Sync();
	return true;
}

bool ABattleStage::ClickPlace(FVector Place)
{
	if (!CanOrder()) return false;
	const kombat::Point To = BattleGround::InRules(Place);
	if (const FBattleAction* Action = AimedAction()) return GiveAimed(*Action, FBattleTarget{ 0, To });
	const TOptional<FBattleWay> Way = WayOfChosen(To);
	if (!Way) return false;
	if (Way->Path.empty())
	{
		SetHint(Way->WhyNot, EBattleTone::Bad);
		return false;
	}
	return Give(kombat::order::Move{ ChosenId, To });
}

void ABattleStage::HoverUnit(int32 UnitId)
{
	const kombat::Unit* Unit = CanOrder() ? kombat::findUnit(Fought.Battle(), UnitId) : nullptr;
	if (Unit && Fought.Shows(*Unit)) PointAt(FBattleTarget{ UnitId, *Unit });
	else HoverNothing();
}

void ABattleStage::HoverPlace(FVector Place)
{
	PointAt(FBattleTarget{ 0, BattleGround::InRules(Place) });
}

void ABattleStage::HoverNothing()
{
	PointAt({});
}

void ABattleStage::Back()
{
	if (Told.Aimed == INDEX_NONE) return;
	Told.Aimed = INDEX_NONE;
	Sync();
}

bool ABattleStage::EndTurn()
{
	if (!CanOrder() || !Fought.EndPlayerTurn()) return false;
	Told.Aimed = INDEX_NONE;
	Sync();
	FollowTurn(); // at once: a Skip before the next frame must find that the turn has changed hands, or the new round gets no banner
	return true;
}

void ABattleStage::Skip()
{
	if (Fought.Phase() == EBattlePhase::None) return;
	Playing.Skip();
	while (OthersAct())
	{
		if (const std::optional<kombat::Outcome> Outcome = Fought.Advance())
		{
			// Through the playback all the same: it writes into the log what happened.
			Playing.Queue(Fought, *Outcome);
			Playing.Skip();
		}
	}
	bPictureBehind = true;
	CatchUp();
	TellNow();
}

void ABattleStage::SetFast(bool bFast)
{
	Playing.SetFast(bFast);
	TellNow();
}

bool ABattleStage::CanOrder() const
{
	return Fought.Phase() == EBattlePhase::Player && !Playing.IsPlaying() && !bPictureBehind;
}

FString ABattleStage::Report() const
{
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("%s, %s"), *Told.Mission, *Told.Round));
	Lines.Add(Told.News);
	Lines.Add(Told.Banner);
	Lines.Add(Told.Hint);
	Lines.Add(Told.Who.Replace(TEXT("\n"), TEXT(", ")));

	Lines.Add(TEXT("Group:"));
	for (const FBattleRow& Row : Told.Group)
	{
		const TArray<FString> Said = TArray<FString>{ Row.Name, Row.Job, Row.Status }.FilterByPredicate([](const FString& Part) { return !Part.IsEmpty(); }); // a drone has no job
		Lines.Add(FString::Join(Said, TEXT(", ")));
	}

	Lines.Add(TEXT("Actions:"));
	for (int32 Number = 0; Number < Told.Actions.Num(); Number++)
	{
		const FBattleAction& Action = Told.Actions[Number];
		FString Line = FString::Printf(TEXT("%d: %s"), Number, *Action.Title);
		if (!Action.Cost.IsEmpty()) Line += FString::Printf(TEXT(", %s"), *Action.Cost);
		if (!Action.WhyNot.IsEmpty()) Line += FString::Printf(TEXT(" [%s]"), *Action.WhyNot);
		if (Number == Told.Aimed) Line += TEXT(" (aimed)");
		Lines.Add(Line);
	}

	Lines.Add(TEXT("Units:"));
	if (Fought.Phase() != EBattlePhase::None)
	{
		for (const kombat::Unit& Unit : Fought.Battle().units)
		{
			if (!Fought.Shows(Unit)) continue;
			Lines.Add(FString::Printf(TEXT("%d %s %s %d %d"), Unit.id, *BattleWords::TagName(Unit), NameOf(FBattleSession::SideOf(Unit)), FMath::RoundToInt32(Unit.x), FMath::RoundToInt32(Unit.z)));
		}
	}

	if (Told.bOver)
	{
		Lines.Add(Told.EndHeading);
		Lines.Add(Told.EndReason);
		Lines.Append(Told.Fates);
	}
	return FString::Join(Lines, TEXT("\n"));
}

void ABattleStage::Sync()
{
	if (Fought.Phase() == EBattlePhase::None) return;
	SyncPanel(); // the buttons first: what is drawn depends on which of them is being aimed
	SyncFigures();
	SyncTags();
	SyncStanding();
	SyncReach();
	DropPlan();
	if (CanOrder()) PlanFor({});
	Changes++;
}

// For the panels and the overlay

TArray<AFigure*> ABattleStage::Figures() const
{
	TArray<AFigure*> InSight;
	for (const TPair<int32, TObjectPtr<AFigure>>& Entry : Units)
	{
		if (!Entry.Value->IsHidden()) InSight.Add(Entry.Value.Get());
	}
	return InSight;
}

// For the playback

AFigure* ABattleStage::FigureOf(int32 UnitId) const
{
	AFigure* Figure = Units.FindRef(UnitId);
	return Figure && !Figure->IsHidden() ? Figure : nullptr;
}

AFigure* ABattleStage::Reveal(const kombat::Unit& Unit)
{
	TObjectPtr<AFigure>& Figure = Units.FindOrAdd(Unit.id);
	if (!Figure) Figure = NewFigure();
	Figure->Show(Unit);
	// Whoever comes into sight while something is played has his name at once, not only when Sync() makes all tags anew.
	const AFigure* Shown = Figure;
	const bool bHasTag = Drawn.Tags.ContainsByPredicate([Shown](const FBattleTag& Tag) { return Tag.Figure.Get() == Shown; });
	if (!bHasTag) AddTag(Unit);
	return Figure;
}

void ABattleStage::Fall(int32 UnitId)
{
	TObjectPtr<AFigure> Figure;
	if (!Units.RemoveAndCopyValue(UnitId, Figure)) return;
	Figure->Fall();
	Bodies.Add(UnitId, Figure);
	// His name and the chance to hit him belong to somebody who stands.
	const AFigure* Fallen = Figure;
	Drawn.Tags.RemoveAll([Fallen](const FBattleTag& Tag) { return Tag.Figure.Get() == Fallen; });
}

void ABattleStage::Say(const FVector& Place, const FString& Text, EBattleTone Tone)
{
	Drawn.Notes.Add(FBattleNote{ Place, Text, Tone, NoteSeconds });
}

void ABattleStage::Fly(const FTracer& Tracer)
{
	Drawn.Tracers.Add(Tracer);
}

void ABattleStage::Burst(const FBlast& Blast)
{
	Drawn.Blasts.Add(Blast);
}

void ABattleStage::LookAt(const FVector& Place)
{
	if (ABattleCamera* View = Camera()) View->BringIntoView(Place);
}

void ABattleStage::LookAtBoth(const FVector& First, const FVector& Second)
{
	if (ABattleCamera* View = Camera()) View->Frame(First, Second);
}

// The camera

ABattleCamera* ABattleStage::Camera() const
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	return Controller ? Controller->GetPawn<ABattleCamera>() : nullptr;
}

void ABattleStage::GiveFirstView()
{
	ABattleCamera* View = Camera();
	if (!View || !View->HasActorBegunPlay()) return;
	bFirstViewGiven = true;

	const UWorld* World = GetWorld();
	const kombat::Battle& Battle = Fought.Battle();
	if (Battle.plan && Battle.plan->area)
	{
		const kombat::Area& Area = *Battle.plan->area;
		const FVector FarLeft = BattleGround::OnLand(World, { Area.left, Area.top });
		const FVector NearRight = BattleGround::OnLand(World, { Area.right, Area.bottom });
		View->SetBounds(FBox2D(FVector2D(FarLeft), FVector2D(NearRight)));
	}
	const double Towards = Fought.Mission() == kombat::TestMission::Assault ? TowardsEnemyInAssault : 0.0;
	View->Face(BattleGround::YawOf(Towards));
	FBox2D Group(ForceInit);
	for (const kombat::Unit& Unit : Battle.units)
	{
		if (FBattleSession::SideOf(Unit) == EBattleSide::Players) Group += FVector2D(BattleGround::OnLand(World, Unit));
	}
	if (!Group.bIsValid) return;
	View->LookAt(FVector(Group.GetCenter(), 0.0));
	View->SetDistance(FMath::Max(FirstViewDistance, FirstViewPerSpread * static_cast<float>(Group.GetSize().Size())));
}

void ABattleStage::ReturnView()
{
	if (ABattleCamera* View = Camera()) View->ReturnToOwnDistance();
}

// The turn

bool ABattleStage::OthersAct() const
{
	return Fought.Phase() == EBattlePhase::Allies || Fought.Phase() == EBattlePhase::Enemy;
}

bool ABattleStage::Give(const kombat::Order& Order)
{
	const std::optional<kombat::Outcome> Outcome = Fought.Give(Order);
	if (!Outcome)
	{
		SetHint(BattleWords::Say(EBattlePhrase::NotPossibleNow), EBattleTone::Bad);
		return false;
	}
	Told.Aimed = INDEX_NONE;
	ChooseAfterOrder();
	// The tags themselves stay until the playback has shown who is still there. Only what the order has made untrue goes at once.
	for (FBattleTag& Tag : Drawn.Tags)
	{
		Tag.Odds.Reset(); // they were the chances of what has just been done
		Tag.bChosen = !Tag.bBody && Tag.Figure.IsValid() && Tag.Figure->UnitId() == ChosenId; // a casualty keeps the id he had as a unit, and is never the chosen one
	}
	PlayBack(*Outcome);
	DropPlan();
	TellNow();
	return true;
}

bool ABattleStage::GiveAimed(const FBattleAction& Action, const FBattleTarget& Pointed)
{
	const TOptional<FBattleTarget> Target = BattleActions::TargetOf(Fought.Battle(), Action, Pointed);
	if (!Target) return false;
	const kombat::Unit* Chosen = ChosenUnit();
	const FBattlePreview Preview = BattleActions::Preview(Fought.Battle(), Chosen, Action, *Target);
	if (!Preview.WhyNot.IsEmpty())
	{
		SetHint(Preview.WhyNot, EBattleTone::Bad);
		return false;
	}
	return Give(BattleActions::OrderFor(Action, Chosen, *Target));
}

void ABattleStage::ChooseAfterOrder()
{
	const kombat::Battle& Battle = Fought.Battle();
	const std::list<kombat::Unit>& Before = Fought.UnitsBefore();
	for (const kombat::Unit& Unit : Battle.units)
	{
		const bool bIsNew = std::ranges::find(Before, Unit.id, &kombat::Unit::id) == Before.end();
		if (bIsNew && FBattleSession::SideOf(Unit) == EBattleSide::Players) ChosenId = Unit.id;
	}
	if (kombat::findUnit(Battle, ChosenId)) return;
	const kombat::Unit* Gone = Fought.Known(ChosenId);
	if (Gone && kombat::findUnit(Battle, Gone->pilot)) ChosenId = Gone->pilot;
}

void ABattleStage::PlayBack(const kombat::Outcome& Outcome)
{
	Playing.Queue(Fought, Outcome);
	bPictureBehind = true;
}

void ABattleStage::CatchUp()
{
	if (Playing.IsPlaying()) return;
	if (bPictureBehind)
	{
		bPictureBehind = false;
		Sync();
	}
	FollowTurn();
}

void ABattleStage::FollowTurn()
{
	const EBattlePhase Phase = Fought.Phase();
	if (Phase != Followed)
	{
		Followed = Phase;
		BeginPhase(Phase);
	}
	else if (OthersAct())
	{
		if (const std::optional<kombat::Outcome> Outcome = Fought.Advance()) PlayBack(*Outcome);
	}
	else if (Phase == EBattlePhase::Player) ReturnView();
	else if (!Told.bOver) TellEnd();
}

void ABattleStage::BeginPhase(EBattlePhase Phase)
{
	const kombat::Battle& Battle = Fought.Battle();
	switch (Phase)
	{
	case EBattlePhase::Allies:
		ShowBanner(FBattleSession::HasAllies(Battle) ? BattleWords::Say(EBattlePhrase::YourAllies) : FString(), EBattleTone::Plain);
		break;
	case EBattlePhase::Enemy:
		ShowBanner(BattleWords::Say(EBattlePhrase::TheEnemy), EBattleTone::Bad);
		Playing.QueueWait(WaitBeforeEnemy);
		break;
	case EBattlePhase::Player:
		ShowBanner(BattleWords::RoundBanner(Battle), EBattleTone::Plain, RoundBannerSeconds);
		if (const kombat::Unit* Chosen = ChosenUnit()) LookAt(BattleGround::OnLand(GetWorld(), *Chosen));
		else ChooseNext();
		break;
	default:
		// The battle is over. A moment to see the last of it, and then FollowTurn() tells how it ended.
		ShowBanner(FString(), EBattleTone::Plain);
		Playing.QueueWait(WaitBeforeEnd);
		break;
	}
}

void ABattleStage::TellEnd()
{
	const kombat::Battle& Battle = Fought.Battle();
	const kombat::TestMission Mission = Fought.Mission();
	Told.EndHeading = BattleWords::EndHeading(Mission, Battle.over->winner == 0);
	Told.EndReason = BattleWords::EndReason(Mission, *Battle.over);
	for (int32 Uid = 1; Uid <= SizeOfGroup(Mission); Uid++) Told.Fates.Add(BattleWords::Fate(Battle, Mission, Uid));
	Told.bOver = true;
	Changes++;
	UE_LOG(LogKombatWar, Log, TEXT("%s. %s"), *Told.EndHeading, *Told.EndReason);
}

void ABattleStage::TellNow()
{
	Told.bCanOrder = CanOrder();
	Told.bPlaying = Playing.IsPlaying() || OthersAct();
	Told.bFast = Playing.IsFast();
}

void ABattleStage::ShowBanner(const FString& Text, EBattleTone Tone, float Seconds)
{
	Told.Banner = Text;
	Told.BannerTone = Tone;
	BannerSeconds = Seconds;
}

void ABattleStage::SetHint(const FString& Text, EBattleTone Tone)
{
	Told.Hint = Text;
	Told.HintTone = Tone;
}

// The parts of Sync()

void ABattleStage::SyncFigures()
{
	const kombat::Battle& Battle = Fought.Battle();

	TSet<int32> OnField;
	for (const kombat::Unit& Unit : Battle.units)
	{
		OnField.Add(Unit.id);
		if (Fought.Shows(Unit)) Reveal(Unit);
		else if (AFigure* Figure = Units.FindRef(Unit.id)) Figure->SetActorHiddenInGame(true);
	}

	// Whoever fell where the player could see it lies there. The playback has laid him down, unless it was skipped: then he may not even have a figure yet.
	for (const kombat::Unit& Fallen : Fought.WhoFell())
	{
		if (Bodies.Contains(Fallen.id) || !kombat::isSoldier(Fallen)) continue;
		Reveal(Fallen);
		Fall(Fallen.id);
	}
	// Whoever else is gone leaves no figure behind: he has left the field alive, nobody saw him fall, or he is a vehicle or a drone.
	for (auto Figure = Units.CreateIterator(); Figure; ++Figure)
	{
		if (OnField.Contains(Figure.Key())) continue;
		Figure.Value()->Destroy();
		Figure.RemoveCurrent();
	}

	for (const kombat::Casualty& Casualty : Battle.casualties)
	{
		TObjectPtr<AFigure>& Body = Bodies.FindOrAdd(Casualty.id);
		if (!Body) Body = NewFigure();
		Body->ShowCasualty(Casualty);
		Body->SetActorHiddenInGame(!LiesThere(Casualty));
	}

	// What is left of a vehicle is its wreck, and of a drone nothing.
	for (auto Body = Bodies.CreateIterator(); Body; ++Body)
	{
		if (Body.Value()->IsSoldier()) continue;
		Body.Value()->Destroy();
		Body.RemoveCurrent();
	}
	for (int32 Number = 0; Number < static_cast<int32>(Battle.wrecks.size()); Number++)
	{
		if (!Wrecks.IsValidIndex(Number)) Wrecks.Add(NewFigure());
		Wrecks[Number]->ShowWreck(Battle.wrecks[Number]);
	}
}

void ABattleStage::SyncTags()
{
	const kombat::Battle& Battle = Fought.Battle();
	Drawn.Tags.Reset();
	for (const kombat::Unit& Unit : Battle.units)
	{
		if (Fought.Shows(Unit)) AddTag(Unit);
	}
	for (const kombat::Casualty& Casualty : Battle.casualties)
	{
		if (!LiesThere(Casualty)) continue;
		FBattleTag Tag;
		Tag.Figure = Bodies.FindRef(Casualty.id).Get();
		Tag.Name = BattleWords::FirstName(Casualty.name);
		Tag.State = BattleWords::BodyState(Casualty);
		Tag.Side = Tag.Figure->Side();
		Tag.bBody = true;
		Drawn.Tags.Add(MoveTemp(Tag));
	}
}

void ABattleStage::AddTag(const kombat::Unit& Unit)
{
	const kombat::Battle& Battle = Fought.Battle();
	FBattleTag Tag;
	Tag.Figure = FigureOf(Unit.id);
	Tag.Name = BattleWords::TagName(Unit);
	Tag.State = BattleWords::TagState(Battle, Unit);
	Tag.Side = FBattleSession::SideOf(Unit);
	Tag.bChosen = Unit.id == ChosenId;
	const bool bSoldier = kombat::isSoldier(Unit);
	// The allied soldiers have no names, and need no tag unless something is wrong with them.
	if (Tag.Side == EBattleSide::Allies && bSoldier && Tag.State.IsEmpty()) return;
	if (!bSoldier) Tag.Hull = static_cast<float>(Unit.hp / kombat::kindOf(Unit).hp);

	const kombat::Unit* Chosen = ChosenUnit();
	const FBattleAction* Action = CanOrder() ? AimedAction() : nullptr;
	if (Chosen && Action && Tag.Side == EBattleSide::Enemy) Tag.Odds = BattleActions::OddsOn(Battle, *Chosen, *Action, Unit);
	Drawn.Tags.Add(MoveTemp(Tag));
}

void ABattleStage::SyncStanding()
{
	const UWorld* World = GetWorld();
	const kombat::Battle& Battle = Fought.Battle();
	FGroundMarks& Marks = Drawn.Standing;
	Marks = FGroundMarks();

	for (const kombat::Unit& Unit : Battle.units)
	{
		if (!Fought.Shows(Unit)) continue;
		const EBattleSide Side = FBattleSession::SideOf(Unit);
		if (Unit.sector) Draw(Marks, BattleGround::Wedge(World, Unit, *Unit.sector), Side == EBattleSide::Enemy ? EnemyColour.CopyWithNewOpacity(0.7f) : OwnColour.CopyWithNewOpacity(0.6f), UsualLine);
		if (Side == EBattleSide::Players && kombat::isOffTheLeash(Unit))
		{
			const std::vector<kombat::Point> Run = kombat::chargeOf(Battle, Unit).path;
			if (!Run.empty()) Draw(Marks, BattleGround::Along(World, Run), ChargeColour, ThickLine);
		}
	}
	for (const kombat::Work& Work : Battle.works) Draw(Marks, BattleGround::Ring(World, Work, kombat::detailsOf(Work.kind).r), WorkColour, UsualLine);
	for (const kombat::Smoke& Smoke : Battle.smokes) Draw(Marks, BattleGround::Ring(World, Smoke, Smoke.r), SmokeColour, UsualLine, true);

	Draw(Marks, BattleGround::Ring(World, Battle.goal, Battle.goal.r), Yellow.CopyWithNewOpacity(0.8f), BoldLine);
	Write(Marks, World, Battle.goal, BattleWords::Text(Battle.goal.name));
	for (const kombat::CollectionPoint& Point : Battle.collectionPoints)
	{
		Draw(Marks, BattleGround::Ring(World, Point, kombat::COLLECTED_WITHIN), FLinearColor::White, UsualLine);
		Write(Marks, World, Point, BattleWords::Say(Point.isRear ? EBattlePhrase::RearCollectionPoint : EBattlePhrase::CollectionPoint));
	}

	if (kombat::mayLeave(Battle) && Battle.plan && Battle.plan->area)
	{
		for (const std::vector<kombat::Point>& Stretch : WaysOut(Battle, *Battle.plan->area))
		{
			Draw(Marks, BattleGround::Along(World, Stretch), WayOutColour, UsualLine, true);
			Write(Marks, World, Stretch[Stretch.size() / 2], BattleWords::Say(EBattlePhrase::WayOut));
		}
	}
}

void ABattleStage::SyncReach()
{
	ChosenReach.reset();
	ReachEdge.Reset();
	const kombat::Unit* Chosen = ChosenUnit();
	if (!Chosen || !CanOrder() || !kombat::canOrder(Fought.Battle(), *Chosen)) return;
	ChosenReach = kombat::flood(Fought.Battle(), *Chosen, Chosen->left);
	if (!AimedAction() && Chosen->left >= kombat::MIN_MOVE)
	{
		ReachEdge = FGroundLine{ BattleGround::Edge(GetWorld(), *ChosenReach), ReachColour, UsualLine, false, true };
	}
}

void ABattleStage::SyncPanel()
{
	const kombat::Battle& Battle = Fought.Battle();
	const kombat::Unit* Chosen = ChosenUnit();
	Told.Round = BattleWords::Round(Battle);
	Told.News = BattleWords::News(Battle, Fought.Mission());
	Told.Who = Chosen ? BattleWords::Who(*Chosen) : FString();

	Told.Group.Reset();
	int32 Uid = 0;
	for (const kombat::Person& Person : kombat::testGroup(Fought.Mission()))
	{
		Uid++;
		const kombat::Unit* Unit = FBattleSession::PersonIn(Battle.units, Uid);
		FBattleRow Row;
		Row.Name = BattleWords::FirstName(Person.name);
		Row.Job = BattleWords::Text(kombat::kindOf(Person.kind).name);
		Row.Status = BattleWords::Status(Battle, Uid);
		if (Unit) Row.Pressure = static_cast<float>(Unit->pressure / 100);
		Row.bChosen = Unit && Unit == Chosen;
		Row.bSpent = !Unit || !FBattleSession::CanStillAct(Battle, *Unit);
		Told.Group.Add(MoveTemp(Row));
	}
	for (const kombat::Unit* Drone : DronesOf(Battle))
	{
		FBattleRow Row;
		Row.Name = BattleWords::Text(kombat::kindOf(*Drone).name);
		Row.Status = BattleWords::DroneStatus(*Drone);
		Row.bChosen = Drone == Chosen;
		Told.Group.Add(MoveTemp(Row));
	}

	// No buttons while the others act: the rules would answer for a turn that is not his.
	Told.Actions.Reset();
	if (Fought.Phase() == EBattlePhase::Player)
	{
		if (Chosen) Told.Actions = BattleActions::ActionsOf(Battle, *Chosen);
		Told.Actions.Append(BattleActions::CallsOf(Battle));
	}
	TellNow();
}

AFigure* ABattleStage::NewFigure()
{
	return GetWorld()->SpawnActor<AFigure>();
}

void ABattleStage::DestroyFigures()
{
	for (const TPair<int32, TObjectPtr<AFigure>>& Entry : Units) Entry.Value->Destroy();
	for (const TPair<int32, TObjectPtr<AFigure>>& Entry : Bodies) Entry.Value->Destroy();
	for (AFigure* Wreck : Wrecks) Wreck->Destroy();
	Units.Reset();
	Bodies.Reset();
	Wrecks.Reset();
}

// What the order under the mouse would do

const kombat::Unit* ABattleStage::ChosenUnit() const
{
	return Fought.Phase() == EBattlePhase::None ? nullptr : kombat::findUnit(Fought.Battle(), ChosenId);
}

const FBattleAction* ABattleStage::AimedAction() const
{
	return Told.Actions.IsValidIndex(Told.Aimed) ? &Told.Actions[Told.Aimed] : nullptr;
}

TOptional<FBattleWay> ABattleStage::WayOfChosen(kombat::Point To) const
{
	const kombat::Unit* Chosen = ChosenUnit();
	if (!Chosen || !ChosenReach) return {};
	return BattleActions::WayTo(Fought.Battle(), *Chosen, *ChosenReach, To);
}

void ABattleStage::PointAt(const TOptional<FBattleTarget>& Pointed)
{
	if (CanOrder() && !IsSame(LastPointed, Pointed)) PlanFor(Pointed);
}

void ABattleStage::PlanFor(const TOptional<FBattleTarget>& Pointed)
{
	LastPointed = Pointed;
	const kombat::Battle& Battle = Fought.Battle();
	const FBattleAction* Action = AimedAction();
	const kombat::Unit* Over = Pointed ? kombat::findUnit(Battle, Pointed->Unit) : nullptr;

	Told.Card = Over ? BattleWords::Card(Battle, Fought.Mission(), *Over) : FString();
	SetHint(BattleWords::Hint(Battle, ChosenUnit(), Action), EBattleTone::Plain);
	Drawn.Plan = FGroundMarks();
	if (ReachEdge) Drawn.Plan.Lines.Add(*ReachEdge);

	if (!Pointed) return;
	if (Action) PlanAction(*Action, *Pointed);
	else if (!Over) PlanWay(Pointed->At);
}

void ABattleStage::PlanWay(kombat::Point To)
{
	const TOptional<FBattleWay> Way = WayOfChosen(To);
	if (!Way) return;
	if (Way->Path.empty())
	{
		SetHint(Way->WhyNot, EBattleTone::Bad);
		return;
	}
	const UWorld* World = GetWorld();
	const kombat::Point End = Way->Path.back();
	const bool bWatched = !Way->Danger.IsEmpty();
	const EBattleTone Tone = bWatched ? EBattleTone::Bad : EBattleTone::Plain;
	Draw(Drawn.Plan, BattleGround::Along(World, Way->Path), bWatched ? Orange : FLinearColor::White, ThickLine);
	for (const int32 Id : Way->Danger)
	{
		if (const kombat::Unit* Watcher = kombat::findUnit(Fought.Battle(), Id)) Draw(Drawn.Plan, Straight(World, *Watcher, End), EnemyColour, UsualLine, true);
	}
	Write(Drawn.Plan, World, End, Way->Words, Tone);
	if (bWatched) SetHint(BattleWords::Say(EBattlePhrase::WayIsWatched), Tone);
}

void ABattleStage::PlanAction(const FBattleAction& Action, const FBattleTarget& Pointed)
{
	const TOptional<FBattleTarget> Target = BattleActions::TargetOf(Fought.Battle(), Action, Pointed);
	if (!Target) return;
	const kombat::Unit* Chosen = ChosenUnit();
	const FBattlePreview Preview = BattleActions::Preview(Fought.Battle(), Chosen, Action, *Target);
	const bool bRefused = !Preview.WhyNot.IsEmpty();
	const EBattleTone Tone = Preview.bRisky ? EBattleTone::Bad : EBattleTone::Plain;
	if (bRefused) SetHint(Preview.WhyNot, EBattleTone::Bad);
	else if (!Preview.Words.IsEmpty()) SetHint(Preview.Words, Tone);

	const UWorld* World = GetWorld();
	FGroundMarks& Marks = Drawn.Plan;
	const bool bIsBlast = Preview.Rings.Num() == static_cast<int32>(UE_ARRAY_COUNT(BlastColours));
	for (int32 Number = 0; Number < Preview.Rings.Num(); Number++)
	{
		Draw(Marks, BattleGround::Ring(World, Target->At, Preview.Rings[Number]), bIsBlast ? BlastColours[Number] : OwnColour, UsualLine);
	}
	if (!Preview.Spot.IsEmpty()) Write(Marks, World, Target->At, Preview.Spot, Tone);
	if (!Chosen) return; // a call to the allies comes from nobody in particular

	const bool bIsFire = Action.Deed == EBattleDeed::Fire || Action.Deed == EBattleDeed::Suppress;
	if (bIsFire) Draw(Marks, Straight(World, *Chosen, Target->At), bRefused ? RefusedColour : Yellow, UsualLine, true);
	if (Preview.Range > 0) Draw(Marks, BattleGround::Ring(World, *Chosen, Preview.Range), FLinearColor::White, ThinLine);
	if (Preview.Sector) Draw(Marks, BattleGround::Wedge(World, *Chosen, *Preview.Sector), OwnColour, ThickLine);
}

void ABattleStage::DropPlan()
{
	Drawn.Plan = FGroundMarks();
	LastPointed.Reset();
	Told.Card.Reset();
	SetHint(FString(), EBattleTone::Plain);
}
