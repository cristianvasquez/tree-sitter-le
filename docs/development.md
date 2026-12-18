# Development of tree-sitter-le

You need Node.js and the tree-sitter CLI.

```sh
make generate
make test
```

If `tree-sitter` is not on `PATH`, give its path: `make test TS=<path>`.

## Files

| File | Content |
|------|---------|
| `grammar.js` | The grammar |
| `src/scanner.c` | Keywords of the declared language, numbers, full stops, indentation, fixed words of the templates |
| `vocabulary.json` | The keywords of each language |
| `src/vocabulary.h` | Generated from `vocabulary.json` by `scripts/vocabulary.mjs` |
| `queries/highlights.scm` | The highlight query |
| `palettes.json` | The colors of the roles of the highlight query |
| `test/` | Corpus and highlight tests |

Commit `src/parser.c`, because editors such as Zed compile it directly.

The scanner takes the language from the declaration. A keyword has the same node type in every language: `"if"` also names `als`, `si` and `wenn`.

## Colors

`queries/highlights.scm` is the only highlight query of LE. Each capture name is a role, not a kind of node:

| Role | Meaning |
|------|---------|
| `variable` | What changes: places, variables, identifiers of a model. `variable.ordinal` is the ordinal in `a second date` |
| `short` | The short name of a variable: the `D` of `a date D` |
| `relation` | The fixed words of a template |
| `value` | What is fixed: names, strings, prefixed names, units |
| `number` | Numbers and dates |
| `structure` | Headers, connectives, operators |
| `negation` | A negation, because it reverses the meaning |

`function`, `comment` and `punctuation.*` are also captures. For the same node, a later pattern wins. An inner node wins from an outer node.

`palettes.json` has these keys:

- `palettes` has a style for each role in each palette.
- `common` has the styles of `function`, `punctuation` and `comment`. All palettes share them.
- `active` is the name of the active palette.

A style has `color`, and optionally `font_style`, `font_weight` and `background_color`.

le-language-server (in `le-editor`) uses the query and the palettes. The editors get the colors from it. To send a change to the editors, see "Change the highlighting" in `le-editor/docs/development.md`.

## What the tree contains

- Each section is a node (`templates`, `knowledge_base`, `scenario`, `query`, ...). Its sentences are children (`template`, `fact`, `rule`, `expectation`, ...).
- `conditions` holds the conditions at one indentation, with the connectives in the field `operator`. Read them from the top down. A connective with a deeper indentation makes a `condition_group`.
- `negation`, `universal`, `aggregate` and `alternatives` contain the deeper lines that follow them.
- In a numbered body, the items are a flat list. The designator (`2.2.1.`) gives the level.
- An article in a sentence is an article node only when it can start a variable phrase.

The scanner applies the last rule with the templates that are before the sentence in the same file. It compares the article and the next word. For example, the template `*a person* has a monthly income of *an amount*` makes the `a` of `a monthly` a `word` in later sentences. If the next word also starts a place (`*a person*`), the article stays an article.

## What the tree cannot contain

In LE, the templates of the document decide how to read a sentence. The grammar does not see them, except for the articles above. A tool must resolve these points with the `template` nodes:

- **The template of a sentence:** the tree does not show which template a sentence matches, or where a variable phrase ends.
- **`and` or `or` inside a line:** the tree does not show if the word joins two conditions. The node is an `inline_connective`, because the word can be part of a template. An example is `the minimum of A and B is C`.
- **A new line without a connective:** the tree does not show if the line starts a condition.
- **A conditional word inside a line:** in some languages the word has other meanings. The tree does not always show if it is an `if`.

The highlight query colors the article and the next word. After an ordinal from `second` to `fifth`, it colors one word more. Thus the three words of `a second date` have the color of a variable. In `a date of payment`, `of payment` has the color of the relation. The query has no word for `first`, and it has only some of the Polish case forms.

At the start of a line, a conditional word is always an `if`. Inside a line, these rules apply:

- Dutch `als` is an `if` only before `de`, `het` or a one-letter variable.
- Swedish `om` is an `if` only before a one-letter variable.
