# Kombat-War Critic Report — December 2026

## Mission Alignment Check

The deck is now 36 unique cards (26 RU, 8 UA, 2 BOTH — Russia leads Ukraine 3.25 : 1), and the lay-friendly first sentence of each description is still the game's strongest teaching asset. But the "real photograph of the actual asset" promise is broken in three ways. (1) The **R-360 Neptune image in `assets-mobile.js` is not a photo at all: the base64 payload decodes to `<!DOCTYPE html…`**, i.e. a saved HTML error page labelled `image/jpeg`. (2) **Magura V5 has no image** and falls back to the generic navy placeholder. (3) Ten Ukrainian-side and later-added cards (Bayraktar TB2, HIMARS, Neptune, T-64BV, Patriot, Baba Yaga Vampire, Bohdana, FAB-500, Kh-101, Magura) have no file in `assets/`, so they only render from the 13 MB `assets-mobile.js`. Separately, several stats, specs and lore lines are factually wrong (listed below). Most of the Critical and High items from the October and November reports (Zircon/Kinzhal FP, Neptune and HIMARS ranges, Geran-2 lore, IRIS-T/F-16/Leopard cards, onboarding, split lore/detail text) are still unresolved in the code. The Updater's file scope appears to be the cause. UX and logic items never ship because they are "out of scope" (see PATCH_NOTES "Skipped Feedback"), so the Updater's scope needs widening for UX work to land.

---

## Sub-Agent Reviews

### WarHammer (Strategy Gamer)

**Verdict: Classic mode is a coin flip. Selector mode is solved by three cards.**

**Dominant cards (stat sums; each stat is 0–100).** Yasen-M 436, Zircon 435, Kinzhal 434, S-400 422, Su-34 414, Iskander-M 407. Zircon (fp 100, spd 100) and Kinzhal (fp 98, spd 100, rng 98) win four of five stats against nearly the whole deck, and only DEF (42) is a counter. Yasen-M (K-561 Kazan) is the strongest card overall (fp 94 / def 88 / spd 72 / rng 90 / tec 92) yet is only rank 11 ("Jack"). Rank and stats contradict each other. Kilo (sum 385, rank 11) equals HIMARS (sum 385, rank 12), and Kh-101 (sum 344) shares rank 12 with Iskander-M (407). In Classic mode this means rank is arbitrary. In Selector mode, whoever holds Yasen-M or S-400 simply picks a stat.

**DEFENSE is semantically broken.** S-400 def 94, S-350 def 85 and Pantsir def 88 outrank every tank (T-72B3M 80, T-90M 90) and Ka-52 (72). Yet the Pantsir lore itself says "dozens have been destroyed by Ukrainian drone strikes." A truck-mounted SAM is a soft target. DEF must mean one thing (armour/survivability), or the stat needs a definition shown to the player.

**Stat scales are inconsistent.** SPEED: FPV Fiber-Optic 120 km/h = 92, Geran-2 185 km/h = 55, Ka-52 300 km/h = 80, Su-34 1,900 km/h = 88, Magura 78 km/h = 70, Bohdana 80 km/h = 55, BTR-82A 80 km/h = 80, Kh-101 ~900 km/h = 58. RANGE: Orlan-10 (~120 km) = 75 but Tornado-S (120 km) = 88; Supercam claims 240 km = 80; Neptune 280 km = 88 versus HIMARS ATACMS 300 km = 85. Pick one formula (for example log-scaled real numbers) and apply it to every card so stats can be derived from the spec sheet.

**Classic mode is zero-skill.** It compares rank only, and the 72-card pool (36×2) has many equal-rank pairs, so ties and Wars trigger often, and each tie resolves to an unrelated rank. There is no decision to make. Selector mode is the only game with choices, and Classic is the default in the dropdown.

**Selector AI.** It still picks its top stat 65% / second 35% (`aiSelectStat`). Players can read it after a handful of rounds. The AI card is face-down while the player picks, which is good, but there is no information to play around. Show one randomly chosen stat of the AI card face-up before the player chooses.

