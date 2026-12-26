// Repeats the battles that tools/record-battles.js has recorded, and compares everything after every order.
#include "Replay.h"

#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "Maps.h"
#include "Words.h"

using namespace kombat;

namespace record {
namespace {

/** One step of a record: what was done, and all the lines about what came of it. */
struct Step {
    int line = 0; // in the file
    std::string what;
    std::string why, sees;
    std::vector<std::string> log, events;
};

/** Thrown where C++ and JavaScript part. */
struct Difference : std::runtime_error {
    using std::runtime_error::runtime_error;
};

/** The part after the first word. */
std::string restOf(const std::string& line) { return line.substr(std::min(line.find(' ') + 1, line.size())); }

class Player {
public:
    Player(std::istream& record, bool asksCommander, Tally& counts) : file(record), usesCommander(asksCommander), tally(counts) {}

    void play() {
        begin(readStep());
        while (!upcoming.empty()) {
            const Step step = readStep();
            carryOut(step);
            tally.steps++;
        }
    }

private:
    // ── Reading ──

    Step readStep() {
        Step step;
        if (upcoming.empty()) readLine();
        step.line = lineNumber;
        step.what = upcoming;
        while (readLine() && !startsStep()) {
            const std::string rest = restOf(upcoming);
            if (upcoming.starts_with("log ")) step.log.push_back(rest);
            else if (upcoming.starts_with("event ")) step.events.push_back(rest);
            else if (upcoming.starts_with("why ")) step.why = rest;
            else if (upcoming.starts_with("sees ")) step.sees = rest;
            else if (upcoming.starts_with("- ")) expected.erase(rest);
            else expected[rest.substr(0, rest.find(' '))] = rest.find(' ') == std::string::npos ? "" : restOf(rest);
        }
        return step;
    }

    bool readLine() {
        lineNumber++;
        if (!std::getline(file, upcoming)) upcoming.clear();
        if (upcoming.ends_with('\r')) upcoming.pop_back(); // Git may have changed the ends of the lines on Windows
        return !upcoming.empty();
    }

    bool startsStep() const {
        const std::string first = upcoming.substr(0, upcoming.find(' '));
        return first == "ai" || first == "idle" || first == "do" || first == "no" || first == "hq";
    }

    // ── Comparing ──

    [[noreturn]] static void differ(const Step& step, const std::string& what, const std::string& wanted, const std::string& got) {
        throw Difference("line " + std::to_string(step.line) + " (" + step.what + "), " + what + "\n    JavaScript: " + wanted + "\n    C++:        " + got);
    }

    void compare(const Step& step, const std::string& what, const std::string& wanted, const Words& got) {
        tally.comparisons++;
        if (!got.matches(wanted, tally.inexact)) differ(step, what, wanted, got.text());
    }

    template <class List> void compareAll(const Step& step, const std::string& what, const std::vector<std::string>& wanted, const List& got) {
        if (wanted.size() != got.size()) differ(step, "number of " + what + "s", std::to_string(wanted.size()), std::to_string(got.size()));
        for (std::size_t i = 0; i < wanted.size(); i++) compare(step, what, wanted[i], wordsOf(got[i]));
    }

    void compareState(const Step& step) {
        Lines lines;
        if (campaign) addLines(*campaign, lines);
        if (battle) addLines(*battle, lines);
        for (const auto& [key, line] : expected) {
            const auto got = lines.find(key);
            if (got == lines.end()) differ(step, key, line, "nothing");
            compare(step, key, line, got->second);
        }
        for (const auto& [key, words] : lines) {
            if (!expected.contains(key)) differ(step, key, "nothing", words.text());
        }
    }

    // ── Carrying out ──

    void begin(const Step& step) {
        const std::vector<std::string_view> words = split(step.what);
        const auto numberAt = [&](std::size_t i) { return static_cast<std::uint32_t>(std::stoul(std::string(words[i]))); };
        if (words[0] == "campaign") {
            campaign = newCampaign(numberAt(1));
        } else {
            battle = newBattle(mapOf(*fromKey<MapId>(words[1])), *fromKey<Faction>(words[2]), numberAt(3), words[4] == "full" ? BattleSize::Full : BattleSize::Skirmish);
        }
        compareState(step);
    }

