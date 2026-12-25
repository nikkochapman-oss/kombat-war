// Saved battle and settings. Storage may be missing, full or blocked (a sandboxed frame throws on the first touch
// of localStorage), so every access is guarded and the game simply plays on without saving.
/* global Client, BATTLE_SIZES, KINDS, FORCES, MAPS, MISSIONS, newBattle, newCampaign */
Client.createStorage = () => {
    const BATTLE_KEY = 'kombat-3d-1';
    const CAMPAIGN_BATTLE_KEY = 'kombat-3d-campaign-battle'; // apart, so that a single battle never costs a campaign its own
    const CAMPAIGN_KEY = 'kombat-3d-campaign';
    const SETTINGS_KEY = 'kombat-3d-prefs';

    function read(key) {
        try {
            return JSON.parse(localStorage.getItem(key));
        } catch {
            return null;
        }
    }

    function write(key, value) {
        try {
            localStorage.setItem(key, JSON.stringify(value));
        } catch {
            // Nothing to do: the battle in memory is still fine.
        }
    }

    const typeOf = value => (Array.isArray(value) ? 'list' : typeof value);
    const isUnit = unit =>
        Boolean(KINDS[unit?.k] && Number.isFinite(unit.x) && Number.isFinite(unit.z) && unit.ammo);

    const hasSameFields = (saved, fresh) =>
        saved.v === fresh.v && Object.keys(fresh).every(name => typeOf(saved[name]) === typeOf(fresh[name]));

    /** Battles saved before there was a set-up phase only lack its field. */
    function upgrade(battle) {
        return battle?.v === 6 ? { ...battle, v: 7, setup: false } : battle;
    }

    /**
     * A save from other rules, or a damaged one, must never stop the page from starting. A fresh battle shows which
     * version and which fields the rules work with now.
     */
    function isIntact(battle) {
        if (!battle?.started) return false;
        const fresh = newBattle('UA');
        return (
            hasSameFields(battle, fresh) &&
            Boolean(MAPS[battle.map]) &&
            battle.units.every(isUnit) &&
            battle.sides.every(faction => FORCES[faction])
        );
    }

    function isCampaign(saved) {
        if (!saved) return false;
        const fresh = newCampaign(1);
        // These two are null or something else, whichever the campaign has come to.
        const { fighting, over, ...fields } = fresh;
        return (
            hasSameFields(saved, fields) &&
            saved.stage >= 0 &&
            saved.stage <= MISSIONS.length &&
            saved.army.every(unit => KINDS[unit?.k] && Number.isFinite(unit.hp) && Number.isFinite(unit.men)) &&
            saved.issued.every(kind => KINDS[kind])
        );
    }

    return {
        /** A single battle that is still going on, or null. */
        loadBattle() {
            const battle = upgrade(read(BATTLE_KEY));
            return isIntact(battle) && !battle.over ? battle : null;
        },
        /** The campaign's battle, which may be over but not settled yet, or null. */
        loadCampaignBattle() {
            const battle = upgrade(read(CAMPAIGN_BATTLE_KEY));
            return isIntact(battle) && battle.plan ? battle : null;
        },
        saveBattle: battle => write(battle.plan ? CAMPAIGN_BATTLE_KEY : BATTLE_KEY, battle),
        loadCampaign() {
            const campaign = read(CAMPAIGN_KEY);
            return isCampaign(campaign) ? campaign : null;
        },
        saveCampaign: campaign => write(CAMPAIGN_KEY, campaign),
        loadSettings() {
            const saved = read(SETTINGS_KEY);
            return {
                side: FORCES[saved?.side] ? saved.side : 'UA',
                isCampaign: Boolean(saved?.isCampaign), // what the player did last: the campaign or a single battle
                size: BATTLE_SIZES.includes(saved?.size) ? saved.size : 'full',
                map: MAPS[saved?.map] ? saved.map : 'river',
                mute: Boolean(saved?.mute),
            };
        },
        saveSettings: settings => write(SETTINGS_KEY, settings),
    };
};