**War rules.** War resolves by rank, even in Selector mode, so FPV Fiber-Optic (rank 5) beats a T-72B3M (rank 7) on a tie only by luck of rank. A player with fewer than 4 cards loses automatically on any tie (`resolveRound`, `handleResolveWar`). This is abrupt, unexplained, and can end a game from a tie in round 1 of the late game.

**Mechanic ideas.** A COST / MASS-PRODUCTION stat (Geran-2 ≈ US$35–50k vs. PAC-3 MSE ≈ US$4M) would add a real axis and teach the central economic lesson of the war.

---

### Casual Cleo (First-Time Mobile Player)

**Verdict: Pretty, and I learned some things, but I couldn't read the part that teaches.**

- **The card text is cut off.** Each card's `description` is the lay-friendly sentence followed by a technical sentence, and the card clamps it to 38px on my phone (about two lines). I only ever see half of the first sentence ("Russia's primary battlefield spy drone — it circles at altitude above Ukrainian positions, filming…"). The plain explanation is the whole point, and I can't see it unless I switch to the Dossier tab.
- **Words I don't know.** "FIREPOWER / DEFENSE / SPEED / RANGE / TECH LEVEL" are fine, but there is no hint what "TECH LEVEL" means, and the chip "// NATO: N/A" on photos of American systems (HIMARS, Patriot) is confusing. "NATO tier" in the Dossier is confusing too. Who is NATO to a Ukrainian-flag card?
- **I still have no instructions.** First screen: "PLAYER_COM_01", "COM_TARGET_RED", "INITIALIZE DECK", "DEPLOY ASSETS", "STAT-SELECTOR WAR (TOP TRUMPS)". Nothing says "higher number wins, winner takes both cards." I learned the rule from my RESERVES counter rising.
- **"COLLATERAL CLASH: WAR!" and "RESOLVE TIEBREAK"** are two different names for the same thing, and I didn't understand why my game suddenly asked for another button.
- **The game over screen** says "CAMPAIGN CONCLUDED" for a win and "COMMAND OVERRULED" for a loss, with the same glow styling for both. I had to read the small body text to know if I'd won.
- **Missing pictures.** The Magura V5 card shows a generic placeholder ship instead of a real boat, and the Neptune photo failed to load. When a picture is missing, the card looks unfinished.
- **What I loved:** flags and country bars; "Tactical Victory" glow; the Dossier's spec sheet with a citation box. After a game I knew what a Geran-2, a HIMARS and a Lancet are.

---

### Colonel Kovacs (Military Analyst)

**Verdict: Good sourcing instincts, but too many specifics are wrong or unverifiable for a game that teaches.**

I checked recent reporting. IRIS-T SLM: Ukraine received its 12th system on 20 Dec 2026 (third of 2026). Patriot/NASAMS deliveries are being delayed by Washington (Zelensky, 14 Dec). Jet-powered Gerans: HUR says Russia stopped producing Geran-3 and is building about 3,000 Geran-4/5 a month; roughly 1,400 jet-powered launches in early 2026 versus 180 in all of 2025; propeller Shaheds still outnumber jets overall. FP-5 Flamingo is confirmed in strikes on Kapustin Yar (Jan), Cheboksary (May), the Moscow region, and a claimed 2,185 km strike on Perm (16 Dec). Ukrainian interceptor drones (Sting etc.) are now a core air-defence layer (~1,500 FPV-class interceptors a day by January; claimed 68% success). The War Ministry codified 1,526 new models in 2026, 91% Ukrainian.

