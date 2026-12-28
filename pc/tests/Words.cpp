#include "Words.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

using namespace kombat;

namespace record {
namespace {

constexpr double TOLERANCE = 1e-6;

std::string_view keyOfSize(BattleSize size) { return size == BattleSize::Full ? "full" : "skirmish"; }

std::string_view keyOfEnding(Ending ending) {
    switch (ending) {
        case Ending::Wiped: return "wiped";
        case Ending::Goal: return "goal";
        case Ending::Time: return "time";
        case Ending::Retreat: return "retreat";
        case Ending::Broken: return "broken";
        case Ending::Away: return "away";
    }
    return "";
}

std::string_view textOf(event::Note note) {
    switch (note) {
        case event::Note::WayBlocked: return "Way blocked";
        case event::Note::Contact: return "Contact!";
        case event::Note::Bounced: return "Bounced";
        case event::Note::Missed: return "Missed";
        case event::Note::Strayed: return "Strayed";
    }
    return "";
}

std::string_view textOf(Plate plate) {
    switch (plate) {
        case Plate::Front: return "front";
        case Plate::Side: return "side";
        case Plate::Rear: return "rear";
        case Plate::Roof: return "roof";
    }
    return "";
}

// ── The state ──

void addLines(const Unit& unit, Lines& lines) {
    const std::string id = std::to_string(unit.id);
    Words& words = lines["unit" + id];
    words.add(unit.side).add(unit.kind).add(Point(unit)).real(unit.face).real(unit.aim).real(unit.hp).real(unit.left);
    words.add(unit.main).add(unit.bonus).add(unit.moved).add(unit.loud).add(unit.acted).add(unit.kills).add(unit.drones).add(unit.pilot).add(unit.uid).add(unit.skill).add(unit.relief).add(unit.trait);
    for (const Weapon* weapon : weaponsOf(unit)) {
        if (weapon->ammo) words.add(std::string(keyOf(weapon->id)) + "=" + std::to_string(unit.ammo[weapon->id]));
        if (weapon->magazine) words.add(unit.loaded[weapon->id]).add(unit.ammo[weapon->id]);
    }
    words.add("riders");
    for (const Unit& rider : unit.riders) words.add(rider.id);
    lines["crew" + id].addAll(unit.crew);
    if (!unit.wounds.empty()) {
        Words& inside = lines["inside" + id].addAll(unit.seats);
        for (const Wound wound : unit.wounds) inside.add(static_cast<int>(wound));
        for (const bool isBroken : unit.faults) inside.add(isBroken);
        for (const bool isBare : unit.bare) inside.add(isBare);
    }
    if (!unit.snap || unit.reloading || unit.holdsFire) lines["alert" + id].add(unit.snap).add(unit.reloading).add(unit.holdsFire);
    if (isSoldier(unit)) lines["soldier" + id].add(unit.posture).real(unit.pressure).add(unit.isHurt).add(unit.carrying).add(unit.isAllied).add(unit.leads).add(unit.wild).add(unit.guidance.leader).real(unit.guidance.grip).add(unit.plates).add(unit.isJamming).add(unit.hasGivenUp).add(unit.hasBeenShotAt).add(unit.hasWaited).add(unit.hasLeftTracks).addAll(unit.traits).add("prisoners").addAll(unit.prisoners);
    if (unit.isParked || unit.isTaken) {
        lines["taken" + id].add(unit.isParked).add(unit.isIdentified);
        for (const Unit& rider : unit.riders) {
            addLines(rider, lines);
            lines["seat" + std::to_string(rider.id)].add(rider.seat);
        }
    }
    if (unit.sector) lines["sector" + id].add(unit.sector->weapon).real(unit.sector->face).real(unit.sector->reach).add(unit.sector->shots).add(unit.sector->isFinal);
    if (!unit.men.empty()) {
        Words& men = lines["men" + id].add(unit.shape);
        for (const Soldier& man : unit.men) men.add(Point(man)).real(man.hp);
    }
    for (const Unit& rider : unit.riders) addLines(rider, lines);
}

// ── Orders and events ──

struct OrderWriter {
    Words words;
    void operator()(const order::Setup&) { words.add("setup"); }
    void operator()(const order::Place& place) { words.add("place").add(place.unit).add(place.at); }
    void operator()(const order::Begin&) { words.add("begin"); }
    void operator()(const order::Move& move) { words.add("move").add(move.unit).add(move.to).add(move.shape); }
    void operator()(const order::Form& form) {
        words.add("form").add(form.unit).add(form.shape);
        if (form.face) words.real(*form.face);
        else words.add("-");
    }
    void operator()(const order::Board& board) { words.add("board").add(board.unit).add(board.carrier); }
    void operator()(const order::Unload& unload) { words.add("unload").add(unload.carrier).add(unload.at); }
    void operator()(const order::Launch& launch) { words.add("launch").add(launch.team); }
    void operator()(const order::Recall& recall) { words.add("recall").add(recall.drone); }
    void operator()(const order::Fire& fire) {
        words.add("fire").add(fire.unit).add(fire.weapon);
        if (const Point* at = std::get_if<Point>(&fire.target)) words.add("at").add(*at);
        else words.add(std::get<int>(fire.target));
        if (fire.mode != FireMode::Burst) words.add(fire.mode);
    }
    void operator()(const order::Sector& sector) { words.add("sector").add(sector.unit).add(sector.weapon).add(sector.at).add(sector.isFinal); }
    void operator()(const order::HoldFire& hold) { words.add("hold").add(hold.unit).add(hold.on); }
    void operator()(const order::Swap& swap) { words.add("swap").add(swap.unit).add(swap.from).add(swap.to); }
    void operator()(const order::Pose& pose) { words.add("pose").add(pose.unit).add(pose.posture); }
    void operator()(const order::Suppress& suppress) { words.add("suppress").add(suppress.unit).add(suppress.weapon).add(suppress.at); }
    void operator()(const order::Treat& treat) { words.add("treat").add(treat.unit).add(treat.casualty); }
    void operator()(const order::Lift& lift) { words.add("lift").add(lift.unit).add(lift.casualty); }
    void operator()(const order::SetDown& down) { words.add("setdown").add(down.unit); }
    void operator()(const order::Capture& capture) { words.add("capture").add(capture.unit).add(capture.prisoner); }
    void operator()(const order::PassOn& given) { words.add("passon").add(given.unit).add(given.prisoner).add(given.to); }
    void operator()(const order::LeaveBe& left) { words.add("leavebe").add(left.unit); }
    void operator()(const order::GetIn& in) { words.add("getin").add(in.unit).add(in.vehicle).add(in.job); }
    void operator()(const order::GetOut& out) { words.add("getout").add(out.vehicle).add(out.rider).add(out.at); }
    void operator()(const order::TellAllies& told) { words.add("tell").add(told.unit); }
    void operator()(const order::Establish& establish) { words.add("establish").add(establish.unit); }
    void operator()(const order::Dig& dig) { words.add("dig").add(dig.unit); }
    void operator()(const order::Reload& reload) { words.add("reload").add(reload.unit).add(reload.weapon); }
    void operator()(const order::HandOver& given) { words.add("handover").add(given.unit).add(given.to).add(given.weapon); }
    void operator()(const order::Jam& jam) { words.add("jam").add(jam.unit).add(jam.on); }
    void operator()(const order::CallFire& call) { words.add("callfire").add(call.unit).add(call.battery).add(call.isSmoke).add(call.at).add(call.isConfirmed); }
    void operator()(const order::CeaseFire& cease) { words.add("ceasefire").add(cease.unit); }
    void operator()(const order::CallBack& back) { words.add("callback").add(back.unit).add(back.soldier); }
    void operator()(const order::Call& call) { words.add("call").add(static_cast<int>(call.call.kind)).add(call.call.at); }
    void operator()(const order::End&) { words.add("end"); }
    void operator()(const order::Retreat&) { words.add("retreat"); }
};

struct EventWriter {
    Words words;
    void operator()(const event::Moved& moved) { words.add("move").add(moved.unit).addAll(moved.path); }
    void operator()(const event::Said& said) {
        words.add("say").add(textOf(said.note));
        if (said.unit) words.add(said.unit);
        else words.add(said.at);
    }
    void operator()(const event::Shot& shot) {
        words.add("shot").add(shot.unit).add(shot.kind).add(shot.weapon).add(shot.icon).add(shot.from).add(shot.at).add(shot.hit).add(shot.by);
        words.add(shot.atDrone).add(shot.quick).add(shot.arc).add(shot.suicide).add(shot.shotDown);
    }
    void operator()(const event::Smoke& smoke) { words.add("smoke").add(smoke.unit).add(smoke.from).add(smoke.at).real(smoke.r).add(smoke.arc); }
    void operator()(const event::Blast& blast) { words.add("blast").add(blast.at).real(blast.rings.lethal).real(blast.rings.severe).real(blast.rings.light).add(blast.air); }
    void operator()(const event::Hurt& hurt) { words.add("hurt").add(hurt.unit).add(static_cast<int>(hurt.amount)).add(hurt.at); }
    void operator()(const event::Down& down) { words.add("down").add(down.unit).add(down.man).add(down.name); }
    void operator()(const event::CrewHit& hit) { words.add("inside").add(hit.unit).add(hit.man).add(hit.name).add(hit.job).add(hit.isDead).add(hit.isSerious); }
    void operator()(const event::Broken& broken) { words.add("broken").add(broken.unit).add(broken.fault); }
    void operator()(const event::Exploded& exploded) { words.add("explode").add(exploded.unit).add(exploded.kind).add(exploded.at); }
    void operator()(const event::Abandoned& left) { words.add("abandon").add(left.unit).add(left.kind).add(left.side).add(left.at); }
    void operator()(const event::Swapped& swapped) { words.add("swap").add(swapped.unit); }
    void operator()(const event::Covering& covering) { words.add("sector").add(covering.unit); }
    void operator()(const event::Posed& posed) { words.add("pose").add(posed.unit); }
    void operator()(const event::Grazed& grazed) { words.add("graze").add(grazed.unit); }
    void operator()(const event::Suppressed& fire) { words.add("suppress").add(fire.unit).add(fire.weapon).add(fire.at); }
    void operator()(const event::Aid& aid) { words.add("aid").add(static_cast<int>(aid.kind)).add(aid.casualty).add(aid.by).add(aid.at).add(aid.name); }
    void operator()(const event::Established& point) { words.add("established").add(point.unit).add(point.at); }
    void operator()(const event::Overrun& point) { words.add("overrun").add(point.at); }
    void operator()(const event::Dead& dead) { words.add("dead").add(dead.unit).add(dead.kind).add(dead.side).add(dead.at).add(dead.adrift); }
    void operator()(const event::Crew& crew) { words.add("crew").add(crew.at).add(crew.side).add(crew.out.size()).addAll(crew.out).addAll(crew.lost); }
    void operator()(const event::Launched& launched) { words.add("launch").add(launched.drone).add(launched.team); }
    void operator()(const event::Recalled& recalled) { words.add("recall").add(recalled.drone).add(recalled.team); }
    void operator()(const event::Formed& formed) { words.add("form").add(formed.unit); }
    void operator()(const event::Boarded& boarded) { words.add("board").add(boarded.unit).add(boarded.carrier); }
    void operator()(const event::Unloaded& unloaded) { words.add("unload").add(unloaded.unit).add(unloaded.carrier).add(unloaded.at); }
    void operator()(const event::Bailed& bailed) { words.add("bail").add(bailed.unit).add(bailed.side).add(bailed.at).add(bailed.men); }
    void operator()(const event::Surrendered& squad) { words.add("surrender").add(squad.unit).add(squad.kind).add(squad.side).add(squad.at).add(squad.men); }
    void operator()(const event::Reacted& reacted) { words.add("react").add(reacted.unit).add(reacted.instinct); }
    void operator()(const event::OffTheLeash& wild) { words.add("offtheleash").add(wild.unit).add(wild.turns); }
    void operator()(const event::CalledBack& back) { words.add("calledback").add(back.unit).add(back.by).add(back.turns); }
    void operator()(const event::Dug& dug) { words.add("dug").add(dug.unit).add(dug.at).add(dug.isDone); }
    void operator()(const event::Collapsed& dugout) { words.add("collapsed").add(dugout.at); }
    void operator()(const event::Reloaded& reloaded) { words.add("reloaded").add(reloaded.unit).add(reloaded.weapon); }
    void operator()(const event::HandedOver& given) { words.add("handedover").add(given.unit).add(given.to).add(given.weapon); }
    void operator()(const event::Stopped& stopped) { words.add("stopped").add(stopped.unit); }
    void operator()(const event::Jamming& jamming) { words.add("jamming").add(jamming.unit).add(jamming.on); }
    void operator()(const event::FireCalled& call) { words.add("firecalled").add(call.unit).add(call.observer).add(call.battery).add(call.at).add(call.rounds); }
    void operator()(const event::DangerClose& danger) { words.add("dangerclose").add(danger.unit).add(danger.battery).add(danger.at).addAll(danger.inside); }
    void operator()(const event::Incoming& incoming) { words.add("incoming").add(incoming.battery).add(incoming.at); }
    void operator()(const event::GaveUp& prisoner) { words.add("giveup").add(prisoner.unit); }
    void operator()(const event::Captured& prisoner) { words.add("captured").add(prisoner.unit).add(prisoner.by); }
    void operator()(const event::PassedOn& prisoner) { words.add("passedon").add(prisoner.unit).add(prisoner.by).add(prisoner.to); }
    void operator()(const event::HandedIn& prisoner) { words.add("handedin").add(prisoner.unit).add(prisoner.by); }
    void operator()(const event::Fetched& prisoner) { words.add("fetched").add(prisoner.unit).add(prisoner.at); }
    void operator()(const event::GotIn& in) { words.add("gotin").add(in.unit).add(in.vehicle).add(in.job); }
    void operator()(const event::GotOut& out) { words.add("gotout").add(out.unit).add(out.vehicle).add(out.at); }
    void operator()(const event::AlliesTold& told) { words.add("told").add(told.unit); }
    void operator()(const event::HitAsWritten& hit) { words.add("written").add(hit.unit).add(hit.by).add(hit.from).add(hit.at); }
    void operator()(const event::Arrived& arrived) { words.add("arrive").addAll(arrived.units); }
    void operator()(const event::Round&) { words.add("round"); }
};

int intFrom(std::string_view word) { return std::atoi(std::string(word).c_str()); }
double realFrom(std::string_view word) { return std::strtod(std::string(word.substr(1)).c_str(), nullptr); }

} // namespace

// ── Words ──

Words& Words::add(int value) { return add(std::to_string(value)); }
Words& Words::add(std::size_t value) { return add(std::to_string(value)); }
Words& Words::add(std::uint32_t value) { return add(std::to_string(value)); }

Words& Words::add(std::string_view text) {
    std::string word(text.empty() ? "_" : text);
    std::ranges::replace(word, ' ', '_');
    words.push_back({std::move(word), std::nullopt});
    return *this;
}

Words& Words::real(double value) {
    std::ostringstream text;
    text.precision(17);
    text << '~' << value;
    words.push_back({text.str(), value});
    return *this;
}

std::string Words::text() const {
    std::string line;
    for (const Word& word : words) line += (line.empty() ? "" : " ") + word.text;
    return line;
}

bool Words::matches(std::string_view expected, int& inexact) const {
    const std::vector<std::string_view> others = split(expected);
    return std::ranges::equal(words, others, [&](const Word& word, std::string_view other) {
        if (!word.number) return word.text == other;
        if (!other.starts_with('~')) return false;
        const double off = std::abs(*word.number - realFrom(other));
        if (off > 0) inexact++;
        return off <= TOLERANCE;
    });
}

std::vector<std::string_view> split(std::string_view line) {
    std::vector<std::string_view> words;
    while (!line.empty()) {
        const std::size_t space = std::min(line.find(' '), line.size());
        if (space > 0) words.push_back(line.substr(0, space));
        line.remove_prefix(std::min(space + 1, line.size()));
    }
    return words;
}

// ── The state ──

void addLines(const Battle& battle, Lines& lines) {
    const Goal& goal = battle.goal;
    lines["battle"].add(battle.map->id).add(keyOfSize(battle.size)).add(battle.seed).add(battle.sides[0]).add(battle.sides[1]).add(goal.name).add(Point(goal)).real(goal.r).add(goal.win[0]).add(goal.win[1]).add(goal.limit).add(goal.holder);
    Words& round = lines["round"].add(battle.turn).add(battle.side).add(battle.at).add(battle.setup).add(battle.rng).add(battle.hold[0]).add(battle.hold[1]).add(battle.nid);
    if (battle.over) round.add(battle.over->winner).add(keyOfEnding(battle.over->why));
    else round.add("-");
    Words& order = lines["order"];
    for (const Entry& entry : battle.order) {
        order.add(entry.id).add(entry.side).add(entry.score);
        for (const Reason& reason : entry.why) order.add(describe(reason));
    }
    Words& smokes = lines["smokes"];
    for (const Smoke& smoke : battle.smokes) smokes.add(Point(smoke)).real(smoke.r).add(smoke.rounds);
    for (const Work& work : battle.works) lines["works"].add(work.kind).add(Point(work)).real(work.face).real(work.left);
    if (battle.conditions.weather != district::Weather::Clear || battle.conditions.isMuddy) lines["conditions"].add(battle.conditions.weather).add(battle.conditions.isMuddy);
    for (const Support& support : battle.support) lines["support"].add(support.battery).add(support.side).add(support.missions).add(support.busyUntil);
    for (const FireMission& mission : battle.missions) lines["missions"].add(mission.battery).add(mission.due).add(mission.salvos).add(mission.laying.at).add(mission.laying.off);
    Words& scars = lines["scars"];
    for (const Scar& scar : battle.scars) scars.add(Point(scar)).real(scar.r);
    Words& wrecks = lines["wrecks"];
    for (const Wreck& wreck : battle.wrecks) wrecks.add(wreck.kind).add(Point(wreck)).real(wreck.face);
    Words& fallen = lines["fallen"];
    for (const Fallen& dead : battle.fallen) fallen.add(dead.side).add(dead.kind).add(dead.name).add(dead.job);
    Words& escaped = lines["escaped"];
    for (const Escaped& crew : battle.escaped) escaped.add(crew.side).add(crew.uid).addAll(crew.crew).add(crew.trait);
    for (const Casualty& casualty : battle.casualties) {
        lines["casualty" + std::to_string(casualty.id)].add(casualty.name).add(Point(casualty)).add(static_cast<int>(casualty.severity)).add(casualty.rounds).add(casualty.isStable).add(casualty.isSafe).add(casualty.carrier);
    }
    for (const ServiceRecord& record : battle.service) {
        Words& words = lines["service" + std::to_string(record.uid)].add(record.shots).add(record.kills).add(record.killsNear).add(record.killsFar).add(record.droneKills).add(record.dronesDowned);
        words.add(record.roundsUnderFire).add(record.roundsPinned).add(record.answers).add(record.wounds).add(record.treated).add(record.firesCalled).add(record.broughtIn).real(record.metres);
    }
    for (const Shared& shared : battle.shared) lines["shared"].add(static_cast<int>(shared.what)).add(shared.by).add(shared.to);
    Words& units = lines["units"];
    for (const Unit& unit : battle.units) units.add(unit.id);
    for (const Unit& unit : battle.units) addLines(unit, lines);
}

void addLines(const Campaign& campaign, Lines& lines) {
    Words& head = lines["campaign"].add(keyOf(campaign.profile)).add(campaign.stage).add(campaign.fights).add(campaign.losses).add(campaign.points).add(campaign.nid).add(campaign.named).add(campaign.hunter).add(campaign.fighting);
    head.add(!campaign.over ? "-" : *campaign.over == CampaignResult::Won ? "won" : "lost");
    Words& army = lines["army"];
    for (const Member& member : campaign.army) army.add(member.id).add(member.kind).real(member.hp).add(member.xp).add(member.drones).add(member.trait).addAll(member.fitted).addAll(member.crew);
    Words& crews = lines["crews"];
    for (const SpareCrew& crew : campaign.crews) crews.add(crew.xp).add(crew.trait).addAll(crew.crew);
    Words& wall = lines["wall"];
    for (const Remembered& dead : campaign.wall) wall.add(dead.name).add(dead.job).add(dead.kind).add(dead.stage);
    lines["issued"].addAll(campaign.issued);
    lines["offers"].addAll(offers(campaign));
    if (!campaign.report) {
        lines["report"].add("-");
        return;
    }
    const Report& report = *campaign.report;
    Words& words = lines["report"].add(report.stage).add(report.won).add(keyOfEnding(report.why)).add(report.points);
    words.add(!report.hunter ? "-" : *report.hunter == HunterFate::Dead ? "dead" : "escaped");
    words.add("lost").addAll(report.lost).add("beaten").addAll(report.beaten).add("fallen").addAll(report.fallen).add("escaped").addAll(report.escaped).add("promoted");
    for (const Promotion& promotion : report.promoted) words.add(promotion.name).add(promotion.kind).add(promotion.skill);
}

Words wordsOf(const Order& order) {
    OrderWriter writer;
    std::visit(writer, order);
    return writer.words;
}

Words wordsOf(const Event& event) {
    EventWriter writer;
    std::visit(writer, event);
    return writer.words;
}

Words wordsOf(const Forecast& forecast, const Weapon& weapon) {
    Words words;
    words.add(describe(forecast.why, &weapon));
    if (forecast.p) words.real(*forecast.p);
    else words.add("-");
    words.real(forecast.men).real(forecast.dmg).add(forecast.shots);
    words.add(forecast.plate ? textOf(*forecast.plate) : "-");
    words.add(forecast.inView).add(forecast.shooters).add(forecast.spotter).add(forecast.corrector).add(forecast.guarded);
    for (const std::vector<Harm>* list : {&forecast.foes, &forecast.own}) {
        words.add(list->size());
        for (const Harm& harm : *list) words.add(harm.unit->id).real(harm.amount);
    }
    return words;
}

Order orderFrom(std::string_view line) {
    const std::vector<std::string_view> words = split(line);
    const std::string_view what = words[0];
    const int unit = words.size() > 1 ? intFrom(words[1]) : 0;
    const auto point = [&](std::size_t first) { return Point{realFrom(words[first]), realFrom(words[first + 1])}; };
    if (what == "setup") return order::Setup{};
    if (what == "begin") return order::Begin{};
    if (what == "place") return order::Place{unit, point(2)};
    if (what == "move") return order::Move{unit, point(2), fromKey<Shape>(words[4])};
    if (what == "form") return order::Form{unit, *fromKey<Shape>(words[2]), words[3] == "-" ? std::nullopt : std::optional(realFrom(words[3]))};
    if (what == "board") return order::Board{unit, intFrom(words[2])};
    if (what == "unload") return order::Unload{unit, point(2)};
    if (what == "launch") return order::Launch{unit};
    if (what == "recall") return order::Recall{unit};
    if (what == "retreat") return order::Retreat{};
    if (what == "end") return order::End{};
    order::Fire fire{unit, *fromKey<WeaponId>(words[2]), {}, {}};
    if (words[3] == "at") fire.target = point(4);
    else fire.target = intFrom(words[3]);
    return fire;
}

} // namespace record
