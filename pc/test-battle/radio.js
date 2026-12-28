// What people say, out of pc/words/radio.json. It stands over the dock for a while.
/* global Client, RADIO */
Client.createRadio = ({ layer }) => {
    const STATIONS = { me: 'Klen', you: 'Dub' };
    const SHOWN_FOR = 7000; // ms
    let hiding = 0;

    const capital = word => word[0].toUpperCase() + word.slice(1);

    /** One of the lines for something that happens. `group` is battle or net. Lines that need a word which is not in `words` are left out. */
    function lineFor(group, event, words) {
        const known = { ...STATIONS, ...words };
        for (const [name, word] of Object.entries(words)) known[capital(name)] = capital(word);
        const lines = RADIO[group][event].lines.map(({ text }) => text.replace(/{(\w+)}/g, (whole, name) => known[name] || whole)).filter(text => !text.includes('{'));
        return lines[Math.floor(Math.random() * lines.length)];
    }

    function hush() {
        clearTimeout(hiding);
        layer.hidden = true;
    }

    function say(group, event, speaker = 'Radio', words = {}) {
        hush();
        layer.replaceChildren(Client.element('b', {}, speaker), ` ${lineFor(group, event, words)}`);
        layer.hidden = false;
        hiding = setTimeout(hush, SHOWN_FOR);
    }

    return { say, hush };
};
