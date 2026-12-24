// The line of big text across the field: a new round, or who holds the bridge.
/* global Client */
Client.createBanner = ({ timeline }) => {
    const element = Client.byId('banner');
    const hide = () => element.classList.remove('on');

    async function show(text, ms) {
        element.textContent = text;
        element.classList.add('on');
        await timeline.wait(ms);
        hide();
    }

    return { show, hide };
};
