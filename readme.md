---
space-uri: https://res.internal/space/263c08a9f8884215c0e6fd3183ce7ca5d7d19418
tags: [repo/push-mirrors]
---
# tree-sitter-le

A [Tree-sitter](https://github.com/tree-sitter/tree-sitter) grammar for Logical English (`.le` files). An editor or tool can use this grammar to parse and highlight LE files.

Logical English (LE) is a language for rules that people can read and computers can run. You declare sentence templates. Then you write facts, rules, and queries with those templates. The [eyemind LE specification](https://eyereasoner.github.io/eyemind/LE-SPEC) defines the language.

```le
the templates are:
*a person* is eligible for *a benefit*.
*a person* lives in *a place*.

the knowledge base housing includes:
Alice lives in Diemen.
a person is eligible for housing support
if the person lives in Diemen.

query eligibility is:
which person is eligible for which benefit.
```

The answer to the query is `Alice is eligible for housing support.` To run an LE program, use [eyemind](https://github.com/eyereasoner/eyemind).

## Features

- **Syntax tree:** each section is a node, with its templates, facts, rules, and queries as children.
- **Highlight query:** `queries/highlights.scm` gives each part of a sentence a role, such as variable, relation, or value.
- **Colors:** `palettes.json` holds dark-theme color palettes for those roles.
- **Ten languages:** one grammar reads all ten languages of the eyemind 1.0.1 specification. A file declares its language, such as `de doeltaal is: prolog.` for Dutch. The default is English.

## Use

No published package exists yet. Use a checkout. The repository contains the generated parser (`src/parser.c`), so you do not have to generate it.

To show the syntax tree of a file, run the [Tree-sitter CLI](https://tree-sitter.github.io/tree-sitter/) in this folder:

```sh
tree-sitter parse <file>.le
```

## Limits

In LE, the templates of a document decide how to read a sentence. A grammar cannot use those templates fully. The tree does not show which template a sentence matches, or where a variable phrase ends. `le-language-server` (in [le-editor](https://github.com/cristianvasquez/le-editor)) finds the template of each sentence.

The [development document](docs/development.md#what-the-tree-cannot-contain) lists all limits.

## Related projects

- [le-editor](https://github.com/cristianvasquez/le-editor): the language server (`server/`), VS Code extension (`vscode/`), and Zed extension (`zed/`).

## Develop

See [docs/development.md](docs/development.md).

## License

[MIT](LICENSE)
