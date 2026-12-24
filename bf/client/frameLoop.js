// Decides when a frame is drawn. The loop has three gears:
//   busy     something moves: every display frame
//   ambient  nothing moves now, but something did a moment ago, or the player touched the game: a few frames a second,
//            for breathing soldiers, drifting smoke and the river
//   asleep   nothing has happened for a while: no timers and no frames at all, so a phone can rest
/* global Client */
Client.createFrameLoop = ({ draw, onTooSlow }) => {
    const AMBIENT_FPS = 12;
    const AMBIENT_FOR_MS = 20000;
    const LONGEST_STEP = 0.05; // seconds; after a pause things carry on instead of jumping

    // Below about 30 frames per second, averaged over this many busy frames, detail is dropped.
    const PACE_FRAMES = 45;
    const PACE_LIMIT_MS = 34;
    const PACE_IGNORE_MS = 400; // a hiccup or a paused tab says nothing about the phone

    let frame = 0;
    let timer = 0;
    let previous = 0;
    let wasBusy = false;
    let lastActivity = 0;
    let paceTotal = 0;
    let paceCount = 0;

    /** Something changed: draw it at the next chance. Cheap, so call it freely. */
    function request() {
        if (frame || document.hidden) return;
        clearTimeout(timer);
        timer = 0;
        frame = requestAnimationFrame(onFrame);
    }

    /** The player did something: keep the ambient life going for a while. Changes ask for their own frames. */
    function wake() {
        lastActivity = performance.now();
        if (!frame && !timer) request();
    }

    function onFrame(now) {
        frame = timer = 0;
        const elapsed = now - previous;
        previous = now;
        if (wasBusy) measurePace(elapsed);
        wasBusy = draw(now, Math.min(LONGEST_STEP, Math.max(0, elapsed) / 1000 || 0.016));
        if (wasBusy) {
            lastActivity = now;
            request();
        } else if (!frame && now - lastActivity < AMBIENT_FOR_MS) {
            timer = setTimeout(request, 1000 / AMBIENT_FPS);
        }
    }

    function measurePace(elapsed) {
        if (elapsed > PACE_IGNORE_MS) return;
        paceTotal += elapsed;
        if (++paceCount < PACE_FRAMES) return;
        const average = paceTotal / paceCount;
        paceTotal = paceCount = 0;
        if (average >= PACE_LIMIT_MS) onTooSlow();
    }

    document.addEventListener('visibilitychange', () => {
        if (!document.hidden) return wake();
        cancelAnimationFrame(frame);
        clearTimeout(timer);
        frame = timer = 0;
    });

    return { request, wake };
};
