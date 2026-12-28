#include "Rules.h"

namespace kombat {

static_assert(std::string_view("’").size() == 3, "the texts of the rules are UTF-8: with Visual C++ use the option /utf-8");

std::string describe(Refusal refusal, const Weapon* weapon) {
    switch (refusal) {
        case Refusal::Allowed: return "";
        case Refusal::ActionUsed: return "Action used";
        case Refusal::BonusActionUsed: return "Bonus action used";
        case Refusal::NoneLeft: return "None left";
        case Refusal::HasMoved: return "Can’t fire after moving";
        case Refusal::NoTimeToSetUp: return "Setting up takes " + std::to_string(weapon ? static_cast<int>(weapon->setup) : 0) + " m of movement";
        case Refusal::OffTheMap: return "Off the map";
        case Refusal::OutOfRange: return "Out of range";
        case Refusal::TooClose: return "Too close";
        case Refusal::NeedsTarget: return "Needs a target";
        case Refusal::OwnUnit: return "Own unit";
        case Refusal::NotInSight: return "Not in sight";
        case Refusal::OnlyHitsDrones: return "Only hits drones";
        case Refusal::CannotHitDrones: return "Can’t hit a drone";
        case Refusal::FliesTooHigh: return "Flies too high";
        case Refusal::TooFarToHitDrone: return "Too far to hit a drone";
        case Refusal::LineBlocked: return "Line of fire blocked";
        case Refusal::NobodyAtWeapon: return "Nobody at the weapon";
        case Refusal::CannotCover: return "Can’t cover a sector";
        case Refusal::NoMachineGun: return "Takes a machine gun";
        case Refusal::HandsFull: return "Has his hands full";
        case Refusal::TooFarAway: return "Too far away";
        case Refusal::NotEnoughTime: return "Not enough action points left";
        case Refusal::HasGivenUp: return "Has given up";
        case Refusal::IsUnarmed: return "Carries no weapon";
        case Refusal::NeedsWholeTurn: return "Takes his whole turn";
        case Refusal::ActsTooLate: return "The other one acts before him";
        case Refusal::AlreadyDugIn: return "Already dug in";
        case Refusal::GroundTooHard: return "The ground is too hard";
        case Refusal::HasToReload: return "Has to reload";
        case Refusal::IsCalled: return "Needs a place and somebody who sees it";
        case Refusal::NoRadio: return "No radio, or it is jammed";
        case Refusal::BatteryBusy: return "The guns are busy";
        case Refusal::RoofOverhead: return "There is a roof overhead";
        case Refusal::NeedsMedic: return "Takes the medic, or the leader once the medic is down";
        case Refusal::PointCloseBy: return "There is a collection point close by";
        case Refusal::EnemyTooClose: return "The enemy is too close";
        case Refusal::NobodyDrives: return "Nobody at the wheel";
        case Refusal::HasToWait: return "Whoever is with him has come as far as he can this turn";
        case Refusal::Immobilised: return "Immobilised";
        case Refusal::GunBroken: return "Gun out of action";
        case Refusal::NoSuchSeat: return "No such seat";
        case Refusal::CannotCarrySoldiers: return "Cannot carry soldiers";
        case Refusal::AlreadyFull: return "Already full";
        case Refusal::NotEnoughSeats: return "Not enough seats";
        case Refusal::SeatTaken: return "Somebody sits there";
        case Refusal::CarrierInWater: return "The vehicle is in the water";
        case Refusal::NotEnoughMovement: return "Not enough movement left";
        case Refusal::NobodyAboard: return "Nobody aboard";
        case Refusal::TooFarFromVehicle: return "Too far from the vehicle";
        case Refusal::NoRoom: return "No room there";
        case Refusal::HasNoDrones: return "Has no drones";
        case Refusal::BattleNotBegun: return "The battle has not begun";
        case Refusal::AlreadyFlying: return "Already flying one";
        case Refusal::HasNoPilot: return "Has no pilot";
        case Refusal::TooFarFromPilot: return "Too far from its pilot";
        case Refusal::CannotFlank: return "Only squads and vehicles can flank";
        case Refusal::FlankFull: return "Only " + std::to_string(FLANK_ROOM) + " units can flank";
        case Refusal::OutsideStartingArea: return "Outside your starting area";
        case Refusal::TooCloseToUnit: return "Too close to another unit";
        case Refusal::NotNow: return "Not now";
        case Refusal::NotOnOffer: return "Not on offer";
        case Refusal::ArmyFull: return "The army is full";
        case Refusal::NotEnoughPoints: return "Not enough points";
        case Refusal::OnlyForVehicles: return "Only for vehicles";
        case Refusal::AlreadyFitted: return "Already fitted";
    }
    return "";
}

} // namespace kombat
