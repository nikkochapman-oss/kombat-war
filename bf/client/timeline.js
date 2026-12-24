// Everything that takes time during a battle: tweens, pauses and waiting for shells to land.
//
// reset() drops all of it at once. The promises of dropped work never settle, so an async function that belongs to
// an abandoned battle just stops where it is and is garbage collected. That is why the playback and turn code needs
// no "is this still my battle?" checks, as long as it only ever awaits promises made here.
/* global Client */
Client.createTimeline = ({ requestFrame }) => {
    const CALM_TWEEN_MS = 80;
    const tweens = [];
    const timers = new Set();
    let battleNumber = 0;

    /** Calls onStep(share 0..1, seconds since the last step) every frame until the time is up. */
    function tween(ms, onStep) {
        const length = Client.prefersCalm() ? Math.min(ms, CALM_TWEEN_MS) : ms;
        const start = performance.now();
        onStep(0, 0);
        requestFrame();
        return new Promise(done => tweens.push({ start, last: start, length, onStep, done }));
    }

    /** Moves all tweens on to this moment. Returns true while any are left. */
    function tick(now) {
        for (let i = tweens.length - 1; i >= 0; i--) {
            const item = tweens[i];
            const time = Math.max(item.last, now); // a frame's time stamp can lie just before the tween began
            const share = Math.min(1, (time - item.start) / item.length);
            item.onStep(share, (time - item.last) / 1000);
            item.last = time;
            if (share < 1) continue;
            tweens.splice(i, 1);
            item.done();
        }
        return tweens.length > 0;
    }

    function wait(ms) {
        return new Promise(done => {
            const timer = setTimeout(() => {
                timers.delete(timer);
                done();
            }, ms);
            timers.add(timer);
        });
    }

    /** Follows a promise made elsewhere (the effects), unless the battle is dropped in the meantime. */
    function follow(promise) {
        const mine = battleNumber;
        return new Promise((done, fail) => {
            promise.then(
                value => mine === battleNumber && done(value),
                error => mine === battleNumber && fail(error)
            );
        });
    }

    function reset() {
        battleNumber++;
        tweens.length = 0;
        timers.forEach(clearTimeout);
        timers.clear();
    }

    return { tween, tick, wait, follow, reset };
};
