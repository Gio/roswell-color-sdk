# Roswell Color SDK [GNUmakefile]
#
#  Note:
#    I found that '.RECIPEPREFIX' doesn't work with '»' in UTF-8 format but
#    does in ISO 8859-1. If this crashes with "permission denied", ensure the
#    character encoding is set to 'ISO 8859-1' or 'Windows 1252'.
#
#  Targets:
#    make
#    make rcsdk             builds librc
#    make test              builds and runs test programs
#    make raylib            imports and builds raylib
#    make release           performs full build
#    make dist              creates .tar archive
#    make clean             cleans built and intermediate files (keeps raylib)
#    make distclean         cleans all built and imported files
#
#  Layout:
#    bios/                  BIOS (bios.c, bios.h)
#    inc/                   headers (raylib/, rcsdk/)
#    src/                   SDK source
#    tests/                 test programs
#    tools/                 art & audio editors
#  Temp:
#    build/                 intermediate files
#    lib/raylib/            raylib web library (libraylib.web.a)
#    vendor/raylib/         raylib 6 source
#    rcsdk-x.y.z/           Roswell Color SDK release
#
#
#  Calling 'make' checks first for 'lib/raylib/libraylib.web.a', and, if not
#  found, checks for the source under vendor/raylib. If not found, it will
#  clone the raylib git repo and proceed with building the SDK.


##### §1 Setup #####
### §1.1 Names
NAME       = rcsdk
VERSION    = 2
SUBVERSION = 0
MINVERSION = 2
DIST_NAME  = $(NAME)-v$(VERSION).$(SUBVERSION).$(MINVERSION)

# Raylib
RAYLIB_VERSION = 6.0


### §1.2 Utils
CC  = emcc
AR  = emar
TAR = tar
ZIP = gzip
LZ  = lzip

# Flags
CFLAGS    = -std=c99 -Wall -Wextra -O2


### §1.3 Directories
srcDir  = src
toolDir = tools
biosDir = bios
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
RAYLIB_HEADER = $(rayINC)/raylib.h
RAYLIB_LIB    = $(rayLIB)/libraylib.web.a

# Objects
OBJS = $(objDir)/core.o     \
       $(objDir)/display.o  \
       $(objDir)/dmg.o      \
       $(objDir)/input.o    \
       $(objDir)/audio.o    \
       $(objDir)/rng.o      \
       $(objDir)/save.o     \
       $(objDir)/platform.o

# Outputs
TMP_LIB    = $(tmpDir)/librc.a


### §1.6 Make stuff
.RECIPEPREFIX = »
.DEFAULT_GOAL = release



##### §2 Macros & Patterns #####
# Object files
$(objDir)/%.o: $(srcDir)/%.c $(srcDir)/internal.h $(incDir)/rc_dev.h $(RAYLIB_HEADER)
» @mkdir -p $(@D)
» $(CC) $(CFLAGS) -I$(srcDir) -I$(incDir) -I$(rayINC) -c -o $@ $<

# Raylib import..
$(raySRC):
» @mkdir -p $(@D)
» git -c advice.detachedHead=false clone --quiet --depth 1 --branch $(RAYLIB_VERSION) $(RAYLIB_REPO) $@

# ..if and only if header/library are missing
ifeq ($(wildcard $(RAYLIB_LIB)),)
$(RAYLIB_LIB): | $(raySRC)
endif
ifeq ($(wildcard $(RAYLIB_HEADER)),)
$(RAYLIB_HEADER): | $(raySRC)
endif

# Just a quick copy
$(RAYLIB_HEADER):
» @mkdir -p $(@D)
» cp $(raySRC)/src/$(notdir $@) $@



##### §3 Targets #####
### §3.1 Cooking
# Raylib
.PHONY: raylib
raylib: $(RAYLIB_LIB) $(RAYLIB_HEADER)
$(RAYLIB_LIB):
» rm -rf $(rayTMP)
» @mkdir -p $(tmpDir) $(@D)
» cp -r $(raySRC)/src $(rayTMP)
» $(MAKE) -C $(rayTMP) PLATFORM=PLATFORM_WEB RAYLIB_LIBTYPE=STATIC RAYLIB_RELEASE_PATH=.
» cp $(rayTMP)/$(notdir $@) $@

# Roswell Color SDK library
.PHONY: rcsdk
rcsdk: $(TMP_LIB)
$(TMP_LIB): $(OBJS)
» rm -f $@
» $(AR) rcs $@ $^


### §3.2 Tasting
# Test suite
# Recursive Make Considered Harmful :(
.PHONY: test
test: release
» $(MAKE) -C tests test


### §3.3 Serving
# Release
.PHONY: release
release: rcsdk raylib
» mkdir -p $(sdkDir)/$(rayLIB) $(sdkDir)/$(rayINC) $(sdkInc) $(sdkLib) $(sdkTool) $(sdkBios)
» cp $(TMP_LIB) $(sdkLib)
» cp $(RAYLIB_LIB) $(sdkDir)/$(rayLIB)
» cp $(incDir)/rc_dev.h $(sdkInc)
» cp $(RAYLIB_HEADER) $(sdkDir)/$(rayINC)
» cp -r $(toolDir)/*.* $(sdkTool)
» cp $(biosDir)/bios.c $(sdkBios)
» cp $(biosDir)/bios.h $(sdkDir)/inc
» cp LICENSE README.md USAGE.md GUIDE.md $(sdkDir)

# Distribution
.PHONY: dist
dist: release
» $(TAR) -cf $(DIST_NAME).tar $(sdkDir)
» $(ZIP) -kf $(DIST_NAME).tar
» $(LZ) -kf $(DIST_NAME).tar


### §3.4 Cleaning
# Easy clean
.PHONY: clean
clean:
» rm -rf $(tmpDir) $(NAME)-*/

# Full clean (even raylib)
.PHONY: distclean
distclean: clean
» rm -rf $(libDir) $(rayINC) $(venDir) $(NAME)-*.tar*
