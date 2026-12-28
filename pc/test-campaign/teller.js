// Turns keys and names from the rules into sentences. Every word comes from pc/words, see build.sh.
window.createTeller = ({ words, book }) => {
    const { campaign, people: written } = words;
    let picture = null; // the newest one

    const capital = text => text.charAt(0).toUpperCase() + text.slice(1);
    const number = count => campaign.numbers[count] ?? String(count);
    const placeName = key => book.places[key].name;
    const personOf = id => picture.people[id - 1];
    const firstName = person => person.name.split(' ')[0];
    const traitOf = key => book.traits[key] || campaign.trait[key];

    /** {Name} in a text is {name} with a capital. */
    function fill(text, values = {}) {
        return text.replace(/{(\w+)}/g, (_, name) => {
            const key = name.charAt(0).toLowerCase() + name.slice(1);
            return key === name ? values[key] : capital(values[key]);
        });
    }

    /** What stands for somebody in a text: his first name, he, him and his. */
    function named({ isWoman, name }) {
        return { name: firstName({ name }), he: isWoman ? 'she' : 'he', him: isWoman ? 'her' : 'him', his: isWoman ? 'her' : 'his' };
    }

    const say = (key, values) => fill(campaign.page[key], values);
    const about = (text, person, values) => fill(text, { ...named(person), ...values });
    const listed = parts => (parts.length > 1 ? `${parts.slice(0, -1).join(', ')} and ${parts.at(-1)}` : parts[0] || '');
    const dateText = ([year, month, day]) => `${day} ${campaign.months[month - 1]} ${year}`;
    const daysAgo = days => (days === 0 ? say('dayToday') : days === 1 ? say('dayYesterday') : say('daysAgo', { count: number(days) }));
    const supplyText = (key, count) => `${number(count)} ${campaign.supply[key][count === 1 ? 'one' : 'many']}`;

    // ── What is known ──

    function reportText(report) {
        const seen = ['hasGuns', 'hasDrones', 'hasVehicles'].filter(what => report[what]).map(what => say(what));
        const lines = [
            say('seen', { source: campaign.source[report.source], days: daysAgo(report.daysOld), what: campaign.strength[report.strength] }),
            capital(`${say('dug', { what: campaign.works[report.works] })}.`),
        ];
        if (seen.length) lines.push(say('andSeen', { what: listed(seen) }));
        lines.push(campaign.age[report.age]);
        return lines.join(' ');
    }

    function newestReport(place) {
        return picture.reports.filter(report => report.place === place).reduce((best, report) => (!best || report.daysOld <= best.daysOld ? report : best), null);
    }

    /** Everything that prisoners have told us so far. */
    function toldByPrisoners() {
        const isTheirs = ({ source }) => source === 'prisoner';
        return [
            ...picture.reports.filter(isTheirs).map(report => say('toldAbout', { place: placeName(report.place), what: reportText(report) })),
            ...picture.warnings.filter(isTheirs).map(warningText),
            ...(picture.tipFrom === 'prisoner' ? [say('toldOfMan', { place: placeName(picture.tip) })] : []),
        ];
    }

    function warningText(warning) {
        const source = campaign.source[warning.source];
        const parts = [warning.target ? say('warnedPlace', { source, place: placeName(warning.target) }) : say('warnedRegion', { source, region: campaign.region[warning.region] })];
        if (warning.when) parts.push(say('warnedWhen', { what: campaign.when[warning.when] }));
        if (warning.strength) parts.push(say('warnedStrength', { what: campaign.strength[warning.strength] }));
        return parts.join(' ');
    }

    // ── News ──

    /** Who says that the important man is there, and since when. */
    const tipText = () => say('tip', { source: campaign.source[picture.tipFrom], days: daysAgo(picture.tipDaysOld) });

    /** What a piece of news is about, apart from places and people. */
    function subjectOf({ kind, supply, trait, request, count, together }) {
        if (together) return campaign.teamTrait[together][kind === 'teamEarned' ? 'earned' : 'lost'];
        if (supply) return supplyText(supply, count);
        if (trait) return traitOf(trait).name.toLowerCase();
        return request ? campaign.capability[request].name.toLowerCase() : '';
    }

    function newsText(news) {
        const person = news.person && personOf(news.person);
        const values = { what: subjectOf(news), count: number(news.count), team: number(news.count + 1), date: dateText(picture.date) };
        if (news.place) values.place = placeName(news.place);
        if (person) Object.assign(values, named(person));
        if (person?.carriesOf) values.other = firstName(personOf(person.carriesOf));
        return fill(campaign.news[news.kind], values);
    }

    /** One of the things that somebody written by hand says at such a moment, or nothing. */
    function lineOf(person, moment) {
        const lines = written[person.key]?.lines[moment];
        return lines ? lines[(person.id + picture.date[2]) % lines.length] : null; // another one tomorrow
    }

    return {
        words: campaign,
        told: words,
        book,
        look(newPicture) {
            picture = newPicture;
        },
        say, fill, about, capital, number, listed, dateText, supplyText, placeName, personOf, firstName, traitOf, reportText, newestReport, toldByPrisoners, warningText, tipText, newsText, lineOf,
    };
};
