// The campaign in a browser: a quick view on the PC rules, to click through a whole campaign. The real game is made in Unreal
// and shares nothing with this page but the rules and the words.
/* global Client */
(async () => {
    const { byId } = Client;
    const SAVED = 'kombat-war-campaign'; // the name under which the browser keeps it
    const BATTLE = 'kombat-war-battle'; // and the battle in which the player is
    const TOLD_FOR = 4000; // milliseconds that a short message stays

    let rules;
    try {
        rules = await window.openRules(window.RULES_WASM);
    } catch (error) {
        byId('loading').textContent = window.WORDS.campaign.page.cannotStart;
        Client.reportError(error);
        return;
    }
    const { ask } = rules;
    const teller = window.createTeller({ words: window.WORDS, book: ask('book') });
    const { say, words } = teller;
    const panels = window.createPanels({ teller, can: line => ask(`can ${line}`), whoGoes: line => ask(`whoGoes ${line}`), decide, launch, tell });
    const map = window.createMap({ teller, onChoose: choose });
    const sheets = window.createSheets({ teller, faultOf: line => ask(`fault ${line}`) });
    let picture = null;

    // ── Keeping it ──

    function storage(action) {
        try {
            return action(window.localStorage);
        } catch {
            return undefined; // a private window, or a page that may not keep anything
        }
    }
    function keep() {
        const text = ask('save');
        const isKept = storage(store => {
            store.setItem(SAVED, text);
            return true;
        });
        byId('unsaved').hidden = Boolean(isKept);
    }

    let battle = null; // the one that has begun: its order, and the lines with which it was played so far

    /** What has been played of the battle that waits. An older one that was never decided does not count. */
    function playedOf(order) {
        const kept = storage(store => JSON.parse(store.getItem(BATTLE)));
        if (battle?.order !== order) battle = kept?.order === order ? kept : { order, played: [] };
        return battle.played;
    }

    function keepBattle(line) {
        battle.played.push(line);
        storage(store => store.setItem(BATTLE, JSON.stringify(battle)));
    }

    // ── Showing it ──

    let hideMessage = 0;
    function tell(text) {
        const node = byId('message');
        node.textContent = text;
        node.hidden = false;
        clearTimeout(hideMessage);
        hideMessage = setTimeout(() => (node.hidden = true), TOLD_FOR);
    }

    function draw() {
        picture = ask('picture');
        teller.look(picture);
        byId('date').textContent = teller.dateText(picture.date);
        byId('weather').textContent = `${words.weather[picture.weather]}.${picture.isMuddy ? ` ${say('mud')}` : ''}`;
        byId('weatherMeans').textContent = words.weatherMeans[picture.weather];
        byId('forecast').textContent = say('tomorrow', { what: words.weather[picture.forecast].toLowerCase() });
        map.show(picture, panels.chosen());
        panels.show(picture);
        keep();
    }

    /** Draws everything, and opens the sheet that cannot wait. */
    function show() {
        draw();
        if (picture.isFighting) decideBattle();
        else if (picture.epilogue) sheets.showEnd(picture, start);
        else if (!picture.hasCommander && picture.people.some(({ whereabouts }) => whereabouts === 'ready')) sheets.showAppointment(picture, appoint);
    }

    /** Puts one of the panels in front. On a wide screen the map stays beside it. */
    function turnTo(name) {
        document.body.dataset.panel = name;
        for (const tab of document.querySelectorAll('#tabs button')) tab.setAttribute('aria-selected', String(tab.dataset.panel === name));
        window.scrollTo(0, 0);
    }

    function choose(place) {
        panels.choose(place);
        map.show(picture, place);
        byId('place').scrollIntoView({ block: 'nearest', behavior: Client.prefersCalm() ? 'auto' : 'smooth' });
    }

    // ── What the player does ──

    function decide(line) {
        const before = picture.news.length;
        const known = teller.toldByPrisoners();
        const why = ask(`do ${line}`);
        show();
        const news = picture.news.slice(before).map(teller.newsText);
        const told = teller.toldByPrisoners().filter(text => !known.includes(text));
        if (told.length) sheets.showTold([...news, ...told], sheets.close);
        else if (why || news.length) tell(why || news.join(' '));
        else if (line.startsWith('handOver')) tell(teller.told.handOver[picture.people.length % teller.told.handOver.length]);
    }

    function appoint(person, school) {
        sheets.close();
        decide(`appoint ${person} ${school}`);
    }

    function launch(line) {
        const why = ask(`do ${line}`);
        if (why) return tell(why);
        draw();
        return decideBattle();
    }

    /** A battle waits. It stays there until it has been decided, also when the page is closed in the middle of it. Once it has begun it has to be fought to its end. */
    function decideBattle(isRefused = false) {
        const sortie = ask('sortie');
        if (!sortie.canBeFought) return takeOutcome(ask('fight'), 'noBattleYet');
        return sheets.askHow(sortie, { isRefused, hasBegun: playedOf(ask('order')).length > 0 }, { onFight: () => fight(sortie), onPaper: () => takeOutcome(ask('fight'), 'wasOnPaper') });
    }

    async function fight({ operation }) {
        const name = teller.fill(words.operation[operation.kind].name, { place: teller.placeName(operation.target) });
        const { text, ...mission } = words.battle[operation.kind];
        const isTimed = operation.order === 'thenLeave';
        const order = ask('order');
        try {
            const result = await window.openBattle({ order, played: playedOf(order), onPlayed: keepBattle, words: words.battle, title: name, mission: { id: operation.kind, name, text: isTimed ? `${text} ${words.battle.heldLongEnough}` : text, ...mission } });
            const outcome = result && ask(`settle ${result}`);
            if (outcome) takeOutcome(outcome);
            else decideBattle();
        } catch (error) {
            Client.reportError(error);
            decideBattle(true);
        }
    }

    function takeOutcome(outcome, how) {
        const before = picture.news.length;
        picture = ask('picture');
        teller.look(picture);
        const news = picture.news.slice(before).map(teller.newsText);
        sheets.showOutcome(outcome, how, news, () => {
            sheets.close();
            turnTo('today');
            show();
        });
        return keep();
    }

    function endDay() {
        const attack = picture.operations.find(({ kind }) => kind === 'hold');
        if (attack) sheets.askBeforeNight(attack.target, sleep);
        else sleep();
    }

    function sleep() {
        const { phase } = picture;
        sheets.close();
        ask('endDay');
        panels.forgetPlans();
        turnTo('today');
        draw();
        const pages = [];
        if (picture.news.some(({ kind }) => kind === 'heardRival')) pages.push(next => sheets.showRival(picture.rival, next));
        if (picture.phase !== phase) pages.push(next => sheets.showPhase(picture, next));
        const turnPage = () => {
            sheets.close();
            if (pages.length) pages.shift()(turnPage);
            else show();
        };
        turnPage();
        const attack = picture.operations.find(({ kind }) => kind === 'hold');
        if (attack && !picture.epilogue) tell(say('attackToday', { place: teller.placeName(attack.target) }));
    }

    // ── The beginning ──

    const newSeed = () => Number(new URLSearchParams(window.location.search).get('seed')) || Math.floor(Math.random() * 2 ** 31);

    function start() {
        const saved = storage(store => store.getItem(SAVED));
        const canGoOn = Boolean(saved) && ask(`load ${saved}`) && !ask('picture').epilogue;
        sheets.showStart({
            canGoOn,
            onGoOn() {
                sheets.close();
                turnTo('today');
                show();
            },
            onBegin(line) {
                ask(`new ${newSeed()} ${line}`);
                panels.forgetPlans();
                turnTo('today');
                show();
                sheets.showArrival(line.startsWith('saved'), sheets.close);
            },
        });
    }

    document.title = say('title');
    for (const tab of document.querySelectorAll('#tabs button')) {
        tab.textContent = say(tab.dataset.panel);
        tab.addEventListener('click', () => turnTo(tab.dataset.panel));
    }
    byId('endDay').textContent = say('endDay');
    byId('endDay').addEventListener('click', endDay);
    byId('unsaved').textContent = say('notSaved');
    byId('onPaper').textContent = say('onPaper');
    start();
    window.TestCampaign = { ask, show }; // for smoke.py
})();
