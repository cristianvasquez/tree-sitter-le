; Highlights for Logical English. The keyword nodes have the English spelling
; in every language: "if" also matches "als", "si" and "wenn".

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
] @keyword

(target_language target: (word) @constant.builtin)

(knowledge_base name: (name) @label)
(contract name: (name) @label)
(include name: (name) @label)
(section_marker name: (name) @label)
(rule_label name: (name) @label)
(scenario name: (name) @label)
(query name: (name) @label)
(expectation query: (name) @label)
(prefix name: (word) @label)

(resource) @string.special

; -------------------------------------------------------- Rules and conditions

[
  "if"
  "only if"
  "and"
  "or"
  "any of"
  "all of"
  "it is not the case that"
  "for all cases in which"
  "it is the case that"
  "it must not be true that"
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
] @keyword

(aggregate_operation) @keyword
(negation_word) @keyword
(designator) @punctuation.special
(annotation mark: (mark) @attribute)

; ---------------------------------------------------------- Places, variables

(place) @variable.parameter

; The tree has no node for a variable phrase: only the templates tell where
; "a person" ends. These patterns take the article and the next word.
(sentence [(indefinite_article) (quantifier) (question_word)] @variable . (word) @variable)
(condition [(indefinite_article) (quantifier) (question_word)] @variable . (word) @variable)
(condition (definite_article) @variable . (word) @variable)
(rule conclusion: (sentence (definite_article) @variable . (word) @variable))
(aggregate (sentence (definite_article) @variable . (word) @variable))
(pronoun) @variable

; A variable id such as X or T1. In a fact it is a name.
(condition (word) @variable (#match? @variable "^[A-Z][0-9]*$"))
(rule conclusion: (sentence (word) @variable (#match? @variable "^[A-Z][0-9]*$")))
(aggregate (sentence (word) @variable (#match? @variable "^[A-Z][0-9]*$")))
(prolog_goal (word) @variable (#match? @variable "^[A-Z][0-9]*$"))
(parenthesized (word) @variable (#match? @variable "^[A-Z][0-9]*$"))

; -------------------------------------------------------------------- Values

(string) @string
(number) @number
(date) @number
(date_time) @number
(boolean) @constant.builtin
(url) @string.special.url
(prefixed_name) @property

; ----------------------------------------------------- Operators, punctuation

(comparison_operator) @operator
(arithmetic_operator) @operator
"\\+" @operator
(compute "=" @operator)
(assignment "=" @operator)

((word) @function.builtin . (parenthesized)
  (#match? @function.builtin "^(ceiling|floor|round|truncate|integer|abs|sqrt)$"))

["." "," ";" ":" "|"] @punctuation.delimiter
["(" ")" "[" "]"] @punctuation.bracket

; ----------------------------------------------------------- Quantity models

["model" "given" "require" "compute" "expect"] @keyword

(model_name) @label
(scenario_name) @label
(type) @type
(unit) @type
(identifier) @variable
(call function: (identifier) @function.builtin)
