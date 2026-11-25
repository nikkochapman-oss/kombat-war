# Kombat-War Critic Report — November 2026

## Mission Alignment Check

Kombat-War is structurally sound: every card has a real photo, real specs, and a genuinely readable lay-audience description—the educational mission is largely working. However, three issues threaten that mission: (1) Russia dominates the deck 26:10 over Ukraine in raw card count, warping both educational balance and gameplay fairness; (2) the Zircon and Kinzhal cards are effectively unbeatable in Selector mode, collapsing meaningful decisions into luck; and (3) seven confirmed-deployed assets of high public salience—IRIS-T SLM, NASAMS, F-16, Leopard 2, Geran-4 jet drone, TOC-3, and Caesar howitzer—are absent, leaving significant gaps in what players learn about the actual 2024–2026 war.

---

## Sub-Agent Reviews

### WarHammer (Strategy Gamer)

**Verdict: Mechanically broken at the top of the curve. Fun at the middle.**

**Dominant Cards — Selector Mode**

The two Russian rank-14 cards, Zircon and Kinzhal, are game-breaking in Selector mode. Zircon scores FP:100, SPD:100, RNG:95, TEC:98 — it wins four of five stat categories against every card in the deck. The only counter is to pick DEF (Zircon DEF=42), but only the opponent who holds Zircon can initiate that comparison when it's their turn. Kinzhal is equally dominant: FP:98, SPD:100, RNG:98, TEC:96. Any round where the AI draws Zircon or Kinzhal and it's the AI's turn, it wins by picking FP or SPD. Players have no meaningful counter play. These two cards should have their FP values reduced to around 88–92 (bringing them in line with other powerful missiles like Iskander-M) since their stat identity should be extreme RANGE and SPEED, not also FIREPOWER.

**Classic Mode — Russian Rank Advantage**

Russia has 2× rank-14s, 2× rank-13s, and 3× rank-12s versus Ukraine's 1× each at those tiers. In classic mode, the deck is 72 cards (36 unique × 2 copies) but only 52 are dealt, leaving 20 undealt per game. When both players hold 26 cards, Russia's higher concentration of EPIC/LEGENDARY ranks means the AI statistically holds more winning cards. This isn't just theme — it structurally disadvantages the player when playing as "blue force." Classic mode feels like flipping a loaded coin.

**Selector Mode AI Logic**

The AI picks its highest stat 65% of the time, second-highest 35%. Against a Zircon, this means SPD:100 or FP:100 almost always. This algorithm is predictable after two or three games — experienced players will learn to hold DEF cards in their hand mentally, but the system doesn't allow any counter-move since you can't see the AI's card until after selection. Consider surfacing one stat of the AI's card before the player picks, to allow real tactical reads.

**War Rounds — Rank Always Wins**

War rounds override Selector mode and revert to rank. This means FPV Fiber-Optic Drone (rank 5) beats T-72B3M (rank 7) in a War round, which is jarring and dissonant. Recommend keeping War rounds in rank-tier spirit: use the average of all five stats, or keep rank but add a multiplier for DEFENSE stat so tankier cards have an edge in attrition.

**Missing Stat Category**

There is no COST or PRODUCTION VOLUME stat. For educational purposes, understanding that a Geran-2 costs ~$50K while a Patriot interceptor costs ~$4M is a core lesson of this war. Even a rough "Affordability" or "Mass Production" stat (1–100) would add a genuinely new strategic axis to Selector mode and reinforce the economic lessons of the conflict.

---

### Casual Cleo (First-Time Mobile Player)

**Verdict: Gets her into the game fast but loses her within three rounds.**

I picked it up cold on my iPhone. The loading screen is instant, which is great — the radar background animation tells me this is a military thing, good. But then I'm immediately at a screen with two panels labeled "PLAYER_COM_01" and "COM_TARGET_RED," a dropdown that says "CLASSIC RANK WAR (2 to ACE)," and a button that says "DEPLOY ASSETS." Nothing tells me what to do or how to win.

**What I understood in 60 seconds:** Click the DEPLOY button. Cards appear. One glows — I won, I think? A log appears at the bottom with tiny text that says something about "neutralized." I didn't understand that winning means I collect the opponent's card. After three rounds I noticed my RESERVES counter went up from 26 to 28. That was my Aha moment — but it took too long.

**What confused me:**
- "RESERVES" and the number — I didn't realize this was my deck size until five rounds in.
- The two-paragraph card descriptions. The first paragraph is perfect — it explains the weapon in plain English. But on my phone, only three lines of text show before it cuts off. The second, more technical paragraph is hidden by the `-webkit-line-clamp`. I never see it in-game.
- In Selector Mode, "TAP A STAT TO BATTLE" appears, but I didn't know what a "stat" was. Renaming it "TAP A NUMBER TO ATTACK" would work better.
- The game-over modal says "CAMPAIGN CONCLUDED" with no explanation of what a campaign is.
- The terminal log at the bottom scrolls by in tiny monospace text — I never read it. It has great educational commentary but it's invisible to me in practice.

