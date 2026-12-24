// The campaign between battles: what the last one brought, the next mission, the army, and recruitment.
// The rules are in bf/core/campaign.js; this file shows them and saves after every change.
/* global Client, ARMY_LIMIT, KINDS, MISSIONS, PRICE, RANKS, atHeadquarters, canMarch, dismiss, isUnique, march, missionOf,
   newCampaign, offers, rankOf, recruit, repair, repairCost, settle, strengthOf, whyNoRecruit */
Client.createHeadquarters = ({ storage, thumbnail, audio, onMarch, onMenu, onCard }) => {
    const { element, byId } = Client;
    const STRENGTH_PIPS = 6;
    const SURE_FOR = 3000; // milliseconds in which a second tap counts as "yes, really"
    const dialog = byId('hq');
    const body = byId('hq-body');
    let campaign = storage.loadCampaign();

    const save = () => storage.saveCampaign(campaign);
    const nameOf = kind => KINDS[kind].info.name;
    const plural = (count, word) => `${count} ${word}${count === 1 ? '' : 's'}`;

    /** "BTR-82A, Russian motor rifle squad ×2" */
    function listKinds(kinds) {
        const counts = new Map();
        for (const kind of kinds) counts.set(kind, (counts.get(kind) || 0) + 1);
        return [...counts].map(([kind, count]) => nameOf(kind) + (count > 1 ? ` ×${count}` : '')).join(', ');
    }

    /** A button for something that cannot be undone: the first tap asks, the second does it. */
    function sureButton(label, question, action) {
        const button = element('button', { class: 'quiet', type: 'button' }, label);
        let isAsked = false;
        button.addEventListener('click', () => {
            if (isAsked) return action();
            isAsked = true;
            button.textContent = question;
            return setTimeout(() => {
                isAsked = false;
                button.textContent = label;
            }, SURE_FOR);
        });
        return button;
    }

    /** Carries out a change at headquarters, if the rules allow it, and shows the result. */
    function change(action) {
        const isDone = action();
        audio.play(isDone ? 'confirm' : 'denied');
        if (!isDone) return;
        save();
        render();
    }

    // ── The parts of the page ──

    function report() {
        const { report: last } = campaign;
        if (!last) return null;
        const { won, why, points, lost, destroyed, promoted, stage } = last;
        const outcome = won ? 'Won' : why === 'retreat' ? 'Withdrawn from' : 'Lost';
        // What a vehicle leaves behind is a gap for good; soldiers and drones can be recruited again.
        const gone = lost.filter(isUnique);
        const lines = [
            ['Earned', plural(points, 'point')],
            destroyed.length && ['Destroyed', listKinds(destroyed)],
            lost.length && ['Lost', listKinds(lost)],
            promoted.length && ['Promoted', promoted.map(({ k, rank }) => `${nameOf(k)} to ${RANKS[rank].n}`).join(', ')],
        ].filter(Boolean);
        return element(
            'section',
            { class: `report ${won ? 'won' : 'lost'}` },
            element('h2', {}, `${outcome}: ${MISSIONS[stage].n}`),
            element('dl', {}, lines.flatMap(([name, text]) => [element('dt', {}, name), element('dd', {}, text)])),
            gone.length > 0 && element('p', { class: 'sub' }, `${listKinds(gone)} cannot be replaced.`),
            !won && !campaign.over && element('p', { class: 'bad' }, 'Lose the next battle too and the campaign is over.')
        );
    }

    function goalLine({ goal, limit, holder }) {
        const [ours, theirs] = goal.win;
        if (!ours) return `Hold out until round ${limit} ends. ${plural(theirs, 'round')} with them alone at ${goal.n} loses the battle.`;
        const time = holder === 1 ? ` You have ${limit} rounds.` : '';
        const race = theirs ? ` They need ${theirs}.` : '';
        return `Hold ${goal.n} alone for ${plural(ours, 'round')}.${race}${time}`;
    }

    function mission() {
        const next = missionOf(campaign);
        const kinds = [...new Set(next.enemy)];
        return element(
            'section',
            {},
            element('h2', {}, `Battle ${campaign.stage + 1} of ${MISSIONS.length}: ${next.n}`),
            element('img', { class: 'field', src: Client.mapPicture(next.map), alt: '' }),
            element('p', {}, next.text),
            element('p', {}, element('b', {}, 'Goal: '), goalLine(next)),
            element('p', {}, element('b', {}, 'Reported enemy: '), listKinds(next.enemy)),
            element('div', { class: 'faces' }, kinds.map(face))
        );
    }

    const face = kind =>
        element(
            'button',
            { class: `face ${KINDS[kind].side}`, type: 'button', 'aria-label': `Card of ${nameOf(kind)}`, onclick: () => onCard(kind) },
            element('img', { src: thumbnail(kind), alt: '' })
        );

    const row = (kind, title, text, ...buttons) =>
        element('li', {}, face(kind), element('div', {}, element('b', {}, title), text), buttons);

    function armyRow(unit) {
        const { k, id, xp, men } = unit;
        const lit = Math.ceil(strengthOf(unit) * STRENGTH_PIPS - 0.01);
        const cost = repairCost(unit);
        const pips = Array.from({ length: STRENGTH_PIPS }, (_, i) => element('i', { class: i < lit ? 'on' : null }));
        const text = element(
            'span',
            {},
            RANKS[rankOf(xp)].n,
            KINDS[k].men ? ` · ${men} of ${KINDS[k].men} soldiers` : '',
            element('span', { class: 'hp UA' }, pips)
        );
        const buttons = [
            cost > 0 &&
                element(
                    'button',
                    { type: 'button', 'data-repair': id, disabled: cost > campaign.points, onclick: () => change(() => repair(campaign, id)) },
                    KINDS[k].men ? 'Refill' : 'Repair',
                    element('small', {}, plural(cost, 'point'))
                ),
            // Only a full army has to make room.
            campaign.army.length >= ARMY_LIMIT &&
                sureButton('Dismiss', 'Sure?', () => change(() => dismiss(campaign, id))),
        ];
        return row(k, nameOf(k), text, ...buttons);
    }

    function repairAll() {
        const damaged = campaign.army.filter(unit => repairCost(unit) > 0);
        const total = damaged.reduce((sum, unit) => sum + repairCost(unit), 0);
        if (damaged.length < 2) return null;
        const action = () => damaged.every(({ id }) => repair(campaign, id));
        return element(
            'button',
            { type: 'button', id: 'b-repair', disabled: total > campaign.points, onclick: () => change(action) },
            `Repair and refill all · ${plural(total, 'point')}`
        );
    }

    function army() {
        return element(
            'section',
            {},
            element('h2', {}, `Your army · ${campaign.army.length} of ${ARMY_LIMIT}`),
            element('ul', { class: 'roster' }, campaign.army.map(armyRow)),
            repairAll()
        );
    }

    function recruitRow(kind) {
        const { side, men, seats } = KINDS[kind];
        const reason = whyNoRecruit(campaign, kind);
        const facts = [
            side === 'RU' && 'Captured',
            isUnique(kind) ? 'Only one' : men ? plural(men, 'soldier') : 'Drone',
            seats && `seats ${seats}`,
        ];
        const button = element(
            'button',
            { type: 'button', class: 'go', 'data-recruit': kind, disabled: Boolean(reason), title: reason || null, onclick: () => change(() => recruit(campaign, kind)) },
            'Recruit',
            element('small', {}, plural(PRICE[kind], 'point'))
        );
        return row(kind, nameOf(kind), element('span', {}, facts.filter(Boolean).join(' · ')), button);
    }

    function recruitment() {
        return element(
            'section',
            {},
            element('h2', {}, 'Recruitment'),
            element('p', { class: 'sub' }, 'Soldiers and drones can always be replaced. Each vehicle comes only once: when it is destroyed, it is gone.'),
            element('ul', { class: 'roster' }, offers(campaign).map(recruitRow))
        );
    }

    function ending() {
        const text =
            campaign.over === 'won'
                ? `Their headquarters has fallen after ${plural(campaign.fights, 'battle')}. ${plural(campaign.army.length, 'unit')} came through it with you.`
                : 'Two defeats in a row were too many. The front has collapsed.';
        return element('section', {}, element('h2', {}, campaign.over === 'won' ? 'The campaign is won' : 'The campaign is lost'), element('p', {}, text));
    }

    function render() {
        const { points, over } = campaign;
        const start = over
            ? element('button', { class: 'go', id: 'b-march', type: 'button', onclick: startOver }, 'New campaign')
            : element('button', { class: 'go', id: 'b-march', type: 'button', disabled: !canMarch(campaign), onclick: goToBattle }, 'March to battle');
        const { scrollTop } = dialog;
        body.replaceChildren(
            ...[
                element('h1', { tabindex: -1, autofocus: true }, 'Headquarters'),
                report(),
                ...(over ? [ending()] : [mission(), army(), recruitment()]),
                element(
                    'div',
                    { class: 'pick' },
                    element('button', { type: 'button', id: 'b-hq-menu', onclick: leave }, 'Main menu'),
                    !over && sureButton('Start over', 'Delete this campaign?', startOver)
                ),
                element('footer', {}, !over && element('b', { id: 'points' }, plural(points, 'point')), start),
            ].filter(Boolean)
        );
        dialog.scrollTop = scrollTop;
    }

    // ── Coming and going ──

    function open() {
        if (!campaign) campaign = newCampaign();
        // A battle that was going on but whose save is gone or no longer fits the rules is fought again.
        campaign.fighting = null;
        save();
        render();
        if (!dialog.open) dialog.showModal();
        dialog.scrollTop = 0;
    }

    function startOver() {
        campaign = newCampaign();
        audio.play('confirm');
        open();
    }

    function leave() {
        dialog.close();
        onMenu();
    }

    function goToBattle() {
        const battle = march(campaign);
        if (!battle) return;
        save();
        dialog.close();
        onMarch(battle);
    }

    /** Brings the army home from a finished battle and shows what it brought. */
    function comeHome(battle) {
        if (campaign && settle(campaign, battle)) save();
        open();
    }

    // There is no battle behind this page, so it can only be left by its own buttons.
    dialog.addEventListener('cancel', event => event.preventDefault());

    return {
        open,
        comeHome,
        /** The battle that is being fought: true if it belongs to this campaign. */
        isFighting: battle => Boolean(campaign?.fighting) && battle?.seed === campaign.fighting,
        /** For the menu: null, or how far the campaign has come. */
        progress: () => campaign && { stage: campaign.stage, count: MISSIONS.length, over: campaign.over, atBase: atHeadquarters(campaign) },
    };
};
