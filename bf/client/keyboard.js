// Keys for a PC: arrows or WASD move the map, Q and E turn it, 1 to 9 pick a weapon, Enter confirms, Escape goes back.
/* global Client */
Client.createKeyboard = ({ camera, onTouched, onWeaponNumber, onConfirm, onBack }) => {
    const TURN_STEP = 0.12; // radians
    const STEPS = {
        arrowleft: [-1, 0],
        arrowright: [1, 0],
        arrowup: [0, -1],
        arrowdown: [0, 1],
        a: [-1, 0],
        d: [1, 0],
        w: [0, -1],
        s: [0, 1],
    };

    function moveView(key) {
        const step = STEPS[key];
        if (step) {
            const metres = Math.max(12, camera.pose.distance * 0.06);
            camera.slide(step[0] * metres, step[1] * metres);
        } else {
            camera.pose.yaw += key === 'q' ? TURN_STEP : -TURN_STEP;
            camera.apply();
        }
    }

    window.addEventListener('keydown', event => {
        if (event.ctrlKey || event.metaKey || event.altKey || document.querySelector('dialog[open]')) return;
        const key = event.key.toLowerCase();
        onTouched();
        if (STEPS[key] || key === 'q' || key === 'e') moveView(key);
        else if (event.repeat) return;
        else if (key === 'escape') onBack();
        else if (/^[1-9]$/.test(key)) onWeaponNumber(Number(key));
        // Enter on a focused button already presses that button.
        else if (key === 'enter' && !event.target.closest?.('button')) onConfirm();
    });
};