**What felt great:**
- When I won, the card glowed and the opponent's greyed out. Very clear.
- The flag icons (🇷🇺 / 🇺🇦) immediately told me which side each weapon belongs to.
- The Glossary / Classified Dossier tab is genuinely good. I scrolled through it after the game and learned a lot. The citation boxes make it feel credible.

**One change that would help the most:** A five-second onboarding overlay on first launch: "Draw cards. The higher number wins. Collect your opponent's card. First to run out of cards loses." Nothing more.

---

### Colonel Kovacs (Military Analyst)

**Research basis:** Cross-referenced against Oryx, IISS Military Balance, CSIS Missile Threat, and current reporting (Nov 2026).

**Factual Errors Requiring Correction**

1. **Neptune (R-360) range stated as "280–400 km."** The production anti-ship Neptune's confirmed range is 280–300 km. The 400 km figure applies to an extended-range land-attack variant (Neptun-R) confirmed in development but not yet in mass service. The lore should state "280–300 km (anti-ship); extended-range land-attack variant in development." The game stat RNG:88 also seems high relative to Kh-101's RNG:93 — Neptune's range is actually shorter than Kh-101's 2,500 km.

2. **Lancet-3 speed spec "80–300 km/h."** The Lancet-3's cruise speed is typically cited at 90–110 km/h in open-source reporting (Jane's, RUSI). A terminal dive speed of ~300 km/h has been cited in some sources but is unconfirmed and should be presented as "terminal dive est. up to 300 km/h (unconfirmed)" to avoid overstating capability.

3. **HIMARS GMLRS range stated as "92 km."** The standard M31A1 GMLRS round has a confirmed range of 70–84 km. The 92 km figure corresponds to the GMLRS-ER (Extended Range) variant. The card should specify "M30A2 GMLRS-ER (Extended Range variant, 92 km)" or change the figure to 70–84 km for the baseline round.

4. **Geran-2 described as "originally imported from Iran and now mass-produced domestically."** This is accurate. However the description misses that Russia has subsequently developed the Geran-3 (2024) and Geran-4 (jet-powered, 2025–2026) variants, which now constitute an estimated 20–25% of one-way attack drone launches per Ukraine's HUR. The lore should acknowledge the evolving variant family, as a player who reads this card in 2026 would immediately think "wait, what about the jet drones?"

5. **Pantsir-S1 described as having "dozens destroyed by Ukrainian drone strikes."** This is factually accurate and confirmed by Oryx, but the DEF stat of 88 — ranking it third-highest in the deck behind S-400 (94) and T-90M (90) — arguably misrepresents its battlefield survivability. The high DEF likely reflects its theoretical capability against missiles, not its survivability against drone saturation. Consider adding a note in lore: "Its radar is vulnerable to saturation by simultaneous small-drone attacks."

**Significant Missing Assets (Confirmed Deployed, High Public Visibility)**

