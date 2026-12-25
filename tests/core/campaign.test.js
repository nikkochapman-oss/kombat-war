const test = require('node:test'), assert = require('node:assert/strict');
const { rules, copy, playOut } = require('./load');
const { MISSIONS, KINDS, PRICE, RECRUITS, ARMY_LIMIT, GROUND_NAME, G, kindAt, isUnique, newCampaign, offers, recruit, whyNoRecruit, repair, repairCost, dismiss, march, canMarch, settle, lineUp, doRetreat, replay, alive } = rules;

/** Fights the next battle on paper: `change` alters the field, then the given side wins. */
function fight(campaign, winner, change = () => {}) {
    const state = march(campaign);
    change(state, k => state.units.find(unit => unit.side === 0 && unit.k === k));
    state.over = { winner, why: 'time' };
    assert.ok(settle(campaign, state));
    return state;
}
const lose = (state, unit) => state.units.splice(state.units.indexOf(unit), 1);
const kindsOf = campaign => campaign.army.map(unit => unit.k);

test('a destroyed vehicle is gone for good, soldiers can be recruited again', () => {
    const campaign = newCampaign(1);
    fight(campaign, 0, (state, own) => { lose(state, own('t64')); lose(state, own('uaSquad')); lose(state, own('fpvTeam')); });
    assert.deepEqual(copy(campaign.report.lost).sort(), ['fpvTeam', 't64', 'uaSquad']);
    campaign.points = 100;
    assert.equal(recruit(campaign, 't64'), false); assert.equal(whyNoRecruit(campaign, 't64'), 'Not on offer');
    for (const kind of ['uaSquad', 'uaSquad', 'fpvTeam', 'fpvTeam']) assert.ok(recruit(campaign, kind), kind);
    campaign.stage = MISSIONS.length - 1;
    assert.ok(!offers(campaign).includes('t64'), 'not later either');
});

test('every vehicle on offer can be had once', () => {
    const campaign = newCampaign(1);
    campaign.stage = MISSIONS.length - 1; campaign.points = 1000;
    for (const { k } of RECRUITS.filter(({ k }) => isUnique(k) && !campaign.issued.includes(k))) {
        campaign.army.length = 0;
        assert.ok(recruit(campaign, k), k); assert.equal(recruit(campaign, k), false, k + ' twice');
    }
});

test('damage, losses and experience come home, also from inside a vehicle', () => {
    const campaign = newCampaign(1);
    fight(campaign, 0, (state, own) => {
        const squad = own('uaSquad'), carrier = own('mtlb');
        own('t64').hp = 40.4; own('t64').kills = 2; carrier.hp = 10;
        squad.men[0].hp = 0; squad.men[1].hp = 0;
        carrier.riders.push(squad); lose(state, squad);
    });
    const [tank, carrier, squad] = campaign.army;
    assert.equal(tank.hp, 40); assert.equal(tank.xp, 6); assert.equal(carrier.hp, 10); assert.equal(squad.crew.length, 4); assert.equal(squad.xp, 2);
    assert.deepEqual(copy(campaign.report.promoted), [{ n: 'Marko Hrytsenko', k: 't64', rank: 1 }]);
    const next = march(campaign), own = k => next.units.find(unit => unit.side === 0 && unit.k === k);
    assert.equal(own('t64').hp, 40); assert.equal(own('t64').skill, 1); assert.equal(alive(own('uaSquad')), 4);
});

test('repairs cost points and bring a unit back to full strength', () => {
    const campaign = newCampaign(1), [tank, , squad] = campaign.army;
    assert.equal(repairCost(tank), 0); assert.equal(repair(campaign, tank.id), false);
    tank.hp = 50; squad.crew.length = 3; campaign.points = 4;
    assert.equal(repairCost(tank), 3); assert.ok(repair(campaign, tank.id)); assert.equal(tank.hp, 100); assert.equal(campaign.points, 1);
    assert.ok(repair(campaign, squad.id)); assert.equal(squad.crew.length, 6); assert.equal(campaign.points, 0);
    tank.hp = 50; assert.equal(repair(campaign, tank.id), false); assert.equal(tank.hp, 50);
});

test('nothing can be bought without points, room, or during a battle', () => {
    const campaign = newCampaign(1);
    campaign.points = PRICE.uaSquad - 1; assert.equal(recruit(campaign, 'uaSquad'), false);
    campaign.points = 500; while (campaign.army.length < ARMY_LIMIT) assert.ok(recruit(campaign, 'fpvTeam'));
    assert.match(whyNoRecruit(campaign, 'fpvTeam'), /limit/);
    assert.ok(dismiss(campaign, campaign.army[4].id)); assert.ok(recruit(campaign, 'fpvTeam'));
    assert.equal(recruit(campaign, 'toString'), false);
    march(campaign);
    const before = JSON.stringify(campaign);
    assert.equal(recruit(campaign, 'fpvTeam'), false); assert.equal(repair(campaign, 1), false); assert.equal(dismiss(campaign, 1), false); assert.equal(march(campaign), null);
    assert.equal(JSON.stringify(campaign), before);
});

