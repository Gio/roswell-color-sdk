# Roswell Color SDK [GNUMakefile]
#
#  Note:
#    I found that '.RECIPEPREFIX' doesn't work with '»' in UTF-8 format but
#    does in ISO 8859-1. If this crashes with "permission denied", ensure the
#    character encoding is set to 'ISO 8859-1' or 'Windows 1252'.
#
#  Targets:
#    make                   performs full build
#    make rcsdk             builds librc
#    make tools             copies tools
#    make bios              copies the boot sequence
#    make test              builds and runs test programs
#    make raylib            imports and builds raylib
#    make release           performs full build
#    make dist              creates .tar archive
#    make clean             cleans built and intermediate files (keeps raylib)
#    make distclean         cleans all built and imported files
#
#  Layout:
#    src/                   SDK source
#    tools/                 art & audio editors
#    bios/                  boot sequence, built into a game (see bios/README.md)
#    tests/                 test programs (see tests/README.md)
#    inc/                   headers (raylib/raylib.h, rc_dev.h)
#    lib/raylib/            raylib web library (libraylib.web.a)
#    vendor/raylib/         raylib 6 source
#    build/                 intermediate files
#    rcsdk-x.y.z/           SDK output
#
#
#  Calling 'make' checks first for 'lib/raylib/libraylib.web.a', and, if not
#  found, checks for the source under vendor/raylib. If not found, it will
#  clone the raylib git repo and proceed with building the SDK.


##### §1 Setup #####
### §1.1 Names
NAME       = rcsdk
VERSION    = 1
SUBVERSION = 0
MINVERSION = 0
DIST_NAME  = $(NAME)-v$(VERSION).$(SUBVERSION).$(MINVERSION)

# Raylib
RAYLIB_VERSION = 6.0

### §1.2 Utils
CC   = emcc
AR   = emar
TAR  = tar
ZIP  = lzip
NODE = node

# Flags (tests link emscripten's own GLFW, which libraylib.web.a needs)
CFLAGS    = -std=c99 -Wall -Wextra -O2
TESTFLAGS =
TESTLIBS  = -sUSE_GLFW=3

### §1.3 Directories
srcDir  = src
toolDir = tools
biosDir = bios
testDir = tests
incDir  = inc
libDir  = lib
venDir  = vendor
tmpDir  = build
objDir  = $(tmpDir)/obj
rayINC  = $(incDir)/raylib
rayLIB  = $(libDir)/raylib
raySRC  = $(venDir)/raylib
rayTMP  = $(tmpDir)/raylib
testTMP = $(tmpDir)/test
sdkDir  = $(DIST_NAME)
sdkInc  = $(sdkDir)/inc/$(NAME)
sdkLib  = $(sdkDir)/lib/$(NAME)
sdkTool = $(sdkDir)/tools
sdkBios = $(sdkDir)/bios

### §1.4 Vendor
RAYLIB_REPO = https://github.com/raysan5/raylib.git

### §1.5 Files
# Raylib
RAYLIB_LIB    = $(rayLIB)/libraylib.web.a
RAYLIB_HEADER = $(rayINC)/raylib.h

# Objects
OBJS = $(objDir)/core.o     \
       $(objDir)/display.o  \
       $(objDir)/dmg.o      \
       $(objDir)/input.o    \
       $(objDir)/audio.o    \
       $(objDir)/rng.o      \
       $(objDir)/platform.o

# Tests
TESTS   = core rng tiles map sprites audio music input dmg bios biosdmg debug
BIOS_JS = $(testTMP)/test_bios.js $(testTMP)/test_biosdmg.js
TEST_JS = $(TESTS:%=$(testTMP)/test_%.js)

# Outputs
TMP_LIB    = $(tmpDir)/librc.a

### §1.6 Make stuff
.RECIPEPREFIX = »
.DEFAULT_GOAL = release


##### §2 Macros & Patterns #####
# Object files
$(objDir)/%.o: $(srcDir)/%.c $(srcDir)/internal.h $(incDir)/rc_dev.h $(RAYLIB_HEADER)
» @mkdir -p $(dir $@)
» $(CC) $(CFLAGS) -I$(srcDir) -I$(incDir) -I$(rayINC) -c -o $@ $<

