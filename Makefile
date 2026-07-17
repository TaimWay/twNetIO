# twNetIO Makefile --- all CPS standard targets
# This Makefile supports both Windows (VCPKG) and Linux (pkg-config) environments.

# ---------------------------------------------------------------------------
# Platform detection
# ---------------------------------------------------------------------------

UNAME_S := $(shell uname -s 2>/dev/null || echo Windows)

ifeq ($(OS),Windows_NT)
    PLATFORM := Windows
else
    PLATFORM := $(UNAME_S)
endif

# ---------------------------------------------------------------------------
# Variables
# ---------------------------------------------------------------------------

CC      ?= gcc
AR      ?= ar
RANLIB  ?= ranlib
CFLAGS  ?= -std=c99 -Wall -Wextra -Wpedantic -O0 -g
LDFLAGS ?=

PROJECT     := twNetIO
LIBNAME     := libtwnetio
VERSION     := 0.1.0

INCDIR  := include
SRCDIR  := src
BLDDIR  := target
LIBDIR  := target/lib
TESTDIR := tests
EXAMPLEDIR := examples

SOURCES := $(wildcard $(SRCDIR)/*.c)
OBJECTS := $(patsubst $(SRCDIR)/%.c,$(BLDDIR)/%.o,$(SOURCES))
TARGET  := $(LIBDIR)/$(LIBNAME).a
BINDIR  := target/bin

DLLNAME   := twnetio.dll
DLLTARGET := $(BINDIR)/$(DLLNAME)
IMPLIB    := $(LIBDIR)/libtwnetio.dll.a

.DEFAULT_GOAL := help

# ---------------------------------------------------------------------------
# Platform-specific settings
# ---------------------------------------------------------------------------

ifeq ($(PLATFORM),Windows)
    # Windows + VCPKG
    VCPKG_ROOT ?= $(VCPKG_ROOT)
    CFLAGS  += -I"$(VCPKG_ROOT)/installed/x64-windows/include"
    LDFLAGS += -L"$(VCPKG_ROOT)/installed/x64-windows/lib" -lcurl -lws2_32 -lwldap32 -lcrypt32
    DLL_LDFLAGS = -shared
    RMDIR   = rm -rf
    MKDIR   = mkdir -p
    EXE_EXT = .exe
    RM      = rm -f
else ifeq ($(PLATFORM),Darwin)
    # macOS
    CFLAGS  += $(shell pkg-config --cflags libcurl 2>/dev/null || echo "-I/usr/local/opt/curl/include")
    LDFLAGS += $(shell pkg-config --libs libcurl 2>/dev/null || echo "-L/usr/local/opt/curl/lib -lcurl")
    DLL_LDFLAGS = -shared -fPIC
    DLLNAME  = libtwnetio.so
    DLLTARGET = $(BINDIR)/$(DLLNAME)
    RMDIR   = rm -rf
    MKDIR   = mkdir -p
    EXE_EXT =
    RM      = rm -f
else
    # Linux
    CFLAGS  += $(shell pkg-config --cflags libcurl 2>/dev/null || echo "")
    LDFLAGS += $(shell pkg-config --libs libcurl 2>/dev/null || echo "-lcurl")
    DLL_LDFLAGS = -shared -fPIC
    DLLNAME  = libtwnetio.so
    DLLTARGET = $(BINDIR)/$(DLLNAME)
    RMDIR   = rm -rf
    MKDIR   = mkdir -p
    EXE_EXT =
    RM      = rm -f
endif

# ---------------------------------------------------------------------------
# Install prefix detection
# ---------------------------------------------------------------------------

ifeq ($(INSTALL_PREFIX),)
    ifeq ($(PLATFORM),Windows)
        GCC_REAL := $(shell realpath "$$(which gcc 2>/dev/null)" 2>/dev/null || echo /mingw64/bin/gcc.exe)
        GCC_HOME := $(shell dirname "$$(dirname "$(GCC_REAL)")" 2>/dev/null)
        ifeq ($(GCC_HOME),)
            GCC_HOME := /mingw64
        endif
        INSTALL_PREFIX  := $(GCC_HOME)
        GCC_TARGET      := $(shell gcc -dumpmachine 2>/dev/null || echo x86_64-w64-mingw32)
        INSTALL_INCDIR  := $(INSTALL_PREFIX)/$(GCC_TARGET)/include
        INSTALL_LIBDIR  := $(INSTALL_PREFIX)/$(GCC_TARGET)/lib
    else
        INSTALL_PREFIX  := /usr/local
        INSTALL_INCDIR  := $(INSTALL_PREFIX)/include
        INSTALL_LIBDIR  := $(INSTALL_PREFIX)/lib
    endif
endif

ifeq ($(INSTALL_INCDIR),)
    INSTALL_INCDIR := $(INSTALL_PREFIX)/include
endif
ifeq ($(INSTALL_LIBDIR),)
    INSTALL_LIBDIR := $(INSTALL_PREFIX)/lib
endif

CFLAGS  += -I$(INCDIR) -I$(SRCDIR)

# ---------------------------------------------------------------------------
# Colours for help output
# ---------------------------------------------------------------------------

GREEN  := \033[0;32m
YELLOW := \033[0;33m
CYAN   := \033[0;36m
NC     := \033[0m

# ---------------------------------------------------------------------------
# Build targets
# ---------------------------------------------------------------------------

$(BLDDIR)/%.o: $(SRCDIR)/%.c
	@$(MKDIR) $(BLDDIR) 2>/dev/null || true
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET): $(OBJECTS)
	@$(MKDIR) $(LIBDIR) 2>/dev/null || true
	$(AR) rcs $@ $^
	$(RANLIB) $@

build: $(TARGET)
	@printf "$(GREEN)[BUILD] $(PROJECT) v$(VERSION) library built successfully.$(NC)\n"

build.debug: build

build.release: clean
build.release: CFLAGS := $(filter-out -O0 -g,$(CFLAGS)) -O3 -DNDEBUG
build.release:
	@$(MAKE) build CFLAGS='$(CFLAGS)'
	@printf "$(GREEN)[BUILD] $(PROJECT) v$(VERSION) release library built successfully.$(NC)\n"

$(DLLTARGET): $(SOURCES)
	@$(MKDIR) $(BINDIR) 2>/dev/null || true
	@$(MKDIR) $(LIBDIR) 2>/dev/null || true
	$(CC) $(CFLAGS) $(DLL_LDFLAGS) -o $@ $^ $(LDFLAGS) -Wl,--out-implib,$(IMPLIB)

build.dll: $(DLLTARGET)
	@printf "$(GREEN)[BUILD] $(PROJECT) DLL + import lib built.$(NC)\n"
	@printf "  $(YELLOW)DLL:    $(DLLTARGET)$(NC)\n"
	@printf "  $(YELLOW)Import: $(IMPLIB)$(NC)\n"

run: build
	@$(CC) $(CFLAGS) tests/main_test.c $(SOURCES) $(LDFLAGS) -o $(BLDDIR)/run_test$(EXE_EXT)
	@$(BLDDIR)/run_test$(EXE_EXT)

tests:
	@printf "$(YELLOW)[TESTS] Running test suite...$(NC)\n"
	@if [ -f $(TESTDIR)/Makefile ]; then \
		$(MAKE) -C $(TESTDIR); \
	elif [ -f $(TESTDIR)/CMakeLists.txt ]; then \
		$(MKDIR) $(BLDDIR)/tests 2>/dev/null || true; \
		cmake -S $(TESTDIR) -B $(BLDDIR)/tests > /dev/null 2>&1; \
		cmake --build $(BLDDIR)/tests 2>&1; \
	else \
		printf "$(YELLOW)[TESTS] No test framework found in $(TESTDIR)/$(NC)\n"; \
	fi
	@if [ -f $(BLDDIR)/tests/tests$(EXE_EXT) ]; then \
		$(BLDDIR)/tests/tests$(EXE_EXT); \
	fi

examples:
	@name=$(name); \
	if [ -z "$$name" ]; then \
		printf "$(YELLOW)[EXAMPLES] Usage: make examples name=<name>$(NC)\n"; \
		printf "Available examples:\n"; \
		ls $(EXAMPLEDIR)/*.c 2>/dev/null | while read f; do \
			printf "  $$(basename $$f .c)\n"; \
		done; \
	else \
		if [ -f $(EXAMPLEDIR)/$$name.c ]; then \
			printf "$(CYAN)[EXAMPLES] Building $$name...$(NC)\n"; \
			$(CC) $(CFLAGS) $(EXAMPLEDIR)/$$name.c $(SOURCES) $(LDFLAGS) -o $(BLDDIR)/example_$$name$(EXE_EXT) && \
			printf "$(GREEN)[EXAMPLES] Running $$name...$(NC)\n" && \
			$(BLDDIR)/example_$$name$(EXE_EXT); \
		else \
			printf "$(YELLOW)[EXAMPLES] Example '$$name' not found in $(EXAMPLEDIR)/$(NC)\n"; \
		fi; \
	fi

clean:
	@printf "$(CYAN)[CLEAN] Removing build artifacts...$(NC)\n"
	@$(RMDIR) $(BLDDIR) 2>/dev/null || true
	@printf "$(GREEN)[CLEAN] Done.$(NC)\n"

format:
	@printf "$(CYAN)[FORMAT] Running clang-format...$(NC)\n"
	@clang-format -i $(INCDIR)/*.h $(SRCDIR)/*.c $(SRCDIR)/*.h 2>/dev/null
	@printf "$(GREEN)[FORMAT] Done.$(NC)\n"

check:
	@printf "$(CYAN)[CHECK] Static analysis...$(NC)\n"
	@$(CC) $(CFLAGS) -fsyntax-only $(SOURCES) $(INCDIR)/*.h 2>&1
	@printf "$(GREEN)[CHECK] Syntax check passed.$(NC)\n"

install: build
	@printf "$(CYAN)[INSTALL] Installing $(PROJECT) (static) ...$(NC)\n"
	@printf "  Prefix:  $(INSTALL_PREFIX)\n"
	@printf "  Include: $(INSTALL_INCDIR)\n"
	@printf "  Lib:     $(INSTALL_LIBDIR)\n"
	@mkdir -p "$(INSTALL_INCDIR)" "$(INSTALL_LIBDIR)" 2>/dev/null || true
	@cp "$(INCDIR)/netio.h" "$(INSTALL_INCDIR)/"
	@cp "$(TARGET)" "$(INSTALL_LIBDIR)/"
	@printf "$(GREEN)[INSTALL] Done.$(NC)\n"
	@printf "  $(GREEN)Now: #include <netio.h>  &  gcc -std=c99 ... -ltwnetio -lcurl$(NC)\n"

install-dll: build.dll
	@printf "$(CYAN)[INSTALL-DLL] Installing $(PROJECT) (shared) ...$(NC)\n"
	@printf "  Prefix:  $(INSTALL_PREFIX)\n"
	@printf "  Include: $(INSTALL_INCDIR)\n"
	@printf "  Lib:     $(INSTALL_LIBDIR)\n"
	@mkdir -p "$(INSTALL_INCDIR)" "$(INSTALL_LIBDIR)" "$(INSTALL_PREFIX)/bin" 2>/dev/null || true
	@cp "$(INCDIR)/netio.h" "$(INSTALL_INCDIR)/"
	@cp "$(IMPLIB)" "$(INSTALL_LIBDIR)/"
	@cp "$(DLLTARGET)" "$(INSTALL_PREFIX)/bin/"
	@if [ -d /mingw64/bin ] && [ "$(INSTALL_PREFIX)" != /mingw64 ]; then \
		cp "$(DLLTARGET)" /mingw64/bin/ 2>/dev/null || true; \
		printf "  $(YELLOW)DLL also copied to /mingw64/bin/ (in PATH)$(NC)\n"; \
	fi
	@if [ -n "$(VCPKG_ROOT)" ] && [ -f "$(VCPKG_ROOT)/installed/x64-windows/bin/libcurl.dll" ]; then \
		cp "$(VCPKG_ROOT)/installed/x64-windows/bin/libcurl.dll" "$(INSTALL_PREFIX)/bin/" 2>/dev/null || true; \
		cp "$(VCPKG_ROOT)/installed/x64-windows/bin/z.dll" "$(INSTALL_PREFIX)/bin/" 2>/dev/null || true; \
		printf "  $(YELLOW)Runtime deps also copied: libcurl.dll z.dll$(NC)\n"; \
	fi
	@printf "$(GREEN)[INSTALL-DLL] Done.$(NC)\n"
	@printf "  $(GREEN)Now: #include <netio.h>  &  gcc -std=c99 ... -ltwnetio$(NC)\n"

uninstall:
	@printf "$(CYAN)[UNINSTALL] Removing ...$(NC)\n"
	@rm -f "$(INSTALL_INCDIR)/netio.h" 2>/dev/null || true
	@rm -f "$(INSTALL_LIBDIR)/libtwnetio.a" 2>/dev/null || true
	@rm -f "$(INSTALL_LIBDIR)/libtwnetio.dll.a" 2>/dev/null || true
	@rm -f "$(INSTALL_PREFIX)/bin/twnetio.dll" 2>/dev/null || true
	@printf "$(GREEN)[UNINSTALL] Done.$(NC)\n"

# ---------------------------------------------------------------------------
# Help (default target)
# ---------------------------------------------------------------------------

help:
	@printf "$(GREEN)========================================$(NC)\n"
	@printf "$(GREEN)  $(PROJECT) v$(VERSION) - Makefile Help$(NC)\n"
	@printf "$(GREEN)========================================$(NC)\n"
	@printf "\n"
	@printf "$(CYAN)Quick:$(NC)\n"
	@printf "  $(YELLOW)make build$(NC)                 Build static library (.a) — no DLL needed\n"
	@printf "  $(YELLOW)make install$(NC)             Install static library to system path\n"
	@printf "  $(YELLOW)make uninstall$(NC)           Remove from system path\n"
	@printf "\n"
	@printf "$(CYAN)Build:$(NC)\n"
	@printf "  $(YELLOW)make build$(NC)                 Build static library (.a)\n"
	@printf "  $(YELLOW)make build.debug$(NC)            Same as 'make build'\n"
	@printf "  $(YELLOW)make build.release$(NC)          Build with -O3 optimisation\n"
	@printf "  $(YELLOW)make build.dll$(NC)            Build shared library (DLL)\n"
	@printf "  $(YELLOW)make install-dll$(NC)          Install shared library (DLL) to system path\n"
	@printf "\n"
	@printf "$(CYAN)Development:$(NC)\n"
	@printf "  $(YELLOW)make check$(NC)                  Fast syntax/type check (no full build)\n"
	@printf "  $(YELLOW)make format$(NC)                 Run clang-format on all source files\n"
	@printf "  $(YELLOW)make tests$(NC)                  Run cmocka test suite\n"
	@printf "  $(YELLOW)make examples name=<name>$(NC)    Build and run an example\n"
	@printf "  $(YELLOW)make clean$(NC)                  Remove all build artifacts\n"
	@printf "\n"
	@printf "$(CYAN)Install prefix:$(NC)  $(INSTALL_PREFIX)\n"
	@printf "\n"
