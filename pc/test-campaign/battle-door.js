// Opens a battle of the campaign on the page of the test battle, and brings back what came of it. It needs no other part of
// this page, so that any layout can use it:
//
//   const result = await window.openBattle({ order, mission, words, title, played, onPlayed });
//
// `order` and the result are texts of the rules, see Kombat/District/Save.h. Whatever changes the battle comes
// as a line to onPlayed. The result is null if the battle was left before its end, and with those lines as `played` it goes on
// from there. A page that cannot open it throws. See ../test-battle/operation.js for the other side.
window.openBattle = ({ order, mission, words, title, played, onPlayed }) => {
    const OPENS_WITHIN = 60000; // milliseconds
    const frame = document.createElement('iframe');
    frame.title = title;
    frame.src = 'battle/index.html?operation';
    frame.allow = 'autoplay';
    frame.style.cssText = 'position:fixed;inset:0;z-index:100;width:100%;height:100%;border:0;background:#1b1d1a';
    return new Promise((resolve, reject) => {
        const finish = settle => {
            clearTimeout(patience);
            window.removeEventListener('message', listen);
            document.body.style.overflow = '';
            frame.remove();
            settle();
        };
        const patience = setTimeout(() => finish(() => reject(new Error('The battle page does not answer'))), OPENS_WITHIN);
        function listen({ source, data }) {
            if (source !== frame.contentWindow || !data) return;
            if (data.isReady) {
                clearTimeout(patience);
                source.postMessage({ order, mission, words, played }, '*');
            } else if ('line' in data) onPlayed(data.line);
            else if ('result' in data) finish(() => resolve(data.result));
        }
        window.addEventListener('message', listen);
        document.body.style.overflow = 'hidden';
        document.body.append(frame);
        frame.focus();
    });
};
