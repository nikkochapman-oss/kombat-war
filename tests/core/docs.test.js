const test = require('node:test'), path = require('path'), { execFileSync } = require('child_process');

test('the tables in docs/RULES.md match the game data', () => {
    execFileSync(process.execPath, [path.join(__dirname, '..', '..', 'docs', 'generate-tables.js'), '--check']);
});
