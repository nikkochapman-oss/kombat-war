// Kombat-War — Asset database (every unit on the board comes from here)
// Add an entry and it becomes a playable unit: engine.js works out its role from `type`.

// ── DECK DATA: Military Assets Deployed in Ukraine ──
const MILITARY_ASSETS = [
    {
        rank: 2,
        name: "Orlan-10",
        country: "RU",
        type: "Tactical Reconnaissance UAV",
        description: "Russia's primary battlefield spy drone — it circles at altitude above Ukrainian positions, filming troop movements and calling in artillery strikes. Composite-body reconnaissance drone operating as the primary target acquisition workhorse of tactical artillery batteries, deploying day/night thermal camera payload bays.",
        stats: { fp: 25, def: 20, spd: 45, rng: 75, tec: 70 },
        nato: "N/A",
        specs: { weight: "15 kg", speed: "150 km/h", ceiling: "5,000 m", launch: "Catapult" },
        citation: "IISS Military Balance 2024, VKS Reconnaissance Drone Systems, p. 198"
    },
    {
        rank: 2,
        name: "Supercam S350",
        country: "RU",
        type: "High-Resolution Mapping UAV",
        description: "A small Russian surveillance drone that silently photographs enemy positions and transmits the footage to artillery units below. Advanced tactical surveillance drone used for high-fidelity battlefield intelligence gathering, digital mapping, and real-time artillery fire adjustment.",
        stats: { fp: 20, def: 22, spd: 40, rng: 80, tec: 75 },
        nato: "N/A",
        specs: { weight: "11.5 kg", endurance: "4.5 hours", speed: "120 km/h", range: "240 km" },
        citation: "Jane's Intelligence Review — UAV Surveillance Platforms in Eastern Ukraine, Jan 2024"
    },
    {
        rank: 3,
        name: "BTR-82A",
        country: "RU",
        type: "Wheeled Armored Personnel Carrier",
        description: "Russia's standard armored troop carrier — a wheeled, lightly armored vehicle that transports infantry into battle behind a large-caliber gun, widely seen in Russian assault footage from Ukraine. Amphibious 8x8 wheeled personnel carrier upgraded with a stabilized 30mm 2A72 autocannon and thermal targeting sights for active front-line infantry support.",
        stats: { fp: 55, def: 45, spd: 80, rng: 50, tec: 60 },
        nato: "BTR-82A",
        specs: { weight: "15.4 tons", armaments: "30mm 2A72 Autocannon", speed: "80 km/h", crew: "3 + 7 Troops" },
        citation: "RUSI Tactical Land Combat Report — Armoured Fighting Vehicles, Oct 2023"
    },
    {
        rank: 3,
        name: "MT-LB",
        country: "BOTH",
        type: "Light Multi-Purpose Armored Towing Vehicle",
        description: "An old Soviet tracked vehicle used as a battlefield workhorse by both Russia and Ukraine — seen carrying troops, towing guns, and fitted with improvised weapons such as ZU-23 anti-aircraft guns and Grad rocket launchers. Classic tracked auxiliary armored tractor, widely deployed in various utility, logistics, and improvised weapons-carrying roles across active frontlines.",
        stats: { fp: 35, def: 40, spd: 61, rng: 45, tec: 40 },
        nato: "MT-LB",
        specs: { weight: "11.9 tons", armaments: "7.62mm PKT Machine Gun", speed: "61 km/h", crew: "2 + 11 Troops" },
        citation: "IISS Military Balance 2024, Russian Auxiliary Formations, p. 201"
    },
    {
        rank: 4,
        name: "Lancet-3",
        country: "RU",
        type: "Loitering Munition Dagger",
        description: "A Russian loitering drone that circles over the battlefield and then nose-dives into its target at high speed, destroying Ukrainian artillery pieces and vehicles that are costly and difficult to replace. Advanced precision loitering weapon featuring cross-wing stabilizers and optical-electronic tracking to execute high-speed diving strikes against counter-battery artillery.",
        stats: { fp: 75, def: 15, spd: 80, rng: 60, tec: 85 },
        nato: "N/A",
        specs: { weight: "12 kg", warhead: "3 kg HE-FRAG/HEAT", speed: "80–300 km/h", endurance: "40 mins" },
        citation: "CSIS Missile Defense Project — Loitering Munitions and Autonomous Drones, 2024"
    },
    {
        rank: 4,
        name: "Geran-2",
        country: "RU",
        type: "Kamikaze Loitering Munition",
        description: "Originally imported from Iran and now mass-produced domestically at Russia's Alabuga facility in Tatarstan, the Geran-2 has been fired by the thousands at Ukrainian cities and power infrastructure — becoming a nightly threat to civilians. Long-range straight-wing cruise drone (Russian designation for the Iranian Shahed-136 derivative) utilizing satellite and inertial guidance to conduct deep standoff strikes on critical infrastructure.",
        stats: { fp: 80, def: 18, spd: 55, rng: 90, tec: 72 },
        nato: "N/A (Iranian Shahed-136 derivative)",
        specs: { weight: "200 kg", warhead: "50 kg HE-Blast", speed: "185 km/h", range: "2,000 km" },
        citation: "CSIS Missile Threat — Long-Range Strike Platforms in the Ukraine Theater, 2024"
    },
    {
        rank: 5,
        name: "FPV Fiber-Optic Drone",
        country: "BOTH",
        type: "Tactically Modified Strike Drone",
        description: "A first-person-view attack drone guided by a physical fiber-optic cable instead of radio signals, making it completely immune to electronic jamming — one of the most innovative adaptations of the Ukraine war. Innovative wire-guided strike drone employing physical fiber-optic cabling, rendering it completely immune to active electronic warfare (EW) jamming systems.",
        stats: { fp: 78, def: 10, spd: 92, rng: 30, tec: 90 },
        nato: "N/A",
        specs: { weight: "1.8 kg", armaments: "PG-7VL Shaped HEAT Charge", speed: "120 km/h", guidance: "Fiber-Optic Wire" },
        citation: "Jane's Defence Weekly — Tactical Field Modifications in the Ukraine Theater, Nov 2024"
    },
    {
        rank: 5,
        name: "FPV Ghoul (Upyr)",
        country: "RU",
        type: "Wireless Strike Quadcopter",
        description: "A cheap Russian first-person-view attack drone carrying a rocket-grenade explosive, flown by a pilot wearing goggles — deployed by the thousands to destroy Ukrainian infantry and light vehicles at close range. Prominent tactical strike quadcopter carrying high-explosive RPG warheads, deploying dynamic frequency-hopping channels to bypass local electronic defense grids.",
        stats: { fp: 74, def: 8, spd: 85, rng: 25, tec: 78 },
        nato: "N/A",
        specs: { weight: "1.5 kg", warhead: "PG-7VS Rocket Grenade", speed: "100 km/h", range: "12 km" },
        citation: "RUSI Drone Warfare Analysis — FPV Quadcopter Operations, Feb 2024"
    },
    {
        rank: 6,
        name: "BMP-3",
        country: "RU",
        type: "Tracked Infantry Fighting Vehicle",
        description: "Russia's most heavily armed infantry carrier — a tracked vehicle that can destroy other armored vehicles using its twin-gun turret, regularly seen in Russian assault footage from the front lines. Highly armed amphibious tracked combat vehicle featuring a dual gun turret integrating a 100mm 2A70 gun-launcher and a coaxial 30mm 2A72 autocannon.",
        stats: { fp: 72, def: 55, spd: 70, rng: 60, tec: 72 },
        nato: "BMP-3",
        specs: { weight: "18.7 tons", armaments: "100mm & 30mm Guns", speed: "70 km/h", crew: "3 + 7 Troops" },
        citation: "IISS Military Balance 2024, Russian Land Forces Command, p. 196"
    },
    {
        rank: 6,
        name: "BMP-2M 'Berezhok'",
        country: "RU",
        type: "Modernized Infantry Fighting Vehicle",
        description: "An upgraded Soviet infantry vehicle fitted with the Berezhok turret module — developed by Russia's KBP Tula design bureau — mounting four laser-guided anti-tank missiles alongside an automatic cannon for devastating anti-armor firepower. Heavily upgraded tracked infantry fighting vehicle fitted with the Berezhok combat module (developed by Russia's KBP Instrument Design Bureau, Tula), integrating 4 ready-to-fire Kornet-EM ATGMs and an automatic grenade launcher.",
        stats: { fp: 75, def: 50, spd: 65, rng: 65, tec: 78 },
        nato: "BMP-2M",
        specs: { weight: "14.3 tons", armaments: "30mm Autocannon & Kornet ATGMs", speed: "65 km/h", crew: "3 + 7 Troops" },
        citation: "Jane's Land Warfare — Tracked Armoured Fighting Vehicles, 2024"
    },
    {
        rank: 7,
        name: "T-72B3M",
        country: "RU",
        type: "Modernized Main Battle Tank",
        description: "Russia's most common main battle tank in Ukraine — a heavily upgraded 1960s Soviet design fitted with digital sights, explosive reactive armor panels that deflect anti-tank missiles, and a more powerful engine. The primary battle tank of Russian armored formations, upgraded with advanced Sosna-U thermal sights, Relikt reactive armor, and a 1130hp diesel engine.",
        stats: { fp: 82, def: 80, spd: 60, rng: 55, tec: 75 },
        nato: "T-72B3M",
        specs: { weight: "46 tons", armaments: "125mm 2A46M-5 Gun", armor: "Relikt ERA & Cage Slat", crew: "3 (Autoloaded)" },
        citation: "RUSI Russian Land Warfare Assessment — Main Battle Tank Performance, 2023"
    },
    {
        rank: 7,
        name: "T-80BVM",
        country: "RU",
        type: "Gas-Turbine Main Battle Tank",
        description: "A modernized Russian battle tank powered by a gas-turbine engine — similar to a jet engine — instead of diesel, allowing reliable cold-weather starts and higher speed bursts suited to Ukrainian winters. Gas-turbine main battle tank optimized for sub-zero ignition, featuring high tactical mobility, Relikt reactive shields, and advanced digital fire-control arrays.",
        stats: { fp: 84, def: 82, spd: 68, rng: 56, tec: 77 },
        nato: "T-80BVM",
        specs: { weight: "46 tons", engine: "GTD-1250 Gas Turbine (1250 hp)", speed: "67-70 km/h (road/cross-terrain)", armaments: "125mm Smoothbore Gun" },
        citation: "IISS Military Balance 2024, Armoured Formations, p. 197"
    },
    {
        rank: 8,
        name: "Ka-52 'Alligator'",
        country: "RU",
        type: "Attack Helicopter",
        description: "Russia's most versatile attack helicopter, with two counter-rotating rotors instead of a tail rotor, giving it exceptional agility — widely used to fire long-range missiles at Ukrainian armor and fortifications from beyond air defense range. Unique heavy combat support helicopter featuring coaxial contra-rotating rotors, heavily armored cockpit capsule, and firing high-speed laser-guided Vikhr ATGMs.",
        stats: { fp: 88, def: 72, spd: 80, rng: 70, tec: 88 },
        nato: "Hokum-B",
        specs: { weight: "10.8 tons", armaments: "Vikhr ATGMs & 30mm Gun", speed: "300 km/h", ceiling: "5,500 m" },
        citation: "Jane's All the World's Aircraft — Tactical Rotary Wing Aviation, 2024"
    },
    {
        rank: 8,
        name: "Mi-28N 'Night Hunter'",
        country: "RU",
        type: "Attack Helicopter",
        description: "A Russian all-weather attack helicopter built to operate in complete darkness using night-vision systems, firing missiles at Ukrainian armor and strongpoints under cover of night. All-weather heavy tandem combat helicopter armed with high-velocity Ataka-V precision missiles and a chin-mounted 30mm 2A42 automatic cannon for close air support operations.",
        stats: { fp: 86, def: 75, spd: 80, rng: 68, tec: 86 },
        nato: "Havoc-B",
        specs: { weight: "10.9 tons", armaments: "Ataka-V ATGMs & 30mm 2A42 Gun", speed: "300 km/h", range: "450 km" },
        citation: "IISS Military Balance 2024, Tactical Air Force Combat Aviation, p. 200"
    },
    {
        rank: 9,
        name: "T-90M 'Proryv'",
        country: "RU",
        type: "Advanced Main Battle Tank",
        description: "Russia's most advanced active battle tank — featuring explosive reactive armor, a thermal-stealth coating called Nakidka that hides it from infrared cameras, and a digital fire control system. Deeply modernized armored platform outfitted with modular Relikt explosive reactive armor, the Kalina automated combat fire control matrix, and Nakidka thermal stealth coating.",
        stats: { fp: 88, def: 90, spd: 60, rng: 58, tec: 85 },
        nato: "Vladimir-M",
        specs: { weight: "48 tons", armaments: "125mm 2A46M-5 Gun", armor: "Relikt ERA & Slat Shields", crew: "3 (Autoloaded)" },
        citation: "IISS Military Balance 2024, Ground Armoured Systems, p. 195"
    },
    {
        rank: 9,
        name: "TOS-1A 'Solntsepek'",
        country: "RU",
        type: "Heavy Thermobaric Rocket Launcher",
        description: "A Russian tank-chassis rocket launcher that fires thermobaric (vacuum bomb) rockets creating massive pressure-blast waves over wide areas. Their use in populated areas in Ukraine has been documented by Human Rights Watch. Highly destructive short-range rocket system firing 220mm thermobaric unguided rockets generating intense high-temperature blast waves over wide tactical areas.",
        stats: { fp: 92, def: 75, spd: 60, rng: 7, tec: 78 },
        nato: "TOS-1A",
        specs: { weight: "45.3 tons", caliber: "220mm (24 launch tubes)", range: "6,000 m", chassis: "T-72 Tank Tracked" },
        citation: "RUSI Land Combat — Russian Thermobaric Artillery Assessment, Dec 2023"
    },
    {
        rank: 10,
        name: "S-350 'Vityaz'",
        country: "RU",
        type: "Medium-Range SAM System",
        description: "A modern Russian air defense system that tracks and fires at dozens of incoming drones and missiles simultaneously using an active radar — protecting Russian formations from Ukrainian long-range strikes. Modern point defense battery utilizing highly agile interceptor missiles and active AESA radar guidance to counter low-altitude saturated drone and cruise missile attacks.",
        stats: { fp: 85, def: 85, spd: 50, rng: 88, tec: 92 },
        nato: "No NATO reporting name assigned",
        specs: { missiles: "9M96E2 active radar", speed: "Mach 5.1", range: "120 km", tracking: "AESA Radar" },
        citation: "RUSI Tactical Anti-Access/Area-Denial (A2/AD) Network Review, 2024"
    },
    {
        rank: 10,
        name: "Pantsir-S1",
        country: "RU",
        type: "Short-Range SAM & AAA System",
        description: "A Russian air defense vehicle combining radar-guided missiles and twin autocannons on a single truck — designed to shoot down drones and low-flying missiles, though dozens have been destroyed by Ukrainian drone strikes. Self-propelled truck-mounted air defense system integrating twin 30mm automatic autocannons and 12 command-guided radar-intercept missiles for drone and missile shielding.",
        stats: { fp: 82, def: 88, spd: 60, rng: 70, tec: 90 },
        nato: "SA-22 Greyhound",
        specs: { weight: "30 tons", armaments: "Twin 30mm Guns & 12 SAMs", range: "20 km (Missile), 4 km (Gun)", tracking: "Dual-band Target Radar" },
        citation: "Jane's Land-Based Air Defence Systems — Point Protection units, 2023-2024"
    },
    {
        rank: 11,
        name: "Project 636.3 Kilo",
        country: "RU",
        type: "Diesel-Electric Attack Submarine",
        description: "A Russian diesel-electric submarine so quiet that NATO nicknamed it 'the Black Hole' — Russia's Black Sea Fleet used these boats to launch cruise missile salvos against Ukrainian cities from submerged positions. Extremely silent diesel-electric attack submarine of the Black Sea Fleet, deployed to launch Kalibr cruise missiles against deep land-based infrastructure targets.",
        stats: { fp: 90, def: 84, spd: 35, rng: 88, tec: 88 },
        nato: "Improved Kilo",
        specs: { displacement: "3,950 tons submerged", armaments: "Kalibr Cruise Missiles & Torpedoes", speed: "17 knots submerged", endurance: "45 days" },
        citation: "IISS Military Balance 2024, Russian Navy Black Sea Fleet, p. 199"
    },
    {
        rank: 11,
        name: "Yasen-M (K-561 Kazan)",
        country: "RU",
        type: "Nuclear Cruise Missile Submarine",
        description: "Russia's most advanced nuclear-powered attack submarine — K-561 Kazan — capable of firing cruise missiles at targets over 1,500 km away while remaining submerged and nearly undetectable, representing a strategic-level threat to European infrastructure. Highly silent 4th-generation nuclear-powered cruise missile submarine (NATO: Graney-M) optimized for deep-sea standalone stealth patrol and firing long-range Kalibr cruise missiles.",
        stats: { fp: 94, def: 88, spd: 72, rng: 90, tec: 92 },
        nato: "Graney-M",
        specs: { displacement: "13,800 tons", armaments: "Kalibr Cruise Missiles (Zircon integration planned)", speed: "28 knots", crew: "64 submariners" },
        citation: "Royal United Services Institute (RUSI) Submarine Threat Assessment, 2024"
    },
    {
        rank: 12,
        name: "Iskander-M",
        country: "RU",
        type: "Theater Ballistic Missile Launcher",
        description: "Russia's most feared surface-to-surface missile system — a mobile launcher that fires two precision ballistic missiles at near-hypersonic speed, used hundreds of times against Ukrainian cities, power plants, and command posts. High-mobility road ballistic system deploying two 9M723 maneuvering missiles to execute precision standoff strikes against critical infrastructure.",
        stats: { fp: 95, def: 40, spd: 90, rng: 92, tec: 90 },
        nato: "SS-26 Stone",
        specs: { weight: "3.8 tons", payload: "480 kg Warhead", speed: "Mach 5.9", range: "500 km (declared); ~700–800 km (assessed)" },
        citation: "CSIS Missile Defense Project — Tactical Ballistic Missile Threat Profiles, 2024"
    },
    {
        rank: 12,
        name: "Su-34 'Fullback'",
        country: "RU",
        type: "All-Weather Strike Fighter",
        description: "Russia's main strike jet in Ukraine — a side-by-side two-seat fighter-bomber that drops satellite-guided glide bombs from beyond Ukrainian air defense range, causing massive destruction to front-line fortifications. Heavy twin-engine tactical fighter-bomber featuring a side-by-side cockpit layout, extensively deployed to launch UMPK satellite-guided precision glide bombs.",
        stats: { fp: 92, def: 68, spd: 88, rng: 80, tec: 86 },
        nato: "Fullback",
        specs: { weight: "45.1 tons max", speed: "1,900 km/h (Mach 1.8)", payload: "8,000 kg including glide bombs", ceiling: "17,000 m" },
        citation: "Jane's All the World's Aircraft — Tactical Strike Aviation Assets, 2024"
    },
    {
        rank: 13,
        name: "S-400 'Triumf'",
        country: "RU",
        type: "Layered Long-Range SAM battery",
        description: "Russia's most powerful air defense system, capable of shooting down aircraft and missiles up to 400 km away — its presence in occupied Ukraine severely restricts Ukrainian Air Force operations across contested airspace. Layered mobile surface-to-air missile system utilizing advanced long-range surveillance radar arrays to engage aircraft and theater-range missiles.",
        stats: { fp: 92, def: 94, spd: 45, rng: 96, tec: 95 },
        nato: "SA-21 Growler",
        specs: { missiles: "40N6E extreme-range", range: "400 km", radar: "48Ya6 Podlet-K1", ceiling: "30,000 m" },
        citation: "RUSI Tactical Air Defence and EW Systems Analysis, 2023"
    },
    {
        rank: 13,
        name: "Tornado-S",
        country: "RU",
        type: "Upgraded Precision MLRS Launcher",
        description: "Russia's most accurate rocket artillery system, firing satellite-guided 300mm rockets that can precisely strike individual buildings from 120 km away — far beyond the range of most Ukrainian counter-battery defenses. Modernized heavy 300mm multiple rocket launcher deploying GLONASS satellite-guided projectiles to execute deep counter-battery precision fire missions.",
        stats: { fp: 94, def: 42, spd: 65, rng: 88, tec: 85 },
        nato: "Tornado-S",
        specs: { weight: "43.7 tons", rocket: "300mm guided projectiles", range: "120 km", chassis: "MAZ-79111 8x8 Truck" },
        citation: "IISS Military Balance 2024, Ground Rocket Artillery, p. 194"
    },
    {
        rank: 14,
        name: "Zircon (Tsirkon)",
        country: "RU",
        type: "Hypersonic Cruise Missile",
        description: "Russia claims this scramjet-powered cruise missile reaches Mach 9 — nine times the speed of sound; Western analysts assess Mach 4–6 terminal speed. Russia has fired Zircons against Ukrainian infrastructure from Black Sea warships since late 2024. Scramjet-powered maneuvering cruise missile designed to neutralize naval and land targets at extreme speed.",
        stats: { fp: 100, def: 42, spd: 100, rng: 95, tec: 98 },
        nato: "SS-N-33 Zircon",
        specs: { speed: "Mach 9 claimed (Western est. Mach 4–6)", payload: "350 kg Warhead", range: "1,000 km", propulsion: "Scramjet" },
        citation: "CSIS Missile Threat — Emerging Hypersonic Capabilities, 2024"
    },
    {
        rank: 14,
        name: "Kinzhal (Kh-47M2)",
        country: "RU",
        type: "Aero-ballistic Hypersonic Missile",
        description: "An air-launched missile dropped from a modified MiG-31K fighter. Russia claims it flies at Mach 10; Western analysts (RUSI, RAND) assess Mach 4–5 in its terminal phase. Ukraine successfully intercepted Kinzhal missiles using US-supplied Patriot air defense systems in May 2023. Air-launched ballistic missile executing maneuvering evasive dives at high terminal velocity.",
        stats: { fp: 98, def: 42, spd: 100, rng: 98, tec: 96 },
        nato: "AS-24 Killjoy",
        specs: { speed: "Mach 10 claimed (Western est. Mach 4–5)", launch: "MiG-31K Jet Interceptor", range: "2,000 km", warhead: "500 kg HE-Fragmentation" },
        citation: "CSIS Missile Threat — Kinzhal Ballistic Interceptor Missile Profile, 2024"
    },
    {
        rank: 8,
        name: "Bayraktar TB2",
        country: "UA",
        type: "Medium-Altitude Long-Endurance Strike UAV",
        description: "A Turkish-made armed drone flown by Ukraine that became a symbol of the war — it hovers up to 27 hours above the battlefield and fires precision-guided bombs at tanks, ships, and artillery below. In the early weeks of the 2022 invasion it destroyed hundreds of Russian vehicles and struck and damaged Russia's patrol boat Vasily Bykov during the Snake Island operation. Medium-altitude long-endurance unmanned combat aerial vehicle carrying four MAM-L/C laser-guided bombs, operated via encrypted datalink with electro-optical/infrared targeting.",
        stats: { fp: 62, def: 22, spd: 68, rng: 78, tec: 88 },
        nato: "N/A",
        specs: { weight: "650 kg MTOW", speed: "222 km/h", endurance: "27 hours", payload: "4× MAM-L/C guided bombs" },
        citation: "Oryx Conflict Intelligence — Bayraktar TB2 Ukrainian Air Force Loss Inventory, 2024"
    },
    {
        rank: 12,
        name: "HIMARS M142",
        country: "UA",
        type: "Precision Multiple Launch Rocket System",
        description: "An American rocket artillery system mounted on a truck that fires GPS-guided rockets from 80–92 km away — far beyond Russian counter-battery range — and can relocate in minutes to avoid return fire. When Ukraine received HIMARS in summer 2022, it destroyed dozens of Russian ammunition depots that had supplied front-line artillery for months. Light wheeled precision multiple launch rocket system firing six GMLRS GPS-guided rockets (92 km) or one ATACMS ballistic missile (300 km+).",
        stats: { fp: 88, def: 42, spd: 78, rng: 85, tec: 92 },
        nato: "N/A",
        specs: { weight: "16.2 tons combat", rockets: "6× GMLRS (92 km) or 1× ATACMS (300 km)", speed: "94 km/h road", crew: "3" },
        citation: "CSIS Missile Defense Project — M142 HIMARS in Ukraine: Strike Capability Assessment, 2024"
    },
    {
        rank: 13,
        name: "R-360 Neptune",
        country: "UA",
        type: "Anti-Ship Cruise Missile",
        description: "A Ukrainian-designed cruise missile that flies low over the sea to avoid radar detection — Ukraine fired two at the Moskva, Russia's Black Sea Fleet flagship, on 13 April 2022, sinking the largest warship destroyed in combat since World War II. Developed by Kyiv's Luch Design Bureau, the Neptune represents Ukraine's most consequential domestically-produced weapon of the war. Subsonic sea-skimming cruise missile using the ARGS-54 active radar seeker and inertial navigation for autonomous terminal guidance against surface combatants.",
        stats: { fp: 90, def: 15, spd: 62, rng: 88, tec: 88 },
        nato: "N/A",
        specs: { weight: "870 kg", warhead: "150 kg HEAT", range: "280–400 km", guidance: "ARGS-54 Active Radar + INS" },
        citation: "IISS Strategic Survey — Black Sea Fleet Maritime Strike Operations, 2024"
    },
    {
        rank: 7,
        name: "T-64BV",
        country: "UA",
        type: "Main Battle Tank",
        description: "Ukraine's most numerous main battle tank — a 1970s Soviet-designed machine continuously upgraded with explosive reactive armor, still fighting on the front lines against Russia's more modern T-72 and T-80 variants. The T-64 was designed at the Kharkiv Morozov Design Bureau in Ukraine, making it the only Soviet-era main battle tank designed on Ukrainian soil — now defending it. Main battle tank of the Ukrainian Ground Forces fitted with Kontakt-1 ERA and a 125mm smoothbore gun.",
        stats: { fp: 72, def: 65, spd: 60, rng: 48, tec: 58 },
        nato: "N/A",
        specs: { weight: "38 tons", armaments: "125mm 2A46 Smoothbore Gun", armor: "Kontakt-1 ERA + Composite", speed: "60 km/h" },
        citation: "IISS Military Balance 2024, Ukrainian Ground Forces Equipment, p. 108"
    },
    {
        rank: 14,
        name: "Patriot PAC-3",
        country: "UA",
        type: "Long-Range Air & Missile Defense System",
        description: "The American Patriot air defense system, provided to Ukraine by the US and Germany, uses phased-array radar to track and shoot down ballistic missiles, cruise missiles, and aircraft at long range using hit-to-kill interceptors. In May 2023 a Ukrainian Patriot battery shot down Russian Kinzhal hypersonic missiles — the world's first combat intercept of that weapon type. Mobile theater air and missile defense system using the AN/MPQ-65 phased array radar and PAC-3 MSE hit-to-kill interceptors engaging ballistic missiles at 60+ km range.",
        stats: { fp: 88, def: 80, spd: 42, rng: 90, tec: 95 },
        nato: "N/A",
        specs: { interceptors: "16× PAC-3 MSE Hit-to-Kill", range: "60+ km (ballistic), 150 km (aircraft)", radar: "AN/MPQ-65 Phased Array", crew: "90 per battery" },
        citation: "Congressional Research Service — Patriot Missile Systems for Ukraine, 2024"
    },
    {
        rank: 5,
        name: "Baba Yaga Vampire",
        country: "UA",
        type: "Heavy Strike Hexacopter UAV",
        description: "Ukraine's most prolific battlefield drone of 2025 — a six-rotor heavy-lift hexacopter nicknamed 'Baba Yaga' after a fearsome witch of Slavic folklore, built by the Ukrainian company SkyFall. It carries grenades, mortar bombs, and anti-tank mines, dropping them precisely into Russian trenches and vehicles at night using thermal cameras. Ukrainian forces logged 2.5 million documented combat missions with Vampire-class drones in 2025, more than any other weapon platform in the war.",
        stats: { fp: 70, def: 12, spd: 65, rng: 42, tec: 72 },
        nato: "N/A",
        specs: { weight: "~30 kg MTOW", payload: "Up to 15 kg bombs/mines", speed: "65 km/h", range: "Up to 60 km" },
        citation: "RNBO Ukraine — Vampire Drone 2025 Combat Operations Summary; Forbes, Dec 2025; NV.ua, Dec 2025"
    },
    {
        rank: 11,
        name: "FAB-500 UMPK",
        country: "RU",
        type: "Precision Glide Bomb System",
        description: "Russia's most-used ground-attack weapon of 2024–2025 — a Soviet-era 500 kg iron bomb fitted with a cheap GPS navigation module and folding wings called the UMPK kit, transforming a dumb gravity bomb into a precision glide weapon. Dropped by Su-34 strike jets (also in this deck) from 60–70 km away — safely beyond most Ukrainian air defense range — Russia deploys approximately 3,500 UMPK-equipped bombs per month. The kit costs a fraction of Western precision munitions, making it one of the most cost-effective battlefield weapons of the modern era.",
        stats: { fp: 92, def: 5, spd: 75, rng: 72, tec: 80 },
        nato: "N/A",
        specs: { weight: "~640 kg total", warhead: "500 kg HE blast/penetrating", range: "60–70 km glide range", guidance: "GLONASS GPS + inertial navigation" },
        citation: "CSIS Missile Threat — UMPK Glide Bomb Profile, 2024; The Aviationist, Nov 2024; Kyiv Independent, 2025"
    },
    {
        rank: 8,
        name: "2S22 Bohdana",
        country: "UA",
        type: "Self-Propelled 155mm Howitzer",
        description: "Ukraine's proudest domestic artillery achievement — a 155mm self-propelled howitzer built entirely in Ukrainian factories on a six-wheel-drive KrAZ truck chassis, firing NATO-standard shells up to 60 km. Unlike Soviet-era artillery, the Bohdana can fire Western GPS-guided shells for precision strikes. Ukraine produced 154 Bohdana howitzers in 2024 alone — the strongest evidence that Ukrainian defence manufacturing survived and expanded under wartime conditions. Named after the Ukrainian word for 'gift of God.'",
        stats: { fp: 78, def: 45, spd: 55, rng: 72, tec: 68 },
        nato: "N/A",
        specs: { weight: "28 tons", armaments: "155mm/52 caliber howitzer", speed: "80 km/h road", range: "42–60 km (GPS shells: 70+ km)" },
        citation: "Army Recognition — Ukraine 2S22 Bohdana SPH Production Summary, 2024; Zelensky statement, Dec 2024"
    },
    {
        rank: 9,
        name: "Magura V5",
        country: "UA",
        type: "Autonomous Naval Strike Drone",
        description: "An 18-foot unmanned speedboat packed with 320 kg of explosives — Ukraine's sea drone programme that single-handedly forced Russia's Black Sea Fleet to withdraw from Crimean ports. In February 2024, Magura V5s became the first naval drones in combat history to sink enemy warships, destroying a Russian guided-missile corvette and a 4,000-ton landing ship. Travelling up to 833 km at 42 knots, these drones conduct autonomous strike missions using onboard cameras. USNI Proceedings called the programme 'a Black Sea equaliser.'",
        stats: { fp: 82, def: 8, spd: 70, rng: 85, tec: 88 },
        nato: "N/A",
        specs: { weight: "1,100 kg loaded", payload: "320 kg explosive warhead", speed: "42 knots (78 km/h)", range: "833 km" },
        citation: "USNI Proceedings — Ukraine's Magura Naval Drones: Black Sea Equalizers, Sep 2025; Army Recognition, Aug 2024"
    },
    {
        rank: 12,
        name: "Kh-101",
        country: "RU",
        type: "Air-Launched Strategic Cruise Missile",
        description: "Russia's most-fired long-range weapon of the entire war — a stealthy air-launched cruise missile carried by Tu-95MS 'Bear' and Tu-160 'Blackjack' strategic bombers, fired over 1,000 times against Ukrainian cities, power plants, and infrastructure since 2022. While Kinzhal and Zircon receive media attention, the Kh-101 is statistically responsible for the bulk of Russian long-range infrastructure destruction in Ukraine. It flies terrain-hugging routes at subsonic speed on a pre-programmed path, making it difficult to intercept without radar coverage along the entire flight path.",
        stats: { fp: 88, def: 20, spd: 58, rng: 93, tec: 85 },
        nato: "AS-23A Kodiak",
        specs: { weight: "2,400 kg", warhead: "450 kg HE penetrating", speed: "Mach 0.6–0.78 (subsonic)", range: "2,500–3,500 km" },
        citation: "CSIS Missile Threat — Kh-101/Kh-102 Air-Launched Cruise Missile Profile, 2024; GlobalSecurity.org"
    },
    {
        rank: 8,
        name: "M2 Bradley",
        country: "UA",
        type: "Tracked Infantry Fighting Vehicle",
        description: "The American fighting vehicle that Ukrainian crews made famous in close fights around Avdiivka. It carries six soldiers, a fast 25 mm chain gun and two TOW missiles that can stop a tank from three kilometres away. Its thermal sights let the crew see first at night. ODIN describes the base M2; Ukraine uses the later M2A2 ODS.",
        stats: { fp: 72, def: 55, spd: 62, rng: 60, tec: 80 },
        nato: "N/A",
        specs: { weight: "22.6 tons", armaments: "25 mm M242, 2 x BGM-71 TOW, 7.62 mm M240C", speed: "68 km/h road", seats: "3 crew + 6 soldiers" },
        citation: "US Army ODIN Worldwide Equipment Guide: M2 Bradley; Oryx for the variant in Ukraine"
    },
    {
        rank: 8,
        name: "Stugna-P",
        country: "UA",
        type: "Anti-Tank Missile Team",
        description: "Ukraine's own laser-guided anti-tank missile, also called Skif. The launcher stands on a tripod while the crew sits up to 50 metres away with a remote control and a screen, so return fire hits an empty launcher. Its RK-2S tandem warhead goes through about 800 mm of armour.",
        stats: { fp: 80, def: 15, spd: 22, rng: 70, tec: 74 },
        nato: "N/A",
        specs: { weight: "92.5 kg with launcher", armaments: "130 or 152 mm laser-guided missile", range: "5 km by day, 3 km at night", crew: "3" },
        citation: "US Army ODIN Worldwide Equipment Guide: Stugna-P (Skif); Militarnyi"
    },
    {
        rank: 8,
        name: "Flakpanzer Gepard",
        country: "UA",
        type: "Self-Propelled Anti-Aircraft Gun",
        description: "A German Cold War anti-aircraft tank that turned out to be one of the best answers to cheap drones. Its radar finds targets 15 km out, and twin 35 mm guns fire 1,100 rounds a minute, far cheaper than a missile. Ukraine uses it to protect cities, power stations and troops from Shahed-type drones.",
        stats: { fp: 62, def: 50, spd: 58, rng: 55, tec: 72 },
        nato: "N/A",
        specs: { weight: "47.5 tons", armaments: "2 x 35 mm Oerlikon", speed: "65 km/h road", radar: "15 km search range" },
        citation: "US Army ODIN Worldwide Equipment Guide: Flakpanzer Gepard"
    },
    {
        rank: 3,
        name: "Leleka-100M2R",
        country: "UA",
        type: "Reconnaissance UAV",
        description: "A small Ukrainian fixed-wing spotter drone named after the stork. It circles for up to five hours with a zoom and a thermal camera, finds targets and corrects artillery fire. The M2R version switches to inertial navigation when satellite signals are jammed.",
        stats: { fp: 15, def: 12, spd: 42, rng: 74, tec: 76 },
        nato: "N/A",
        specs: { weight: "12 kg take-off", wingspan: "3.3 m", speed: "60-70 km/h cruise", endurance: "5 h, 55 km video link" },
        citation: "US Army ODIN Worldwide Equipment Guide: Leleka-100M2R"
    },
    {
        rank: 8,
        name: "BMD-4",
        country: "RU",
        type: "Airborne Infantry Fighting Vehicle",
        description: "The Russian airborne troops' fighting vehicle: light enough to drop by parachute, able to swim, and armed like a much bigger machine with a 100 mm gun, a 30 mm autocannon and gun-launched missiles. The price is thin armour. Most of those seen in Ukraine are the modernised BMD-4M.",
        stats: { fp: 76, def: 32, spd: 70, rng: 62, tec: 72 },
        nato: "N/A",
        specs: { weight: "13.5 tons", armaments: "100 mm 2A70, 30 mm 2A72, Arkan missile", speed: "70 km/h road", seats: "3 crew + 6 soldiers" },
        citation: "US Army ODIN Worldwide Equipment Guide: BMD-4; Oryx for the variant in Ukraine"
    },
    {
        rank: 8,
        name: "9M133 Kornet",
        country: "RU",
        type: "Anti-Tank Missile Team",
        description: "Russia's heavy portable anti-tank missile. It rides a laser beam to targets up to about five kilometres away, and its tandem warhead is built to defeat reactive armour. A thermobaric version is used against bunkers and buildings. A trained crew sets it up in under a minute.",
        stats: { fp: 86, def: 15, spd: 22, rng: 72, tec: 72 },
        nato: "AT-14 Spriggan",
        specs: { weight: "63.7 kg with tripod", armaments: "Tandem HEAT or thermobaric missile", range: "100 m to 5 km", crew: "2 (3 in this game)" },
        citation: "US Army ODIN Worldwide Equipment Guide: 9M133 Kornet"
    },
    {
        rank: 6,
        name: "9K333 Verba",
        country: "RU",
        type: "Portable Air Defence Missile",
        description: "Russia's newest shoulder-fired anti-aircraft missile. Its seeker looks in three bands at once, which makes it harder to fool with flares and better at finding faint targets such as drones.",
        stats: { fp: 48, def: 12, spd: 24, rng: 58, tec: 80 },
        nato: "SA-29",
        specs: { weight: "18 kg", warhead: "1.5 kg blast-fragmentation", range: "6 km", ceiling: "4.5 km" },
        citation: "US Army ODIN Worldwide Equipment Guide: 9K333 Verba"
    },
    {
        rank: 3,
        name: "ZALA 421-16E2",
        country: "RU",
        type: "Reconnaissance UAV",
        description: "A quiet Russian flying-wing spotter drone. It stays up for more than four hours, finds targets for artillery and Lancet drones, and films the result. Ukrainian air defence and interceptor drones hunt it because its absence blinds the guns behind it.",
        stats: { fp: 15, def: 12, spd: 48, rng: 72, tec: 72 },
        nato: "N/A",
        specs: { weight: "7.5 kg", wingspan: "2.8 m", speed: "up to 110 km/h", endurance: "4+ h" },
        citation: "US Army ODIN Worldwide Equipment Guide: ZALA 421-16E2; Militarnyi"
    },
    {
        rank: 9,
        name: "2S19M2 Msta-SM2",
        country: "RU",
        type: "Self-Propelled 152mm Howitzer",
        description: "The backbone of Russian tube artillery: a tracked, turreted 152 mm howitzer with automated fire control that can fire up to ten rounds a minute. It uses ordinary high-explosive shells as well as the laser-guided Krasnopol, usually with a drone finding the target.",
        stats: { fp: 80, def: 48, spd: 48, rng: 70, tec: 68 },
        nato: "N/A",
        specs: { weight: "43.2 tons", armaments: "152 mm 2A64 howitzer, 12.7 mm NSV", speed: "60 km/h road", range: "24.7 km, 29 km base-bleed" },
        citation: "US Army ODIN Worldwide Equipment Guide: 2S19M2 (Msta-SM2)"
    }
];

