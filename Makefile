CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -std=c11
PROBES = ledger boot-record die-map-probe timing-probe full-context

.PHONY: check probes
check: build/diag-test
	./build/diag-test
	python3 tools/linux/test_check.py
	python3 tools/test_reports.py
	python3 tools/test_evidence.py
	python3 tools/verify.py

build:
	mkdir -p build

build/diag-test: firmware/diagnostics/diag.c firmware/diagnostics/test.c firmware/diagnostics/diag.h | build
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@

probes: $(addprefix build/,$(PROBES))

build/%: tools/linux/%.c | build
	$(CC) $(CFLAGS) $< -o $@
