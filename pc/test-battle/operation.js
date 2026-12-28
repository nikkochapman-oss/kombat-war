// The door between this page and the campaign, which opens it in a frame. The order for the battle comes in through it, and
// what became of the battle goes out. See ../test-campaign/battle-door.js for the other side. Nothing here draws anything.
window.askForOperation = () => {
    if (window.parent === window || !new URLSearchParams(window.location.search).has('operation')) return Promise.resolve(null);
    const tell = message => window.parent.postMessage(message, '*');
    return new Promise(resolve => {
        window.addEventListener('message', ({ source, data }) => {
            if (source !== window.parent || !data?.order) return;
            const { order, mission, words } = data;
            const isHold = mission.id === 'hold';
            const news = ({ brokenOff, mayLeave, held }) => {
                if (brokenOff) return words.leaving;
                if (mayLeave) return isHold ? words.mayGo : words.getOut;
                return isHold && held ? words.theyAreOnIt.replace('{count}', held) : mission.task;
            };
            resolve({
                line: `operation ${order}`,
                mission: { ...mission, news, reasons: words.reasons, needsAllies: mission.id === 'assault' },
                words,
                /** Back to the campaign. Without a result the battle has not been decided, and can be fought again. */
                close: result => tell({ result: result || null }),
            });
        });
        tell({ isReady: true });
    });
};
