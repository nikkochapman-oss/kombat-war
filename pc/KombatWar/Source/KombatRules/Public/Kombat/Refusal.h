#pragma once

#include <cstdint>
#include <string>

#include "Kombat/Api.h"

namespace kombat {

struct Weapon;

/** Why something is not allowed. The functions whyNo...() return one of these, or Allowed. */
enum class Refusal : std::uint8_t {
    Allowed,
    // firing
    ActionUsed, BonusActionUsed, NoneLeft, HasMoved, NoTimeToSetUp, OffTheMap, OutOfRange, TooClose, NeedsTarget, OwnUnit, NotInSight,
    OnlyHitsDrones, CannotHitDrones, FliesTooHigh, TooFarToHitDrone, LineBlocked, NobodyAtWeapon, CannotCover, NoMachineGun, HasToReload, HasGivenUp, IsUnarmed, HandsFull, TooFarAway, NotEnoughTime,
    // fire that is called
    IsCalled, NoRadio, BatteryBusy, RoofOverhead,
    // calling back, digging
    NeedsWholeTurn, ActsTooLate, AlreadyDugIn, GroundTooHard,
    // collection points
    NeedsMedic, PointCloseBy, EnemyTooClose,
    // crews
    NobodyDrives, HasToWait, NoSuchSeat, Immobilised, GunBroken,
    // riding
    CannotCarrySoldiers, AlreadyFull, NotEnoughSeats, SeatTaken, CarrierInWater, NotEnoughMovement, NobodyAboard, TooFarFromVehicle, NoRoom,
    // drones
    HasNoDrones, BattleNotBegun, AlreadyFlying, HasNoPilot, TooFarFromPilot,
    // starting places
    CannotFlank, FlankFull, OutsideStartingArea, TooCloseToUnit,
    // campaign
    NotNow, NotOnOffer, ArmyFull, NotEnoughPoints, OnlyForVehicles, AlreadyFitted,
};

/** In words, for the player. The weapon is needed for NoTimeToSetUp only. */
KOMBATRULES_API std::string describe(Refusal refusal, const Weapon* weapon = nullptr);

} // namespace kombat
