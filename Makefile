TS ?= tree-sitter

generate:
	node scripts/vocabulary.mjs
	$(TS) generate

test:
	$(TS) test

build: generate test
