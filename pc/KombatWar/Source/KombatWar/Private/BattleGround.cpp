#include "BattleGround.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "LandscapeProxy.h"

namespace
{
	constexpr double CentimetresInAMetre = 100.0;

	constexpr double MouseRayStep = 200.0;      // cm
	constexpr double MouseRayLength = 150000.0; // cm
	constexpr int32 MouseRayHalvings = 8;       // of the last step: that finds the land to within a centimetre

	constexpr double LinesAboveLand = 15.0;     // cm: a line that lay in the land would vanish behind every bump
	constexpr double WayPointEvery = 2.5;       // metres
	constexpr double WedgePointEvery = 3.0;     // metres
	constexpr double RingPointEvery = 2.0;      // metres
	constexpr int32 FewestPointsOfRing = 16;

	/** The place that lies so many metres from another in a direction of the rules. */
	kombat::Point PlaceTowards(kombat::Point From, double Direction, double Metres)
	{
		return {From.x + FMath::Sin(Direction) * Metres, From.z - FMath::Cos(Direction) * Metres};
	}

	FVector PointOfLine(const UWorld* World, kombat::Point At)
	{
		return BattleGround::OnLand(World, At, LinesAboveLand);
	}

	/** A line from corner to corner, with more points between any two corners that are further apart than `PointEvery` metres. */
	TArray<FVector> LineOnLand(const UWorld* World, const std::vector<kombat::Point>& Corners, double PointEvery)
	{
		TArray<FVector> Line;
		if (Corners.empty()) return Line;
		Line.Add(PointOfLine(World, Corners.front()));
		for (std::size_t Next = 1; Next < Corners.size(); ++Next)
		{
			const kombat::Point From = Corners[Next - 1], To = Corners[Next];
			const int32 Pieces = FMath::Max(1, FMath::CeilToInt32(kombat::gap(From, To) / PointEvery));
			for (int32 Piece = 1; Piece <= Pieces; ++Piece)
			{
				const double Share = static_cast<double>(Piece) / Pieces;
				Line.Add(PointOfLine(World, {FMath::Lerp(From.x, To.x, Share), FMath::Lerp(From.z, To.z, Share)}));
			}
		}
		return Line;
	}
}

double BattleGround::HeightAt(const UWorld* World, const FVector& Place)
{
	if (!World) return Place.Z;
	// The land itself is asked, not whatever lies below: neither the view nor a figure may climb over roofs and trees.
	for (const ALandscapeProxy* Land : TActorRange<ALandscapeProxy>(World))
	{
		if (const TOptional<float> Height = Land->GetHeightAtLocation(Place)) return *Height;
	}
	return Place.Z;
}

FVector BattleGround::OnLand(const UWorld* World, kombat::Point At, double Lift)
{
	FVector Place(At.x * CentimetresInAMetre, At.z * CentimetresInAMetre, 0.0);
	Place.Z = HeightAt(World, Place) + Lift;
	return Place;
}

kombat::Point BattleGround::InRules(const FVector& Place)
{
	return {Place.X / CentimetresInAMetre, Place.Y / CentimetresInAMetre};
}

float BattleGround::YawOf(double Face)
{
	return static_cast<float>(FMath::RadiansToDegrees(Face) - 90.0);
}

double BattleGround::Bearing(kombat::Point From, kombat::Point To)
{
	return FMath::Atan2(To.x - From.x, From.z - To.z);
}

double BattleGround::TurnBetween(double From, double To)
{
	return FMath::UnwindRadians(To - From);
}

TOptional<FVector> BattleGround::UnderMouse(const APlayerController& Player)
{
	FVector Eye, Direction;
	if (!Player.DeprojectMousePositionToWorld(Eye, Direction)) return {};

	const UWorld* World = Player.GetWorld();
	const auto PlaceAfter = [&](double Distance) { return Eye + Direction * Distance; };
	const auto IsBelowLand = [&](double Distance)
	{
		const FVector Place = PlaceAfter(Distance);
		return Place.Z < HeightAt(World, Place);
	};

	for (double Distance = MouseRayStep; Distance <= MouseRayLength; Distance += MouseRayStep)
	{
		if (!IsBelowLand(Distance)) continue;
		double Above = Distance - MouseRayStep, Below = Distance;
		for (int32 Halving = 0; Halving < MouseRayHalvings; ++Halving)
		{
			const double Middle = (Above + Below) / 2;
			(IsBelowLand(Middle) ? Below : Above) = Middle;
		}
		FVector Place = PlaceAfter(Below);
		Place.Z = HeightAt(World, Place);
		return Place;
	}
	return {};
}

TArray<FVector> BattleGround::Along(const UWorld* World, const std::vector<kombat::Point>& Path)
{
	return LineOnLand(World, Path, WayPointEvery);
}

TArray<FVector> BattleGround::Ring(const UWorld* World, kombat::Point Centre, double Radius)
{
	const int32 Pieces = FMath::Max(FewestPointsOfRing, FMath::RoundToInt32(UE_DOUBLE_TWO_PI * Radius / RingPointEvery));
	TArray<FVector> Line;
	Line.Reserve(Pieces + 1);
	for (int32 Piece = 0; Piece <= Pieces; ++Piece)
	{
		Line.Add(PointOfLine(World, PlaceTowards(Centre, UE_DOUBLE_TWO_PI * Piece / Pieces, Radius)));
	}
	return Line;
}

TArray<FVector> BattleGround::Wedge(const UWorld* World, kombat::Point From, const kombat::Sector& Sector)
{
	const double Width = 2 * Sector.half;
	const int32 Pieces = FMath::Max(1, FMath::CeilToInt32(Width * Sector.reach / WedgePointEvery));
	std::vector<kombat::Point> Outline{From};
	for (int32 Piece = 0; Piece <= Pieces; ++Piece)
	{
		Outline.push_back(PlaceTowards(From, Sector.face - Sector.half + Width * Piece / Pieces, Sector.reach));
	}
	Outline.push_back(From);
	return LineOnLand(World, Outline, WedgePointEvery);
}

TArray<FVector> BattleGround::Edge(const UWorld* World, const kombat::Reach& Reach)
{
	const auto CanBeReached = [&](int32 Across, int32 Down)
	{
		return Across >= 0 && Across < kombat::GX && Down >= 0 && Down < kombat::GZ && Reach.cost[Down * kombat::GX + Across] <= Reach.limit;
	};
	TArray<FVector> Pieces;
	const auto AddSide = [&](kombat::Point From, kombat::Point To)
	{
		Pieces.Add(PointOfLine(World, From));
		Pieces.Add(PointOfLine(World, To));
	};

	for (int32 Down = 0; Down < kombat::GZ; ++Down)
	{
		for (int32 Across = 0; Across < kombat::GX; ++Across)
		{
			if (!CanBeReached(Across, Down)) continue;
			const double Left = Across * kombat::CELL, Top = Down * kombat::CELL;
			const double Right = Left + kombat::CELL, Bottom = Top + kombat::CELL;
			if (!CanBeReached(Across - 1, Down)) AddSide({Left, Top}, {Left, Bottom});
			if (!CanBeReached(Across + 1, Down)) AddSide({Right, Top}, {Right, Bottom});
			if (!CanBeReached(Across, Down - 1)) AddSide({Left, Top}, {Right, Top});
			if (!CanBeReached(Across, Down + 1)) AddSide({Left, Bottom}, {Right, Bottom});
		}
	}
	return Pieces;
}
