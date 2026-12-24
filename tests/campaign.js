// Difficulty check: the computer plays whole campaigns for both sides.  node tests/campaign.js [campaigns = 20] [first battle = 1]
// With a later first battle the army starts with the points it would have earned by then.
// The computer throws units away more freely than a careful player, so these numbers are a lower bound.
const { rules, playOut } = require('./core/load');
const { MISSIONS, PRICE, KINDS, newCampaign, march, settle, offers, recruit, repair, repairCost, isUnique } = rules;
const count = +process.argv[2] || 20, start = (+process.argv[3] || 1) - 1, table = MISSIONS.map(() => ({ fought: 0, won: 0, rounds: 0, army: 0, points: 0, lost: 0 })), ends = { won: 0, lost: 0 };

/** Repairs first, then the dearest vehicle, then squads and drones in turn. */
function spend(campaign) {
    for (const unit of [...campaign.army].sort((a, b) => PRICE[b.k] - PRICE[a.k])) if (repairCost(unit)) repair(campaign, unit.id);
    const have = kind => campaign.army.filter(unit => unit.k === kind).length;
    for (;;) {
        const choices = offers(campaign).sort((a, b) => (have(a) - have(b)) || PRICE[b] - PRICE[a]);
        const squads = campaign.army.filter(unit => KINDS[unit.k].inf).length, first = squads < 2 ? ['uaSquad'] : [];
        const saving = choices.find(isUnique);
        if (saving && !first.length && campaign.points < PRICE[saving] && campaign.points + 6 >= PRICE[saving]) return;
        if (![...first, ...choices].some(kind => recruit(campaign, kind))) return;
    }
}

for (let i = 1; i <= count; i++) {
    const campaign = newCampaign(i);
    campaign.stage = start; campaign.points += start * 11;
    while (!campaign.over) {
        spend(campaign);
        const row = table[campaign.stage], size = campaign.army.length;
        row.fought++; row.army += size; row.points += campaign.army.reduce((sum, unit) => sum + PRICE[unit.k], 0);
        const state = playOut(march(campaign));
        settle(campaign, state);
        row.won += state.over.winner === 0; row.rounds += state.turn; row.lost += campaign.report.lost.length;
    }
    ends[campaign.over]++;
}
MISSIONS.forEach(({ n, enemy }, i) => {
    const { fought, won, rounds, army, points, lost } = table[i], mean = sum => (sum / fought).toFixed(1);
    if (fought) console.log(`${i + 1}. ${n.padEnd(16)} won ${String(Math.round(won / fought * 100)).padStart(3)}% of ${fought}, ${mean(rounds)} rounds, army ${mean(army)} units worth ${mean(points)} against ${enemy.reduce((sum, kind) => sum + PRICE[kind], 0)}, ${mean(lost)} lost`);
});
console.log(`Campaigns: ${ends.won} won, ${ends.lost} lost`);
