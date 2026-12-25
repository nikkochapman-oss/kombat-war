// The menu: choice of side, map and size, new battle, short rules, sound. It is also the last page of a finished battle.
// Its text stands in battlefield.html.
/* global Client, GOAL_WIN, MAPS */
Client.createMenu = ({ settings, state, onStart, onCampaign, onRetreat, getProgress, onSettingsChanged }) => {
    const { byId, Phase } = Client;
    const TITLE = 'Kombat-War 3D battle';

    const dialog = byId('menu');
    const sideButtons = [...dialog.querySelectorAll('[data-side]')];
    const sizeButtons = [...dialog.querySelectorAll('[data-size]')];
    let isLeaving = false; // for headquarters, or for a battle that is still being set up
    const mapButtons = Object.values(MAPS).map(({ id, n }) =>
        Client.element(
            'button',
            { type: 'button', 'data-map': id, onclick: () => changeSettings({ map: id }) },
            Client.element('img', { src: Client.mapPicture(id), alt: '' }),
            n
        )
    );
    byId('maps').append(...mapButtons);
    const hasBattle = () => state.phase !== Phase.MENU;

    function showSettings() {
        for (const button of sideButtons)
            button.setAttribute('aria-pressed', button.dataset.side === settings.side);
        for (const button of mapButtons)
            button.setAttribute('aria-pressed', button.dataset.map === settings.map);
        for (const button of sizeButtons)
            button.setAttribute('aria-pressed', button.dataset.size === settings.size);
        byId('b-mute').textContent = `Sound: ${settings.mute ? 'off' : 'on'}`;
    }

    function showCampaign() {
        const progress = getProgress();
        const isRunning = progress && !progress.over;
        const battle = progress && Math.min(progress.stage + 1, progress.count);
        const place = progress?.atBase ? 'at headquarters' : 'in the field';
        byId('b-campaign').firstChild.data = isRunning ? 'Continue campaign' : 'Campaign';
        byId('campaign-note').textContent = isRunning
            ? `Battle ${battle} of ${progress.count}, ${place}`
            : 'Eight linked battles for Ukraine. Your army carries over, and what is destroyed stays destroyed.';
        // In the campaign's own battle there is nothing to continue, but there is a way out.
        const isInBattle = Boolean(state.battle?.plan) && hasBattle() && state.phase !== Phase.OVER;
        byId('b-campaign').hidden = isInBattle;
        byId('b-retreat').hidden = !isInBattle;
        byId('b-retreat').disabled = !state.takesOrders();
        askRetreat(false);
    }

    let isRetreatAsked = false;
    function askRetreat(isAsked) {
        isRetreatAsked = isAsked;
        byId('b-retreat').firstChild.data = isAsked ? 'Tap again to retreat' : 'Retreat';
    }

    function open({ title = TITLE, message = '' } = {}) {
        byId('menu-title').textContent = title;
        byId('menu-message').textContent = message;
        byId('menu-message').hidden = !message;
        byId('b-back').hidden = !hasBattle() || state.phase === Phase.OVER;
        showSettings();
        showCampaign();
        if (!dialog.open) dialog.showModal();
        dialog.scrollTop = 0;
    }

    function changeSettings(change) {
        Object.assign(settings, change);
        showSettings();
        onSettingsChanged();
    }

    for (const button of sideButtons) {
        button.addEventListener('click', () => changeSettings({ side: button.dataset.side }));
    }
    for (const button of sizeButtons) {
        button.addEventListener('click', () => changeSettings({ size: button.dataset.size }));
    }
    byId('b-mute').addEventListener('click', () => changeSettings({ mute: !settings.mute }));
    byId('b-back').addEventListener('click', () => dialog.close());
    /** Drawing another map takes a moment, so there may be no battle yet when the dialog closes. It must not come back then. */
    const leaveFor = action => () => {
        isLeaving = true;
        dialog.close();
        action();
    };
    byId('b-start').addEventListener('click', leaveFor(onStart));
    byId('b-campaign').addEventListener('click', leaveFor(onCampaign));
    byId('b-retreat').addEventListener('click', () => {
        if (!isRetreatAsked) return askRetreat(true);
        dialog.close();
        return onRetreat();
    });
    byId('menu-goal').textContent = GOAL_WIN;

    // Without a battle there is nothing behind the menu, so it stays. A browser may close a dialog for good on a
    // second press of Escape or Back, whatever `cancel` says; then it opens again.
    Client.closeOnBackdrop(dialog, hasBattle);
    dialog.addEventListener('cancel', event => {
        if (!hasBattle()) event.preventDefault();
    });
    dialog.addEventListener('close', () => {
        if (!hasBattle() && !isLeaving) open();
        isLeaving = false;
    });

    return { open };
};