    void carryOut(const Step& step) {
        const std::string first = step.what.substr(0, step.what.find(' '));
        const std::size_t before = battle ? battle->orders.size() : 0;
        std::vector<Event> events;
        if (first == "hq") atHeadquarters(step);
        else if (first == "do" || first == "no") events = give(step, first == "do");
        else if (usesCommander) events = askCommander(step, first == "ai");
        else events = repeat(step);
        compareAll(step, "event", step.events, events);
        if (first != "hq") compareAll(step, "log", step.log, std::vector<Order>(battle->orders.begin() + static_cast<std::ptrdiff_t>(before), battle->orders.end()));
        compareState(step);
    }

    /** An order by hand. */
    std::vector<Event> give(const Step& step, bool isAllowed) {
        const Order order = orderFrom(restOf(step.what));
        if (!step.sees.empty()) comparePreview(step, std::get<order::Fire>(order));
        std::optional<Outcome> outcome = applyOrder(*battle, order);
        if (outcome.has_value() != isAllowed) differ(step, "answer", isAllowed ? "carried out" : "refused", outcome ? "carried out" : "refused");
        return outcome ? std::move(outcome->events) : std::vector<Event>{};
    }

    void comparePreview(const Step& step, const order::Fire& fire) {
        const Unit& unit = *findUnit(*battle, fire.unit);
        const Weapon& weapon = *weaponOf(kindOf(unit.kind), fire.weapon);
        const Point* at = std::get_if<Point>(&fire.target);
        const Target target = at ? Target(*at) : Target(*findUnit(*battle, std::get<int>(fire.target)));
        const Refusal noWeapon = whyNoWeapon(unit, weapon), why = noWeapon == Refusal::Allowed ? whyNoShot(*battle, unit, weapon, target) : noWeapon;
        compare(step, "why", step.why, Words().add(describe(why, &weapon)));
        compare(step, "forecast", step.sees, wordsOf(forecast(*battle, unit, weapon, target), weapon));
    }

    /** What the computer ordered in JavaScript. */
    std::vector<Event> repeat(const Step& step) {
        std::vector<Event> events;
        for (const std::string& line : step.log) {
            std::optional<Outcome> outcome = applyOrder(*battle, orderFrom(line));
            if (!outcome) differ(step, "answer to " + line, "carried out", "refused");
            events.insert(events.end(), std::make_move_iterator(outcome->events.begin()), std::make_move_iterator(outcome->events.end()));
        }
        return events;
    }

    /** What the computer orders in C++. */
    std::vector<Event> askCommander(const Step& step, bool hasOrder) {
        std::optional<Outcome> outcome = commander.step(*battle);
        tally.choices++;
        if (outcome.has_value() != hasOrder) differ(step, "the computer", hasOrder ? step.log[0] : "nothing to order", outcome ? wordsOf(battle->orders.back()).text() : "nothing to order");
        return outcome ? std::move(outcome->events) : std::vector<Event>{};
    }

    void atHeadquarters(const Step& step) {
        const std::vector<std::string_view> words = split(step.what);
        const std::string_view action = words[1];
        const auto id = [&] { return std::stoi(std::string(words[2])); };
        const auto wasDone = [&] {
            if (action == "recruit") return recruit(*campaign, *fromKey<KindId>(words[2]));
            if (action == "repair") return repair(*campaign, id());
            if (action == "dismiss") return dismiss(*campaign, id());
            if (action == "settle") return settle(*campaign, *std::exchange(battle, std::nullopt));
            battle = march(*campaign, mapOf(missionOf(*campaign).map));
            commander = {};
            return battle.has_value();
        }();
        if (wasDone != (words.back() == "1")) differ(step, "answer", std::string(words.back()), wasDone ? "1" : "0");
    }

    std::istream& file;
    bool usesCommander;
    Tally& tally;
    std::string upcoming;
    int lineNumber = 0;
    std::map<std::string, std::string> expected; // the state in JavaScript, line by line
    std::optional<Campaign> campaign;
    std::optional<Battle> battle;
    Commander commander;
};

} // namespace

std::string replayRecord(const std::filesystem::path& path, bool asksCommander, Tally& tally) {
    std::ifstream file(path);
    if (!file) return "cannot be read";
    try {
        Player(file, asksCommander, tally).play();
        return "";
    } catch (const std::exception& difference) {
        return difference.what();
    }
}

} // namespace record
