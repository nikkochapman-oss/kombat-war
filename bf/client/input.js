// Fingers and mouse on the battlefield. One gesture runs at a time:
//   press   down, but not moved yet: a tap when it lifts, a long press if it stays
//   drag    one finger or the left button moves the map
//   turn    the right button turns the view
//   pinch   two fingers zoom, turn and move
//   spent   already answered by a long press: nothing more comes of it
// When one finger of a pinch lifts, the other carries on as a drag. It never ends in a tap.
/* global Client, mid */
Client.createInput = ({
    canvas,
    camera,
    onTouched,
    onTap,
    onLongPress,
    onHover,
    onHoverEnd,
    onViewSettled,
}) => {
    const TAP_SLACK = 9; // pixels a finger may wander and still tap
    const LONG_PRESS_MS = 430;
    const HOVER_EVERY_MS = 60;
    const WHEEL_SETTLED_MS = 150;
    const WHEEL_LINE = 16; // pixels; some browsers report wheel steps in lines
    const RIGHT_BUTTON = 2;

    const pointers = new Map(); // pointer id -> { x, y, type }
    let gesture = null;
    let longPressTimer = 0;
    let wheelTimer = 0;
    let lastHover = 0;

    function pinchShape() {
        const [a, b] = pointers.values();
        return {
            x: (a.x + b.x) / 2,
            y: (a.y + b.y) / 2,
            width: Math.max(20, Math.hypot(a.x - b.x, a.y - b.y)),
            angle: Math.atan2(b.y - a.y, b.x - a.x),
        };
    }

    // ── Starting ──

    function startPress(event) {
        gesture = { kind: 'press', x: event.clientX, y: event.clientY, button: event.button };
        if (event.pointerType === 'mouse') return;
        const { clientX, clientY } = event;
        longPressTimer = setTimeout(() => {
            if (gesture?.kind !== 'press') return;
            // The sheet that opens now swallows the coming pointerup, so this gesture must not wait for it.
            if (onLongPress(clientX, clientY)) gesture = { kind: 'spent' };
        }, LONG_PRESS_MS);
    }

    /** A first touch means that no other finger is down, whatever became of earlier ones. */
    function forgetLostPointers(event) {
        if (!event.isPrimary) return;
        for (const [id, pointer] of pointers) if (pointer.type === event.pointerType) pointers.delete(id);
    }

    function onDown(event) {
        onTouched();
        clearTimeout(longPressTimer);
        camera.stopGlide();
        forgetLostPointers(event);
        pointers.set(event.pointerId, { x: event.clientX, y: event.clientY, type: event.pointerType });
        try {
            canvas.setPointerCapture(event.pointerId);
        } catch {
            // The finger is gone again already. The gesture then simply ends with the next touch.
        }
        if (pointers.size === 1) startPress(event);
        else gesture = { kind: 'pinch', shape: pinchShape() };
    }

    // ── Moving ──

    function movePress(event) {
        if (Math.hypot(event.clientX - gesture.x, event.clientY - gesture.y) <= TAP_SLACK) return;
        clearTimeout(longPressTimer);
        onHoverEnd();
        // Start from where the finger came down, so that the ground stays under it.
        gesture = { kind: gesture.button === RIGHT_BUTTON ? 'turn' : 'drag', x: gesture.x, y: gesture.y };
        moveDrag(event);
    }

    function moveDrag(event) {
        if (gesture.kind === 'turn') {
            camera.pose.yaw += (event.clientX - gesture.x) * 0.006;
            camera.apply();
        } else {
            camera.drag(gesture.x, gesture.y, event.clientX, event.clientY);
        }
        gesture.x = event.clientX;
        gesture.y = event.clientY;
    }

    function movePinch() {
        const before = gesture.shape;
        const now = pinchShape();
        camera.pose.distance *= mid(before.width / now.width, 0.8, 1.25);
        camera.pose.yaw -= Client.turnBetween(before.angle, now.angle);
        camera.drag(before.x, before.y, now.x, now.y);
        camera.apply();
        gesture.shape = now;
    }

    function onMove(event) {
        const pointer = pointers.get(event.pointerId);
        if (!pointer) {
            if (event.pointerType === 'mouse') hover(event);
            return;
        }
        pointer.x = event.clientX;
        pointer.y = event.clientY;
        if (gesture?.kind === 'press') movePress(event);
        else if (gesture?.kind === 'drag' || gesture?.kind === 'turn') moveDrag(event);
        else if (gesture?.kind === 'pinch') movePinch();
    }

    function hover(event) {
        const now = performance.now();
        if (now - lastHover < HOVER_EVERY_MS) return;
        lastHover = now;
        onHover(event.clientX, event.clientY);
    }

    // ── Ending ──

    function onLift(event) {
        if (!pointers.delete(event.pointerId)) return;
        clearTimeout(longPressTimer);
        if (gesture?.kind === 'pinch') {
            // Start the zoom afresh with the fingers that are left, or carry on with the last one.
            if (pointers.size > 1) gesture.shape = pinchShape();
            else gesture = { kind: 'drag', ...pointers.values().next().value };
            return;
        }
        const ended = gesture;
        gesture = null;
        if (ended?.kind === 'press') {
            if (event.type === 'pointerup' && ended.button !== RIGHT_BUTTON)
                onTap(event.clientX, event.clientY);
        } else if (ended) {
            onViewSettled();
        }
    }

    /** When the page loses the finger or the mouse, for example to another app. */
    function letGo() {
        clearTimeout(longPressTimer);
        pointers.clear();
        gesture = null;
    }

    function onWheel(event) {
        event.preventDefault();
        onTouched();
        const pixels =
            event.deltaMode === WheelEvent.DOM_DELTA_LINE ? event.deltaY * WHEEL_LINE : event.deltaY;
        camera.zoomAt(event.clientX, event.clientY, Math.exp(mid(pixels, -120, 120) * 0.0016));
        clearTimeout(wheelTimer);
        wheelTimer = setTimeout(onViewSettled, WHEEL_SETTLED_MS);
    }

    canvas.addEventListener('pointerdown', onDown);
    canvas.addEventListener('pointermove', onMove);
    canvas.addEventListener('pointerup', onLift);
    canvas.addEventListener('pointercancel', onLift);
    canvas.addEventListener('pointerleave', onHoverEnd);
    canvas.addEventListener('wheel', onWheel, { passive: false });
    canvas.addEventListener('contextmenu', event => event.preventDefault());
    // A tap can make the dock grow, or open a sheet, right under the finger. The browser would then send the click
    // that follows every touch to whatever is there now. Taps are read from pointer events, so no click is needed.
    canvas.addEventListener('touchend', event => event.cancelable && event.preventDefault(), {
        passive: false,
    });
    window.addEventListener('blur', letGo);
};
