// Every struct names its fields once, in pass(). A Writer turns them into words and a Reader does the reverse, so what is
// saved and what is loaded cannot differ.
#include "Kombat/District/Save.h"

#include <charconv>
#include <type_traits>

#include "Internals.h"

namespace kombat::district {
namespace {

constexpr std::string_view VERSION = "kombat-district-4", ORDER_VERSION = "kombat-order-2", RESULT_VERSION = "kombat-result-1";
constexpr std::size_t MOST_ENTRIES = 100000;       // in one list. More than that is not a saved game

class Writer {
public:
    std::string text;

    bool word(std::string_view& value) {
        (text += value) += ' ';
        return true;
    }
    bool number(auto& value) {
        std::string digits = std::to_string(value);
        std::string_view view = digits;
        return word(view);
    }
    /** Text of any kind, behind its length. */
    bool letters(std::string& value) {
        std::size_t size = value.size();
        number(size);
        ((text += value) += ' ');
        return true;
    }
};

class Reader {
public:
    explicit Reader(std::string_view all) : rest(all) {}
    bool isDone() const { return rest.empty(); }

    bool word(std::string_view& value) {
        const std::size_t end = rest.find(' ');
        if (end == std::string_view::npos) return false;
        value = rest.substr(0, end);
        rest.remove_prefix(end + 1);
        return true;
    }
    bool number(auto& value) {
        std::string_view digits;
        if (!word(digits)) return false;
        const char* end = digits.data() + digits.size();
        const auto [stop, error] = std::from_chars(digits.data(), end, value);
        return error == std::errc() && stop == end;
    }
    bool letters(std::string& value) {
        std::size_t size = 0;
        if (!number(size) || size >= rest.size() || rest[size] != ' ') return false;
        value = rest.substr(0, size);
        rest.remove_prefix(size + 1);
        return true;
    }

private:
    std::string_view rest;
};

template <class Archive, class Value> requires std::is_integral_v<Value> bool pass(Archive& archive, Value& value) { return archive.number(value); }
template <class Archive> bool pass(Archive& archive, bool& value) {
    int digit = value;
    const bool isPassed = archive.number(digit);
    value = digit != 0;
    return isPassed;
}
template <class Archive> bool pass(Archive& archive, std::string& value) { return archive.letters(value); }

template <class Archive, class Enum> requires std::is_enum_v<Enum> bool pass(Archive& archive, Enum& value) {
    static_assert(COUNT_OF<Enum> > 0, "This enum has no words yet, see Ids.h");
    std::string_view word = keyOf(value);
    if (!archive.word(word)) return false;
    const std::optional<Enum> known = fromKey<Enum>(word);
    value = known.value_or(value);
    return known.has_value();
}

template <class Archive, class... Fields> bool all(Archive& archive, Fields&... fields);

template <class Archive, class Value> bool pass(Archive& archive, std::optional<Value>& value) {
    bool isThere = value.has_value();
    if (!pass(archive, isThere)) return false;
    if (!isThere) return true;
    if (!value) value.emplace();
    return pass(archive, *value);
}
template <class Archive, class Value> bool pass(Archive& archive, std::vector<Value>& values) {
    std::size_t size = values.size();
    if (!archive.number(size) || size > MOST_ENTRIES) return false;
    if constexpr (std::is_same_v<Archive, Reader>) values.clear();
    for (std::size_t i = 0; i < size; i++) {
        if constexpr (std::is_same_v<Archive, Reader>) values.emplace_back();
        if (!pass(archive, values[i])) return false;
    }
    return true;
}
template <class Archive, class Value, std::size_t SIZE> bool pass(Archive& archive, std::array<Value, SIZE>& values) {
    return std::ranges::all_of(values, [&](Value& value) { return pass(archive, value); });
}
/** Behind each value stands its word, so that new words may come in between. */
template <class Archive, class Enum, class Value> bool pass(Archive& archive, EnumArray<Enum, Value>& values) {
    std::size_t size = COUNT_OF<Enum>;
    if (!archive.number(size) || size > COUNT_OF<Enum>) return false;
    for (std::size_t i = 0; i < size; i++) {
        Enum key = static_cast<Enum>(i);
        if (!pass(archive, key) || !pass(archive, values[key])) return false;
    }
    return true;
}

// ── The fields of every struct ──

template <class Archive> bool pass(Archive& archive, Person& it) {
    return all(archive, it.id, it.key, it.name, it.trade, it.age, it.isWoman, it.home, it.speciality, it.practice, it.traits, it.grade, it.xp, it.leadership, it.morale, it.tiredness, it.whereabouts, it.since, it.backOn, it.lastSeen,
        it.team, it.joinedOn, it.fights, it.isFirst);
}
template <class Archive> bool pass(Archive& archive, Trust& it) { return all(archive, it.a, it.b, it.value); }
template <class Archive> bool pass(Archive& archive, Memento& it) { return all(archive, it.of, it.carriedBy); }
template <class Archive> bool pass(Archive& archive, Bond& it) { return all(archive, it.a, it.b, it.tie); }
template <class Archive> bool pass(Archive& archive, Team& it) { return all(archive, it.at, it.duty, it.scouts, it.hasActed, it.flownIn); }
template <class Archive> bool pass(Archive& archive, TeamRecord& it) { return all(archive, it.traits, it.nights, it.unseen, it.weary, it.broughtBack, it.dronesDown); }
template <class Archive> bool pass(Archive& archive, Garrison& it) { return all(archive, it.allies, it.dug, it.stood); }
template <class Archive> bool pass(Archive& archive, Report& it) { return all(archive, it.place, it.day, it.source, it.strength, it.works, it.hasVehicles, it.hasDrones, it.hasGuns); }
template <class Archive> bool pass(Archive& archive, Warning& it) { return all(archive, it.day, it.source, it.region, it.target, it.when, it.strength); }
template <class Archive> bool pass(Archive& archive, Tip& it) { return all(archive, it.place, it.day, it.source); }
template <class Archive> bool pass(Archive& archive, Operation& it) { return all(archive, it.kind, it.target, it.team, it.neighbour, it.sought, it.order, it.isLast); }
template <class Archive> bool pass(Archive& archive, Sortie& it) { return all(archive, it.operation, it.people, it.teams, it.from, it.isNight, it.vehicle, it.reporter, it.seed); }
template <class Archive> bool pass(Archive& archive, Request& it) { return all(archive, it.id, it.what, it.where, it.state, it.askedOn); }
template <class Archive> bool pass(Archive& archive, FireSupport& it) { return all(archive, it.guns, it.calls); }
template <class Archive> bool pass(Archive& archive, Vehicle& it) { return all(archive, it.id, it.kind, it.condition); }
template <class Archive> bool pass(Archive& archive, Captive& it) { return all(archive, it.id, it.rank, it.role, it.takenAt, it.takenOn, it.askedBy, it.seems, it.isDone); }
template <class Archive> bool pass(Archive& archive, Rival& it) { return all(archive, it.meetings, it.expects); }
template <class Archive> bool pass(Archive& archive, Fought& it) { return all(archive, it.day, it.kind, it.place, it.isWon, it.isNight, it.isWithdrawn, it.sent, it.dead, it.wounded, it.leftBehind, it.helped); }
template <class Archive> bool pass(Archive& archive, News& it) { return all(archive, it.kind, it.place, it.person, it.item, it.trait, it.request, it.count, it.together); }
template <class Archive> bool pass(Archive& archive, Picture& it) {
    return all(archive, it.day, it.phaseBegan, it.phase, it.weather, it.forecast, it.isMuddy, it.holders, it.garrisons, it.headquarters, it.people, it.trust, it.mementoes, it.teams, it.records, it.commander, it.school, it.commanders, it.grief,
        it.reports, it.warnings, it.tip, it.operations, it.last, it.sortie, it.hasFought, it.standing, it.requests, it.stores, it.fireSupport, it.vehicles, it.captives, it.exchangeValue, it.rival, it.reporterLeaves, it.stories, it.diary, it.news);
}
template <class Archive> bool pass(Archive& archive, Force& it) { return all(archive, it.soldiers, it.skill, it.vehicles, it.drones, it.hasGuns, it.dug); }
template <class Archive> bool pass(Archive& archive, Attack& it) { return all(archive, it.from, it.target, it.day, it.found, it.underway); }
template <class Archive> bool pass(Archive& archive, Secret& it) { return all(archive, it.person, it.trait); }
template <class Archive> bool pass(Archive& archive, LeftBehind& it) { return all(archive, it.person, it.isAlive); }
template <class Archive> bool pass(Archive& archive, Delivery& it) { return all(archive, it.request, it.day); }
template <class Archive> bool pass(Archive& archive, Truth& it) {
    return all(archive, it.rng, it.tomorrow, it.forces, it.disturbed, it.wary, it.attack, it.deafUntil, it.nextPlan, it.decisive, it.lastDay, it.officer, it.secrets, it.leftBehind, it.natures, it.deliveries, it.nid);
}
template <class Archive> bool pass(Archive& archive, Epilogue& it) {
    return all(archive, it.day, it.front, it.last, it.wereThere, it.held, it.won, it.lost, it.heart, it.opinion, it.knownFor, it.commander, it.commanders, it.firstPeople, it.dead, it.friends, it.mementoes, it.isWrittenUp);
}
template <class Archive> bool pass(Archive& archive, Campaign& it) { return all(archive, it.picture, it.truth, it.epilogue); }
template <class Archive> bool pass(Archive& archive, Sought& it) { return all(archive, it.id, it.name, it.isAlive); }
template <class Archive> bool pass(Archive& archive, BattleOrder& it) {
    return all(archive, it.kind, it.place, it.phase, it.isLast, it.order, it.seed, it.weather, it.isMuddy, it.isNight, it.people, it.school, it.bonds, it.teamTraits, it.stores, it.fireSupport, it.vehicle, it.allies, it.works, it.enemy, it.enemyWorks,
        it.neighbour, it.reporter, it.sought, it.isTargetThere, it.isExpected);
}
template <class Archive> bool pass(Archive& archive, Fared& it) { return all(archive, it.id, it.fate, it.isAlive, it.savedBy, it.isBroughtOut, it.usedAs, it.wasOverwhelmed, it.shown, it.earned, it.lost); }
template <class Archive> bool pass(Archive& archive, Prisoner& it) { return all(archive, it.rank, it.role, it.nature); }
template <class Archive> bool pass(Archive& archive, Incident& it) { return all(archive, it.by, it.to, it.isGood); }
template <class Archive> bool pass(Archive& archive, CallForHelp& it) { return all(archive, it.wasPossible, it.wasAnswered, it.wentWell); }
template <class Archive> bool pass(Archive& archive, BattleResult& it) {
    return all(archive, it.isWon, it.isWithdrawn, it.wasUnseen, it.done, it.people, it.incidents, it.soldiersLost, it.vehiclesLost, it.dronesLost, it.alliesLost, it.used, it.vehicleCondition, it.taken, it.prisoners, it.calls, it.isReporterHurt, it.target);
}

template <class Archive, class... Fields> bool all(Archive& archive, Fields&... fields) { return (pass(archive, fields) && ...); }

// ── Does it make sense? ──

/** Every id and every number that the rules use without asking leads somewhere. */
bool isSound(const Campaign& campaign) {
    const Picture& picture = campaign.picture;
    const Truth& truth = campaign.truth;
    const auto isPerson = [&](int id) { return id >= 1 && id <= static_cast<int>(picture.people.size()); };
    const auto isTeam = [](std::size_t team) { return team < TEAMS; };
    const auto isVehicle = [&](int id) { return std::ranges::find(picture.vehicles, id, &Vehicle::id) != picture.vehicles.end(); };
    for (std::size_t i = 0; i < picture.people.size(); i++) {
        const Person& person = picture.people[i];
        if (person.id != static_cast<int>(i) + 1 || (person.team && !isTeam(*person.team)) || person.xp < 0) return false;
    }
    if (!isPerson(picture.commander) || truth.natures.size() != picture.captives.size()) return false;
    if ((picture.holders[sourceOf(Holder::Us)] != Holder::Us && !campaign.epilogue) || picture.holders[sourceOf(Holder::Them)] != Holder::Them) return false;
    if (!std::ranges::all_of(truth.leftBehind, isPerson, &LeftBehind::person) || !std::ranges::all_of(truth.secrets, isPerson, &Secret::person)) return false;
    if (!std::ranges::all_of(picture.trust, [&](const Trust& pair) { return isPerson(pair.a) && isPerson(pair.b); })) return false;
    if (!std::ranges::all_of(picture.operations, [&](const Operation& operation) { return std::ranges::all_of(operation.sought, isPerson); })) return false;
    for (const Request& request : picture.requests) {
        const bool isListed = std::ranges::find(truth.deliveries, request.id, &Delivery::request) != truth.deliveries.end();
        if (isListed != (request.state == RequestState::OnItsWay) || (request.what == Capability::HoldGround) != request.where.has_value()) return false;
    }
    const bool isHeld = std::ranges::any_of(picture.operations, [](const Operation& operation) { return operation.kind == OperationKind::Hold; });
    const bool isUnderway = truth.attack && truth.attack->underway;
    if (picture.sortie) {
        const Sortie& sortie = *picture.sortie;
        if (sortie.people.empty() || sortie.teams.empty() || !std::ranges::all_of(sortie.people, isPerson) || !std::ranges::all_of(sortie.teams, isTeam) || (sortie.vehicle && !isVehicle(*sortie.vehicle))) return false;
        if ((sortie.operation.kind == OperationKind::Hold && !isUnderway) || (sortie.operation.isLast && !picture.last) || !std::ranges::all_of(sortie.operation.sought, isPerson)) return false;
    }
    return !isHeld || isUnderway || picture.hasFought || campaign.epilogue;
}

template <class Value> std::string written(std::string_view version, Value value) { // a copy: a Writer changes nothing, but shares its code with a Reader
    Writer writer;
    writer.word(version);
    pass(writer, value);
    return std::move(writer.text);
}

template <class Value> std::optional<Value> read(std::string_view wanted, std::string_view text) {
    Reader reader(text);
    std::string_view version;
    Value value;
    const bool isRead = reader.word(version) && version == wanted && pass(reader, value) && reader.isDone();
    return isRead ? std::optional(std::move(value)) : std::nullopt;
}

} // namespace

std::string save(const Campaign& campaign) { return written(VERSION, campaign); }
std::string save(const BattleOrder& order) { return written(ORDER_VERSION, order); }
std::string save(const BattleResult& result) { return written(RESULT_VERSION, result); }

std::optional<Campaign> load(std::string_view text) {
    std::optional<Campaign> campaign = read<Campaign>(VERSION, text);
    return campaign && isSound(*campaign) ? std::move(campaign) : std::nullopt;
}

std::optional<BattleOrder> loadOrder(std::string_view text) {
    std::optional<BattleOrder> order = read<BattleOrder>(ORDER_VERSION, text);
    return order && !order->people.empty() ? std::move(order) : std::nullopt;
}

std::optional<BattleResult> loadResult(std::string_view text) { return read<BattleResult>(RESULT_VERSION, text); }

} // namespace kombat::district
