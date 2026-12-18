// Writes src/vocabulary.h, the phrase tables of the scanner, from vocabulary.json.
// Each phrase is lower case, with one space between words.
const fs = require('node:fs');
const path = require('node:path');

const root = path.resolve(__dirname, '..');
const vocabulary = JSON.parse(fs.readFileSync(path.join(root, 'vocabulary.json'), 'utf8'));

// The scanner symbol of each entry of vocabulary.json.
const SYMBOLS = {
  TEMPLATES_HEADER: ['templates', 'predicates'],
  FUNCTIONS_HEADER: ['functions'],
  ONTOLOGY_HEADER: ['ontology'],
  CONSTANTS_HEADER: ['constants'],
  PREFIXES_HEADER: ['prefixes'],
  PROPERTIES_HEADER: ['properties'],
  KNOWLEDGE_BASE: ['kb'],
  INCLUDES: ['includes'],
  INCLUDES_RESOURCES: ['resources'],
  INCLUDES_SCENARIOS: ['scenarios'],
  CONTRACT: ['contract'],
  STATES_THAT: ['states'],
  SCENARIO: ['scenario'],
  QUERY: ['query'],
  SECTION: ['section'],
  RULE: ['rule'],
  IS: ['is'],
  IF: ['if'],
  ONLY_IF: ['onlyIf'],
  AND: ['and'],
  OR: ['or'],
  ANY_OF: ['either', 'any', 'atLeastOne'],
  ALL_OF: ['all'],
  NOT_THE_CASE: ['not'],
  FOR_ALL_CASES: ['forAll'],
  IT_IS_THE_CASE: ['consequence'],
  MUST_NOT: ['mustNot'],
  UNKNOWN_WHETHER: ['unknownWhether'],
  FOR_WHICH: ['forWhich'],
  MINIMAL_CHANGE: ['flip'],
  SUCH_THAT: ['suchThat'],
  COLLECTION_OF: ['collectionOf'],
  COLLECTION_WHERE: ['collectionWhere'],
  AND_UNKNOWNS: ['unknowns'],
  AND_ANY_UNKNOWNS: ['anyUnknowns'],
  SYNONYM: ['synonym'],
  OPPOSITE: ['opposite'],
  ACCORDING_TO: ['accordingTo'],
  AS_STATED_IN: ['statedIn'],
  WITH_PROVENANCE: ['withProvenance'],
  CONFER: ['confer'],
  BECAUSE: ['because'],
  AT: ['at'],
  COMPARISON_PHRASE: ['comparison'],
  NEGATION_WORD: ['inlineNegation'],
  DEFINITE_ARTICLE: ['definite'],
  INDEFINITE_ARTICLE: ['indefinite'],
  QUANTIFIER: ['some', 'each'],
  PRONOUN: ['pronouns'],
  QUESTION_WORD: ['which', 'who', 'what', 'when', 'where'],
  BOOLEAN: ['boolFalse', 'boolTrue'],
};

// Headers that every language writes in English.
const ENGLISH = {
  FACTS_BACKGROUND: ['the facts background includes these resources'],
  ANNEXES: ['the annexes to the contract are'],
  PROLOG: ['prolog'],
};

const product = (...lists) => lists.reduce((all, list) => all.flatMap((a) => list.map((b) => `${a} ${b}`)));
const line = (symbol, phrase) => `    {${symbol}, ${JSON.stringify(phrase)}},`;

const languages = Object.entries(vocabulary);
const tables = languages.map(([code, words]) => {
  const rows = [];
  const add = (symbol, phrases) => rows.push(...phrases.map((phrase) => line(symbol, phrase)));
  for (const [symbol, keys] of Object.entries(SYMBOLS))
    add(
      symbol,
      keys.flatMap((key) => words[key]),
    );
  for (const [symbol, phrases] of Object.entries(ENGLISH)) add(symbol, phrases);
  const operations = ['sum', 'count', 'average', 'min', 'max', 'list'].flatMap((key) => words[key]);
  add('AGGREGATE_OF', product(words.isThe, operations, words.ofEach));
  add('EXPECTS', [...words.expects, ...product(words.expects, [...words.answers, ...words.changes])]);
  return `static const Phrase PHRASES_${code}[] = {\n${[...new Set(rows)].join('\n')}\n    {0, NULL},\n};\n`;
});

fs.writeFileSync(
  path.join(root, 'src/vocabulary.h'),
  `// Generated from vocabulary.json by scripts/vocabulary.js. Do not edit.

enum Language { ${languages.map(([code]) => `LANGUAGE_${code}`).join(', ')}, LANGUAGE_COUNT };

${tables.join('\n')}
static const Phrase *const PHRASES[LANGUAGE_COUNT] = {
${languages.map(([code]) => `    PHRASES_${code},`).join('\n')}
};

// The opening words of the language declaration, in the order of the languages.
static const char *const OPENERS[LANGUAGE_COUNT] = {
${languages.map(([, words]) => `    ${JSON.stringify(words.opener[0])},`).join('\n')}
};
`,
);
