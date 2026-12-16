; Highlights for Logical English. The keyword nodes have the English spelling
; in every language: "if" also matches "als", "si" and "wenn".
;
; Each capture name is a role, not a kind of node:
;   variable          what changes: places, variables, identifiers of a model
;   variable.ordinal  the ordinal in a variable phrase: the second of "a second date"
;   short             the short name of a variable: the D of "a date D"
;   relation          the relation: the fixed words of a template
;   value             what is fixed: names, strings, prefixed names, units
;   number            numbers and dates
;   structure         the structure: headers, connectives, operators
;   negation          a negation, because it reverses the meaning
;   function          a built-in function: round, sqrt, ...
;   comment           a comment
;   punctuation.*     punctuation
;
; When two patterns capture the same node, the later pattern wins. An inner
; node wins from an outer node.
;
; The consumer is the language server le-language-server. The two editors get
; the colors from it. The colors of the roles are in palettes.json.

(comment) @comment

; ------------------------------------------------------------------ Sections

[
  "the target language is"
  "the templates are"
  "the functions are"
  "the ontology is"
  "the constants are"
  "the prefixes are"
  "the RDF properties are"
  "the knowledge base"
  "includes"
  "includes these resources"
  "includes these scenarios"
  "the facts background includes these resources"
  "the contract"
  "states that"
  "the annexes to the contract are"
  "section"
  "scenario"
  "query"
  "rule"
  "is"
  "with provenance"
] @structure

(target_language target: (word) @value)

(knowledge_base name: (name) @value)
(contract name: (name) @value)
(include name: (name) @value)
(section_marker name: (name) @value)
(rule_label name: (name) @value)
(scenario name: (name) @value)
(query name: (name) @value)
(expectation query: (name) @value)
(prefix name: (word) @value)

(resource) @value

; -------------------------------------------------------- Rules and conditions

[
  "if"
  "only if"
  "and"
  "or"
  "any of"
  "all of"
  "for all cases in which"
  "it is the case that"
  "it is unknown whether"
  "for which"
  "which minimal change"
  "such that"
  "where"
  "prolog"
  "expects"
  "and unknowns"
  "and any unknowns"
  "synonym"
  "opposite"
  "according to"
  "as stated in"
  "because"
  "confer"
  "at"
] @structure

(aggregate_operation) @structure
["it is not the case that" "it must not be true that" (negation_word)] @negation
(designator) @punctuation.special
(annotation mark: (mark) @structure)

; ---------------------------------------------------------- Places, variables

; The relation. The patterns after these give the variables their own color.
(sentence (word) @relation)
(condition (word) @relation)
(template [(word) (indefinite_article) (definite_article) (quantifier)] @relation)

(place) @variable
(place "*" @punctuation.special)

; The tree has no node for a variable phrase: only the templates tell where
; "a person" ends. These patterns take the article and the next word.
(sentence [(indefinite_article) (quantifier) (question_word)] @variable . (word) @variable)
(condition [(indefinite_article) (quantifier) (question_word)] @variable . (word) @variable)
(condition (definite_article) @variable . (word) @variable)
(rule conclusion: (sentence (definite_article) @variable . (word) @variable))
(aggregate (sentence (definite_article) @variable . (word) @variable))
(pronoun) @variable

; An ordinal is not the end of a variable phrase: color the word after it too.
(sentence [(indefinite_article) (definite_article)] . (word) @variable.ordinal . (word) @variable
  (#match? @variable.ordinal "^(second|third|fourth|fifth|tweede|derde|vierde|vijfde|segund[oa]|tercer[oa]?|cuart[oa]|quint[oa]|terceir[oa]|quart[oa]|deuxième|seconde?|troisième|quatrième|cinquième|second[oa]|terz[oa]|zweite[nrms]?|dritte[nrms]?|vierte[nrms]?|fünfte[nrms]?|andra|tredje|fjärde|femte|anden|andet|fjerde|drug[ai]|drugiego|trzeci|trzecia|trzeciego|czwart[ya]|piąt[ya])$"))
(condition [(indefinite_article) (definite_article)] . (word) @variable.ordinal . (word) @variable
  (#match? @variable.ordinal "^(second|third|fourth|fifth|tweede|derde|vierde|vijfde|segund[oa]|tercer[oa]?|cuart[oa]|quint[oa]|terceir[oa]|quart[oa]|deuxième|seconde?|troisième|quatrième|cinquième|second[oa]|terz[oa]|zweite[nrms]?|dritte[nrms]?|vierte[nrms]?|fünfte[nrms]?|andra|tredje|fjärde|femte|anden|andet|fjerde|drug[ai]|drugiego|trzeci|trzecia|trzeciego|czwart[ya]|piąt[ya])$"))

; A variable id such as X or T1. In a fact it is a name.
(condition (word) @short (#match? @short "^[A-Z][0-9]*$"))
(rule conclusion: (sentence (word) @short (#match? @short "^[A-Z][0-9]*$")))
(aggregate (sentence (word) @short (#match? @short "^[A-Z][0-9]*$")))
(prolog_goal (word) @short (#match? @short "^[A-Z][0-9]*$"))
(parenthesized (word) @short (#match? @short "^[A-Z][0-9]*$"))

; -------------------------------------------------------------------- Values

(string) @value
(number) @number
(date) @number
(date_time) @number
(boolean) @value
(url) @value
(prefixed_name) @value

; ----------------------------------------------------- Operators, punctuation

(comparison_operator) @structure
(arithmetic_operator) @structure
"\\+" @negation
(compute "=" @structure)
(assignment "=" @structure)

((word) @function . (parenthesized)
  (#match? @function "^(ceiling|floor|round|truncate|integer|abs|sqrt)$"))

["." "," ";" ":" "|"] @punctuation.delimiter
["(" ")" "[" "]"] @punctuation.bracket

; ----------------------------------------------------------- Quantity models

["model" "given" "require" "compute" "expect"] @structure

(model_name) @value
(scenario_name) @value
(type) @value
(unit) @value
(identifier) @variable
(call function: (identifier) @function)