const STAT_MAPPINGS = {
    fp: "FIREPOWER",
    def: "DEFENSE",
    spd: "SPEED",
    rng: "RANGE",
    tec: "TECH LEVEL"
};

// ── AUDIO ENGINE (Web Audio API) ──
const AudioController = {
    ctx: null,

    async init() {
        if (!this.ctx) {
            this.ctx = new (window.AudioContext || window.webkitAudioContext)();
        }
        if (this.ctx.state === 'suspended') {
            await this.ctx.resume();
        }
    },

    async playTone(freq, type, duration, vol) {
        try {
            await this.init();
            const osc = this.ctx.createOscillator();
            const gain = this.ctx.createGain();
            
            osc.type = type || 'sine';
            osc.frequency.setValueAtTime(freq, this.ctx.currentTime);
            
            gain.gain.setValueAtTime(vol || 0.1, this.ctx.currentTime);
            gain.gain.exponentialRampToValueAtTime(0.0001, this.ctx.currentTime + duration);
            
            osc.connect(gain);
            gain.connect(this.ctx.destination);
            
            osc.start();
            osc.stop(this.ctx.currentTime + duration);
        } catch (e) {
            // Audio blocked/unsupported
        }
    },

    beep() { this.playTone(880, 'sine', 0.1, 0.05); },
    draw() { this.playTone(440, 'triangle', 0.15, 0.08); },
    win() {
        this.playTone(587.33, 'sine', 0.1, 0.05);
        setTimeout(() => this.playTone(880, 'sine', 0.25, 0.05), 100);
    },
    lose() {
        this.playTone(349.23, 'sawtooth', 0.15, 0.04);
        setTimeout(() => this.playTone(220, 'sawtooth', 0.3, 0.04), 120);
    },
    war() {
        this.playTone(180, 'square', 0.4, 0.1);
        setTimeout(() => this.playTone(180, 'square', 0.4, 0.1), 150);
    }
};