**Factual errors in lore (fix every one):**
1. **T-72B3M** — lore says "1960s Soviet design." The T-72 entered service in 1973. Use "1970s."
2. **T-64BV** — "the only Soviet-era main battle tank designed on Ukrainian soil" is false. The T-80UD and T-84 were also designed at Kharkiv. Say "the first." Weight "38 tons" is the T-64B; the T-64BV with Kontakt-1 is ~42 t.
3. **T-90M** — `nato: "Vladimir-M"` is not a NATO reporting name ("Vladimir" is an informal nickname for the T-90). Use "No NATO name (informal: 'Vladimir')." Also Nakidka is not standard on the T-90M and not generally seen in Ukraine, so remove it from the lore or mark it "reportedly".
4. **Zircon** — lore says it has been fired "from Black Sea warships since late 2024." First claimed use against Ukraine was February 2024 (Kyiv, Ukrainian military statements), and the documented launches were from land-based launchers, not warships. Fix both. FP still 100 (see Critical).
5. **Kh-101** — "Russia's most-fired long-range weapon of the entire war" is false. Shahed/Geran drones outnumber it by orders of magnitude, and S-300, Iskander and Kalibr also count. Also "range 2,500–3,500 km": 3,500+ is the Kh-102 (nuclear). Use ~2,500–2,800 km. The card was added with this claim in August and it was repeated in the patch notes.
6. **Bayraktar TB2** — lore says it "hovers" up to 27 hours; it is a fixed-wing aircraft that loiters. "Destroyed hundreds of Russian vehicles in the early weeks" is not supported by Oryx visual confirmation, and TB2 effectiveness collapsed once Russian air defence adapted by mid-2022. The claim that it damaged the *Vasily Bykov* on Snake Island is disputed; the well-documented TB2 hits were on Raptor patrol boats. The citation (an Oryx *loss* inventory) does not support the success claims.
7. **R-360 Neptune** — warhead is HE-fragmentation / semi-armour-piercing, not "HEAT." Range "280–400 km" is a mix of the baseline Neptune (~280–300 km) and the Long Neptune (~1,000 km). "Largest warship destroyed in combat since WWII" is disputed; ARA General Belgrano (1982) was larger. Say "the largest Russian warship lost since WWII." *(Still unfixed from the November report.)*
8. **HIMARS** — "GMLRS (92 km)" is wrong. Standard GMLRS is ~70–84 km and GMLRS-ER ~150 km. Fix `rockets` spec and the lore ("80–92 km"). *(Still unfixed.)*
9. **Magura V5** — type says "Autonomous." Magura V5 is remotely piloted (satellite/radio link), not autonomous. "Single-handedly forced the fleet out of Crimea" is overstated (missiles, ATACMS, Storm Shadow and Neptune played a role). The "USNI Proceedings … 'a Black Sea equaliser'" quote cannot be verified, so remove the quote unless it can be sourced.
10. **Baba Yaga Vampire** — "2.5 million documented combat missions … more than any other weapon platform" is implausible next to FPV drones and is not verified. Specs: "range up to 60 km" is not credible for a 30 kg heavy-lift hex (typical link-limited ~10–15 km). "Baba Yaga" is a generic nickname for heavy bomber drones, and Vampire is one model of it.
11. **Yasen-M Kazan** — the game is about assets *deployed in Ukraine*. Kazan's Kalibr strikes on Ukraine are not confirmed. Re-label as "Russian Navy strategic threat" or replace with a confirmed asset (for example Black Sea Fleet Buyan-M missile corvette or Admiral Makarov-class frigate).
12. **FAB-500 UMPK** — glide range of 60–70 km belongs to the larger UMPK-equipped bombs (FAB-1500). The FAB-500 UMPK is ~40–60 km.
13. **Supercam S350** — "range: 240 km" is not credible for a 4.5-hour, 120 km/h drone (datalink range is typically ~100–120 km); the card (rng 80) outranges Orlan-10 on that basis.
14. **FPV Fiber-Optic Drone** — specs list a PG-7VL warhead (≈2.6 kg) on a 1.8 kg drone; physically impossible. "Completely immune to electronic warfare" is overstated (immune to radio jamming only; cable snags, short range).
15. **FPV Ghoul (Upyr)** — 1.5 kg airframe carrying a PG-7VS grenade (~2.2 kg) is not credible. The identity of "Ghoul/Upyr" as one specific model is poorly documented. Verify or relabel as a generic "Russian FPV bomber".
16. **Pantsir-S1** — `weight: 30 tons` is wrong for the KamAZ-mounted version (~20 t); 30+ t is the MZKT/tracked variant.
17. **Tornado-S** — specs mix in Smerch data: "43.7 tons / MAZ-79111 8×8" do not match the KamAZ-based Tornado-S launcher.
18. **Su-34** — ceiling "17,000 m" is wrong; service ceiling is ~15,000 m.
19. **Iskander-M** — `weight: 3.8 tons` is the missile mass, not the launcher (~40 t). Label it "Missile weight."
20. **Citations** — many carry page numbers ("IISS Military Balance 2024 … p. 198") and report titles that cannot be verified. For a card whose point is credibility, only cite sources that exist.

