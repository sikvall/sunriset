# SPDX-License-Identifier: MIT
# Makefile for sunriset and libsunriset

VERSION     := $(shell sed -n 's/^\#define SUNRISET_VERSION[[:space:]]*"\([^"]*\)".*/\1/p' include/version.h)
CC          ?= cc
AR          ?= ar
PREFIX      ?= /usr/local
BINDIR      := $(PREFIX)/bin
LIBDIR      := $(PREFIX)/lib
INCLUDEDIR  := $(PREFIX)/include
PKGCONFIGDIR := $(LIBDIR)/pkgconfig

CFLAGS      ?= -O2
WARNFLAGS   := -Wall -Wextra -Wpedantic
LIB_CFLAGS  := -std=c11 $(WARNFLAGS) $(CFLAGS) -Iinclude
CLI_CFLAGS  := -std=c11 -D_POSIX_C_SOURCE=200809L $(WARNFLAGS) $(CFLAGS) -Iinclude
LDFLAGS     ?=
STATIC      ?= 0
ifeq ($(STATIC),1)
TARGET_LDFLAGS := $(LDFLAGS) -static
else
TARGET_LDFLAGS := $(LDFLAGS)
endif
LDLIBS      := -lm

LIB_SRCS    := src/timeutil.c src/grid.c src/solar.c src/moon.c
LIB_OBJS    := $(LIB_SRCS:.c=.o)
LIB_PICOBJS := $(LIB_SRCS:.c=.pic.o)

CLI_SRCS    := src/cli.c src/format.c src/main.c
CLI_OBJS    := $(CLI_SRCS:.c=.o)

STATIC_LIB  := libsunriset.a
SHARED_LIB  := libsunriset.so
TARGET      := sunriset
PC_FILE     := sunriset.pc
TEST_BIN    := tests/test_lib
TARBALL     := $(TARGET)-$(VERSION).tar.gz
DEB_ARCH    := $(shell dpkg --print-architecture 2>/dev/null || uname -m)
DEB_PKG     := $(TARGET)_$(VERSION)_$(DEB_ARCH).deb
DIST_FILES  := LICENSE Makefile PROJECT.md README.md LIBREADME.md CHANGELOG.md \
               include/sunriset.h include/version.h \
               $(LIB_SRCS) $(CLI_SRCS) src/cli.h tests/test_lib.c

.PHONY: all lib static test install uninstall tarball deb clean

all: lib $(TARGET) $(PC_FILE)

lib: $(STATIC_LIB) $(SHARED_LIB)

$(STATIC_LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(SHARED_LIB): $(LIB_PICOBJS)
	$(CC) -shared -o $@ $^ $(LDLIBS)

src/timeutil.o: src/timeutil.c include/sunriset.h include/version.h
	$(CC) $(LIB_CFLAGS) -c -o $@ $<

src/grid.o: src/grid.c include/sunriset.h include/version.h
	$(CC) $(LIB_CFLAGS) -c -o $@ $<

src/solar.o: src/solar.c include/sunriset.h include/version.h
	$(CC) $(LIB_CFLAGS) -c -o $@ $<

src/moon.o: src/moon.c include/sunriset.h include/version.h
	$(CC) $(LIB_CFLAGS) -c -o $@ $<

%.pic.o: %.c include/sunriset.h include/version.h
	$(CC) $(LIB_CFLAGS) -fPIC -c -o $@ $<

src/cli.o: src/cli.c src/cli.h include/sunriset.h include/version.h
	$(CC) $(CLI_CFLAGS) -c -o $@ $<

src/format.o: src/format.c src/cli.h include/sunriset.h include/version.h
	$(CC) $(CLI_CFLAGS) -c -o $@ $<

src/main.o: src/main.c src/cli.h include/sunriset.h include/version.h
	$(CC) $(CLI_CFLAGS) -c -o $@ $<

$(TARGET): $(CLI_OBJS) $(STATIC_LIB)
	$(CC) $(TARGET_LDFLAGS) -o $@ $(CLI_OBJS) $(STATIC_LIB) $(LDLIBS)

static: $(CLI_OBJS) $(STATIC_LIB)
	$(CC) $(LDFLAGS) -static -o $(TARGET) $(CLI_OBJS) $(STATIC_LIB) $(LDLIBS)

$(PC_FILE): Makefile include/version.h
	@printf 'prefix=%s\n' '$(PREFIX)' > $@
	@printf 'exec_prefix=$${prefix}\n' >> $@
	@printf 'libdir=$${exec_prefix}/lib\n' >> $@
	@printf 'includedir=$${prefix}/include\n\n' >> $@
	@printf 'Name: sunriset\n' >> $@
	@printf 'Description: Solar sunrise/sunset, twilight, and lunar calculation library\n' >> $@
	@printf 'Version: %s\n' '$(VERSION)' >> $@
	@printf 'Libs: -L$${libdir} -lsunriset -lm\n' >> $@
	@printf 'Cflags: -I$${includedir}\n' >> $@

$(TEST_BIN): tests/test_lib.c $(STATIC_LIB)
	$(CC) $(LIB_CFLAGS) -o $@ tests/test_lib.c $(STATIC_LIB) $(LDLIBS)

test: $(TEST_BIN) $(TARGET)
	./$(TEST_BIN)

install: all
	install -d $(DESTDIR)$(BINDIR) $(DESTDIR)$(LIBDIR) \
		$(DESTDIR)$(INCLUDEDIR) $(DESTDIR)$(PKGCONFIGDIR)
	install -m 755 $(TARGET) $(DESTDIR)$(BINDIR)/$(TARGET)
	install -m 644 $(STATIC_LIB) $(DESTDIR)$(LIBDIR)/$(STATIC_LIB)
	install -m 755 $(SHARED_LIB) $(DESTDIR)$(LIBDIR)/$(SHARED_LIB)
	install -m 644 include/sunriset.h $(DESTDIR)$(INCLUDEDIR)/sunriset.h
	install -m 644 include/version.h $(DESTDIR)$(INCLUDEDIR)/version.h
	install -m 644 $(PC_FILE) $(DESTDIR)$(PKGCONFIGDIR)/$(PC_FILE)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET) \
		$(DESTDIR)$(LIBDIR)/$(STATIC_LIB) \
		$(DESTDIR)$(LIBDIR)/$(SHARED_LIB) \
		$(DESTDIR)$(INCLUDEDIR)/sunriset.h \
		$(DESTDIR)$(INCLUDEDIR)/version.h \
		$(DESTDIR)$(PKGCONFIGDIR)/$(PC_FILE)

