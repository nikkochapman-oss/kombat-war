// What people say, out of pc/words/radio.json. It stands over the dock for a while.
/* global Client, RADIO */
Client.createRadio = ({ layer }) => {
    const STATIONS = { me: 'Klen', you: 'Dub' };
    const SHOWN_FOR = 7000; // ms
    let hiding = 0;

    /** One of the lines for something that happens. `group` is battle or net. Lines that need more than the call signs are left out. */
    function lineFor(group, event) {
        const lines = RADIO[group][event].lines.map(({ text }) => text.replace(/{(me|you)}/g, (_, who) => STATIONS[who])).filter(text => !text.includes('{'));
        return lines[Math.floor(Math.random() * lines.length)];
    }

    function hush() {
        clearTimeout(hiding);
        layer.hidden = true;
    }

    function say(group, event, speaker = 'Radio') {
        hush();
        layer.replaceChildren(Client.element('b', {}, speaker), ` ${lineFor(group, event)}`);
        layer.hidden = false;
        hiding = setTimeout(hush, SHOWN_FOR);
    }

    return { say, hush };
};