**Balance.** Ukraine has 8 cards vs. Russia's 26 plus 2 shared. Total UA: TB2, HIMARS, Neptune, T-64BV, Patriot, Baba Yaga, Bohdana, Magura. Missing: **any Western armour or infantry vehicle** (Leopard 2, Bradley, M1 Abrams, Stryker), **any Western fighter** (F-16), **IRIS-T SLM / NASAMS** (the backbone of Ukraine's air defence), **Caesar / PzH 2000 / M777** artillery, **Storm Shadow / SCALP**, **FP-5 Flamingo** (confirmed in 2026 deep strikes), **interceptor drones (Sting)**, **ground robots (UGVs)**, and **Ukrainian FPVs**. On the Russian side the biggest gaps are the **jet-powered Geran-3/4/5** (the largest 2026 development), **Kh-59/Kh-69 and KAB-1500 glide bombs**, and **Molniya**. Russia also has no ship above submarine level, no Buyan-M, and nothing for Kalibr launched from surface ships, despite Kalibr being the most publicised naval weapon.

---

### UX Vera (Mobile UX Designer)

**Verdict: Strong visual identity. The information hierarchy is inverted, and the loading strategy is a risk.**

- **Hierarchy.** Card order is Title → country bar → photo → clipped description → stats. The educational lay explanation is the lowest-contrast, smallest, and most truncated item, and it is clamped to 38px (`styles.css` `.card-description` at the ≤600px breakpoint, ~line 1523) with `-webkit-line-clamp: 3` in the base rule (~line 745). At 12px that is ~2 lines. Fix: show a single plain-language sentence in a dedicated `lore` field (≤110 chars) unclamped, and keep the technical text for the Dossier.
- **Page weight.** `assets-mobile.js` is **13.1 MB**, loaded synchronously at `index.html:157` on every launch, and it contains 52 base64 images, so the first paint waits for all of it on a phone. The code comment says it is only for `file://` offline mode, but it is always included, and because `getCardImage` prefers `window.IMAGE_*` over the `assets/` files, the lazy-loaded files are never used where a base64 constant exists. Load it only on `file:` protocol, or remove it and ship real files in `assets/` (the service worker already caches them).
- **Corrupt asset.** `window.IMAGE_R_360_NEPTUNE` is an HTML document, so the `<img>` fails and the `onerror` falls back to the generic missile illustration. Replace it with a real photo.
- **Contrast.** `--color-text-dim: 220, 10%, 76%` on `rgba(0,0,0,.1)` over the panel is acceptable, but the 0.55–0.65rem labels (Glossary mini card type, `.card-stat-label` areas, terminal log at 0.63rem) are below 10.5px on 375px screens and fail the usual legibility floor.
- **Tap targets.** `.interactive-card .card-stat-row` in the ≤600px block has padding 2px 4px at 0.67rem font (~20px tall). In Selector mode, the only core interaction in the game is below the 44px guideline. Set `min-height: 44px`. *(Open since the October report.)*
- **State clarity.** "Tactical Victory" and "Neutralized By Red Force" render in the same style. The game over modal titles use identical `hud-glow-text` (a code comment in `checkGameOver` says "we could styled color here"). Colour and icon should separate win from loss.
- **Dead ends.** (1) A war with fewer than 4 cards instantly ends the game with only a log line explaining why. (2) The "RESOLVE TIEBREAK" button appears with no explanation of what will happen. (3) Game over offers only "RE-DEPLOY DECK", with no link to the Dossier for the cards just seen.
- **Educational prominence.** The Dossier is a separate tab called "CLASSIFIED DOSSIER", which implies secrecy rather than learning. After each round, offer a "What is this?" tap on the combat log entry or card to open that card's Dossier entry.
- **Accessibility.** Selector-mode pulsing border animation has no `prefers-reduced-motion` override. Stat bars carry no text alternative beyond the number.