| Asset | Country | Why It Matters |
|---|---|---|
| **IRIS-T SLM** | UA | Germany has delivered 9 batteries as of late 2025; most-cited Ukrainian air defense after Patriot; intercepted Kh-101 and Iskander missiles in confirmed engagements |
| **NASAMS** (Norwegian/US) | UA | First US-supplied air defense system for Ukraine; confirmed in service since 2022; mentioned in Congressional testimony and major media coverage |
| **F-16AM/BM** | UA | Ukraine received F-16s from Netherlands/Denmark; first Western fighter aircraft in the war; enormous public visibility |
| **Leopard 2A6** | UA | Germany/NATO-supplied MBT; the most-discussed Western tank contribution; Oryx tracks confirmed losses |
| **Geran-4** (jet-powered) | RU | Jet-powered OWA drone; faster than interceptors; production reportedly surpassed Geran-2 piston variants by Aug 2026 per HUR |
| **TOC-3 / TOS-2** | RU | Upgraded thermobaric system with 15–24 km range (vs TOS-1A's 6 km); new variant shown in Russian military footage 2026 |
| **Caesar 155mm SPH** | UA | French/Danish-supplied 6×6 wheeled 155mm howitzer; widely reported in Ukraine service since 2022; counterpart to Bohdana |

**Ukrainian vs Russian Balance**

The deck has 26 Russian cards and 10 Ukrainian/shared cards. Ukraine has no cards at ranks 2, 3, 4, 6, 10, or 11. In Classic mode this means Russia occupies nearly all low-to-mid rank slots, making rank diversity effectively a Russian monopoly. This is partly accurate (Russia has more equipment variety) but educationally counterproductive: a player who repeatedly draws Ukrainian cards will only ever see 8 assets, while Russian cards offer 26 different learning moments. Recommend adding at least 4–6 Ukrainian assets across the missing rank tiers (ranks 3–6) — candidates: NASAMS (rank 10–11), Leopard 2 (rank 7–8), F-16 (rank 10), Stugna-P ATGM system (rank 4–5), Caesar howitzer (rank 8), Gepard AA tank (rank 6).

**Lore Quality: Generally Strong**

The Bayraktar TB2, HIMARS, Magura V5, Bohdana, and Baba Yaga lore texts are genuinely excellent — accurate, well-sourced, and educational. The Zircon and Kinzhal lore correctly flags Western vs. Russian speed claims with appropriate hedging. The TOS-1A Human Rights Watch citation is appropriate given the educational mission.

---

### UX Vera (Mobile UX Designer)

**Verdict: Good bones, significant friction on mobile, educational hierarchy inverted on the card.**

**Information Hierarchy on the Card (Critical)**

Each card has two description paragraphs. The first is a plain-English layperson summary (perfect for the mission). The second is a technical paragraph with military jargon (operator details, sensor systems, warhead types). On the card, `card-description` is `height: 48px` with `-webkit-line-clamp: 3`, which renders approximately 3 lines. On most cards, this height crops into the *second* (technical) paragraph and sometimes swallows the end of the first. The layperson summary — the core educational content — often gets partially clipped. **Fix:** Split `description` into `lore` (first plain paragraph, always shown fully on card) and `detail` (technical paragraph, shown only in Glossary dossier). Increase card description height by 8–12px or reduce technical text from the card.

**Stat Labels — Not Self-Explanatory**

"TECH LEVEL" is ambiguous for a new player. It could mean how advanced the design is, how digital it is, or how hard it is to operate. "FIREPOWER" and "RANGE" are clear. "DEFENSE" and "SPEED" are acceptable. "TECH LEVEL" should be renamed to "TECH GRADE" with a one-line tooltip on hover/long-press: "Electronic systems sophistication: sensors, guidance, ECM."

**No Onboarding State**

There is no game state between "app loads" and "first round starts" that explains the rules. On desktop the MODE selector label reads "ENGAGEMENT PROTOCOL:" (hidden on mobile via `display: none`), and there is no rules overlay. **Fix:** A one-time dismissible tooltip chain on first launch (3 steps, skip button) is sufficient. Store `kombat_onboarded=1` in localStorage.

**Win/Loss State Lacks Color Differentiation**

The announcement banner text changes ("Tactical Victory" vs "Neutralized By Red Force"), but both use `color: hsl(var(--color-text-bright))` — white on dark. The winning card glows amber, the losing card dims — this part works. But the banner text should use `--color-secondary` (green) for wins and `--color-accent` (red) for losses, ensuring the state is readable at a glance without decoding military language.

**Game Over Modal — Missed Educational Moment**

The modal shows "Rounds Played" and "Tiebreak Wars Triggered." These are game stats, not learning stats. Adding "Unique Assets Seen: X/36" or "Countries represented in your deck: Russia · Ukraine" would reinforce the educational mission at the natural conclusion moment. These values are computable from the existing deck logic.

**Glossary Grid — Card Thumbnails Too Small on Mobile**

At 375px viewport, `grid-template-columns: repeat(auto-fill, minmax(95px, 1fr))` renders ~3 cards per row at 95px. The `.glossary-mini-img-wrapper` is 80px tall. Military vehicle photos at 80px are barely recognizable — especially drones, which look like specs. **Fix:** Increase minimum column width to 120px on mobile, or offer a list view toggle with the flag + name as text rows.

**Missing Touch Target on Stat Rows in Selector Mode**

Each `.card-stat-row` on a touch device needs a minimum tap target of 44×44px. Currently, `font-size: 0.67rem` rows with `padding: 2px 4px` produce tap targets roughly 20–24px tall. Players with large fingers will frequently mis-tap. **Fix:** Add `min-height: 44px; display: flex; align-items: center;` to `.card-stat-row` within the `@media (max-width: 600px)` block.

**Positive Notes**

The radar sweep background animation is atmospheric without being distracting. The card deal animation (`draw-deal-card`) is satisfying. The Glossary dossier panel is excellent desktop UX — the citation box in particular gives the app real credibility. The PWA setup (manifest, service worker, apple-mobile-web-app-capable) is properly implemented.

---

## Synthesized Action List

### Critical

- **Fix stat tap targets on mobile.** `card-stat-row` in Selector mode has ~20px tap height. Add `min-height: 44px` to the `≤600px` block. Players can't reliably select stats. (`styles.css` ~line 1526)

- **Correct Neptune range lore and stat.** "280–400 km" is inaccurate; standard Neptune is 280–300 km. Update `description` and `specs.range` for the R-360 Neptune card. Consider reducing `rng: 88` to `rng: 82` to reflect shorter range than Kh-101/Iskander. (`game.js` ~line 318)

- **Correct HIMARS GMLRS range.** The spec "6× GMLRS (92 km)" should read "6× GMLRS M31A1 (70–84 km) or GMLRS-ER (92 km)." Update `specs.rockets` in the HIMARS card. (`game.js` ~line 310)

- **Reduce Zircon and Kinzhal FP stats.** Zircon FP:100, Kinzhal FP:98 make both cards auto-win on the most-picked stat. Reduce to FP:88 and FP:85 respectively, keeping their identity as extreme-range/speed weapons. Their RNG and SPD at 95–100 remain their defining stats. (`game.js` ~lines 275, 286)

### High Priority

- **Add IRIS-T SLM as a Ukrainian card, rank 10.** Germany has delivered 9 batteries; it is Ukraine's second-most-deployed Western air defense after Patriot and absent from the deck. Sample stats: fp:60, def:78, spd:52, rng:75, tec:88. This also fills Ukraine's empty rank 10 slot.

- **Add F-16AM as a Ukrainian card, rank 11 or 12.** The first Western fighter aircraft in the war is a defining visual and educational asset. Its absence is conspicuous. Sample stats: fp:80, def:52, spd:95, rng:72, tec:88. Fills Ukraine's empty rank 11 slot.

- **Add Leopard 2A6 as Ukrainian, rank 8.** The most-discussed Western tank transfer; pairs educationally with Ukraine's T-64BV. Stats comparable to T-80BVM but with better def/tec profile.

- **Add Geran-4 (jet-powered variant) as a Russian rank-5 card.** Jet-powered OWA drones surpassed piston variants in Russian production by 2026 per HUR. The Geran-2 card should reference the evolving variant family in its lore, and Geran-4 deserves its own card given its tactical significance (500–600 km/h vs 185 km/h).

- **Split card `description` into `lore` and `detail` fields.** Show `lore` (plain paragraph) fully on the card; move `detail` (technical paragraph) to Glossary-only. This fixes the educational hierarchy inversion on the 48px clipped card body. (`game.js` renderCard and all 36 card objects; `styles.css` card-description)

- **Add onboarding overlay (first launch only).** Three-step dismissible tooltip: "Draw cards → higher rank/stat wins → collect the deck → first to zero loses." Store flag in localStorage. No backend required.

- **Rename TECH LEVEL to TECH GRADE with tooltip.** "TECH LEVEL" is ambiguous for first-time players. Add a long-press/hover tooltip explaining the stat. (`game.js` STAT_MAPPINGS; `styles.css`)

- **Update Geran-2 lore to reference Geran-3/4 variants.** The description should acknowledge the jet-powered family for educational completeness. One sentence: "Russia has since developed jet-powered variants (Geran-3, Geran-4) reaching 500–600 km/h, now making up an estimated 20–25% of one-way attack drone launches."

### Nice to Have

- **Add "Unique Assets Seen" counter to Game Over modal.** Track and display `uniqueAssetsSeen / 36` in the end-of-game modal to reward exploration and reinforce the educational angle. Computable from existing game state.

- **Add a production-cost or mass-production stat.** A "VOLUME" or "UNIT COST" stat would teach one of the war's most important lessons: asymmetric cost between cheap Geran-2s and expensive interceptors. This would make Selector mode decisions genuinely strategic.

- **Add Caesar 155mm SPH as Ukrainian rank 8.** The French-supplied wheeled howitzer is the European counterpart to the American Bohdana and educationally rounds out the artillery picture.

- **Add NASAMS as Ukrainian rank 10–11.** The first US-supplied air defense in the war; educationally significant for showing US commitment. Gives Ukraine a second air defense card at that tier.

- **Color-code win/loss announcement banner.** "Tactical Victory" and "Neutralized By Red Force" both display in white. Use `--color-secondary` (green) for win and `--color-accent` (red) for loss state to make the outcome readable without reading the text. (`styles.css` .announcement-banner)

- **Fix outdated comment** in `renderGlossaryGrid()`: "Browse unique assets (13 base assets in MILITARY_ASSETS)" — the deck has 36 unique assets, not 13. (`game.js` ~line 1127)

- **Consider surfacing one AI stat before player picks in Selector Mode.** Show one of the AI's stats (randomly chosen) face-up before the player selects. Creates real tactical reads and meaningful decisions against the AI's predictable algorithm.
