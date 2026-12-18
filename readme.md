---
space-uri: https://res.internal/space/263c08a9f8884215c0e6fd3183ce7ca5d7d19418
tags: [repo/rdf]
---
# tree-sitter-le

A [Tree-sitter](https://github.com/tree-sitter/tree-sitter) grammar for Logical English (`.le` files), used by editors and tools to parse and highlight LE documents.

Logical English (LE) is a language for rules that people can read and computers can execute. You declare sentence templates, then write facts, rules, and queries using those templates. See the [eyemind LE specification](https://eyereasoner.github.io/eyemind/LE-SPEC) for the language definition.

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

The query evaluates to `Alice is eligible for housing support.` To run LE programs, use [eyemind](https://github.com/eyereasoner/eyemind).

## Features

- **Syntax tree:** parses each section (`templates`, `knowledge_base`, `scenario`, `query`, ...) and its child sentences.
- **Highlight query:** `queries/highlights.scm` assigns each part of a sentence a semantic role (variable, relation, value, etc.).
- **Color palettes:** `palettes.json` defines dark-theme palettes for those roles.
- **Ten languages:** supports all ten languages in the eyemind 1.0.1 specification (declared at the top of a file, e.g., `de doeltaal is: prolog.` for Dutch; defaults to English).

## Use

There is no published package yet; use a checkout. The generated parser (`src/parser.c`) is committed, so you do not need to regenerate it.

To inspect the syntax tree of a file with the [Tree-sitter CLI](https://tree-sitter.github.io/tree-sitter/):

```sh
tree-sitter parse <file>.le
```

## Limitations

In Logical English, a document's declared templates determine how sentences are parsed, which a context-free grammar cannot fully resolve. The syntax tree therefore does not show which template a sentence matches or exact variable phrase boundaries; `le-language-server` (in [le-editor](https://github.com/cristianvasquez/le-editor)) handles template resolution.

See [docs/development.md](docs/development.md#what-the-tree-cannot-contain) for full details.

## Related projects

- [le-editor](https://github.com/cristianvasquez/le-editor): the language server (`server/`), VS Code extension (`vscode/`), and Zed extension (`zed/`).

## Develop

See [docs/development.md](docs/development.md).

## License

[MIT](LICENSE)
