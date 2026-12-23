BLOOD ?= blood

check:
	@$(BLOOD) check

lint:
	@$(BLOOD) lint

test:
	@$(BLOOD) test

example:
	@$(BLOOD) build listen.main -o listen
	@$(BLOOD) build debounce.main -o debounce

# Builds the listen example outside this workspace, against the last commit.
external:
	@BLOOD=$(BLOOD) sh tools/check-external.sh

.DEFAULT_GOAL := check
.PHONY: check lint test example external
