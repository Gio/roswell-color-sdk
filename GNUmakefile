# Pod Link Cable library [GNUmakefile]
#
#  Note:
#    I found that '.RECIPEPREFIX' doesn't work with '»' in UTF-8 format but
#    does in ISO 8859-1. If this crashes with "permission denied", ensure the
#    character encoding is set to 'ISO 8859-1' or 'Windows 1252'.
#
#  Targets:
#    make
#    make plc               builds libplc.a
#    make release           performs full build
#    make dist              creates .tar archive
#    make clean             cleans built and intermediate files
#    make distclean         cleans all built files and archives
#
#  Layout:
#    bios/                  link BIOS (plc_bios.c, plc_bios.h)
#    inc/                   development header (plc_dev.h)
#    src/                   library source
#  Temp:
#    build/                 intermediate files
#    plc-x.y.z/             Pod Link Cable library release
#
#
#  The library builds on its own: it needs nothing of the Roswell Color SDK.
#  The game compiles bios/plc_bios.c with the SDK, which joins the two.
#


##### §1 Setup #####
### §1.1 Names
NAME       = plc
VERSION    = 0
SUBVERSION = 1
MINVERSION = 0
DIST_NAME  = $(NAME)-v$(VERSION).$(SUBVERSION).$(MINVERSION)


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
biosDir = bios
incDir  = inc
tmpDir  = build
objDir  = $(tmpDir)/obj
plcDir  = $(DIST_NAME)
plcInc  = $(plcDir)/inc/$(NAME)
plcLib  = $(plcDir)/lib/$(NAME)
plcBios = $(plcDir)/bios


### §1.4 Files
# Objects
OBJS = $(objDir)/link.o     \
       $(objDir)/platform.o

# Outputs
TMP_LIB = $(tmpDir)/libplc.a


### §1.5 Make stuff
.RECIPEPREFIX = »
.DEFAULT_GOAL = release



##### §2 Macros & Patterns #####
# Object files
$(objDir)/%.o: $(srcDir)/%.c $(srcDir)/internal.h $(incDir)/plc_dev.h
» @mkdir -p $(@D)
» $(CC) $(CFLAGS) -I$(srcDir) -I$(incDir) -c -o $@ $<



##### §3 Targets #####
### §3.1 Cooking
# Pod Link Cable library
.PHONY: plc
plc: $(TMP_LIB)
$(TMP_LIB): $(OBJS)
» rm -f $@
» $(AR) rcs $@ $^


### §3.2 Serving
# Release
.PHONY: release
release: plc
» mkdir -p $(plcInc) $(plcLib) $(plcBios)
» cp $(TMP_LIB) $(plcLib)
» cp $(incDir)/plc_dev.h $(plcInc)
» cp $(biosDir)/plc_bios.c $(plcBios)
» cp $(biosDir)/plc_bios.h $(plcDir)/inc
» cp LICENSE README.md USAGE.md GUIDE.md $(plcDir)

# Distribution
.PHONY: dist
dist: release
» $(TAR) -cf $(DIST_NAME).tar $(plcDir)
» $(ZIP) -kf $(DIST_NAME).tar
» $(LZ) -kf $(DIST_NAME).tar


### §3.3 Cleaning
# Easy clean
.PHONY: clean
clean:
» rm -rf $(tmpDir) $(NAME)-*/

# Full clean
.PHONY: distclean
distclean: clean
» rm -rf $(NAME)-*.tar*
