# PC version: art direction

Reference: the look of Jagged Alliance 3 (screenshots from Nicholas, December 2026). It is a guide to mood and quality. Every model, texture and icon must be our own or licensed, and the setting is the war in Ukraine.

## Picture

- **Camera** low and close by default, about 45 degrees, with free zoom and turning. A soldier should fill a tenth of the screen height; the phone's high view stays as the far end of the zoom.
- **Light** one warm, low sun, long soft shadows, haze in the distance, dust in the air. Later: overcast, dawn, snow.
- **Ground** blended textures with real grass, tyre and track marks, puddles, rubble, shell craters.
- **Cover is made of things**: wrecked cars, sheds, barrels, log piles, sandbags, concrete blocks, burnt-out vehicles. Each has a height and stops fire, as walls do in the rules today.
- **Ukrainian setting** sunflower and wheat fields, planted tree lines, village houses with tin roofs and painted fences, log-walled trenches, bus stops, power lines, autumn mud, anti-drone netting over roads, camouflage nets over positions.
- **Soldiers** full human models with animation for kneeling, leaning out of cover, prone, reloading, being hit. Enemies that are known but out of sight show as a pale outline.

## Panels

- Unit portraits with health and movement left, down the left edge.
- Weapon with ammunition at the lower left, actions along the bottom, "End turn" at the lower right.
- State over each enemy: healthy, wounded, no line of sight.
- Mouse and keyboard first, controller second.

## What carries over

`bf/core/` and `bf/data.js` hold every rule and number and contain no drawing code. `docs/RULES.md` describes them for a rewrite in another engine, and recorded orders replay exactly, which gives the port its tests. The PC version replaces `bf/client/`, the models, effects and sound.

New for the rules: small objects as cover (today only buildings, woods and trenches count), and standing, kneeling and lying soldiers.