tarball: $(DIST_FILES)
	@rm -rf .dist-stage
	@mkdir -p .dist-stage/$(TARGET)-$(VERSION)/include \
		.dist-stage/$(TARGET)-$(VERSION)/src \
		.dist-stage/$(TARGET)-$(VERSION)/tests
	@cp LICENSE Makefile PROJECT.md README.md LIBREADME.md CHANGELOG.md .dist-stage/$(TARGET)-$(VERSION)/
	@cp include/sunriset.h include/version.h .dist-stage/$(TARGET)-$(VERSION)/include/
	@cp $(LIB_SRCS) $(CLI_SRCS) src/cli.h .dist-stage/$(TARGET)-$(VERSION)/src/
	@cp tests/test_lib.c .dist-stage/$(TARGET)-$(VERSION)/tests/
	tar -czf $(TARBALL) -C .dist-stage $(TARGET)-$(VERSION)
	@rm -rf .dist-stage
	@echo "Created $(TARBALL)"

deb: all
	@rm -rf .deb-stage $(PC_FILE)
	$(MAKE) install PREFIX=/usr DESTDIR=$(CURDIR)/.deb-stage
	@rm -f $(PC_FILE)
	@$(MAKE) $(PC_FILE) PREFIX=$(PREFIX)
	@install -d .deb-stage/DEBIAN
	@printf 'Package: %s\n' '$(TARGET)' > .deb-stage/DEBIAN/control
	@printf 'Version: %s\n' '$(VERSION)' >> .deb-stage/DEBIAN/control
	@printf 'Section: science\n' >> .deb-stage/DEBIAN/control
	@printf 'Priority: optional\n' >> .deb-stage/DEBIAN/control
	@printf 'Architecture: %s\n' '$(DEB_ARCH)' >> .deb-stage/DEBIAN/control
	@printf 'Depends: libc6\n' >> .deb-stage/DEBIAN/control
	@printf 'Maintainer: Täpp-Anders Sikvall <anders@sikvall.se>\n' >> .deb-stage/DEBIAN/control
	@printf 'Description: Solar sunrise/sunset, twilight, and lunar calculator\n' >> .deb-stage/DEBIAN/control
	@printf ' Calculates sunrise, sunset, twilight, solstices/equinoxes, and lunar\n' >> .deb-stage/DEBIAN/control
	@printf ' rise/set/quarter tables with height dip and Maidenhead grid support.\n' >> .deb-stage/DEBIAN/control
	@printf ' Includes the libsunriset C11 library and development headers.\n' >> .deb-stage/DEBIAN/control
	dpkg-deb --root-owner-group --build .deb-stage $(DEB_PKG)
	@rm -rf .deb-stage
	@echo "Created $(DEB_PKG)"

clean:
	rm -rf $(LIB_OBJS) $(LIB_PICOBJS) $(CLI_OBJS) \
		$(STATIC_LIB) $(SHARED_LIB) $(TARGET) $(PC_FILE) $(TEST_BIN) \
		$(TARBALL) $(DEB_PKG) .dist-stage .deb-stage