test('a battle is settled once only, and only the one being fought', () => {
    const campaign = newCampaign(1), other = march(newCampaign(2)), state = march(campaign);
    assert.equal(settle(campaign, state), false, 'not over yet');
    for (const battle of [other, state]) battle.over = { winner: 0, why: 'goal' };
    assert.equal(settle(campaign, other), false);
    assert.ok(settle(campaign, state)); const { points } = campaign;
    assert.equal(settle(campaign, state), false); assert.equal(campaign.points, points); assert.equal(campaign.stage, 1);
});

test('a lost battle is fought again; two in a row end the campaign', () => {
    const campaign = newCampaign(1);
    fight(campaign, 1); assert.equal(campaign.stage, 0); assert.equal(campaign.over, null);
    fight(campaign, 0); assert.equal(campaign.stage, 1); assert.equal(campaign.losses, 0);
    fight(campaign, 1); fight(campaign, 1); assert.equal(campaign.over, 'lost'); assert.equal(march(campaign), null);
});

test('winning all battles wins the campaign, and the rewards grow', () => {
    const campaign = newCampaign(1), earned = [];
    while (!campaign.over) { fight(campaign, 0); earned.push(campaign.report.points); }
    assert.equal(campaign.over, 'won'); assert.equal(earned.length, MISSIONS.length); assert.ok(earned.at(-1) > earned[0]);
});

test('an army that lost everything can still raise two squads', () => {
    const campaign = newCampaign(1);
    campaign.points = 0;
    fight(campaign, 1, state => { state.units = state.units.filter(unit => unit.side === 1); });
    assert.equal(canMarch(campaign), false);
    assert.ok(recruit(campaign, 'uaSquad') && recruit(campaign, 'uaSquad')); assert.ok(canMarch(campaign));
});

test('retreating saves the army but loses the battle', () => {
    const campaign = newCampaign(1), state = march(campaign);
    assert.ok(doRetreat(state)); assert.equal(doRetreat(state), null);
    assert.ok(settle(campaign, state)); assert.equal(campaign.army.length, 5); assert.equal(campaign.losses, 1); assert.equal(campaign.report.why, 'retreat');
    assert.equal(doRetreat(rules.newBattle('UA', 1)), null, 'there is none in a single battle');
});

test('any army finds room on dry open ground, and so does every enemy', () => {
    const armies = [...Object.keys(KINDS).map(kind => Array(ARMY_LIMIT).fill(kind)), ...MISSIONS.map(mission => mission.enemy)];
    for (const army of armies) {
        const places = lineUp(army);
        places.forEach(([kind, x, z], i) => {
            assert.ok(x % 5 === 2.5 && z % 5 === 2.5 && x > 10 && x < 990 && z < 1395, `${kind} at ${x}, ${z}`);
            if (!KINDS[kind].air) assert.ok([G.FIELD, G.ROAD].includes(kindAt(x, z)));
            for (const [, ox, oz] of places.slice(i + 1)) assert.ok(Math.hypot(ox - x, oz - z) >= 40);
        });
    }
});

test('every mission has a goal that can be reached and an end', () => {
    for (const { n, goal, limit, holder } of MISSIONS) {
        assert.ok(['FIELD', 'ROAD', 'BRIDGE', 'TRENCH', 'HOUSE', 'WOODS', 'MUD'].some(name => G[name] === kindAt(goal.x, goal.z)), n);
        assert.ok(limit > Math.max(...goal.win) + 5 && goal.win.some(Boolean), n);
        if (!goal.win[0]) assert.equal(holder, 0, n); if (!goal.win[1]) assert.equal(holder, 1, n);
    }
});

test('campaign battles replay exactly and run by their own goal', () => {
    const campaign = newCampaign(3), state = march(campaign), { seed, plan } = copy(state);
    playOut(state);
    assert.ok(state.turn <= plan.goal.limit + 1);
    assert.equal(JSON.stringify(replay('UA', seed, copy(state.orders), 'full', plan)), JSON.stringify(state));
});

test('a campaign survives being saved at any point', () => {
    const campaign = newCampaign(4), saved = copy(campaign);
    fight(campaign, 0); fight(saved, 0);
    assert.equal(JSON.stringify(saved), JSON.stringify(campaign));
});
