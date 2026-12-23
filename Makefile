BLOOD ?= blood

check:
	@$(BLOOD) check

lint:
	@$(BLOOD) lint

test:
	@$(BLOOD) test

example:
	@$(BLOOD) build listen.main -o listen

.DEFAULT_GOAL := check
.PHONY: check lint test example
