---
space-uri: https://res.internal/space/263c08a9f8884215c0e6fd3183ce7ca5d7d19418
tags: [repo/rdf]
---

# [tree-sitter-le](https://res.internal/repo/263c08a9f8884215c0e6fd3183ce7ca5d7d19418)

Logical English (LE) grammar for [tree-sitter](https://github.com/tree-sitter/tree-sitter), with a highlight query. It follows the [LE specification of eyemind](https://eyereasoner.github.io/eyemind/LE-SPEC) (eyemind 1.0.1).

One grammar reads the ten languages of the specification. The scanner takes the language from the declaration (`de doeltaal is: prolog.`); the default is English. Keywords have the same node type in every language: `"if"` also names `als`, `si` and `wenn`.

## Files

| File | Content |
|------|---------|
| `grammar.js` | The grammar |
| `src/scanner.c` | Keywords of the declared language, numbers, full stops, indentation, fixed words of the templates |
| `vocabulary.json` | The keywords of each language |
| `src/vocabulary.h` | Generated from `vocabulary.json` by `scripts/vocabulary.mjs` |
| `queries/highlights.scm` | Highlights |
| `palettes.json` | The colors of the roles of the highlight query |
| `test/` | Corpus and highlight tests |

`src/parser.c` is committed because editors such as Zed compile it directly.

```sh
make generate
make test
```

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

`function`, `comment` and `punctuation.*` are also captures. For the same node, a later pattern wins, and an inner node wins from an outer node.

`palettes.json` gives the colors. `palettes` has a style for each role in each palette. `common` has the styles of `function`, `punctuation` and `comment`, the same in all palettes. A style has the keys `color`, `font_style`, `font_weight` and `background_color`. To change the active palette, set `active` to the name of a palette.

The language server le-language-server is the consumer of the query and of the palettes. The editors get the colors from it.

## What the tree contains

- Each section is a node (`templates`, `knowledge_base`, `scenario`, `query`, ...), with its sentences as children (`template`, `fact`, `rule`, `expectation`, ...).
- `conditions` holds the conditions at one indentation, with the connectives in the field `operator`. Read them from the top down. A connective that is indented deeper makes a `condition_group`.
- `negation`, `universal`, `aggregate` and `alternatives` contain the deeper lines that follow them.
- In a numbered body, the items are a flat list. The designator (`2.2.1.`) gives the level.
- An article in a sentence is an article node only when it can start a variable phrase. With the template `*a person* has a monthly income of *an amount*`, the `a` of `a monthly` is a `word` in the sentences after it. The scanner knows only the templates that are before the sentence in the same file, and compares the article and the next word. If the next word also starts a place (`*a person*`), the article stays an article.

## What the tree cannot contain

In LE, the templates of the document decide how a sentence is read. A grammar does not see them. A tool must resolve these points with the `template` nodes:

- Which template a sentence matches, and where a variable phrase ends. The highlight query colors the article and the next word, and after an ordinal from `second` to `fifth` one word more (the query has no word for `first`, and only some of the Polish case forms): in `a second date`, the three words have the color of a variable. In the variable phrase `a date of payment`, `of payment` has the color of the relation.
- Whether an `and` or `or` inside a line joins two conditions. It is an `inline_connective`, because it can be a word of a template, as in `the minimum of A and B is C`.
- Whether a new line without a connective starts a condition.
- Whether a conditional word inside a line is an `if`, in languages where it has other meanings. Dutch `als` inside a line is an `if` only before `de`, `het` or a one-letter variable. Swedish `om` is an `if` only before a one-letter variable. At the start of a line the word is always an `if`.