---

## Synthesized Action List

### Critical

- **Replace the corrupt Neptune image.** `window.IMAGE_R_360_NEPTUNE` in `assets-mobile.js` is an HTML page, not a JPEG. Supply a real photograph (for example Wikimedia Commons `File:Neptune_R-360_missile,_Kyiv_2021,_05.jpg`) and verify the file begins with `/9j/` (JPEG) before committing.
- **Add a real photo for Magura V5** (currently the generic navy placeholder). If no verified photo can be obtained, say so on the card ("Photo unavailable") instead of showing an unrelated ship.
- **Stop shipping cards without an `assets/` file.** Ten cards (TB2, HIMARS, Neptune, T-64BV, Patriot, Baba Yaga, Bohdana, FAB-500, Kh-101, Magura) exist only as base64 in `assets-mobile.js`. Write them to `assets/` using the names `getCardImage` expects, then make `assets-mobile.js` load only under `file:` (or delete it).
- **Fix factual errors in lore and specs** (Kovacs items 1–19 above). The minimum set, one edit each in `MILITARY_ASSETS`:
  - T-72B3M lore: "1960s" → "1970s".
  - T-64BV lore: "the only Soviet-era… designed on Ukrainian soil" → "the first…"; `weight` → "~42 tons".
  - T-90M `nato` → "No NATO name (informal: 'Vladimir')"; remove or soften Nakidka.
  - Zircon lore: first used Feb 2024 and fired from land-based launchers; and set `stats.fp` to 88 (still 100).
  - Kinzhal `stats.fp` 98 → 85 (still open).
  - Kh-101: remove "most-fired long-range weapon of the entire war"; `range` → "~2,500–2,800 km".
  - TB2: "hovers" → "loiters"; remove "destroyed hundreds of Russian vehicles", and fix the Vasily Bykov claim; replace the Oryx-loss citation with a source that supports the statement.
  - Neptune: `warhead` → "150 kg HE-fragmentation"; `range` → "~280–300 km (Long Neptune ~1,000 km)"; `rng` 88 → 82; "largest warship since WWII" → "largest Russian warship lost since WWII".
  - HIMARS: `rockets` → "6× GMLRS (70–84 km), GMLRS-ER (~150 km) or 1× ATACMS (300 km)".
  - Magura V5: type "Autonomous" → "Uncrewed (remote-piloted)"; delete the unverifiable USNI quote and "single-handedly".
  - Pantsir `weight` → "~20 tons"; Su-34 `ceiling` → "15,000 m"; Iskander `weight` → "Missile 3.8 t (launcher ~40 t)"; Tornado-S chassis/weight → verified KamAZ figures; FAB-500 range → "40–60 km"; Supercam range → "~120 km (datalink)".
  - FPV Fiber-Optic: remove the PG-7VL warhead spec (say "~1 kg shaped charge"); change "completely immune" to "immune to radio jamming".
  - Fix or remove the Baba Yaga "2.5 million missions … more than any other platform" claim and the 60 km range.
- **Fix the mobile card layout so the lay explanation is visible.** Split `description` into `lore` (one plain sentence, ≤110 characters, shown unclamped under the photo) and `detail` (Dossier only). Touches all 36 card objects, `renderCard`, `renderDossierDetail` and `.card-description`.

### High Priority

