# Roswell Color SDK tests [GNUmakefile]
#
#  The test cartridge: one program that checks every library function against
#  the result rc_dev.h documents. tests/ is its project folder, as a game's is,
#  and it builds against the SDK release next to it, which the top-level
#  'make release' writes. It is built twice from the same sources: as a color
#  game (rpc_bios.h) and as a DMG game (rp_bios.h).
#
#  Targets:
#    make test              builds both and runs each in headless Chromium;
#                           fails if any check fails (the default)
#    make view              builds both and serves them, to open in a browser
#    make build             builds both
#    make clean             removes what this file built
#
#  Settings, on the command line (make test TIMEOUT=300):
#    SDK                    the SDK release (default: the newest ../rcsdk-v*)
#    EMCC, EMRUN            Emscripten's compiler and runner
#    BROWSER                the browser 'make test' runs (default: chromium)
#    PROFILE                the browser profile it uses, kept between runs
#    BROWSER_ARGS           what it passes the browser
#    TIMEOUT                seconds a run may take before it fails
#    PORT                   the port 'make view' serves on
#
#  Uses '>' in place of a tab to start recipe lines.
#
#  A run writes its whole report, warnings included, to a log beside its page
#  (../build/test/rpc_test.log, rp_test.log; view.log for 'make view'), each
#  run replacing the last. 'make test' then prints each suite's tally and every
#  failed check from it. A page exits with 0 when all checks passed and 1 when
#  any failed; emrun hands that on as its own exit code, and a run that does
#  not finish in TIMEOUT seconds exits with 2.


##### Setup #####
SDK     ?= $(patsubst %/,%,$(lastword $(sort $(wildcard ../rcsdk-v*/))))
EMCC    ?= emcc
EMRUN   ?= emrun

BROWSER      ?= chromium
PROFILE      ?= $(HOME)/snap/chromium/common/rctest
BROWSER_ARGS ?= --headless=new --user-data-dir=$(PROFILE) --no-first-run \
                --autoplay-policy=no-user-gesture-required --enable-unsafe-swiftshader
TIMEOUT      ?= 120
PORT         ?= 6931

CFLAGS  = -std=c99 -Wall -Wextra -O2 -DRC_DEBUG
INCS    = -I. -I$(SDK)/inc/rcsdk -I$(SDK)/inc/raylib
LIBS    = $(SDK)/lib/rcsdk/librc.a $(SDK)/lib/raylib/libraylib.web.a
LDFLAGS = -sUSE_GLFW=3 -sEXIT_RUNTIME=1 --emrun

outDir  = ../build/test
SOURCES = rctest.c $(wildcard test_*.c)
HEADERS = rctest.h rpc_bios.h rp_bios.h

COLOR   = $(outDir)/rpc_test.html
DMG     = $(outDir)/rp_test.html

VIEW_LOG = $(outDir)/view.log

RUN     = $(EMRUN) --browser=$(BROWSER) --browser-args="$(BROWSER_ARGS)" \
          --kill-exit --timeout=$(TIMEOUT) --timeout-returncode=2

# The lines of a report that 'make test' prints: which build, each suite's
# tally, every failed check, and the total.
SUMMARY = ^Roswell Color SDK tests|: [0-9]+ checks|^   FAIL

.RECIPEPREFIX = >
.DEFAULT_GOAL = test

ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(SDK),)
$(error No SDK release next to tests/: run 'make release' at the top first, or name one with SDK=)
endif
endif


##### Building #####
.PHONY: build
build: $(COLOR) $(DMG)

$(COLOR): $(SOURCES) $(HEADERS) $(LIBS) $(outDir)/rpc_bios.ok
> $(EMCC) $(CFLAGS) $(INCS) -o $@ $(SOURCES) $(LIBS) $(LDFLAGS)

$(DMG): $(SOURCES) $(HEADERS) $(LIBS) $(outDir)/rp_bios.ok
> $(EMCC) $(CFLAGS) -DRCT_DMG $(INCS) -o $@ $(SOURCES) $(LIBS) $(LDFLAGS)

# The cartridge headers are copies of the SDK's bios.h with the cartridge
# header block filled in. Everything outside that block must still match.
HEADER_BLOCK = /^\/\* --- The cartridge header/,/^\/\* -* \*\/$$/d

$(outDir)/%_bios.ok: %_bios.h $(SDK)/inc/rcsdk/bios.h
> @mkdir -p $(@D)
> @sed '$(HEADER_BLOCK)' $(SDK)/inc/rcsdk/bios.h > $(@:.ok=.sdk)
> @sed '$(HEADER_BLOCK)' $< > $(@:.ok=.copy)
> @if ! cmp -s $(@:.ok=.sdk) $(@:.ok=.copy); then \
>     echo "$<: differs from the SDK's bios.h outside the cartridge header:"; \
>     diff $(@:.ok=.sdk) $(@:.ok=.copy); \
>     exit 1; \
> fi
> @touch $@


##### Running #####
.PHONY: test
test: $(COLOR) $(DMG)
> @status=0; \
> for page in $(COLOR) $(DMG); do \
>     log=$${page%.html}.log; \
>     rm -f $$log; \
>     $(RUN) --log-stdout=$$log --log-stderr=$$log $$page || status=1; \
>     grep -E '$(SUMMARY)' $$log 2>/dev/null; \
>     echo "Full report: $$log"; \
>     echo; \
> done; \
> if [ $$status -ne 0 ]; then echo "tests: FAILED"; else echo "tests: passed"; fi; \
> exit $$status

.PHONY: view
view: $(COLOR) $(DMG)
> @rm -f $(VIEW_LOG)
> @echo "Open http://localhost:$(PORT)/rpc_test.html (color) or http://localhost:$(PORT)/rp_test.html (DMG)."
> @echo "Every page loaded writes its report to $(VIEW_LOG). Ctrl+C stops the server."
> $(EMRUN) --no-browser --serve-after-exit --port=$(PORT) \
>     --log-stdout=$(VIEW_LOG) --log-stderr=$(VIEW_LOG) $(COLOR)


##### Cleaning #####
.PHONY: clean
clean:
> rm -rf $(outDir)
