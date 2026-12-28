// Lets a web page play the campaign by the C++ rules. Built with build.sh.
//
// The page writes a line of text into buffer(), calls run() with its length and reads the answer, JSON, from the address
// that run() returns; answer_length() tells how long it is. The commands are listed in command().
//
// Only the Picture goes out, and no number that the player must not see: those leave as words, see Telling.h. A battle is
// settled on paper by PaperBattle.cpp, as in the tests ("fight"), or it is fought somewhere else: "order" gives it away as text,
// and "settle" takes the text of its result, see Kombat/District/Save.h.
#include "../test-battle/Talk.h"
#include "../tests/PaperBattle.h"
#include "Kombat/District/Battles.h"
#include "Kombat/District/Climate.h"
#include "Kombat/District/Decisions.h"
#include "Kombat/District/Save.h"
#include "Kombat/District/Telling.h"
#include "Kombat/Kinds.h"
#include "Kombat/Traits.h"

using namespace kombat;
using namespace kombat::district;

namespace {

constexpr std::size_t BUFFER = 1 << 20;
char input[BUFFER];
std::string answer;
std::optional<Campaign> campaign;

// ── What never changes ──

template <class Enum> void writeKeys(Json& json, std::string_view name) {
    json.key(name).open('[');
    for (const std::string_view key : KEYS<Enum>) json.value(key);
    json.close(']');
}

void writeBook(Json& json) {
    json.open('{').key("places").open('{');
    for (const PlaceId id : allPlaces()) {
        const district::Place& place = placeOf(id);
        json.key(keyOf(id)).open('{').pair("name", place.name).pair("use", keyOf(place.use)).pair("region", keyOf(place.region)).key("roads").open('[');
        for (const PlaceId next : neighboursOf(id)) json.value(keyOf(next));
        json.close(']').close('}');
    }
    json.close('}').key("traits").open('{'); // names and tips of those that the battle has too. The others are in the words
    for (std::size_t i = 0; i < COUNT_OF<SoldierTrait>; i++) {
        const auto trait = static_cast<SoldierTrait>(i);
        json.key(keyOf(trait)).open('{').pair("name", detailsOf(trait).name).pair("tip", detailsOf(trait).tip).close('}');
    }
    json.close('}').key("flaws").open('{');
    for (std::size_t i = 0; i < COUNT_OF<TraitName>; i++) {
        const auto trait = static_cast<TraitName>(i);
        if (flawWeight(trait)) json.pair(keyOf(trait), flawWeight(trait));
    }
    json.close('}');
    writeKeys<Capability>(json, "capabilities");
    writeKeys<School>(json, "schools");
    writeKeys<Closeness>(json, "closeness");
    json.close('}');
}

// ── The picture ──

template <class Enum> void pairIf(Json& json, std::string_view name, const std::optional<Enum>& what) {
    if (what) json.pair(name, keyOf(*what));
}
void pairIf(Json& json, std::string_view name, const std::optional<int>& what) {
    if (what) json.pair(name, *what);
}
void pairIf(Json& json, std::string_view name, const std::optional<std::size_t>& what) {
    if (what) json.pair(name, *what);
}

template <class List, class Write> void writeList(Json& json, std::string_view name, const List& list, Write write) {
    json.key(name).open('[');
    for (const auto& entry : list) write(entry);
    json.close(']');
}

void writeDate(Json& json, std::string_view name, int day) {
    const Date date = dateOf(day);
    json.key(name).open('[').value(date.year).value(date.month).value(date.day).close(']');
}

void write(Json& json, const Picture& picture, const Person& person) {
    json.open('{').pair("id", person.id).pair("key", person.key).pair("name", person.name).pair("trade", person.trade).pair("age", yearsOf(person, picture.day)).pair("isWoman", person.isWoman);
    pairIf(json, "home", person.home);
    json.pair("speciality", keyOf(person.speciality)).pair("grade", keyOf(person.grade)).pair("whereabouts", keyOf(person.whereabouts)).pair("isWithUs", isWithUs(person));
    json.pair("mood", keyOf(moodOf(person))).pair("rest", keyOf(restOf(person))).pair("experience", keyOf(experienceOf(person))).pair("leading", keyOf(leadingOf(person)));
    json.pair("isYoung", isMouldable(person)).pair("wantsOut", wantsOut(person)).pair("refuses", refuses(person, OperationKind::Assault));
    pairIf(json, "team", person.team);
    pairIf(json, "lastSeen", person.lastSeen);
    writeDate(json, "since", person.since);
    writeList(json, "traits", person.traits, [&](TraitName trait) { json.value(keyOf(trait)); });
    json.key("ties").open('[');
    for (const Person& other : picture.people) {
        const Tie tie = other.id == person.id ? Tie::None : tieBetween(picture, person.id, other.id);
        if (tie != Tie::None && isWithUs(other)) json.open('{').pair("other", other.id).pair("tie", keyOf(tie)).close('}');
    }
    json.close(']');
    for (const Memento& memento : picture.mementoes) {
        if (memento.carriedBy == person.id) json.pair("carriesOf", memento.of);
    }
    json.close('}');
}

void write(Json& json, const Picture& picture, const Report& report) {
    json.open('{').pair("place", keyOf(report.place)).pair("source", keyOf(report.source)).pair("daysOld", picture.day - report.day).pair("age", keyOf(ageOf(report, picture.day)));
    json.pair("strength", keyOf(report.strength)).pair("works", keyOf(report.works)).pair("hasVehicles", report.hasVehicles).pair("hasDrones", report.hasDrones).pair("hasGuns", report.hasGuns).close('}');
}

void write(Json& json, const Picture& picture, const Warning& warning) {
    json.open('{').pair("source", keyOf(warning.source)).pair("daysOld", picture.day - warning.day).pair("region", keyOf(warning.region));
    pairIf(json, "target", warning.target);
    pairIf(json, "when", warning.when);
    pairIf(json, "strength", warning.strength);
    json.close('}');
}

void write(Json& json, const Operation& operation) {
    json.open('{').pair("kind", keyOf(operation.kind)).pair("target", keyOf(operation.target)).pair("order", keyOf(operation.order)).pair("isLast", operation.isLast).pair("isRisky", isRisky(operation.kind));
    pairIf(json, "team", operation.team);
    pairIf(json, "neighbour", operation.neighbour);
    writeList(json, "sought", operation.sought, [&](int id) { json.value(id); });
    json.close('}');
}

void write(Json& json, const News& news) {
    json.open('{').pair("kind", keyOf(news.kind)).pair("count", news.count);
    pairIf(json, "place", news.place);
    pairIf(json, "person", news.person);
    pairIf(json, "supply", news.item);
    pairIf(json, "trait", news.trait);
    pairIf(json, "request", news.request);
    pairIf(json, "together", news.together);
    json.close('}');
}

void write(Json& json, const Picture& picture, PlaceId id) {
    const Garrison& garrison = picture.garrisons[id];
    json.key(keyOf(id)).open('{').pair("holder", keyOf(picture.holders[id])).pair("isSupplied", isSupplied(picture.holders, id));
    if (picture.holders[id] == Holder::Us) json.pair("company", keyOf(companyAt(garrison))).pair("works", keyOf(worksOf(garrison.dug)));
    json.close('}');
}

void write(Json& json, const Epilogue& epilogue) {
    const auto places = [&](std::string_view name, const std::vector<PlaceId>& list) { writeList(json, name, list, [&](PlaceId id) { json.value(keyOf(id)); }); };
    json.open('{').pair("front", keyOf(epilogue.front)).key("last");
    write(json, epilogue.last);
    json.pair("wereThere", epilogue.wereThere);
    places("won", epilogue.won);
    places("lost", epilogue.lost);
    pairIf(json, "heart", epilogue.heart);
    json.pair("opinion", keyOf(epilogue.opinion)).pair("commander", epilogue.commander).pair("isFirstCommander", epilogue.commander == SERGEANT);
    writeList(json, "knownFor", epilogue.knownFor, [&](Fame fame) { json.value(keyOf(fame)); });
    writeList(json, "dead", epilogue.dead, [&](int id) { json.value(id); });
    writeList(json, "friends", epilogue.friends, [&](const Bond& bond) { json.open('[').value(bond.a).value(bond.b).close(']'); });
    writeList(json, "mementoes", epilogue.mementoes, [&](const Memento& memento) { json.open('[').value(memento.carriedBy).value(memento.of).close(']'); });
    json.pair("isWrittenUp", epilogue.isWrittenUp);
    json.close('}');
}

void write(Json& json, const Campaign& now) {
    const Picture& picture = now.picture;
    json.open('{');
    writeDate(json, "date", picture.day);
    json.pair("phase", keyOf(picture.phase)).pair("weather", keyOf(picture.weather)).pair("forecast", keyOf(picture.forecast)).pair("isMuddy", picture.isMuddy);
    json.pair("headquarters", keyOf(picture.headquarters)).pair("commander", picture.commander).pair("hasCommander", hasCommander(picture)).pair("school", keyOf(picture.school)).pair("isMourning", picture.grief > 0).pair("hasReporter", picture.reporterLeaves.has_value());
    json.pair("hasFought", picture.hasFought).pair("isFighting", picture.sortie.has_value()).pair("opinion", keyOf(opinionOf(picture.standing)));
    json.key("places").open('{');
    for (const PlaceId id : allPlaces()) write(json, picture, id);
    json.close('}');
    writeList(json, "people", picture.people, [&](const Person& person) { write(json, picture, person); });
    json.key("teams").open('[');
    for (std::size_t i = 0; i < TEAMS; i++) {
        const Team& team = picture.teams[i];
        json.open('{').pair("at", keyOf(team.at)).pair("duty", keyOf(team.duty)).pair("hasActed", team.hasActed).pair("leader", leaderOf(picture, i));
        pairIf(json, "scouts", team.scouts);
        writeList(json, "traits", picture.records[i].traits, [&](TeamTrait trait) { json.value(keyOf(trait)); });
        json.close('}');
    }
    json.close(']');
    writeList(json, "reports", picture.reports, [&](const Report& report) { write(json, picture, report); });
    writeList(json, "warnings", picture.warnings, [&](const Warning& warning) { write(json, picture, warning); });
    writeList(json, "operations", picture.operations, [&](const Operation& operation) { write(json, operation); });
    if (picture.last) write(json.key("last"), *picture.last);
    json.key("stores").open('{');
    for (std::size_t i = 0; i < COUNT_OF<Supply>; i++) json.pair(KEYS<Supply>[i], picture.stores.values[i]);
    json.close('}');
    if (picture.fireSupport) json.key("guns").open('{').pair("kind", keyOf(picture.fireSupport->guns)).pair("calls", picture.fireSupport->calls).close('}');
    writeList(json, "vehicles", picture.vehicles, [&](const Vehicle& vehicle) { json.open('{').pair("id", vehicle.id).pair("name", kindOf(vehicle.kind).name).pair("state", keyOf(stateOf(vehicle))).close('}'); });
    writeList(json, "requests", picture.requests, [&](const Request& request) {
        json.open('{').pair("what", keyOf(request.what)).pair("state", keyOf(request.state));
        pairIf(json, "where", request.where);
        json.close('}');
    });
    writeList(json, "captives", picture.captives, [&](const Captive& captive) {
        json.open('{').pair("id", captive.id).pair("rank", keyOf(captive.rank)).pair("role", keyOf(captive.role)).pair("takenAt", keyOf(captive.takenAt)).pair("isDone", captive.isDone);
        pairIf(json, "seems", captive.seems);
        json.close('}');
    });
    if (picture.tip) json.pair("tip", keyOf(picture.tip->place)).pair("tipFrom", keyOf(picture.tip->source)).pair("tipDaysOld", picture.day - picture.tip->day);
    json.key("rival").open('{').pair("meetings", picture.rival.meetings).pair("expects", keyOf(picture.rival.expects)).close('}');
    writeList(json, "news", picture.news, [&](const News& news) { write(json, news); });
    if (now.epilogue) write(json.key("epilogue"), *now.epilogue);
    json.close('}');
}

/** What the player learns when a battle is over. Whether somebody left behind is alive is not among it. */
void writeOutcome(Json& json, const Sortie& sortie, const BattleResult& result) {
    json.open('{').key("operation");
    write(json, sortie.operation);
    json.pair("sent", sortie.people.size()).pair("alliesLost", result.alliesLost);
    json.pair("isWon", result.isWon).pair("isWithdrawn", result.isWithdrawn).pair("target", keyOf(result.target)).pair("prisoners", result.prisoners.size());
    writeList(json, "people", result.people, [&](const Fared& fared) {
        json.open('{').pair("id", fared.id).pair("fate", keyOf(fared.fate));
        pairIf(json, "savedBy", fared.savedBy);
        json.close('}');
    });
    writeList(json, "taken", result.taken, [&](const Vehicle& vehicle) { json.value(kindOf(vehicle.kind).name); });
    json.close('}');
}

// ── What the page can say ──

std::optional<PlaceId> placeIn(Words& words) { return fromKey<PlaceId>(words.word()); }
std::size_t teamIn(Words& words) { return static_cast<std::size_t>(words.number()); }
/** A number, or a dash for none. */
std::optional<int> maybeNumberIn(Words& words) {
    const std::string_view word = words.word();
    return word == "-" || word.empty() ? std::nullopt : std::optional(std::atoi(std::string(word).c_str()));
}
std::optional<std::size_t> maybeTeamIn(Words& words) {
    const std::optional<int> number = maybeNumberIn(words);
    return number ? std::optional(static_cast<std::size_t>(*number)) : std::nullopt;
}
/** The words that are left, as numbers. */
std::vector<int> numbersIn(Words& words) {
    std::vector<int> numbers;
    while (!words.isEmpty()) numbers.push_back(words.number());
    return numbers;
}

decision::Launch launchFrom(Words& words) {
    decision::Launch launch{.operation = teamIn(words), .team = teamIn(words), .support = maybeTeamIn(words), .isNight = words.word() == "night", .vehicle = maybeNumberIn(words)};
    launch.reporter = fromKey<Closeness>(words.word());
    launch.staying = numbersIn(words);
    return launch;
}

std::optional<Decision> decisionFrom(Words& words) {
    const std::string_view what = words.word();
    if (what == "memorial") return decision::HoldMemorial{};
    if (what == "headquarters") {
        const std::optional<PlaceId> to = placeIn(words);
        return to ? std::optional<Decision>(decision::MoveHeadquarters{*to}) : std::nullopt;
    }
    if (what == "ask") {
        const std::optional<Capability> capability = fromKey<Capability>(words.word());
        return capability ? std::optional<Decision>(decision::Ask{*capability, placeIn(words)}) : std::nullopt;
    }
    if (what == "launch") return launchFrom(words);
    if (what == "march") {
        const std::size_t team = teamIn(words);
        const std::optional<PlaceId> to = placeIn(words);
        return to ? std::optional<Decision>(decision::March{team, *to}) : std::nullopt;
    }
    if (what == "duty") {
        const std::size_t team = teamIn(words);
        const std::optional<Duty> duty = fromKey<Duty>(words.word());
        return duty ? std::optional<Decision>(decision::SetDuty{team, *duty, placeIn(words)}) : std::nullopt;
    }
    const int id = words.number(); // of a person or a prisoner
    if (what == "assign") return decision::Assign{id, maybeTeamIn(words)};
    if (what == "promote") return decision::Promote{id};
    if (what == "welcome") return decision::Welcome{id};
    if (what == "turnAway") return decision::TurnAway{id};
    if (what == "leave") return decision::SendOnLeave{id};
    if (what == "letGo") return decision::LetGo{id};
    if (what == "question") return decision::Question{id, words.number()};
    if (what == "handOver") return decision::HandOver{id};
    if (what == "appoint") {
        const std::optional<School> school = fromKey<School>(words.word());
        return school ? std::optional<Decision>(decision::Appoint{id, *school}) : std::nullopt;
    }
    return std::nullopt;
}

/** What is best, then so many traits, those traits, and the flaws. */
std::optional<CommanderPlan> planFrom(Words& words) {
    const std::optional<School> school = fromKey<School>(words.word());
    if (!school) return std::nullopt;
    CommanderPlan plan{*school, {}, {}};
    for (int traits = words.number(); !words.isEmpty(); traits--) {
        const std::optional<TraitName> trait = fromKey<TraitName>(words.word());
        if (!trait) return std::nullopt;
        (traits > 0 ? plan.traits : plan.flaws).push_back(*trait);
    }
    return plan;
}

/** False if there is no battle to which this result could belong. */
void settleWith(Json& json, const BattleResult& result) {
    const std::optional<Sortie> sortie = campaign->picture.sortie;
    if (settle(*campaign, result)) writeOutcome(json, *sortie, result);
    else json.value(false);
}

void command(std::string_view line, Json& json) {
    Words words(line);
    const std::string_view what = words.word();
    if (what == "book") return writeBook(json);
    if (what == "fault") { // what is wrong with a commander
        const std::optional<CommanderPlan> plan = planFrom(words);
        json.value(keyOf(plan ? whyNoCommander(*plan) : CommanderFault::NoTrait));
        return;
    }
    if (what == "new") { // a number for the dice, whether the man who briefed us lived, and the commander
        const auto seed = static_cast<std::uint32_t>(words.number());
        const std::vector<Fared> firstMorning = {{.id = BRIEFER, .fate = words.word() == "saved" ? Fate::SeriousWound : Fate::Dead}};
        const std::optional<CommanderPlan> plan = planFrom(words);
        if (plan) campaign = newCampaign(seed, *plan, firstMorning);
        json.value(plan && campaign);
        return;
    }
    if (what == "load") {
        std::optional<Campaign> saved = load(line.substr(std::min(what.size() + 1, line.size())));
        const bool isLoaded = saved.has_value();
        if (isLoaded) campaign = std::move(saved);
        json.value(isLoaded);
        return;
    }
    if (!campaign) {
        json.value(false);
        return;
    }
    if (what == "save") {
        json.value(save(*campaign));
    } else if (what == "picture") {
        write(json, *campaign);
    } else if (what == "can" || what == "do") { // empty if it can be done, or was
        const std::optional<Decision> decision = decisionFrom(words);
        const Objection objection = decision ? whyNot(campaign->picture, *decision) : Objection::NoSuchThing;
        if (what == "do" && objection == Objection::None) decide(*campaign, *decision);
        json.value(describe(objection));
    } else if (what == "whoGoes") { // the line of a launch follows
        words.word();
        json.open('[');
        for (const int id : whoGoes(campaign->picture, launchFrom(words))) json.value(id);
        json.close(']');
    } else if (what == "fight") {
        const std::optional<BattleOrder> order = battleOrderOf(*campaign);
        if (!order) {
            json.value(false);
            return;
        }
        settleWith(json, fightOnPaper(*order));
    } else if (what == "sortie") { // the battle that waits to be decided
        if (!campaign->picture.sortie) {
            json.value(false);
            return;
        }
        const Operation& operation = campaign->picture.sortie->operation;
        json.open('{').key("operation");
        write(json, operation);
        json.pair("canBeFought", canBeFought(operation.kind)).close('}');
    } else if (what == "order") {
        const std::optional<BattleOrder> order = battleOrderOf(*campaign);
        json.value(order ? save(*order) : "");
    } else if (what == "settle") { // the text of the result follows
        const std::optional<BattleResult> result = loadResult(line.substr(std::min(what.size() + 1, line.size())));
        if (result) settleWith(json, *result);
        else json.value(false);
    } else if (what == "endDay") {
        json.value(endDay(*campaign));
    } else {
        json.value(false);
    }
}

} // namespace

#define EXPORT(name) __attribute__((export_name(#name)))
extern "C" {
EXPORT(buffer) char* buffer() { return input; }
EXPORT(run) const char* run(int length) {
    Json json;
    command({input, static_cast<std::size_t>(length)}, json);
    answer = std::move(json.text);
    return answer.data();
}
EXPORT(answer_length) int answer_length() { return static_cast<int>(answer.size()); }
}
