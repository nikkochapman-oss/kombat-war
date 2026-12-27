#include "DistrictScene.h"
#include "Testing.h"

using namespace scene;
using enum PlaceId;
using enum OperationKind;

namespace {

struct Battle {
    OperationKind kind{};
    bool isNight = false;
};

/** He has watched us do this, and says so. */
Campaign afterMeeting(std::initializer_list<Battle> battles) {
    Campaign campaign = quietCampaign();
    campaign.picture.phaseBegan = campaign.picture.day;
    for (const auto& [kind, isNight] : battles) campaign.picture.diary.push_back({.day = campaign.picture.day, .kind = kind, .isNight = isNight});
    hearRival(campaign, false);
    return campaign;
}

bool isReadyFor(Campaign campaign, OperationKind kind, bool isNight = false) {
    if (kind == Hold) attackNow(campaign, HirkaKrynytsia, RachyiBrid, 10);
    campaign.picture.operations = {{.kind = kind, .target = kind == Hold ? RachyiBrid : HirkaKrynytsia}};
    CHECK(decide(campaign, decision::Launch{.isNight = isNight}));
    return battleOrderOf(campaign)->isExpected;
}

} // namespace

TEST("he learns what we do most and is ready for it, and for nothing else") {
    const Campaign raider = afterMeeting({{Raid}, {Snatch}, {Assault}});
    CHECK(raider.picture.rival.expects == Habit::Raids && isReadyFor(raider, Raid) && isReadyFor(raider, KillOrCapture) && !isReadyFor(raider, Assault) && !isReadyFor(raider, Reconnaissance, true));
    const Campaign stormer = afterMeeting({{Assault}, {Assault}, {Hold}});
    CHECK(stormer.picture.rival.expects == Habit::Assaults && isReadyFor(stormer, Assault) && !isReadyFor(stormer, Hold));
    const Campaign holder = afterMeeting({{Hold}, {Hold}, {Reconnaissance}});
    CHECK(holder.picture.rival.expects == Habit::Stands && isReadyFor(holder, Hold) && !isReadyFor(holder, Raid));
}

TEST("whoever always comes at night is expected at night, whatever he comes for, and not by day") {
    const Campaign campaign = afterMeeting({{Raid, true}, {Assault, true}, {Hold, true}});
    CHECK(campaign.picture.rival.expects == Habit::NightAttacks && isReadyFor(campaign, Raid, true) && isReadyFor(campaign, Assault, true) && !isReadyFor(campaign, Raid) && !isReadyFor(campaign, Hold, true));
}

TEST("whoever does something else each time cannot be read, and he speaks to us only once in a phase") {
    Campaign campaign = afterMeeting({{Raid}, {Assault}, {Reconnaissance}});
    CHECK(campaign.picture.rival.meetings == 1 && campaign.picture.rival.expects == Habit::None && isInNews(campaign, NewsKind::HeardRival) && !isReadyFor(campaign, Raid));
    campaign.picture.diary.push_back({.day = campaign.picture.day, .kind = Raid});
    hearRival(campaign, true);
    CHECK(campaign.picture.rival.meetings == 1 && campaign.picture.rival.expects == Habit::None);
    CHECK(afterMeeting({{Raid}, {Raid}}).picture.rival.meetings == 0);
}

TEST("what we did in the last phase of the war no longer helps him") {
    Campaign campaign = quietCampaign();
    for (int i = 0; i < 5; i++) campaign.picture.diary.push_back({.day = campaign.picture.day - 100, .kind = Assault});
    campaign.picture.phaseBegan = campaign.picture.day;
    for (int i = 0; i < 3; i++) campaign.picture.diary.push_back({.day = campaign.picture.day, .kind = Raid});
    hearRival(campaign, false);
    CHECK(campaign.picture.rival.expects == Habit::Raids);
}
