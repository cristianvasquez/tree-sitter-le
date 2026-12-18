TS ?= tree-sitter

.PHONY: generate test build

generate:
	node scripts/vocabulary.js
	$(TS) generate

test:
	$(TS) test

build: generate test