# Test programs
$(testTMP)/test_%.js: $(testDir)/test_%.c $(testDir)/rctest.h $(TMP_LIB) $(RAYLIB_LIB)
» @mkdir -p $(dir $@)
» $(CC) $(CFLAGS) $(TESTFLAGS) -I$(incDir) -I$(rayINC) -o $@ $< $(TMP_LIB) $(RAYLIB_LIB) $(TESTLIBS)

# The boot sequence is source a game builds in, so its tests compile it too
$(BIOS_JS): $(testTMP)/test_%.js: $(testDir)/test_%.c $(testDir)/rctest.h \
            $(biosDir)/bios.c $(biosDir)/bios.h $(TMP_LIB) $(RAYLIB_LIB)
» @mkdir -p $(dir $@)
» $(CC) $(CFLAGS) $(TESTFLAGS) -I$(incDir) -I$(rayINC) -I$(biosDir) -o $@ \
      $< $(biosDir)/bios.c $(TMP_LIB) $(RAYLIB_LIB) $(TESTLIBS)

$(testTMP)/test_dmg.js:     TESTFLAGS = -DRC_DMG
$(testTMP)/test_biosdmg.js: TESTFLAGS = -DRC_DMG
$(testTMP)/test_debug.js:   TESTFLAGS = -DRC_DEBUG


##### §3 Targets #####
### §3.1 Cooking
# Raylib
.PHONY: raylib
$(raySRC):
» @mkdir -p $(dir $@)
» git -c advice.detachedHead=false clone --quiet --depth 1 --branch $(RAYLIB_VERSION) $(RAYLIB_REPO) $@

raylib: $(RAYLIB_LIB) $(RAYLIB_HEADER)
$(RAYLIB_LIB): | $(raySRC)
» rm -rf $(rayTMP)
» @mkdir -p $(tmpDir) $(dir $@)
» cp -r $(raySRC)/src $(rayTMP)
» $(MAKE) -C $(rayTMP) PLATFORM=PLATFORM_WEB RAYLIB_LIBTYPE=STATIC RAYLIB_RELEASE_PATH=.
» cp $(rayTMP)/$(notdir $@) $@

$(RAYLIB_HEADER): | $(raySRC)
» @mkdir -p $(dir $@)
» cp $(raySRC)/src/$(notdir $@) $@

# Art & Audio Tools
.PHONY: tools
tools:
» mkdir -p $(sdkTool)
» cp -r $(toolDir)/. $(sdkTool)

# Boot sequence: source, built into each game rather than into the library
.PHONY: bios
bios:
» mkdir -p $(sdkBios)
» cp -r $(biosDir)/. $(sdkBios)


# Roswell Color SDK library
.PHONY: rcsdk
rcsdk: $(TMP_LIB)
$(TMP_LIB): $(OBJS)
» rm -f $@
» $(AR) rcs $@ $^

### §3.2 Tasting
# Test suite
.PHONY: test
test: $(TEST_JS)
» @for t in $(TEST_JS); do $(NODE) $$t || exit 1; done

### §3.3 Serving
# Release
.PHONY: release
release: rcsdk raylib tools bios
» mkdir -p $(sdkDir)/$(rayLIB) $(sdkDir)/$(rayINC) $(sdkInc) $(sdkLib)
» cp $(TMP_LIB) $(sdkLib)
» cp $(RAYLIB_LIB) $(sdkDir)/$(rayLIB)
» cp $(incDir)/rc_dev.h $(sdkInc)
» cp $(RAYLIB_HEADER) $(sdkDir)/$(rayINC)
» cp LICENSE $(sdkDir)

# Distribution
.PHONY: dist
dist: release
» $(TAR) -cf $(DIST_NAME).tar $(sdkDir)
» $(ZIP) -kf $(DIST_NAME).tar

### §3.4 Cleaning
# Easy clean
.PHONY: clean
clean:
» rm -rf $(objDir) $(testTMP) $(TMP_LIB) $(sdkDir)

# Full clean (even raylib)
.PHONY: distclean
distclean:
» rm -rf $(tmpDir) $(libDir) $(rayINC) $(venDir) $(sdkDir) $(DIST_NAME).tar $(DIST_NAME).tar.*
