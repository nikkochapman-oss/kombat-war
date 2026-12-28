#include "Kombat/District/People.h"

#include <iterator>

#include "Recruits.h"

namespace kombat::district {
namespace {

using enum TraitName;

struct Written {
    std::string_view key, name, trade;
    int age = 0;
    std::optional<PlaceId> home;
    bool isWoman = false;
    Speciality speciality{};
    std::vector<TraitName> traits;
};

/** People written by hand, with the keys, names, trades and homes of pc/words/people.json. The first four play the first morning, the others may join in the east. */
const std::vector<Written>& writtenPeople() {
    static const std::vector<Written> ALL = {
        {"sergeant", "Andrii Stetsenko", "crane driver", 0, {}, false, Speciality::Rifle, {}},
        {"zakhar", "Zakhar Perevoznyk", "minibus driver", 54, {}, false, Speciality::Radio, {Talker, ClearVoice}},
        {"iryna", "Iryna Sydorenko", "paramedic", 36, {}, true, Speciality::Medic, {Tourniquet, Hothead}},
        {"bohdan", "Bohdan Kravchuk", "bricklayer", 47, {}, false, Speciality::MachineGun, {CalmUnderFire, LoneWolf}},
        {"taras", "Taras Melnyk", "wedding photographer", 33, {}, false, Speciality::Rockets, {QuickHands, Superstitious}},
        {"nadia", "Nadia Kravets", "electrician", 29, PlaceId::KolisnyiDvir, true, Speciality::Drones, {SticksLegend, LoneWolf}},
        {"petro", "Petro Hnatiuk", "student", 21, PlaceId::TryDorohy, false, Speciality::Rifle, {Runner, Jumpy}},
        {"oksana", "Oksana Bondar", "air traffic controller", 41, {}, true, Speciality::Radio, {CalmCaller}},
        {"yurii", "Yurii Tkachenko", "forest warden", 45, PlaceId::SovynyiHai, false, Speciality::Drones, {EagleEyes, TunnelVision}},
        {"stepan", "Stepan Moroz", "farmer", 58, PlaceId::DovhiSady, false, Speciality::Driver, {MapReader, BadKnees}},
        {"larysa", "Larysa Panchenko", "maths teacher", 50, PlaceId::SovynyiHai, true, Speciality::Rifle, {BigBrother, RangeStar}},
        {"vasyl", "Vasyl Rudenko", "miner", 52, PlaceId::ChornyiTerykon, false, Speciality::Engineer, {MineNose, HeavySmoker}},
        {"kateryna", "Kateryna Lytvyn", "nurse", 31, PlaceId::LypovaHreblia, true, Speciality::Medic, {MedicsHands, Homesick}},
        {"mykola", "Mykola Shapoval", "railwayman", 44, PlaceId::VilkhovaStantsiia, false, Speciality::MachineGun, {IronStomach, Hothead}},
        {"sofiia", "Sofiia Yarema", "physics student", 22, {}, true, Speciality::Drones, {DroneKid, ThermalEye}},
        {"hryhorii", "Hryhorii Pavlenko", "mechanic", 39, PlaceId::KolisnyiDvir, false, Speciality::Driver, {GreaseMonkey, EscapeArtist}},
        {"nazar", "Nazar Oliinyk", "beekeeper", 37, PlaceId::MedovaBalka, false, Speciality::Rifle, {Hunter, GunShy}},
        {"halyna", "Halyna Zinchenko", "shopkeeper", 55, PlaceId::HirkaKrynytsia, true, Speciality::Radio, {Scrounger, LooseLips}},
        {"denys", "Denys Havryliuk", "demolition worker", 34, {}, false, Speciality::Engineer, {SteadyHands, RangeWashout}},
        {"ryan", "Ryan Novak", "carpenter", 38, {}, false, Speciality::Rockets, {ForeignVolunteer, SteadyHands}},
    };
    return ALL;
}
constexpr std::size_t FIRST_MORNING = 4;

// Names to put together, from pc/words/names.json. Nobody known to the public may come out. pc/tests/check_names.py compares them.
constexpr std::string_view MEN[] = {
    "Anton", "Arsen", "Artem", "Borys", "Danylo", "Denys", "Fedir", "Hlib", "Ihor", "Illia", "Ivan", "Kyrylo", "Leonid", "Luka", "Marko", "Matvii", "Mykhailo", "Mykyta",
    "Oleh", "Oleksii", "Orest", "Ostap", "Pavlo", "Roman", "Ruslan", "Serhii", "Tymofii", "Vadym", "Valentyn", "Viktor", "Vitalii", "Volodymyr", "Yaroslav", "Yevhen",
    "Zinovii"};
constexpr std::string_view WOMEN[] = {
    "Alina", "Alla", "Antonina", "Daryna", "Hanna", "Khrystyna", "Lesia", "Lidiia", "Liubov", "Liudmyla", "Mariia", "Maryna", "Myroslava", "Nadiia", "Nataliia", "Nina",
    "Olena", "Olha", "Polina", "Raisa", "Solomiia", "Svitlana", "Tamara", "Tetiana", "Uliana", "Valentyna", "Vira", "Viktoriia", "Yana", "Yevheniia", "Yuliia", "Zlata",
    "Zoia"};
constexpr std::string_view SURNAMES[] = {
    "Babiichuk", "Barabash", "Bezruchko", "Bilokin", "Boichenko", "Borsuk", "Chumak", "Demchuk", "Dibrova", "Fedorchuk", "Harbuz", "Harmash", "Hlushko", "Holub", "Honchar",
    "Horobets", "Ivanchenko", "Katrych", "Kolisnyk", "Korniienko", "Kryvonis", "Kulyk", "Kushch", "Lavrynenko", "Makarenko", "Mazur", "Melnychuk", "Nahirniak", "Nechyporenko",
    "Ostapchuk", "Palamar", "Pasichnyk", "Perepelytsia", "Pryimak", "Pylypenko", "Reshetnyk", "Skliar", "Slobodian", "Stelmakh", "Sulyma", "Teslenko", "Tkach", "Tsymbal",
    "Vakulenko", "Vovk", "Yermolenko", "Zhuk", "Zozulia"};
constexpr std::string_view TAKEN[] = {
    "Denys Harmash", "Ihor Mazur", "Ivan Honchar", "Marko Bezruchko", "Mykhailo Honchar", "Mykhailo Tkach", "Oleh Kulyk", "Roman Zozulia", "Serhii Harmash", "Viktor Pylypenko",
    "Volodymyr Vakulenko", "Volodymyr Yermolenko", "Yaroslav Honchar"};

constexpr std::string_view TRADES[] = {"baker", "bus driver", "cook", "gardener", "goalkeeper", "locksmith", "plumber", "postman", "roofer", "tailor", "tram driver", "vet", "waiter", "welder"};
constexpr TraitName RECRUIT_SKILLS[] = {CalmUnderFire, RangeWashout, RangeStar, Ox, Runner, EarForDrones, LightSleeper, SteadyHands, Hunter, Scrounger, NightOwl, SharpEar, IronStomach, DroneKid};
constexpr TraitName RECRUIT_FLAWS[] = {Jumpy, Talker, GlassJaw, Hothead, HeavySmoker, Superstitious, GunShy, TunnelVision, BadKnees, Homesick};
constexpr int HAS_FLAW = 50, IS_LOCAL = 40, IS_WOMAN = 25;         // percent
constexpr int FOLLOWER = 5, BORN_LEADER = 30;       // the leadership somebody arrives with is between these
constexpr int OLD_ENOUGH = 18, OLDEST = 50;         // years
constexpr std::size_t MOST_TRAITS = 3;

/** People go by their first names here, so nobody new has that of somebody who is with us, as long as there are others. */
std::vector<std::string_view> firstNamesLeft(std::span<const std::string_view> all, std::span<const Person> known) {
    std::vector<std::string_view> left;
    std::ranges::copy_if(all, std::back_inserter(left), [&](std::string_view name) {
        return std::ranges::none_of(known, [&](const Person& other) { return isWithUs(other) && std::string_view(other.name).substr(0, other.name.find(' ')) == name; });
    });
    return left.empty() ? std::vector(all.begin(), all.end()) : left;
}

Person personFrom(const Written& written) {
    Person person;
    person.key = written.key;
    person.name = written.name;
    person.trade = written.trade;
    person.age = written.age;
    person.home = written.home;
    person.isWoman = written.isWoman;
    person.speciality = written.speciality;
    person.traits = written.traits;
    return person;
}

} // namespace

Person stranger(std::uint32_t& rng, std::span<const Person> known) {
    const auto isTaken = [&](const std::string& name) {
        return std::ranges::find(TAKEN, name) != std::end(TAKEN) || std::ranges::any_of(known, [&](const Person& other) { return other.name == name; });
    };
    Person person;
    person.isWoman = happens(rng, IS_WOMAN);
    const std::vector<std::string_view> firstNames = person.isWoman ? firstNamesLeft(WOMEN, known) : firstNamesLeft(MEN, known);
    do {
        person.name = pick(rng, firstNames); // one after the other: in a single sum every compiler would throw the dice in its own order
        (person.name += ' ') += pick(rng, SURNAMES);
    } while (isTaken(person.name));
    person.age = between(rng, OLD_ENOUGH, OLDEST);
    person.trade = pick(rng, TRADES);
    if (happens(rng, IS_LOCAL)) person.home = pick(rng, allPlaces());
    person.speciality = static_cast<Speciality>(between(rng, 0, static_cast<int>(COUNT_OF<Speciality>) - 1));
    person.traits.push_back(pick(rng, RECRUIT_SKILLS));
    if (happens(rng, HAS_FLAW)) person.traits.push_back(pick(rng, RECRUIT_FLAWS));
    person.leadership = between(rng, FOLLOWER, BORN_LEADER);
    return person;
}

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
    if (waiting.empty()) return stranger(rng, known);
    Person person = personFrom(*pick(rng, waiting));
    person.leadership = between(rng, FOLLOWER, BORN_LEADER);
    return person;
}

CommanderFault whyNoCommander(const CommanderPlan& plan) {
    if (plan.traits.empty()) return CommanderFault::NoTrait;
    if (plan.traits.size() > MOST_TRAITS) return CommanderFault::TooManyTraits;
    if (std::ranges::any_of(plan.traits, [](TraitName trait) { return flawWeight(trait) > 0; })) return CommanderFault::FlawAmongTraits;
    if (std::ranges::find(plan.traits, ForeignVolunteer) != plan.traits.end()) return CommanderFault::NotFromHere; // the sergeant was at the school north of Kyiv on the first morning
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
