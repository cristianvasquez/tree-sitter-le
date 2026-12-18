/// <reference types="tree-sitter-cli/dsl" />
// Logical English, in the ten languages of LE-SPEC section 18.
// src/scanner.c reads the words: which phrase is a keyword depends on the
// declared language, and the grouping of conditions depends on indentation.
// Keywords have the same node type in every language: "if" also names "als".

const sep1 = (rule, separator) => seq(rule, repeat(seq(separator, rule)));
const quantity = '[A-Za-z][A-Za-z0-9]*(\\^[0-9]+)?';

module.exports = grammar({
  name: 'le',

  // The order is the order of enum TokenType in src/scanner.c.
  externals: ($) => [
    // Zero-width marks.
    $._header_start,
    $._label_start,
    $._sentence_start,
    $._model_start,
    $._group_open,
    $._group_close,
    $._alternative_start,
    $._newline,
    // Values.
    $.word,
    $.number,
    $.date,
    $.date_time,
    $.string,
    $.url,
    $.prefixed_name,
    $.designator,
    $._stop,
    $._place_open,
    $._place_close,
    $._template_comma,
    $._provenance_comma,
    '(',
    '[',
    // Section headers.
    $._opener,
    $._templates_header,
    $._functions_header,
    $._ontology_header,
    $._constants_header,
    $._prefixes_header,
    $._properties_header,
    $._knowledge_base,
    $._includes,
    $._includes_resources,
    $._includes_scenarios,
    $._contract,
    $._states_that,
    $._scenario,
    $._query,
    $._section_keyword,
    $._rule,
    $._facts_background,
    $._annexes,
    $._is,
    $._is_header,
    $._is_iri,
    // Sentences and conditions.
    $._if,
    $._only_if,
    $._and,
    $._or,
    $._inline_and,
    $._inline_or,
    $._item_and,
    $._item_or,
    $._any_of,
    $._all_of,
    $._numbered_any_of,
    $._numbered_all_of,
    $._not_the_case,
    $._numbered_not_the_case,
    $._for_all_cases,
    $._it_is_the_case,
    $._must_not,
    $._unknown_whether,
    $._for_which,
    $._minimal_change,
    $._aggregate_of,
    $._collection_of,
    $._such_that,
    $._collection_where,
    $._prolog,
    $._expects,
    $._and_unknowns,
    $._and_any_unknowns,
    $._synonym,
    $._opposite,
    $._according_to,
    $._as_stated_in,
    $._with_provenance,
    $._confer,
    $._because,
    $._at,
    // Classes of words.
    $._comparison_phrase,
    $.negation_word,
    $.definite_article,
    $.indefinite_article,
    $.quantifier,
    $.pronoun,
    $.question_word,
    $.boolean,
    $._error_sentinel,
  ],

  extras: ($) => [/\s/, $.comment],

  word: ($) => $.identifier,

  rules: {
    document: ($) =>
      choice(
        seq(optional($.target_language), $.quantity_model),
        seq(
          repeat(choice($.target_language, $._statement)),
          optional(seq($._section, repeat(choice($._section, $.target_language)))),
        ),
      ),

    comment: (_) => token(choice(/[%#][^\n]*/, seq('/*', /[^*]*\*+([^/*][^*]*\*+)*/, '/'))),

    target_language: ($) =>
      seq(
        $._header_start,
        alias($._opener, 'the target language is'),
        ':',
        field('target', $.word),
        alias($._stop, '.'),
      ),

    // ------------------------------------------------------------ Sections

    _section: ($) =>
      choice(
        $.templates,
        $.functions,
        $.ontology,
        $.constants,
        $.prefixes,
        $.rdf_properties,
        $.knowledge_base,
        $.contract,
        $.include,
        $.scenario,
        $.query,
      ),

    templates: ($) =>
      seq($._header_start, alias($._templates_header, 'the templates are'), ':', repeat($._template_list)),
    functions: ($) =>
      seq($._header_start, alias($._functions_header, 'the functions are'), ':', repeat($._template_list)),
    ontology: ($) => seq($._header_start, alias($._ontology_header, 'the ontology is'), ':', repeat($._statement)),
    constants: ($) => seq($._header_start, alias($._constants_header, 'the constants are'), ':', repeat($.constant)),
    prefixes: ($) => seq($._header_start, alias($._prefixes_header, 'the prefixes are'), ':', repeat($.prefix)),
    rdf_properties: ($) =>
      seq($._header_start, alias($._properties_header, 'the RDF properties are'), ':', repeat($.rdf_property)),
    knowledge_base: ($) =>
      seq(
        $._header_start,
        alias($._knowledge_base, 'the knowledge base'),
        optional(field('name', $.name)),
        alias($._includes, 'includes'),
        ':',
        repeat($._statement),
      ),
    contract: ($) =>
      seq(
        $._header_start,
        alias($._contract, 'the contract'),
        optional(field('name', $.name)),
        alias($._states_that, 'states that'),
        ':',
        repeat($._statement),
      ),
    include: ($) =>
      seq(
        $._header_start,
        choice(
          seq(
            alias($._knowledge_base, 'the knowledge base'),
            optional(field('name', $.name)),
            choice(
              alias($._includes_resources, 'includes these resources'),
              alias($._includes_scenarios, 'includes these scenarios'),
            ),
          ),
          alias($._facts_background, 'the facts background includes these resources'),
        ),
        ':',
        sep1(field('resource', $.resource), ','),
        optional(','),
        alias($._stop, '.'),
      ),
    resource: (_) => /[^\s,:%#]([^\s,]*[^\s,.])?/,

    scenario: ($) =>
      seq(
        $._header_start,
        alias($._scenario, 'scenario'),
        field('name', $.name),
        alias($._is_header, 'is'),
        optional(
          seq(
            alias($._provenance_comma, ','),
            alias($._as_stated_in, 'as stated in'),
            field('document', alias($._items, $.source)),
          ),
        ),
        ':',
        repeat($._statement),
      ),
    query: ($) =>
      seq(
        $._header_start,
        alias($._query, 'query'),
        field('name', $.name),
        alias($._is_header, 'is'),
        ':',
        optional(
          seq(
            $._sentence_start,
            optional(seq(alias($._for_which, 'for which'), field('subject', alias($._items, $.sentence)), ':')),
            optional(alias($._minimal_change, 'which minimal change')),
            field('goal', $.conditions),
            alias($._stop, '.'),
          ),
        ),
      ),
    name: ($) => repeat1(choice($.word, $.number, $.date, $.date_time, $.string, $.prefixed_name, $.url, $.symbol)),

    // ------------------------------------------------- Templates and bindings

    _template_list: ($) =>
      seq(
        $._sentence_start,
        $.template,
        repeat(seq(alias($._template_comma, ','), $.template)),
        optional(alias($._template_comma, ',')),
        alias($._stop, '.'),
      ),
    template: ($) => seq($._template_items, repeat($.annotation)),
    _template_items: ($) => repeat1(choice($._item, ',')),

    annotation: ($) =>
      seq(
        ';',
        choice(
          seq(alias($._synonym, 'synonym'), field('template', alias($._template_items, $.template))),
          seq(alias($._opposite, 'opposite'), optional(':'), field('template', alias($._template_items, $.template))),
          field('mark', alias($._items, $.mark)),
        ),
      ),

    constant: ($) =>
      seq(
        $._sentence_start,
        field('name', alias($._items, $.sentence)),
        alias($._is, 'is'),
        field('value', alias($._items, $.value)),
        alias($._stop, '.'),
      ),
    prefix: ($) =>
      seq(
        $._sentence_start,
        field('name', $.word),
        alias($._is_iri, 'is'),
        field('iri', choice($.url, $.prefixed_name)),
        alias($._stop, '.'),
      ),
    rdf_property: ($) =>
      seq(
        $._sentence_start,
        field('template', alias($._items, $.template)),
        alias($._is_iri, 'is'),
        field('property', choice($.url, $.prefixed_name)),
        alias($._stop, '.'),
      ),

    // ----------------------------------------------------------- Statements

    _statement: ($) => choice($.fact, $.rule, $.constraint, $.denial, $.assumption, $.expectation, $.section_marker),

    section_marker: ($) =>
      seq(
        $._label_start,
        choice(
          seq(alias($._section_keyword, 'section'), field('name', $.name), alias($._is_header, 'is')),
          alias($._annexes, 'the annexes to the contract are'),
        ),
        ':',
      ),

    rule_label: ($) =>
      seq(
        $._label_start,
        alias($._rule, 'rule'),
        field('name', $.name),
        optional(
          seq(
            alias($._with_provenance, 'with provenance'),
            field('document', alias($._items, $.source)),
            repeat($.provenance),
          ),
        ),
        ':',
      ),

    fact: ($) =>
      seq(
        optional(field('label', $.rule_label)),
        $._sentence_start,
        field('conclusion', $.sentence),
        repeat($.provenance),
        optional($.annotation),
        alias($._stop, '.'),
      ),
    rule: ($) =>
      seq(
        optional(field('label', $.rule_label)),
        $._sentence_start,
        field('conclusion', $.sentence),
        choice(
          seq(
            alias($._if, 'if'),
            choice(
              seq(optional(alias($._and, 'and')), field('body', $.conditions)),
              seq(':', field('body', $.numbered_conditions)),
            ),
          ),
          seq(alias($._only_if, 'only if'), field('body', $.conditions)),
        ),
        optional($.annotation),
        alias($._stop, '.'),
      ),
    constraint: ($) =>
      seq(
        $._sentence_start,
        alias($._must_not, 'it must not be true that'),
        field('body', $.conditions),
        alias($._stop, '.'),
      ),
    denial: ($) =>
      seq($._sentence_start, alias($._not_the_case, 'it is not the case that'), $.sentence, alias($._stop, '.')),
    assumption: ($) =>
      seq($._sentence_start, alias($._unknown_whether, 'it is unknown whether'), $.sentence, alias($._stop, '.')),
    expectation: ($) =>
      seq(
        $._sentence_start,
        field('query', alias($.sentence, $.name)),
        alias($._expects, 'expects'),
        field('answers', $.list),
        optional(
          choice(
            seq(alias($._and_unknowns, 'and unknowns'), field('unknowns', $.list)),
            alias($._and_any_unknowns, 'and any unknowns'),
          ),
        ),
        alias($._stop, '.'),
      ),

    provenance: ($) =>
      seq(
        alias($._provenance_comma, ','),
        choice(
          seq(alias($._according_to, 'according to'), field('source', alias($._items, $.source))),
          seq(
            alias($._as_stated_in, 'as stated in'),
            field('document', alias($._items, $.source)),
            optional(seq(alias($._at, 'at'), field('locator', alias($._items, $.source)))),
          ),
          seq(alias($._because, 'because'), field('note', alias($._items, $.source))),
          seq(alias($._confer, 'confer'), field('note', alias($._items, $.source))),
        ),
      ),

    // ----------------------------------------------------------- Conditions

    // Conditions at one indentation, joined from the top down. A connective
    // that is indented deeper opens a condition_group.
    conditions: ($) => seq($._condition, repeat(seq(field('operator', $._connective), $._condition))),
    _connective: ($) => choice(alias($._and, 'and'), alias($._or, 'or')),

    _condition: ($) => choice($._simple_condition, $.condition_group),
    condition_group: ($) =>
      seq(
        $._simple_condition,
        $._group_open,
        repeat1(seq(field('operator', $._connective), $._condition)),
        $._group_close,
      ),
    _simple_condition: ($) => choice($.condition, $.negation, $.universal, $.aggregate, $.alternatives, $.prolog_goal),

    condition: ($) =>
      seq(
        $._condition_items,
        optional(seq(alias($._according_to, 'according to'), field('source', alias($._items, $.source)))),
      ),
    negation: ($) => seq(alias($._not_the_case, 'it is not the case that'), $.conditions, $._group_close),
    universal: ($) =>
      seq(
        alias($._for_all_cases, 'for all cases in which'),
        field('cases', $.conditions),
        alias($._it_is_the_case, 'it is the case that'),
        optional(':'),
        field('consequence', $.conditions),
        $._group_close,
      ),
    aggregate: ($) =>
      seq(
        field('result', alias($._condition_items, $.sentence)),
        choice(
          seq(
            field('operation', alias($._aggregate_of, $.aggregate_operation)),
            field('item', alias($._items, $.sentence)),
            alias($._such_that, 'such that'),
          ),
          seq(
            field('operation', alias($._collection_of, $.aggregate_operation)),
            field('item', alias($._items, $.sentence)),
            alias($._collection_where, 'where'),
          ),
        ),
        $.conditions,
        $._group_close,
      ),
    alternatives: ($) =>
      seq(
        field('kind', choice(alias($._any_of, 'any of'), alias($._all_of, 'all of'))),
        optional(':'),
        $.conditions,
        repeat(seq($._alternative_start, $.conditions)),
        $._group_close,
      ),
    prolog_goal: ($) => prec.right(seq(alias($._prolog, 'prolog'), repeat1(choice($._item, ',', ';', ':', '\\+')))),

    numbered_conditions: ($) => repeat1($.numbered_condition),
    numbered_condition: ($) =>
      prec.right(
        seq(
          field('number', $.designator),
          choice(
            seq(
              field(
                'kind',
                choice(
                  alias($._numbered_any_of, 'any of'),
                  alias($._numbered_all_of, 'all of'),
                  alias($._numbered_not_the_case, 'it is not the case that'),
                ),
              ),
              ':',
            ),
            $.conditions,
          ),
          optional(';'),
          optional(field('operator', choice(alias($._item_and, 'and'), alias($._item_or, 'or')))),
        ),
      ),

    // ----------------------------------------------------------------- Words

    sentence: ($) => repeat1(choice($._item, ',')),

    _items: ($) => repeat1($._item),
    _condition_items: ($) =>
      repeat1(
        choice($._item, ',', $.inline_connective, $.negation_word, alias($._comparison_phrase, $.comparison_operator)),
      ),
    // An "and" or "or" inside a line. Only the templates tell whether it joins
    // two conditions or is a word of one, as in "the minimum of A and B is C".
    inline_connective: ($) => choice(alias($._inline_and, 'and'), alias($._inline_or, 'or')),

    _item: ($) =>
      choice(
        $.word,
        $.number,
        $.date,
        $.date_time,
        $.string,
        $.url,
        $.prefixed_name,
        $.boolean,
        $.definite_article,
        $.indefinite_article,
        $.quantifier,
        $.pronoun,
        $.question_word,
        $.place,
        $.list,
        $.parenthesized,
        $.comparison_operator,
        $.arithmetic_operator,
        $.symbol,
      ),
    place: ($) =>
      seq(
        alias($._place_open, '*'),
        optional(choice($.definite_article, $.indefinite_article, $.quantifier, $.question_word)),
        repeat1(choice($.word, $.number)),
        alias($._place_close, '*'),
      ),
    list: ($) => seq('[', optional(seq(sep1($._items, ','), optional(seq('|', $._items)))), ']'),
    parenthesized: ($) => seq('(', optional(sep1($._items, ',')), ')'),
    comparison_operator: (_) => choice('=', '==', '!=', '\\=', '\\==', '<', '>', '<=', '=<', '>='),
    arithmetic_operator: (_) => choice('+', '-', '*', '/', '//'),
    symbol: (_) => token(prec(-1, /[^\sp{L}p{N}_:;,%#"'[\]()|*]/)),

    // ------------------------------------------------------- Quantity models

    quantity_model: ($) =>
      seq(
        $._model_start,
        'model',
        field('name', $.model_name),
        $._newline,
        repeat(choice($.given, $.require, $.compute)),
        repeat($.model_scenario),
      ),
    model_name: (_) => /[^\s%#]+([ \t]+[^\s%#]+)*/,
    given: ($) =>
      seq('given', field('name', $.identifier), ':', field('type', alias($.identifier, $.type)), $._newline),
    require: ($) => seq('require', $.comparison, $._newline),
    compute: ($) =>
      seq(
        'compute',
        field('name', $.identifier),
        ':',
        field('type', alias($.identifier, $.type)),
        '=',
        field('value', $._expression),
        $._newline,
      ),
    model_scenario: ($) =>
      prec.right(seq('scenario', field('name', $.scenario_name), $._newline, repeat(choice($.assignment, $.expect)))),
    scenario_name: (_) => /[a-z][a-z0-9-]*/,
    assignment: ($) =>
      seq(
        field('name', $.identifier),
        '=',
        field('value', choice($.measurement, alias($._signed, $.unary_expression))),
        $._newline,
      ),
    _signed: ($) => seq(choice('-', '+'), $.measurement),
    expect: ($) => seq('expect', $.comparison, $._newline),
    comparison: ($) =>
      seq(
        field('left', $._expression),
        field('operator', alias(choice('<', '<=', '=', '!=', '>=', '>'), $.comparison_operator)),
        field('right', $._expression),
      ),
    _expression: ($) => choice($.identifier, $.measurement, $.binary_expression, $.unary_expression, $.call, $.group),
    group: ($) => seq('(', $._expression, ')'),
    call: ($) => seq(field('function', $.identifier), '(', $._expression, ')'),
    unary_expression: ($) => prec(3, seq('-', $._expression)),
    binary_expression: ($) =>
      choice(
        prec.left(
          1,
          seq($._expression, field('operator', alias(choice('+', '-'), $.arithmetic_operator)), $._expression),
        ),
        prec.left(
          2,
          seq($._expression, field('operator', alias(choice('*', '/'), $.arithmetic_operator)), $._expression),
        ),
      ),
    measurement: ($) => prec.right(seq(alias($._model_number, $.number), optional(field('unit', $.unit)))),
    _model_number: (_) => /([0-9]+(\.[0-9]+)?|\.[0-9]+)([eE][+-]?[0-9]+)?/,
    unit: (_) => token(choice('1', new RegExp(`${quantity}(/${quantity})*`))),
    identifier: (_) => /[A-Za-z][A-Za-z0-9_]*/,
  },
});
