#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleSession.h"
#include "Figure.generated.h"

class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * One unit, casualty or wreck on the field, put together from the engine's plain shapes until there are models.
 * A soldier is a body, a head and a short bar for his weapon; a vehicle is a hull, a turret and a barrel; a drone is a small flat box in the air.
 * It shows what it is told and decides nothing. Directions are those of the rules: radians, clockwise from north.
 */
UCLASS()
class KOMBATWAR_API AFigure : public AActor
{
	GENERATED_BODY()

public:
	AFigure();

	/** Makes it this unit as it is now: the shapes of its kind, the colour of its side, its place, where it faces and aims, its posture. It is seen from then on, even if it was hidden. */
	void Show(const kombat::Unit& Unit);
	/** Makes it one of the player's people who is down: lying where he fell, in a paler colour. */
	void ShowCasualty(const kombat::Casualty& Casualty);
	/** Makes it what is left of a vehicle: dark, and without a side. */
	void ShowWreck(const kombat::Wreck& Wreck);
	/** It is hit and out of the fight, where it is now: a soldier lies in a paler colour, a vehicle turns dark, a drone is gone from sight. */
	void Fall();

	/** Puts it on the land at a place of the rules. A drone stays as high above it as it was. */
	void MoveTo(kombat::Point At);
	/** Turns the whole of it. */
	void TurnTo(double Face);
	/** Turns the turret of a vehicle, and the whole of anything else. */
	void AimAt(double Aim);
	/** How high above the land a drone flies, in cm: low enough that the long lens still shows it from the usual distance, together with the land under it. */
	static constexpr double DroneHeight = 600.0;
	/** How high a drone flies now: 1 is that height, 0 is on the ground. */
	void SetHeight(double Share);

	/** The id of the unit or the casualty that it stands for, or 0 for a wreck. */
	int32 UnitId() const { return Id; }
	EBattleSide Side() const { return SideShown; }
	kombat::Posture Posture() const { return PostureShown; }
	bool IsSoldier() const;
	bool IsAircraft() const;

	/** Where it is, in the rules' metres. */
	kombat::Point Place() const;
	double Face() const { return FaceShown; }
	double Aim() const { return AimShown; }

	/** The box round everything of it that is seen, in cm. */
	FBox Extent() const;
	/** The point above its head where its name is written, in cm. */
	FVector Top() const;
	/** The point where a round leaves it, in cm: the end of the bar or of the barrel. */
	FVector Muzzle() const;

private:
	/** What the shapes are put together as. */
	enum class EBuild : uint8 { Soldier, Vehicle, Drone };

	void BuildSoldier(kombat::Posture Stance);
	/** A stand-in of the size of the kind that is shown. */
	void BuildVehicle();
	void BuildDrone();

	/** Makes a part a shape of this size with its middle at this place. Both are in cm and count from the figure's feet, with its front at +X. */
	static void ShapePart(UStaticMeshComponent& Part, UStaticMesh* Mesh, const FVector& Middle, const FVector& Size, const FRotator& Turn = FRotator::ZeroRotator);

	/** Gives the body and the head a colour. The weapon or the barrel stays dark. */
	void Paint(const FLinearColor& Colour);
	static void PaintPart(UStaticMeshComponent& Part, const FLinearColor& Colour);
	static FLinearColor ColourOf(EBattleSide Whose);
	/** The colour of somebody of that side who is down. */
	static FLinearColor PaleColourOf(EBattleSide Whose);

	/** A soldier's body, a vehicle's hull, or the whole of a drone. */
	UPROPERTY(VisibleAnywhere, Category = "Figure")
	TObjectPtr<UStaticMeshComponent> Body;

	/** A soldier's head or a vehicle's turret. */
	UPROPERTY(VisibleAnywhere, Category = "Figure")
	TObjectPtr<UStaticMeshComponent> Head;

	/** A soldier's weapon or a vehicle's barrel. */
	UPROPERTY(VisibleAnywhere, Category = "Figure")
	TObjectPtr<UStaticMeshComponent> Gun;

	/** Carries the head and the gun, so that a vehicle's turret turns apart from its hull. */
	UPROPERTY(VisibleAnywhere, Category = "Figure")
	TObjectPtr<USceneComponent> Turret;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Cube;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Cylinder;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Sphere;

	EBuild Built = EBuild::Soldier;
	int32 Id = 0;
	kombat::KindId KindShown{};
	EBattleSide SideShown = EBattleSide::Players;
	kombat::Posture PostureShown{};
	double FaceShown = 0.0;
	double AimShown = 0.0;
};
