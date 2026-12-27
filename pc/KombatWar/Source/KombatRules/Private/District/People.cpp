#include "Kombat/District/People.h"

#include "Recruits.h"

namespace kombat::district {
namespace {

using enum TraitName;

struct Written {
    std::string_view name, trade;
    std::optional<PlaceId> home;
    Speciality speciality{};
    std::vector<TraitName> traits;
};

/** People written by hand. The first four play the first morning, the others may join in the east. */
const std::vector<Written>& writtenPeople() {
    static const std::vector<Written> ALL = {
        {"Andrii Stetsenko", "crane driver", {}, Speciality::Rifle, {}},
        {"Maksym Didenko", "market trader", {}, Speciality::Radio, {Talker, ClearVoice}},
        {"Iryna Sydorenko", "paramedic", {}, Speciality::Medic, {Tourniquet, DragHim}},
        {"Bohdan Kravchuk", "bricklayer", {}, Speciality::MachineGun, {Ox, CalmUnderFire}},
        {"Taras Melnyk", "wedding photographer", {}, Speciality::Rockets, {QuickHands, Superstitious}},
        {"Nadia Kravets", "electrician", PlaceId::KolisnyiDvir, Speciality::Drones, {LegendOnTheSticks, LoneWolf}},
        {"Petro Hnatiuk", "student", PlaceId::TryDorohy, Speciality::Rifle, {Runner, Jumpy}},
        {"Oksana Bondar", "air traffic controller", {}, Speciality::Radio, {CalmCaller, EarForDrones}},
        {"Yurii Tkachenko", "forest warden", PlaceId::SovynyiHai, Speciality::Drones, {EagleEyes, NightOwl}},
        {"Stepan Moroz", "farmer", PlaceId::DovhiSady, Speciality::Driver, {MapReader, BadKnees}},
        {"Larysa Panchenko", "maths teacher", PlaceId::SovynyiHai, Speciality::Rifle, {BigBrother, RangeStar}},
        {"Vasyl Rudenko", "miner", PlaceId::ChornyiTerykon, Speciality::Engineer, {MineNose, HeavySmoker}},
        {"Kateryna Lytvyn", "nurse", PlaceId::LypovaHreblia, Speciality::Medic, {MedicsHands, Homesick}},
        {"Mykola Shapoval", "railwayman", PlaceId::VilkhovaStantsiia, Speciality::MachineGun, {IronStomach, Hothead}},
        {"Sofiia Yarema", "physics student", {}, Speciality::Drones, {DroneKid, ThermalEye}},
        {"Hryhorii Pavlenko", "mechanic", PlaceId::KolisnyiDvir, Speciality::Driver, {GreaseMonkey, EscapeArtist}},
        {"Nazar Oliinyk", "beekeeper", PlaceId::MedovaBalka, Speciality::Rifle, {Hunter, GunShy}},
        {"Halyna Zinchenko", "shopkeeper", PlaceId::HirkaKrynytsia, Speciality::Radio, {Scrounger, LooseLips}},
        {"Denys Havryliuk", "demolition worker", {}, Speciality::Engineer, {SteadyHands, RangeWashout}},
        {"Ryan Novak", "carpenter from Canada", {}, Speciality::Rockets, {ForeignVolunteer, SteadyHands}},
    };
    return ALL;
}
constexpr std::size_t FIRST_MORNING = 4;

constexpr std::string_view TRADES[] = {"baker", "bus driver", "cook", "gardener", "goalkeeper", "locksmith", "plumber", "postman", "roofer", "tailor", "tram driver", "vet", "waiter", "welder"};
constexpr TraitName RECRUIT_SKILLS[] = {CalmUnderFire, RangeWashout, RangeStar, Ox, Runner, EarForDrones, LightSleeper, SteadyHands, Hunter, Scrounger, NightOwl, SharpEar, IronStomach, DroneKid};
constexpr TraitName RECRUIT_FLAWS[] = {Jumpy, Talker, GlassJaw, Hothead, HeavySmoker, Superstitious, GunShy, TunnelVision, BadKnees, Homesick};
constexpr int HAS_FLAW = 50, IS_LOCAL = 40;         // percent
constexpr int FOLLOWER = 5, BORN_LEADER = 30;       // the leadership somebody arrives with is between these
constexpr std::size_t MOST_TRAITS = 3;

Person personFrom(const Written& written) {
    Person person;
    person.name = written.name;
    person.trade = written.trade;
    person.home = written.home;
    person.speciality = written.speciality;
    person.traits = written.traits;
    return person;
}

Person stranger(std::uint32_t& rng, std::span<const Person> known) {
    const NameLists& names = namesOf(Faction::UA);
    const auto isTaken = [&](std::string_view name) {
        return std::ranges::any_of(known, [&](const Person& other) { return other.name == name; });
    };
    Person person;
    do {
        person.name = std::string(pick(rng, names.first)) + ' ' + std::string(pick(rng, names.last));
    } while (isTaken(person.name));
    person.trade = pick(rng, TRADES);
    if (happens(rng, IS_LOCAL)) person.home = pick(rng, allPlaces());
    person.speciality = static_cast<Speciality>(between(rng, 0, static_cast<int>(COUNT_OF<Speciality>) - 1));
    person.traits.push_back(pick(rng, RECRUIT_SKILLS));
    if (happens(rng, HAS_FLAW)) person.traits.push_back(pick(rng, RECRUIT_FLAWS));
    return person;
}

} // namespace

bool has(const Person& person, TraitName trait) { return std::ranges::find(person.traits, trait) != person.traits.end(); }

bool isWithUs(const Person& person) {
    return person.whereabouts == Whereabouts::Ready || person.whereabouts == Whereabouts::InHospital || person.whereabouts == Whereabouts::OnLeave;
}

std::span<const Person> firstMorningPeople() {
    static const std::vector<Person> PEOPLE = [] {
        std::vector<Person> people;
        for (const Written& written : std::span(writtenPeople()).first(FIRST_MORNING)) {
            people.push_back(personFrom(written));
            people.back().id = static_cast<int>(people.size());
        }
        people.front().grade = Grade::Sergeant;
        return people;
    }();
    return PEOPLE;
}

Person newcomer(std::uint32_t& rng, std::span<const Person> known) {
    std::vector<const Written*> waiting;
    for (const Written& written : std::span(writtenPeople()).subspan(FIRST_MORNING)) {
        if (std::ranges::none_of(known, [&](const Person& other) { return other.name == written.name; })) waiting.push_back(&written);
    }
    Person person = waiting.empty() ? stranger(rng, known) : personFrom(*pick(rng, waiting));
    person.id = static_cast<int>(known.size()) + 1;
    person.leadership = between(rng, FOLLOWER, BORN_LEADER);
    return person;
}

CommanderFault whyNoCommander(const CommanderPlan& plan) {
    if (plan.traits.empty()) return CommanderFault::NoTrait;
    if (plan.traits.size() > MOST_TRAITS) return CommanderFault::TooManyTraits;
    if (std::ranges::any_of(plan.traits, [](TraitName trait) { return flawWeight(trait) > 0; })) return CommanderFault::FlawAmongTraits;
    if (std::ranges::any_of(plan.flaws, [](TraitName trait) { return flawWeight(trait) == 0; })) return CommanderFault::NoFlaw;
    std::set<TraitName> chosen(plan.traits.begin(), plan.traits.end());
    chosen.insert(plan.flaws.begin(), plan.flaws.end());
    if (chosen.size() < plan.traits.size() + plan.flaws.size()) return CommanderFault::ChosenTwice;
    int price = 0, paid = 0;
    for (int number = 1; number < static_cast<int>(plan.traits.size()); number++) price += number;
    for (const TraitName flaw : plan.flaws) paid += flawWeight(flaw);
    return paid < price ? CommanderFault::FlawsDoNotPay : CommanderFault::None;
}

} // namespace kombat::district
