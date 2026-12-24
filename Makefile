BLOOD ?= blood

check:
	@$(BLOOD) check

lint:
	@$(BLOOD) lint

test:
	@$(BLOOD) test
	@out=$$(mktemp -d) || exit 1; trap 'rm -rf "$$out"' EXIT; \
	  $(CC) tools/test-wm-events.c -framework CoreFoundation -framework CoreGraphics -o "$$out/events" && "$$out/events"

example:
	@$(BLOOD) build listen.main -o listen
	@$(BLOOD) build debounce.main -o debounce

# Checks external consumers outside this workspace, against the last commit.
external:
	@BLOOD=$(BLOOD) sh tools/check-external.sh

.DEFAULT_GOAL := check
.PHONY: check lint test example external
