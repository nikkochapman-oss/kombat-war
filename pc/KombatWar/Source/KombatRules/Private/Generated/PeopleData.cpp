// Written by tools/export-rules.js from bf/data.js and bf/core/. Do not edit: change those and run it again.

#include "../Tables.h"

namespace kombat {
namespace {

constexpr Hero ALL_HEROES[] = {
    {.faction = Faction::UA, .kind = KindId::T64, .name = "Marko Hrytsenko", .trait = Trait::Eyes, .bio = "Drove a tram in Kharkiv. Talks to the tank and swears that it listens."},
    {.faction = Faction::UA, .kind = KindId::Mtlb, .name = "Petro Lysenko", .trait = Trait::Legs, .bio = "Mended tractors for thirty years. There is nothing on tracks that he cannot start."},
    {.faction = Faction::UA, .kind = KindId::Bradley, .name = "Iryna Koval", .trait = Trait::Calm, .bio = "Taught maths. Counts everyone in and counts everyone out."},
    {.faction = Faction::UA, .kind = KindId::Bohdana, .name = "Danylo Shevchuk", .trait = Trait::Aim, .bio = "Surveyed roads before the war. Still measures every distance twice."},
    {.faction = Faction::UA, .kind = KindId::Gepard, .name = "Oksana Bondar", .trait = Trait::Eyes, .bio = "Guided airliners in to land. Hears a drone before the radar does."},
    {.faction = Faction::UA, .kind = KindId::Stugna, .name = "Taras Melnyk", .trait = Trait::Aim, .bio = "Photographed weddings. Knows how to wait for the right moment."},
    {.faction = Faction::UA, .kind = KindId::UaSquad, .name = "Olena Savchuk", .trait = Trait::Calm, .bio = "Ran the village shop. The squad does what she says, and so did the customers."},
    {.faction = Faction::UA, .kind = KindId::FpvTeam, .name = "Nadia Kravets", .trait = Trait::Aim, .bio = "An electrician. Flies through windows that others would miss."},
    {.faction = Faction::UA, .kind = KindId::LelekaTeam, .name = "Yurii Tkachenko", .trait = Trait::Legs, .bio = "Used to watch birds. Now he flies one."},
    {.faction = Faction::RU, .kind = KindId::T90, .name = "Viktor Sorokin", .trait = Trait::Eyes, .bio = "Their best tank commander. When a fight turns against him he leaves, and he comes back for the next one."},
};

constexpr std::string_view UAFirst[] = {"Andrii", "Bohdan", "Vasyl", "Denys", "Yevhen", "Ivan", "Kyrylo", "Mykola", "Maksym", "Nazar", "Oleh", "Pavlo", "Roman", "Serhii", "Stepan", "Tymofii", "Artem", "Hryhorii", "Halyna", "Kateryna", "Larysa", "Mariia", "Sofiia", "Yuliia"};
constexpr std::string_view UALast[] = {"Boiko", "Vasylenko", "Havryliuk", "Didenko", "Yurchenko", "Zinchenko", "Karpenko", "Klymenko", "Kovalchuk", "Marchenko", "Moroz", "Oliinyk", "Panchenko", "Polishchuk", "Romaniuk", "Rudenko", "Sydorenko", "Shapoval", "Lytvyn", "Kushnir", "Hnatiuk", "Pavlenko", "Stetsenko", "Yarema"};
constexpr std::string_view RUFirst[] = {"Aleksei", "Anton", "Boris", "Vadim", "Gleb", "Dmitri", "Yegor", "Igor", "Kirill", "Leonid", "Maksim", "Nikita", "Oleg", "Pavel", "Ruslan", "Semyon", "Timur", "Fyodor", "Yakov", "Artyom"};
constexpr std::string_view RULast[] = {"Abramov", "Belov", "Vlasov", "Gusev", "Yermakov", "Zhukov", "Zaitsev", "Kiselyov", "Krylov", "Lapin", "Medvedkin", "Nosov", "Orlov", "Panin", "Rybakov", "Sobolev", "Titov", "Filatov", "Shubin", "Yashin"};
constexpr NameLists ALL_NAMES[] = {{UAFirst, UALast}, {RUFirst, RULast}};

} // namespace

const EnumArray<Trait, TraitText> TRAITS{{{
    {"Sharp eyes", "Acts sooner: +2 initiative."},
    {"Steady hands", "10% more likely to hit."},
    {"Fast mover", "Gets 15% further each turn."},
    {"Cool head", "Is never surprised."},
    {"Quick way out", "The whole crew gets out if the vehicle is destroyed."},
}}};

std::span<const Hero> heroes() { return ALL_HEROES; }
const NameLists& namesOf(Faction faction) { return ALL_NAMES[static_cast<std::size_t>(faction)]; }

} // namespace kombat
