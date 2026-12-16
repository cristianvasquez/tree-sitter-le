// Reads the words of Logical English.
//
// The same word is a keyword in one language and a plain word in another, and
// "and" groups conditions by the indentation of its line. So the scanner keeps
// the declared language and a stack of open groups of conditions. It also keeps
// the fixed words of the templates, to tell "a monthly income of" from "a person".

#include "tree_sitter/alloc.h"
#include "tree_sitter/parser.h"

// Editors compile this to WASM, where few functions of the C library exist:
// strchr and strstr do not.
#include <stddef.h>
#include <string.h>

// The order is the order of `externals` in grammar.js.
enum TokenType {
    HEADER_START, LABEL_START, SENTENCE_START, MODEL_START,
    GROUP_OPEN, GROUP_CLOSE, ALTERNATIVE_START,
    NEWLINE,
    WORD, NUMBER, DATE, DATE_TIME, STRING, URL, PREFIXED_NAME,
    DESIGNATOR, STOP, PLACE_OPEN, PLACE_CLOSE,
    TEMPLATE_COMMA, PROVENANCE_COMMA, PAREN_OPEN, BRACKET_OPEN,
    OPENER, TEMPLATES_HEADER, FUNCTIONS_HEADER, ONTOLOGY_HEADER,
    CONSTANTS_HEADER, PREFIXES_HEADER, PROPERTIES_HEADER,
    KNOWLEDGE_BASE, INCLUDES, INCLUDES_RESOURCES, INCLUDES_SCENARIOS,
    CONTRACT, STATES_THAT, SCENARIO, QUERY, SECTION, RULE,
    FACTS_BACKGROUND, ANNEXES, IS, IS_HEADER, IS_IRI,
    IF, ONLY_IF, AND, OR, INLINE_AND, INLINE_OR, ITEM_AND, ITEM_OR,
    ANY_OF, ALL_OF, NUMBERED_ANY_OF, NUMBERED_ALL_OF,
    NOT_THE_CASE, NUMBERED_NOT_THE_CASE,
    FOR_ALL_CASES, IT_IS_THE_CASE, MUST_NOT, UNKNOWN_WHETHER,
    FOR_WHICH, MINIMAL_CHANGE, AGGREGATE_OF, COLLECTION_OF,
    SUCH_THAT, COLLECTION_WHERE, PROLOG,
    EXPECTS, AND_UNKNOWNS, AND_ANY_UNKNOWNS, SYNONYM, OPPOSITE,
    ACCORDING_TO, AS_STATED_IN, WITH_PROVENANCE, CONFER, BECAUSE, AT,
    COMPARISON_PHRASE, NEGATION_WORD, DEFINITE_ARTICLE,
    INDEFINITE_ARTICLE, QUANTIFIER, PRONOUN, QUESTION_WORD, BOOLEAN,
    ERROR_SENTINEL,
    TOKEN_COUNT,
};

typedef struct {
    uint8_t symbol;
    const char *text;
} Phrase;

#include "vocabulary.h"

// ------------------------------------------------------------------- State

enum LevelKind { GROUP, CONSTRUCT, UNIVERSAL, ALTERNATIVES };

#define UNSET (-1)
#define MAX_LEVELS 64
#define MAX_INDENT 4000
#define MAX_PHRASES 240  // the state must fit in the buffer of tree-sitter

enum Place { NO_PLACE, PLACE_START, IN_PLACE };

// An open group of conditions. A line that starts with a connective belongs
// to the group when its indentation is greater than `floor`.
typedef struct {
    int16_t kind;
    int16_t floor;
    int16_t base;  // indentation of the connectives of the group
    int16_t item;  // ALTERNATIVES: indentation of the lines that start one
} Level;

typedef struct {
    uint8_t language;
    bool in_body;        // after "if", where connectives count
    bool numbered;       // the body has numbered conditions
    bool entry_pending;  // the next token starts a condition
    bool in_query;       // the next sentence is the goal of a query
    int16_t line_indent;
    int16_t entry_indent;
    int16_t root_base;
    bool in_templates;       // in a section that declares templates
    bool has_place;          // the template has a place between stars
    uint8_t place;           // enum Place
    uint8_t phrase_count;
    uint8_t template_start;  // phrase_count at the start of the template
    uint8_t depth;
    // Hashes, see "Words of the templates".
    uint16_t phrases[MAX_PHRASES];
    Level levels[MAX_LEVELS];
} Scanner;

_Static_assert(sizeof(Scanner) <= TREE_SITTER_SERIALIZATION_BUFFER_SIZE, "the state is too large");

static void reset_body(Scanner *s) {
    s->in_body = s->numbered = s->entry_pending = false;
    s->root_base = UNSET;
    s->entry_indent = 0;
    s->depth = 0;
}

static void start_body(Scanner *s) {
    s->in_body = s->entry_pending = true;
    s->numbered = false;
    s->root_base = UNSET;
    s->depth = 0;
}

static void push(Scanner *s, int kind, int floor, int base) {
    if (s->depth == MAX_LEVELS) return;
    s->levels[s->depth++] = (Level){(int16_t)kind, (int16_t)floor, (int16_t)base, UNSET};
}

static Level *top(Scanner *s) { return s->depth ? &s->levels[s->depth - 1] : NULL; }

static int16_t *base_of(Scanner *s) { return s->depth ? &top(s)->base : &s->root_base; }

// -------------------------------------------------------------- Characters

static bool is_space(int32_t c) {
    return c == ' ' || (c >= '\t' && c <= '\r') || c == 0xA0 || c == 0xFEFF || c == 0x2028 || c == 0x2029;
}

static bool is_digit(int32_t c) { return c >= '0' && c <= '9'; }

// Letters, digits and underscores. iswalpha depends on the locale, so the
// ranges above ASCII are written here: all but punctuation and symbols.
static bool is_word_char(int32_t c) {
    if (c < 0x80) return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || is_digit(c) || c == '_';
    if (c < 0xC0) return c == 0xAA || c == 0xB2 || c == 0xB3 || c == 0xB5 || c == 0xB9 || c == 0xBA || (c >= 0xBC && c <= 0xBE);
    if (c == 0xD7 || c == 0xF7) return false;
    if (c >= 0x2000 && c < 0x2C00) {
        return (c >= 0x2070 && c <= 0x209C) || (c >= 0x2100 && c < 0x2190);
    }
    return !(c >= 0x3000 && c <= 0x3004) && !(c >= 0x3008 && c <= 0x3020) && c != 0xFEFF;
}

