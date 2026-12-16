---
space-uri: https://res.internal/space/263c08a9f8884215c0e6fd3183ce7ca5d7d19418
tags: [repo/rdf]
---
# tree-sitter-le

A [tree-sitter](https://github.com/tree-sitter/tree-sitter) grammar for Logical English (files `.le`). An editor or a tool can use it to parse and highlight LE files.

Logical English (LE) is a language for rules that people can read and a computer can run. You declare sentence templates. Then you write facts, rules and queries with those sentences. The [LE specification of eyemind](https://eyereasoner.github.io/eyemind/LE-SPEC) defines the language.

```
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

The answer to the query is `Alice is eligible for housing support.` To run a program, use [eyemind](https://github.com/eyereasoner/eyemind).

## Functions

- **Syntax tree:** each section is a node, with its templates, facts, rules and queries as children.
- **Highlight query:** `queries/highlights.scm` gives each part of a sentence a role, for example variable, relation or value.
- **Colors:** `palettes.json` has color palettes for these roles. The palettes are for a dark theme.
- **Ten languages:** one grammar reads the ten languages of the specification. A file declares its language, for example `de doeltaal is: prolog.` for Dutch. The default is English.

The grammar follows the specification of eyemind 1.0.1.

## Use

There is no published package yet. Use a checkout. The repository contains the generated parser (`src/parser.c`), thus you do not have to generate it.

To see the syntax tree of a file, run the [tree-sitter CLI](https://tree-sitter.github.io/tree-sitter/) in this folder:

```sh
tree-sitter parse <file>.le
```

## Limits

In LE, the templates of the document decide how to read a sentence. A grammar cannot use them fully. Thus the tree does not show which template a sentence matches, or where a variable phrase ends. le-language-server finds the template of each sentence.

The [development document](docs/development.md#what-the-tree-cannot-contain) gives all the limits.

## Related projects

- [le-language-server](https://github.com/cristianvasquez/le-language-server): the language server, which uses this grammar for its highlighting.
- [vscode-le](https://github.com/cristianvasquez/vscode-le): the extension for VS Code.
- [zed-le](https://github.com/cristianvasquez/zed-le): the extension for Zed.

## Develop

See [docs/development.md](docs/development.md).

## License

[MIT](LICENSE)
