// Saved battle and settings. Storage may be missing, full or blocked (a sandboxed frame throws on the first touch
// of localStorage), so every access is guarded and the game simply plays on without saving.
/* global Client, BATTLE_SIZES, KINDS, FORCES, newBattle */
Client.createStorage = () => {
    const BATTLE_KEY = 'kombat-3d-1';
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

    /**
     * A save from other rules, or a damaged one, must never stop the page from starting. A fresh battle shows which
     * version and which fields the rules work with now.
     */
    function isPlayable(battle) {
        if (!battle?.started || battle.over) return false;
        const fresh = newBattle('UA');
        return (
            battle.v === fresh.v &&
            Object.keys(fresh).every(name => typeOf(battle[name]) === typeOf(fresh[name])) &&
            battle.units.every(isUnit) &&
            battle.sides.every(faction => FORCES[faction])
        );
    }

    return {
        loadBattle() {
            const battle = read(BATTLE_KEY);
            return isPlayable(battle) ? battle : null;
        },
        saveBattle: battle => write(BATTLE_KEY, battle),
        loadSettings() {
            const saved = read(SETTINGS_KEY);
            return {
                side: FORCES[saved?.side] ? saved.side : 'UA',
                size: BATTLE_SIZES.includes(saved?.size) ? saved.size : 'full',
                mute: Boolean(saved?.mute),
            };
        },
        saveSettings: settings => write(SETTINGS_KEY, settings),
    };
};