- **Fix Selector-mode tap targets.** Add `min-height: 44px` to `.interactive-card .card-stat-row` in the `@media (max-width: 600px)` block (~line 1526).
- **Add a first-launch onboarding overlay** (flag in `localStorage`): "Press DEPLOY. Higher number wins. Winner takes both cards. You win when your opponent has none." Replace "TAP A STAT TO BATTLE" with "TAP A NUMBER TO ATTACK" and add a one-line definition of each stat (DEF = armour/survivability; TECH = sensors and electronics).
- **Normalise stat scales and DEF semantics.** Derive SPD and RNG from the spec fields with one log-scaled formula (see WarHammer examples: Geran-2 55 vs. FPV 92; Orlan-10 75 vs. Tornado-S 88). Lower SAM DEF values (S-400 94, S-350 85, Pantsir 88) below the main battle tanks, or redefine DEF as "survivability" and say so on the card.
- **Reconcile rank with stats.** Yasen-M (sum 436) is rank 11 but Kh-101 (344) and Iskander-M (407) are rank 12 and Zircon (435) is 14. Either derive rank from stat sum or document that rank is "historical significance."
- **Update the roster for 2026.** Add, in this order:
  1. **Geran-3/4 jet drone** (RU, rank 6–7; ~500–600 km/h; HUR: ~3,000 Geran-4/5 a month by August 2026) and update Geran-2 lore to mention the jet family.
  2. **IRIS-T SLM** (UA, rank 10; Ukraine received its 12th system on 20 Dec 2026). Suggested stats: fp 60, def 70, spd 52, rng 75, tec 88.
  3. **F-16AM** (UA, rank 11 or 12; first Western fighter in the war).
  4. **Leopard 2A6** (UA, rank 8–9) and **Caesar** or **M777** artillery.
  5. **FP-5 Flamingo** (UA, rank 12–13; confirmed strikes in 2026, claimed 2,185 km Perm strike on 16 Dec) with a "claimed" label where the range is unverified.
  6. **Interceptor drone (Sting)** (UA, rank 5): the 2026 counter to Shaheds; it also gives Ukraine a cheap card.
  7. **NASAMS** (UA, rank 10) — its delivery is currently slowed, which is itself a useful lesson.
  
  Each needs a verified photograph per the mission, so ship only cards whose image file exists in `assets/`.
- **Rebalance the sides.** Target at least 14 UA cards (currently 8 of 36) before adding more Russian ones, and prioritise confirmed-deployed assets. Replace Yasen-M with a confirmed Black Sea Fleet asset or relabel it clearly.
- **Make Classic mode a decision.** Either make Selector the default dropdown option, or add a "Strongest stat" bonus so rank is not the only comparison. At minimum, resolve rank ties by total stat sum before triggering a War.
- **Differentiate win and loss visually.** Colour `Tactical Victory` with `--color-secondary` and `Neutralized By Red Force` with `--color-accent`. Give the game-over modal separate win/loss titles and colours (the `checkGameOver` comment already notes this).
- **Explain Wars.** Use one name ("WAR") in both the banner and button, and add one line of explanatory text. Replace the automatic loss on fewer than 4 cards with "play your last card" or award the pool to the player with more cards.
- **Load performance.** Stop loading the 13 MB `assets-mobile.js` on HTTP(S) (see Critical).

### Nice to Have

- **Show one AI stat face-up before the player picks** in Selector mode, to create real tactical reads.
- **Add a COST / MASS-PRODUCTION stat** (e.g. Geran-2 ≈ US$35–50k vs. PAC-3 MSE ≈ US$4M).
- **"Unique assets seen: X / 36"** on the game-over modal, with links to the Dossier entries.
- **"What is this?" link** on the combat-log lines that opens the card's Dossier entry.
- **Rename "CLASSIFIED DOSSIER" to "FIELD GUIDE"** and "TECH LAYER"/"TECH LEVEL" to one consistent label.
- **Add `prefers-reduced-motion`** handling for the pulsing stat-row border, and raise the 0.55–0.65rem labels to ≥0.7rem.
- **Fix the stale comment** in `renderGlossaryGrid` ("13 base assets") and the stale "26 unique realistic photos" comment above `getCardImage`.
- **Audit citations.** Remove invented page numbers and any source you cannot link to.