static bool is_letter(int32_t c) { return is_word_char(c) && !is_digit(c); }

static bool is_apostrophe(int32_t c) { return c == '\'' || c == 0x2019; }

static int32_t fold(int32_t c) {
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c == 0x2019) return '\'';
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) return c + 32;
    if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177)) return c | 1;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E)) return c + (c & 1);
    return c;
}

// ------------------------------------------------------------------ Buffer

// Folded text in UTF-8, with one space between words.
typedef struct {
    char text[256];
    unsigned size;
    bool overflow;
} Buffer;

static void append(Buffer *b, int32_t c) {
    if (b->size + 5 > sizeof b->text) {
        b->overflow = true;
        return;
    }
    if (c < 0x80) {
        b->text[b->size++] = (char)c;
    } else if (c < 0x800) {
        b->text[b->size++] = (char)(0xC0 | (c >> 6));
        b->text[b->size++] = (char)(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        b->text[b->size++] = (char)(0xE0 | (c >> 12));
        b->text[b->size++] = (char)(0x80 | ((c >> 6) & 0x3F));
        b->text[b->size++] = (char)(0x80 | (c & 0x3F));
    } else {
        b->text[b->size++] = (char)(0xF0 | (c >> 18));
        b->text[b->size++] = (char)(0x80 | ((c >> 12) & 0x3F));
        b->text[b->size++] = (char)(0x80 | ((c >> 6) & 0x3F));
        b->text[b->size++] = (char)(0x80 | (c & 0x3F));
    }
    b->text[b->size] = 0;
}

// Whether the buffer ends with the words of a phrase.
static bool ends_with(const Buffer *b, const char *phrase) {
    unsigned n = (unsigned)strlen(phrase);
    return b->size >= n && memcmp(b->text + b->size - n, phrase, n) == 0 &&
           (b->size == n || b->text[b->size - n - 1] == ' ');
}

static bool phrase_ends(const Scanner *s, const Buffer *b, int symbol) {
    for (const Phrase *p = PHRASES[s->language]; p->text; p++) {
        if (p->symbol == symbol && ends_with(b, p->text)) return true;
    }
    return false;
}

static bool phrase_inside(const Scanner *s, const Buffer *b, int symbol) {
    for (const Phrase *p = PHRASES[s->language]; p->text; p++) {
        if (p->symbol != symbol) continue;
        unsigned n = (unsigned)strlen(p->text);
        for (unsigned i = 0; i + n <= b->size; i++) {
            if (memcmp(b->text + i, p->text, n) == 0) return true;
        }
    }
    return false;
}

// --------------------------------------------------- Words of the templates

// In "*a person* has a monthly income of *an amount*", "a monthly" is fixed
// text and "a person" is not. The scanner keeps a hash of each article with the
// next word outside the stars, and of the first word of each place. In a
// sentence, an article is a plain word when it starts such a fixed text. When
// the next word also starts a place, the article stays an article.

static uint16_t hash_phrase(const char *first, unsigned n, const char *second, unsigned m) {
    uint32_t h = 2166136261u;
    for (unsigned i = 0; i < n; i++) h = (h ^ (uint8_t)first[i]) * 16777619u;
    h = (h ^ ' ') * 16777619u;
    for (unsigned i = 0; i < m; i++) h = (h ^ (uint8_t)second[i]) * 16777619u;
    return (uint16_t)(h ^ (h >> 16));
}

static uint16_t hash_place(const char *word, unsigned n) { return hash_phrase("*", 1, word, n); }

static bool knows(const Scanner *s, uint16_t hash) {
    for (unsigned i = 0; i < s->phrase_count; i++) if (s->phrases[i] == hash) return true;
    return false;
}

static void learn(Scanner *s, uint16_t hash) {
    if (s->phrase_count < MAX_PHRASES && !knows(s, hash)) s->phrases[s->phrase_count++] = hash;
}

// Without stars, the articles of a template start its places: forget them.
static void end_template(Scanner *s) {
    if (!s->has_place) s->phrase_count = s->template_start;
    s->template_start = s->phrase_count;
    s->has_place = false;
    s->place = NO_PLACE;
}

// ------------------------------------------------------------------- Lexing

static void advance(TSLexer *lexer) { lexer->advance(lexer, false); }

static void advance_into(TSLexer *lexer, Buffer *b) {
    append(b, fold(lexer->lookahead));
    advance(lexer);
}

static void skip_spaces(TSLexer *lexer) {
    while (!lexer->eof(lexer) && is_space(lexer->lookahead)) advance(lexer);
}

static void skip_blanks(TSLexer *lexer) {
    while (lexer->lookahead == ' ' || lexer->lookahead == '\t') advance(lexer);
}

static bool at_line_end(TSLexer *lexer) {
    return lexer->lookahead == '\n' || lexer->lookahead == '\r' || lexer->eof(lexer);
}

// A word that is written against the next one, such as "l'" in "l'article".
static bool is_elision(const Scanner *s, const char *word) {
    static const char *const FRENCH[] = {"l'", "d'", "qu'", "n'", "s'", "j'", "c'", "m'", "t'", NULL};
    static const char *const ITALIAN[] = {"l'", "d'", "un'", "dell'", "all'", "dall'", "nell'", "sull'", NULL};
    const char *const *forms = s->language == LANGUAGE_fr ? FRENCH : s->language == LANGUAGE_it ? ITALIAN : NULL;
    for (; forms && *forms; forms++) {
        if (strcmp(*forms, word) == 0) return true;
    }
    return false;
}

static int best_exact(const Scanner *s, const char *text, const bool *valid) {
    for (const Phrase *p = PHRASES[s->language]; p->text; p++) {
        if (valid[p->symbol] && strcmp(p->text, text) == 0) return p->symbol;
    }
    return -1;
}

// Reads the rest of a word: letters and digits, joined by hyphens or
// apostrophes. A final 's is a word of its own. `mark` ends the token after
// each part, because a joining sign counts only before another part. With
// `elision`, the place after an elided word is also marked and reported there.
static void read_word(const Scanner *s, TSLexer *lexer, Buffer *b, bool mark, const bool *valid, int *elision) {
    unsigned start = b->size;
    for (;;) {
        while (is_word_char(lexer->lookahead)) advance_into(lexer, b);
        if (mark && !(elision && *elision >= 0)) lexer->mark_end(lexer);
        if (lexer->lookahead == '-') {
            Buffer saved = *b;
            advance_into(lexer, b);
            if (is_word_char(lexer->lookahead)) continue;
            *b = saved;
            b->overflow = true;  // the position is past the word: no longer phrase
            return;
        }
        if (is_apostrophe(lexer->lookahead)) {
            Buffer saved = *b;
            advance_into(lexer, b);
            if (elision && *elision < 0 && is_letter(lexer->lookahead) && is_elision(s, b->text + start)) {
                int symbol = best_exact(s, b->text + start, valid);
                *elision = symbol >= 0 ? symbol : WORD;
                if (mark) lexer->mark_end(lexer);
                continue;
            }
            if (is_word_char(lexer->lookahead)) {
                bool s_only = fold(lexer->lookahead) == 's';
                advance_into(lexer, b);
                if (!s_only || is_word_char(lexer->lookahead)) continue;
            }
            *b = saved;
            b->overflow = true;
            return;
        }
        return;
    }
}

// The words after the current position, for a decision that marks no token.
// Reads while the text can still become a phrase of one of the symbols.
// `start` holds the characters of the first word that the caller read.
static int peek_phrase(const Scanner *s, TSLexer *lexer, const Buffer *start, const bool *wanted) {
    Buffer b = {{0}, 0, false};
    if (start) b = *start;
    int found = -1;
    for (;;) {
        if (!is_word_char(lexer->lookahead) && !b.size) return found;
        read_word(s, lexer, &b, false, wanted, NULL);
        int symbol = best_exact(s, b.text, wanted);
        if (symbol >= 0) found = symbol;
        if (b.overflow) return found;
        bool longer = false;
        for (const Phrase *p = PHRASES[s->language]; p->text && !longer; p++) {
            longer = wanted[p->symbol] && strncmp(p->text, b.text, b.size) == 0 && p->text[b.size] == ' ';
        }
        if (!longer) return found;
        if (lexer->lookahead == ',') advance(lexer);
        if (!is_space(lexer->lookahead)) return found;
        skip_spaces(lexer);
        append(&b, ' ');
    }
}

// ----------------------------------------------------- Starts of sentences

// Reads to the colon that ends a header, and collects the words before it.
static bool read_to_colon(TSLexer *lexer, Buffer *b) {
    b->size = 0;
    b->text[0] = 0;
    for (;;) {
        if (lexer->eof(lexer)) return false;
        int32_t c = lexer->lookahead;
        if (c == ':') return true;
        if (c == '%' || c == '#' || c == ';' || c == '"') {
            // A name or a document can be a quoted text.
            if (c != '"') return false;
            advance(lexer);
            while (lexer->lookahead != '"') {
                if (at_line_end(lexer)) return false;
                advance(lexer);
            }
            advance(lexer);
            append(b, '"');
            continue;
        }
        if (c == '.') {
            advance(lexer);
            if (is_space(lexer->lookahead) || lexer->eof(lexer)) return false;
            append(b, '.');
            continue;
        }
        if (is_space(c)) {
            skip_spaces(lexer);
            if (b->size && lexer->lookahead != ':') append(b, ' ');
        } else if (c == ',') {
            advance(lexer);
            append(b, ' ');
            append(b, ',');
        } else {
            advance_into(lexer, b);
        }
        if (b->overflow) return false;
    }
}

static bool is_header_symbol(int symbol) {
    switch (symbol) {
        case TEMPLATES_HEADER: case FUNCTIONS_HEADER: case ONTOLOGY_HEADER: case CONSTANTS_HEADER:
        case PREFIXES_HEADER: case PROPERTIES_HEADER: case FACTS_BACKGROUND: case ANNEXES:
        case KNOWLEDGE_BASE: case CONTRACT: case SCENARIO: case QUERY: case SECTION: case RULE:
            return true;
        default:
            return false;
    }
}

// Whether the text after a header phrase makes it a header.
static bool verify_header(const Scanner *s, TSLexer *lexer, int symbol, bool first_on_line) {
    Buffer rest;
    rest.overflow = false;
    if (!read_to_colon(lexer, &rest)) return false;
    switch (symbol) {
        case KNOWLEDGE_BASE:
            return phrase_ends(s, &rest, INCLUDES) || phrase_ends(s, &rest, INCLUDES_RESOURCES) ||
                   phrase_ends(s, &rest, INCLUDES_SCENARIOS);
        case CONTRACT:
            return phrase_ends(s, &rest, STATES_THAT);
        case SCENARIO:
            return first_on_line && (phrase_ends(s, &rest, IS) || phrase_inside(s, &rest, AS_STATED_IN));
        case QUERY: case SECTION:
            return first_on_line && phrase_ends(s, &rest, IS);
        case RULE: {
            if (!rest.size) return false;
            if (phrase_inside(s, &rest, WITH_PROVENANCE)) return true;
            int spaces = 0;
            for (unsigned i = 0; i < rest.size; i++) spaces += rest.text[i] == ' ';
            return spaces < 4;
        }
        default:
            return rest.size == 0;
    }
}

// A sentence starts here. Only the words up to the colon tell a header from a
// sentence, so this emits a mark of no width, and the words are read after it.
static bool scan_start(Scanner *s, TSLexer *lexer, const bool *valid, bool first_on_line, int indent) {
    int32_t c = lexer->lookahead;
    if (c == '%' || c == '#') return false;
    if (c == '/') {
        advance(lexer);
        if (lexer->lookahead == '*') return false;
    }
    reset_body(s);
    if (first_on_line) s->line_indent = (int16_t)indent;

    int result = SENTENCE_START;
    Buffer b = {{0}, 0, false};
    while (is_word_char(lexer->lookahead)) {
        bool lower_case = lexer->lookahead == 'm';
        read_word(s, lexer, &b, false, valid, NULL);
        if (b.overflow) break;
        if (lower_case && valid[MODEL_START] && strcmp(b.text, "model") == 0 && is_space(lexer->lookahead)) {
            result = MODEL_START;
            break;
        }
        int found = -1;
        bool longer = false;
        for (int i = 0; i < LANGUAGE_COUNT; i++) {
            if (strcmp(OPENERS[i], b.text) == 0) found = OPENER;
            if (strncmp(OPENERS[i], b.text, b.size) == 0 && OPENERS[i][b.size] == ' ') longer = true;
        }
        for (const Phrase *p = PHRASES[s->language]; p->text; p++) {
            if (!is_header_symbol(p->symbol)) continue;
            if (strcmp(p->text, b.text) == 0) found = p->symbol;
            if (strncmp(p->text, b.text, b.size) == 0 && p->text[b.size] == ' ') longer = true;
        }
        if (found >= 0) {
            if (verify_header(s, lexer, found, first_on_line)) {
                result = found == RULE || found == SECTION || found == ANNEXES ? LABEL_START : HEADER_START;
            }
            break;
        }
        if (!longer || !is_space(lexer->lookahead)) break;
        skip_spaces(lexer);
        append(&b, ' ');
    }
    if (!valid[result]) {
        // A sentence where only a header can stand, or the reverse.
        if (result == SENTENCE_START || !valid[SENTENCE_START]) return false;
        result = SENTENCE_START;
    }
    if (result == HEADER_START) {
        end_template(s);
        s->in_templates = false;
    }
    if (result == SENTENCE_START && s->in_query) start_body(s);
    s->in_query = false;
    lexer->result_symbol = (TSSymbol)result;
    return true;
}

// ------------------------------------------------------ Groups of conditions

// Whether the buffer is the first word of a phrase of more words.
static bool starts_phrase(const Scanner *s, const Buffer *b, int symbol) {
    for (const Phrase *p = PHRASES[s->language]; p->text; p++) {
        if (p->symbol == symbol && strncmp(p->text, b->text, b->size) == 0 && p->text[b->size] == ' ') return true;
    }
    return false;
}

// Whether a universal waits for its consequence below other open groups.
static bool closes_cases(const Scanner *s, int32_t c) {
    if (!s->depth || s->levels[s->depth - 1].kind == UNIVERSAL) return false;
    bool first = false;
    for (const Phrase *p = PHRASES[s->language]; p->text; p++) {
        first |= p->symbol == IT_IS_THE_CASE && (c >= 0x80 || p->text[0] == (char)fold(c));
    }
    for (int i = s->depth - 1; first && i >= 0; i--) {
        if (s->levels[i].kind == UNIVERSAL) return true;
    }
    return false;
}

static bool group_token(Scanner *s, TSLexer *lexer, int symbol) {
    if (symbol == GROUP_CLOSE) s->depth--;
    lexer->result_symbol = (TSSymbol)symbol;
    return true;
}

// The zero-width token before a connective that starts a line, or -1.
static int before_connective(Scanner *s, int indent, const bool *valid) {
    Level *level = top(s);
    if (level && indent <= level->floor && valid[GROUP_CLOSE]) return GROUP_CLOSE;
    int16_t *base = base_of(s);
    if (*base == UNSET || indent <= *base || !valid[GROUP_OPEN]) {
        *base = (int16_t)indent;
        return -1;
    }
    push(s, GROUP, *base, indent);
    return GROUP_OPEN;
}

// The zero-width token before another word that starts a line, or -1: a line
// at the indentation of the first alternative starts the next one.
static int before_line(Scanner *s, int indent, const bool *valid) {
    int i = s->depth - 1;
    while (i >= 0 && s->levels[i].kind != ALTERNATIVES) i--;
    if (i < 0 || s->levels[i].item != indent) return -1;
    if (i < s->depth - 1) return valid[GROUP_CLOSE] ? GROUP_CLOSE : -1;
    if (!valid[ALTERNATIVE_START]) return -1;
    s->levels[i].base = UNSET;
    return ALTERNATIVE_START;
}

// ---------------------------------------------------------- Numbers and dates

static bool digits_at(const char *t, unsigned size, unsigned at, unsigned count) {
    if (at + count > size) return false;
    for (unsigned i = 0; i < count; i++) if (!is_digit(t[at + i])) return false;
    return true;
}

static bool is_date_text(const char *t, unsigned n) {
    return n == 10 && digits_at(t, n, 0, 4) && t[4] == '-' && digits_at(t, n, 5, 2) && t[7] == '-' && digits_at(t, n, 8, 2);
}

static bool is_dotted_date_text(const char *t, unsigned n) {
    return n == 10 && digits_at(t, n, 0, 2) && t[2] == '.' && digits_at(t, n, 3, 2) && t[5] == '.' && digits_at(t, n, 6, 4);
}

// 2018-06-29T10:30:00Z and 2018-06-29:00:00.
static bool is_date_time_text(const char *t, unsigned n) {
    if (n < 16 || !is_date_text(t, 10) || (t[10] != 't' && t[10] != ':') || !digits_at(t, n, 11, 2)) return false;
    unsigned i = 13, parts = 0;
    while (parts < 2 && i < n && t[i] == ':' && digits_at(t, n, i + 1, 2)) i += 3, parts++;
    if (!parts) return false;
    if (i + 1 < n && t[i] == '.' && is_digit(t[i + 1])) for (i++; i < n && is_digit(t[i]);) i++;
    if (i < n && t[i] == 'z') i++;
    else if (i < n && (t[i] == '+' || t[i] == '-') && digits_at(t, n, i + 1, 2) && i + 3 < n && t[i + 3] == ':' && digits_at(t, n, i + 4, 2)) i += 6;
    return i == n;
}

// 1,000,000.5 in English and Dutch, 1.000.000,5 in the other languages.
static bool is_number_text(const char *t, unsigned n, char group, char point) {
    unsigned i = 0;
    while (i < n && is_digit(t[i])) i++;
    if (i == 0 && !(point == '.' && t[0] == '.')) return false;
    if (i >= 1 && i <= 3) {
        while (i < n && t[i] == group && digits_at(t, n, i + 1, 3) && !(i + 4 < n && is_digit(t[i + 4]))) i += 4;
    }
    if (i < n && t[i] == point) {
        unsigned start = ++i;
        while (i < n && is_digit(t[i])) i++;
        if (i == start) return false;
    }
    if (i < n && t[i] == 'e') {
        i++;
        if (i < n && (t[i] == '+' || t[i] == '-')) i++;
        unsigned start = i;
        while (i < n && is_digit(t[i])) i++;
        if (i == start) return false;
    }
    return i == n;
}

// 1. and 2.2.1.
static bool is_designator_text(const char *t, unsigned n) {
    if (n < 2 || t[n - 1] != '.') return false;
    for (unsigned i = 0; i < n; i++) {
        if (t[i] == '.' ? i == 0 || t[i - 1] == '.' : !is_digit(t[i])) return false;
    }
    return true;
}

// The longest number, date or designator. Digits before a letter, as in
// "3rd", start a word: the result is then WORD, with the digits in the buffer.
static int scan_number(const Scanner *s, TSLexer *lexer, Buffer *b, const bool *valid, bool first_on_line) {
    bool english = s->language == LANGUAGE_en || s->language == LANGUAGE_nl;
    char group = english ? ',' : '.', point = english ? '.' : ',';
    int found = -1;
    while (b->size < 48) {
        int32_t c = lexer->lookahead;
        if (!is_digit(c) && (c <= 0 || c > 0x7F || !memchr(".,:-+eETZz", (int)c, 10))) break;
        advance_into(lexer, b);
        if (first_on_line && valid[DESIGNATOR] && is_designator_text(b->text, b->size) &&
            !is_digit(lexer->lookahead) && !at_line_end(lexer)) {
            lexer->mark_end(lexer);
            return DESIGNATOR;
        }
        if (is_word_char(lexer->lookahead)) continue;
        int symbol = is_date_time_text(b->text, b->size) ? DATE_TIME
            : is_date_text(b->text, b->size) || (s->language == LANGUAGE_de && is_dotted_date_text(b->text, b->size)) ? DATE
            : is_number_text(b->text, b->size, group, point) ? NUMBER : -1;
        if (symbol >= 0) {
            found = symbol;
            lexer->mark_end(lexer);
        }
    }
    if (found < 0 && b->size && is_digit(b->text[0])) return WORD;
    return found;
}

// --------------------------------------------------------------------- Words

static bool is_restricted(int symbol) {
    return symbol == IF || symbol == EXPECTS || symbol == IS || symbol == ANY_OF || symbol == ALL_OF || symbol == PROLOG;
}

// "if" inside a line. In some languages the word is often a plain word, as in
// Dutch "geldt als koopovereenkomst". Only the templates decide; this guesses.
static bool inline_if(Scanner *s, TSLexer *lexer) {
    if (s->language == LANGUAGE_en || s->language == LANGUAGE_de || s->language == LANGUAGE_pl) return true;
    skip_spaces(lexer);
    if (lexer->lookahead == ':') return true;
    if (s->language == LANGUAGE_nl || s->language == LANGUAGE_sv) {
        // A condition refers back: "als de persoon ...", "om X ...". Swedish
        // has no article to see, and "om" also means "about".
        bool capital = lexer->lookahead >= 'A' && lexer->lookahead <= 'Z';
        Buffer b = {{0}, 0, false};
        while (is_word_char(lexer->lookahead)) advance_into(lexer, &b);
        return (capital && b.size == 1) || (s->language == LANGUAGE_nl && (!strcmp(b.text, "de") || !strcmp(b.text, "het")));
    }
    // A later "if" that starts a line is the real one.
    bool line_start = false;
    for (unsigned n = 0; n < 2000 && !lexer->eof(lexer); n++) {
        int32_t c = lexer->lookahead;
        if (is_word_char(c)) {
            Buffer b = {{0}, 0, false};
            while (is_word_char(lexer->lookahead)) advance_into(lexer, &b);
            if (line_start && phrase_ends(s, &b, IF)) return false;
            line_start = false;
            continue;
        }
        advance(lexer);
        if (c == '\n') line_start = true;
        else if (!is_space(c)) line_start = false;
        if (c == '.' && is_space(lexer->lookahead)) return true;
    }
    return true;
}

// The symbol of a keyword that needs more context than its own words, or -1.
// The token already ends after the word, so this can read on.
static int resolve(Scanner *s, TSLexer *lexer, int symbol, const bool *valid, bool first_on_line) {
    switch (symbol) {
        case IS:
            if (valid[IS]) return IS;
            skip_spaces(lexer);
            if (valid[IS_HEADER]) return lexer->lookahead == ':' || lexer->lookahead == ',' ? IS_HEADER : -1;
            if (valid[IS_IRI]) {
                if (!is_letter(lexer->lookahead)) return -1;
                while (is_word_char(lexer->lookahead) || lexer->lookahead == '-' || lexer->lookahead == '+' || lexer->lookahead == '.') advance(lexer);
                if (lexer->lookahead != ':') return -1;
                advance(lexer);
                return is_word_char(lexer->lookahead) || lexer->lookahead == '/' ? IS_IRI : -1;
            }
            return -1;
        case IF:
            return first_on_line || inline_if(s, lexer) ? IF : -1;
        case EXPECTS:
            skip_spaces(lexer);
            return lexer->lookahead == '[' ? EXPECTS : -1;
        case PROLOG:
            skip_blanks(lexer);
            return at_line_end(lexer) || lexer->lookahead == '.' ? -1 : PROLOG;
        default:
            return symbol;
    }
}

// Changes the state for a keyword that opens a body or a group.
static void enter(Scanner *s, int symbol) {
    switch (symbol) {
        case IF: case ONLY_IF: case MUST_NOT:
            start_body(s);
            break;
        case QUERY:
            s->in_query = true;
            break;
        case TEMPLATES_HEADER: case FUNCTIONS_HEADER:
            s->in_templates = true;
            break;
        case NOT_THE_CASE:
            if (s->in_body) push(s, CONSTRUCT, s->line_indent, UNSET);
            s->entry_pending = true;
            break;
        case FOR_ALL_CASES:
            push(s, UNIVERSAL, s->line_indent, UNSET);
            s->entry_pending = true;
            break;
        case IT_IS_THE_CASE:
            *base_of(s) = UNSET;
            s->entry_pending = true;
            break;
        case SUCH_THAT: case COLLECTION_WHERE:
            push(s, CONSTRUCT, s->entry_indent, UNSET);
            s->entry_pending = true;
            break;
        case ANY_OF: case ALL_OF:
            push(s, ALTERNATIVES, s->line_indent, UNSET);
            s->entry_pending = true;
            break;
        case AND: case OR: case MINIMAL_CHANGE:
            s->entry_pending = true;
            break;
        default:
            break;
    }
}

// Whether an "and" inside a line surely joins two conditions: a construct
// follows it. A numbered condition can also end with it.
static int inline_connective(const Scanner *s, TSLexer *lexer, bool is_and, const bool *valid) {
    bool wanted[TOKEN_COUNT] = {false};
    bool new_line = false;
    while (!lexer->eof(lexer) && is_space(lexer->lookahead)) {
        new_line |= lexer->lookahead == '\n';
        advance(lexer);
    }
    if (s->numbered && new_line && is_digit(lexer->lookahead) && valid[is_and ? ITEM_AND : ITEM_OR]) return is_and ? ITEM_AND : ITEM_OR;
    wanted[NOT_THE_CASE] = wanted[FOR_ALL_CASES] = wanted[PROLOG] = true;
    if (valid[is_and ? AND : OR] && peek_phrase(s, lexer, NULL, wanted) >= 0) return is_and ? AND : OR;
    return is_and ? INLINE_AND : INLINE_OR;
}

// Whether the article at the start of `b` is fixed text of a template. In a
// template this learns it. `size` is the size of the article, whose token is
// already marked. `b` can hold the words after it.
static bool is_fixed_article(Scanner *s, TSLexer *lexer, Buffer *b, unsigned size) {
    bool elided = size && b->text[size - 1] == '\'';
    if (b->size == size) {
        if (!is_space(lexer->lookahead)) return false;
        skip_spaces(lexer);
        append(b, ' ');
        read_word(s, lexer, b, false, NULL, NULL);
    }
    unsigned start = elided ? size : size + 1, end = start;
    while (end < b->size && b->text[end] != ' ') end++;
    if (end <= start) return false;
    uint16_t hash = hash_phrase(b->text, size, b->text + start, end - start);
    if (!s->in_templates) return knows(s, hash) && !knows(s, hash_place(b->text + start, end - start));
    learn(s, hash);
    return false;
}

// `b` holds the first characters of the word when the caller read them.
static bool scan_word(Scanner *s, TSLexer *lexer, const bool *valid, Buffer *b, bool capital, bool first_on_line, bool recovery) {
    int elision = -1, best = -1;
    unsigned words = 0, best_size = 0;

    if (valid[OPENER] && !recovery) {
        // The declaration sets the language of the words after it.
        for (;;) {
            read_word(s, lexer, b, false, valid, NULL);
            for (int i = 0; i < LANGUAGE_COUNT; i++) {
                if (strcmp(OPENERS[i], b->text) == 0) {
                    s->language = (uint8_t)i;
                    lexer->mark_end(lexer);
                    lexer->result_symbol = OPENER;
                    return true;
                }
            }
            // The other headers are valid at the same place.
            bool longer = false;
            for (int i = 0; i < LANGUAGE_COUNT; i++) {
                longer |= strncmp(OPENERS[i], b->text, b->size) == 0 && OPENERS[i][b->size] == ' ';
            }
            int symbol = best_exact(s, b->text, valid);
            if (symbol >= 0) {
                best = symbol;
                lexer->mark_end(lexer);
            }
            for (const Phrase *p = PHRASES[s->language]; p->text; p++) {
                longer |= valid[p->symbol] && strncmp(p->text, b->text, b->size) == 0 && p->text[b->size] == ' ';
            }
            if (!longer || b->overflow || !is_space(lexer->lookahead)) break;
            skip_spaces(lexer);
            append(b, ' ');
        }
        if (best < 0) return false;
        enter(s, best);
        lexer->result_symbol = (TSSymbol)best;
        return true;
    }

    for (;;) {
        read_word(s, lexer, b, words == 0 || elision >= 0, valid, words == 0 ? &elision : NULL);
        words++;
        bool bare_id = words == 1 && capital && b->size == 1;
        if (bare_id) break;  // a variable such as A, E or O, not a keyword

        if (words == 1 && s->in_body && !recovery && elision < 0) {
            bool is_and = phrase_ends(s, b, AND), is_or = !is_and && phrase_ends(s, b, OR);
            if (is_and || is_or) {
                if (first_on_line && valid[is_and ? AND : OR]) {
                    s->entry_pending = true;
                    lexer->result_symbol = is_and ? AND : OR;
                    return true;
                }
                int in_line = is_and ? INLINE_AND : INLINE_OR, at_end = is_and ? ITEM_AND : ITEM_OR;
                if (valid[in_line] || valid[at_end] || valid[is_and ? AND : OR]) {
                    int symbol = valid[in_line] ? inline_connective(s, lexer, is_and, valid)
                        : valid[at_end] ? at_end : is_and ? AND : OR;
                    if (symbol == AND || symbol == OR) s->entry_pending = true;
                    lexer->result_symbol = (TSSymbol)symbol;
                    return true;
                }
            }
        }

        // The symbols that need a look at the text after them are tested by
        // `resolve`; the others end the token here.
        bool wanted[TOKEN_COUNT];
        memcpy(wanted, valid, sizeof wanted);
        wanted[IS] = valid[IS] || valid[IS_HEADER] || valid[IS_IRI];
        wanted[ANY_OF] = valid[ANY_OF] || valid[NUMBERED_ANY_OF];
        wanted[ALL_OF] = valid[ALL_OF] || valid[NUMBERED_ALL_OF];
        wanted[AND] = wanted[OR] = false;
        int symbol = b->overflow && words > 1 ? -1 : best_exact(s, b->text, wanted);
        if (symbol == ANY_OF || symbol == ALL_OF) {
            // A group ends its line, or has a colon.
            if (lexer->lookahead != ':' && !at_line_end(lexer)) symbol = -1;
            else if (s->numbered) symbol = symbol == ANY_OF ? NUMBERED_ANY_OF : NUMBERED_ALL_OF;
        } else if (symbol == NOT_THE_CASE && s->numbered && lexer->lookahead == ':') {
            symbol = NUMBERED_NOT_THE_CASE;
        }
        if (symbol >= 0 && !recovery && is_restricted(symbol) && words == 1 && (symbol != ANY_OF && symbol != ALL_OF)) {
            lexer->mark_end(lexer);
            Buffer before = *b;
            bool at_space = is_space(lexer->lookahead);
            int resolved = resolve(s, lexer, symbol, valid, first_on_line);
            if (resolved >= 0) {
                enter(s, resolved);
                lexer->result_symbol = (TSSymbol)resolved;
                return true;
            }
            // "expects answers" and "is the sum of each" go on with the word
            // at the current position; after another look ahead, stop here.
            if ((symbol != EXPECTS && symbol != IS) || !at_space || !is_word_char(lexer->lookahead)) break;
            *b = before;
            append(b, ' ');
            if (symbol == IS && valid[IS_IRI]) break;
            continue;
        }
        if (symbol >= 0) {
            best = symbol;
            best_size = b->size;
            elision = -1;
            lexer->mark_end(lexer);
        }

        // An address or a prefixed name, which its first word starts.
        if (words == 1 && best < 0 && lexer->lookahead == ':' && elision < 0) {
            advance(lexer);
            if (lexer->lookahead == '/' && valid[URL]) {
                advance(lexer);
                if (lexer->lookahead != '/') break;
                advance(lexer);
                bool any = false;
                while (!lexer->eof(lexer) && !is_space(lexer->lookahead)) {
                    int32_t c = lexer->lookahead;
                    advance(lexer);
                    if (c != '.' && c != ',' && c != ';' && c != ':') lexer->mark_end(lexer), any = true;
                }
                if (any) best = URL;
            } else if (is_word_char(lexer->lookahead) && valid[PREFIXED_NAME]) {
                while (is_word_char(lexer->lookahead) || lexer->lookahead == '.' || lexer->lookahead == '-') {
                    bool part = is_word_char(lexer->lookahead);
                    advance(lexer);
                    if (part) lexer->mark_end(lexer);
                }
                best = PREFIXED_NAME;
            }
            break;
        }
        if (b->overflow) break;

        bool longer = false;
        for (const Phrase *p = PHRASES[s->language]; p->text && !longer; p++) {
            longer = wanted[p->symbol] && strncmp(p->text, b->text, b->size) == 0 && p->text[b->size] == ' ';
        }
        if (!longer) break;
        // German, Danish and Polish write a comma before "dass", "at", "że".
        if (lexer->lookahead == ',' && s->language != LANGUAGE_en) advance(lexer);
        if (!is_space(lexer->lookahead)) break;
        skip_spaces(lexer);
        if (!is_word_char(lexer->lookahead)) break;
        append(b, ' ');
    }

    if (best < 0) {
        best = elision >= 0 ? elision : WORD;
        if (elision >= 0) while (best_size < b->size && b->text[best_size++] != '\'') {}
    }
    if (!valid[best]) return false;
    if (!recovery) {
        bool article = best == DEFINITE_ARTICLE || best == INDEFINITE_ARTICLE || best == QUANTIFIER;
        if (s->place == PLACE_START && !article) {
            if (s->in_templates && best == WORD) learn(s, hash_place(b->text, b->size));
            s->place = IN_PLACE;
        } else if (s->place == NO_PLACE && article && valid[WORD] && is_fixed_article(s, lexer, b, best_size)) {
            best = WORD;
        }
        enter(s, best);
    }
    lexer->result_symbol = (TSSymbol)best;
    return true;
}

// --------------------------------------------------------------- Punctuation

// "*a person*": the sign touches the first and the last word of the place.
// Other uses of the sign multiply.
static bool scan_place_open(TSLexer *lexer) {
    if (!is_word_char(lexer->lookahead)) return false;
    bool space = false;
    for (unsigned n = 0; n < 200; n++) {
        int32_t c = lexer->lookahead;
        if (c == '*') return !space;
        if (!is_word_char(c) && !is_space(c) && c != '-' && !is_apostrophe(c)) return false;
        if (lexer->eof(lexer)) return false;
        space = is_space(c);
        advance(lexer);
    }
    return false;
}

static bool scan_comma(Scanner *s, TSLexer *lexer, const bool *valid) {
    advance(lexer);
    lexer->mark_end(lexer);
    if (valid[TEMPLATE_COMMA]) {
        skip_blanks(lexer);
        // A comma inside a line belongs to the words of the template.
        if (!at_line_end(lexer) && lexer->lookahead != '*' && lexer->lookahead != '%' && lexer->lookahead != '#') return false;
        end_template(s);
        lexer->result_symbol = TEMPLATE_COMMA;
        return true;
    }
    if (!valid[PROVENANCE_COMMA]) return false;
    bool wanted[TOKEN_COUNT] = {false};
    wanted[ACCORDING_TO] = wanted[AS_STATED_IN] = wanted[BECAUSE] = wanted[CONFER] = true;
    skip_spaces(lexer);
    if (peek_phrase(s, lexer, NULL, wanted) < 0) return false;
    lexer->result_symbol = PROVENANCE_COMMA;
    return true;
}

static bool scan_string(TSLexer *lexer) {
    int32_t quote = lexer->lookahead;
    advance(lexer);
    while (lexer->lookahead != quote) {
        if (lexer->lookahead == '\\') advance(lexer);
        if (at_line_end(lexer)) return false;
        advance(lexer);
    }
    advance(lexer);
    lexer->mark_end(lexer);
    lexer->result_symbol = STRING;
    return true;
}

// ---------------------------------------------------------------------- Scan

static bool scan(Scanner *s, TSLexer *lexer, const bool *valid) {
    bool recovery = valid[ERROR_SENTINEL];
    lexer->mark_end(lexer);

    bool skipped = false, new_line = lexer->get_column(lexer) == 0;
    int indent = 0;
    while (!lexer->eof(lexer) && is_space(lexer->lookahead)) {
        int32_t c = lexer->lookahead;
        if (c == '\n' && valid[NEWLINE] && !recovery) {
            advance(lexer);
            lexer->mark_end(lexer);
            lexer->result_symbol = NEWLINE;
            return true;
        }
        if (c == '\n') new_line = true, indent = 0;
        else if (indent < MAX_INDENT) indent += c == '\t' ? 4 : c == ' ' ? 1 : 0;
        skipped = true;
        lexer->advance(lexer, true);
    }
    int32_t c = lexer->lookahead;

    if (lexer->eof(lexer)) {
        if (recovery) return false;
        if (valid[NEWLINE]) {
            lexer->result_symbol = NEWLINE;
            return true;
        }
        return s->depth && valid[GROUP_CLOSE] ? group_token(s, lexer, GROUP_CLOSE) : false;
    }

    if (!recovery && (valid[SENTENCE_START] || valid[HEADER_START] || valid[MODEL_START] || valid[LABEL_START])) {
        lexer->mark_end(lexer);
        return scan_start(s, lexer, valid, new_line, indent);
    }
    if (c == '%' || c == '#') return false;
    if (c == '/') return false;  // a comment or a division

    if (new_line) s->line_indent = (int16_t)indent;

    bool word = is_letter(c), capital = fold(c) != c;
    bool grouping = s->in_body && !recovery;
    Buffer b = {{0}, 0, false};

    // A full stop, a semicolon and a number of a condition end all groups.
    if (c == '.') {
        advance(lexer);
        if (is_space(lexer->lookahead) || lexer->eof(lexer)) {
            if (grouping && s->depth && valid[GROUP_CLOSE]) return group_token(s, lexer, GROUP_CLOSE);
            if (!valid[STOP]) return false;
            lexer->mark_end(lexer);
            reset_body(s);
            end_template(s);
            lexer->result_symbol = STOP;
            return true;
        }
        if (!is_digit(lexer->lookahead) || !skipped || !valid[NUMBER]) return false;
        append(&b, '.');
        int symbol = scan_number(s, lexer, &b, valid, false);
        if (symbol != NUMBER) return false;
        lexer->result_symbol = NUMBER;
        return true;
    }
    if (c == ';') {
        return grouping && s->numbered && s->depth && valid[GROUP_CLOSE] ? group_token(s, lexer, GROUP_CLOSE) : false;
    }

    // "it is the case that" closes the groups inside the cases of a universal.
    // It is tested before the token is marked. When only its first words are
    // here, they become one word.
    if (grouping && word && valid[GROUP_CLOSE] && !valid[IT_IS_THE_CASE] && closes_cases(s, c)) {
        bool wanted[TOKEN_COUNT] = {false};
        wanted[IT_IS_THE_CASE] = true;
        while (is_word_char(lexer->lookahead)) advance_into(lexer, &b);
        if (starts_phrase(s, &b, IT_IS_THE_CASE)) {
            if (peek_phrase(s, lexer, &b, wanted) >= 0) return group_token(s, lexer, GROUP_CLOSE);
            if (!valid[WORD]) return false;
            lexer->mark_end(lexer);
            lexer->result_symbol = WORD;
            return true;
        }
    }

    // At the start of a line, a connective or an alternative can open or close
    // a group. The test reads the word, but the token is marked only later.
    if (grouping && new_line && word) {
        Buffer first = b;
        while (is_word_char(lexer->lookahead)) advance_into(lexer, &first);
        bool whole = lexer->lookahead != '-' && !is_apostrophe(lexer->lookahead) && !(capital && first.size == 1);
        bool is_and = whole && phrase_ends(s, &first, AND), is_or = whole && !is_and && phrase_ends(s, &first, OR);
        bool connective = (is_and && valid[AND]) || (is_or && valid[OR]) ||
                          ((is_and || is_or) && s->depth && valid[GROUP_CLOSE]) || ((is_and || is_or) && valid[GROUP_OPEN]);
        int symbol = connective ? before_connective(s, indent, valid) : before_line(s, indent, valid);
        if (symbol >= 0) return group_token(s, lexer, symbol);
        if (connective && valid[is_and ? AND : OR]) {
            lexer->mark_end(lexer);
            s->entry_pending = true;
            lexer->result_symbol = is_and ? AND : OR;
            return true;
        }
        b = first;
    } else if (grouping && new_line && !is_digit(c)) {
        int symbol = before_line(s, indent, valid);
        if (symbol >= 0) return group_token(s, lexer, symbol);
    }

    if (new_line && s->depth && top(s)->kind == ALTERNATIVES && top(s)->item == UNSET) top(s)->item = (int16_t)indent;
    if (s->entry_pending) {
        s->entry_pending = false;
        s->entry_indent = s->line_indent;
    }

    if (is_digit(c)) {
        if (grouping && new_line && s->numbered && s->depth && valid[GROUP_CLOSE]) return group_token(s, lexer, GROUP_CLOSE);
        if (grouping && new_line) {
            int symbol = before_line(s, indent, valid);
            if (symbol >= 0) return group_token(s, lexer, symbol);
        }
        int symbol = scan_number(s, lexer, &b, valid, new_line);
        if (symbol < 0) return false;
        if (symbol == WORD) return scan_word(s, lexer, valid, &b, false, false, recovery);
        if (!valid[symbol]) return false;
        if (symbol == DESIGNATOR) s->numbered = true;
        lexer->result_symbol = (TSSymbol)symbol;
        return true;
    }
    if (word) return scan_word(s, lexer, valid, &b, capital, new_line, recovery);

    switch (c) {
        case '"':
            return valid[STRING] && scan_string(lexer);
        case '\'':
        case 0x2019:
            if (!skipped && valid[WORD] && !new_line) {
                // The possessive 's is a word of its own.
                advance(lexer);
                if (fold(lexer->lookahead) == 's') {
                    advance(lexer);
                    if (is_word_char(lexer->lookahead)) return false;
                    lexer->mark_end(lexer);
                    lexer->result_symbol = WORD;
                    return true;
                }
                return false;
            }
            return c == '\'' && valid[STRING] && scan_string(lexer);
        case '*':
            if (!valid[PLACE_OPEN] && !valid[PLACE_CLOSE]) return false;
            advance(lexer);
            lexer->mark_end(lexer);
            if (valid[PLACE_CLOSE] && !recovery) {
                s->place = NO_PLACE;
                lexer->result_symbol = PLACE_CLOSE;
                return true;
            }
            if (!valid[PLACE_OPEN] || !scan_place_open(lexer)) return false;
            if (!recovery) {
                s->place = PLACE_START;
                s->has_place = true;
            }
            lexer->result_symbol = PLACE_OPEN;
            return true;
        case ',':
            return !recovery && (valid[TEMPLATE_COMMA] || valid[PROVENANCE_COMMA]) && scan_comma(s, lexer, valid);
        case '(':
        case '[': {
            int symbol = c == '(' ? PAREN_OPEN : BRACKET_OPEN;
            if (!valid[symbol]) return false;
            advance(lexer);
            lexer->mark_end(lexer);
            lexer->result_symbol = (TSSymbol)symbol;
            return true;
        }
        default:
            return false;
    }
}

// --------------------------------------------------------------- Entry points

void *tree_sitter_le_external_scanner_create(void) {
    Scanner *s = ts_calloc(1, sizeof(Scanner));
    reset_body(s);
    return s;
}

void tree_sitter_le_external_scanner_destroy(void *payload) { ts_free(payload); }

// The used part of the state: the phrases and the levels come last.
unsigned tree_sitter_le_external_scanner_serialize(void *payload, char *buffer) {
    Scanner *s = payload;
    unsigned head = offsetof(Scanner, phrases), phrases = s->phrase_count * sizeof *s->phrases;
    unsigned levels = s->depth * sizeof(Level);
    memcpy(buffer, s, head);
    memcpy(buffer + head, s->phrases, phrases);
    memcpy(buffer + head + phrases, s->levels, levels);
    return head + phrases + levels;
}

void tree_sitter_le_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
    Scanner *s = payload;
    memset(s, 0, sizeof *s);
    reset_body(s);
    if (!length) return;
    unsigned head = offsetof(Scanner, phrases);
    memcpy(s, buffer, head);
    unsigned phrases = s->phrase_count * sizeof *s->phrases;
    memcpy(s->phrases, buffer + head, phrases);
    memcpy(s->levels, buffer + head + phrases, s->depth * sizeof(Level));
}

bool tree_sitter_le_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
    return scan(payload, lexer, valid_symbols);
}
