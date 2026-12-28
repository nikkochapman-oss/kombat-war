# The panel of the chosen person

Agreed with the owner on 27 December 2026: different kinds of choices look different, so that a player knows each one without reading. The test battle in the browser has it (`pc/test-battle/panel.js`, `pictures.js` and `style.css`). The panel in Unreal is built the same way.

Every kind has a place, a shape and a picture of its own. Colour helps, but no kind is known by its colour alone.

| Kind | What is in it | Shape |
| --- | --- | --- |
| How he is | Standing, kneeling, lying | Three figures in one rounded frame beside his name. The present one is filled. No words on them |
| The weapon in his hands | Snap, burst, aimed, reload | One wide tile: an outline of the weapon with what is loaded, then the ways to fire as one joined strip, then the magazine with the number that are left |
| Fire on an area | Sector of fire, final line, suppress | Pieces of a map with a dashed edge. Each shows from above what it covers: a wedge, a line, a patch |
| The pouch | Grenades, launchers, shotgun, mortar, drones, jammer | Sunken squares in one tray, with a picture and the number left in the upper right corner |
| What only sometimes applies | Dig in, treat, carry, put down, hand over, call back, collection point, bring a drone back | Round labels with a small picture and a word. Hold fire is a switch among them |
| The radio | Call for fire, the orders to the allies | One dark set with a loudspeaker and an aerial. After "Guns" its keys are the batteries, and the question whether he means it is asked there too |

**The same everywhere**

- The price is a row of small marks along the lower edge, one for each action point. A plus sign behind it means that it takes more if he has more. Posture shows its price only in words.
- What he cannot do now is pale, and says why when it is touched. What does not apply is missing.
- One line under the panel tells the name, the price in words and what it is for: when the mouse points at something, or when a finger stays on it for half a second. Holding does not give the order.
- What is chosen is filled dark. An ally who waits for a call makes the key for "push" pulse.
- On a phone everything breaks into rows. Nothing in the panel is to be found only by sliding it sideways. While he chooses a place on the map, everything folds away except what he has chosen, the line that explains, the radio and "End turn". An arrow beside the name brings the rest back, and nothing is ordered by it.

**The pictures** are outlines in one weight of line (1.7 on a square of 24), round ends, no shading, no faces. The ground that something covers is a pale area in the colour of the line. They are our own, as paths in `pictures.js`, which can be used in Unreal as SVG files.
