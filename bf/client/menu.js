// The menu: choice of side, new battle, short rules, sound. It is also the last page of a finished battle.
// Its text stands in battlefield.html.
/* global Client, GOAL_WIN */
Client.createMenu = ({ settings, state, onStart, onSettingsChanged }) => {
    const { byId, Phase } = Client;
    const TITLE = 'Kombat-War 3D battle';

    const dialog = byId('menu');
    const sideButtons = [...dialog.querySelectorAll('[data-side]')];
    const hasBattle = () => state.phase !== Phase.MENU;

    function showSettings() {
        for (const button of sideButtons)
            button.setAttribute('aria-pressed', button.dataset.side === settings.side);
        byId('b-mute').textContent = `Sound: ${settings.mute ? 'off' : 'on'}`;
    }

    function open({ title = TITLE, message = '' } = {}) {
        byId('menu-title').textContent = title;
        byId('menu-message').textContent = message;
        byId('menu-message').hidden = !message;
        byId('b-back').hidden = !hasBattle() || state.phase === Phase.OVER;
        showSettings();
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
    byId('b-mute').addEventListener('click', () => changeSettings({ mute: !settings.mute }));
    byId('b-back').addEventListener('click', () => dialog.close());
    byId('b-start').addEventListener('click', () => {
        onStart();
        dialog.close();
    });
    byId('menu-goal').textContent = GOAL_WIN;

    // Without a battle there is nothing behind the menu, so it stays. A browser may close a dialog for good on a
    // second press of Escape or Back, whatever `cancel` says; then it opens again.
    Client.closeOnBackdrop(dialog, hasBattle);
    dialog.addEventListener('cancel', event => {
        if (!hasBattle()) event.preventDefault();
    });
    dialog.addEventListener('close', () => {
        if (!hasBattle()) open();
    });

    return { open };
};
