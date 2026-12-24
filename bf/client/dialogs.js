// Behaviour that every dialog of the page shares.
/* global Client */

/**
 * Closes a dialog with a tap beside it. The press itself has to start there: the click that ends the long press which
 * opened the sheet, or a drag that began inside, must not close it.
 */
Client.closeOnBackdrop = (dialog, mayClose = () => true) => {
    let startedOutside = false;
    dialog.addEventListener('pointerdown', event => (startedOutside = event.target === dialog));
    dialog.addEventListener('click', event => {
        if (startedOutside && event.target === dialog && mayClose()) dialog.close();
        startedOutside = false;
    });
};
