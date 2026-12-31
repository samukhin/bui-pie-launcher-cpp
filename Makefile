SHELL := /bin/bash
.SUFFIXES:

ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
export PATH := $(HOME)/.local/bin:$(PATH)

VERSION ?= 0.1.0
BUI_REPO ?= https://github.com/ppmpreetham/BUI.git
BUI_REF ?= 44946768864edc0f58f87c9d980911777ccf979a
BUI_DIR ?= $(ROOT)/.deps/BUI
BUI_BUILD_DIR ?= $(ROOT)/.build/bui
BUI_STAMP := $(BUI_BUILD_DIR)/.bui-built

CXX ?= g++
CXXFLAGS ?= -O2
ALL_CXXFLAGS := -std=c++20 -Wall -Wextra $(CXXFLAGS)
CPPFLAGS += -I$(ROOT)/src -I$(BUI_DIR)/kit/include -I$(BUI_DIR)/gpu/include -I$(BUI_DIR)/core/include
CPPFLAGS += -I$(BUI_DIR)/kit/extern/wayland_dynload
CPPFLAGS += -DBUI_PIE_LAUNCHER_VERSION=\"$(VERSION)\"
WAYLAND_COMPAT_LDFLAGS := -Wl,--wrap=wayland_dynload_client_init \
                          -Wl,--wrap=BK_press -Wl,--wrap=BK_release \
                          -Wl,--wrap=BK_motion -Wl,--wrap=BK_cancel

BUI_LIBS := $(BUI_BUILD_DIR)/kit/libbui_kit.a \
            $(BUI_BUILD_DIR)/gpu/libbui_gpu.a \
            $(BUI_BUILD_DIR)/core/libbui_core.a
LDLIBS := -Wl,--start-group $(BUI_LIBS) -Wl,--end-group -ldl -lm -lpthread

BIN := $(ROOT)/bin/bui-pie-launcher
STATIC_BIN := $(ROOT)/bin/bui-pie-launcher-static
OBJ_DIR := $(ROOT)/.build/obj
LIB_SRC := src/text_util.cpp src/desktop.cpp src/desktop_scan.cpp src/launch.cpp src/catalog.cpp src/pie_ui.cpp src/pie_window.cpp src/pointer_compat.cpp src/wayland_compat.cpp src/ui.cpp src/indicator.cpp src/instance.cpp src/chooser.cpp src/cli.cpp
MAIN_SRC := src/main.cpp
LIB_OBJ := $(patsubst src/%.cpp,$(OBJ_DIR)/%.o,$(LIB_SRC))
ALL_OBJ := $(LIB_OBJ) $(OBJ_DIR)/main.o
TEST_BIN := $(ROOT)/.build/ui_test
TEST_SRC := $(wildcard tests/*.cpp)
TEST_OBJ := $(patsubst tests/%.cpp,$(OBJ_DIR)/tests/%.o,$(TEST_SRC))
DEPS := $(ALL_OBJ:.o=.d) $(TEST_OBJ:.o=.d)
PREFIX ?= $(HOME)/.local
BINDIR ?= $(PREFIX)/bin

.PHONY: all static test test-sanitize run list clean distclean update-bui install uninstall

all: $(BIN)

static: $(STATIC_BIN)

$(BUI_STAMP): $(ROOT)/scripts/build-bui.sh
	@BUI_REPO="$(BUI_REPO)" BUI_REF="$(BUI_REF)" \
	  BUI_DIR="$(BUI_DIR)" BUI_BUILD_DIR="$(BUI_BUILD_DIR)" \
	  BUI_DEPS_DIR="$(ROOT)/.deps" \
	  "$(ROOT)/scripts/build-bui.sh"
	@mkdir -p "$(BUI_BUILD_DIR)"
	@touch "$@"

$(OBJ_DIR)/%.o: src/%.cpp | $(BUI_STAMP)
	@mkdir -p "$(dir $@)"
	$(CXX) $(ALL_CXXFLAGS) $(CPPFLAGS) -MMD -MP -c "$<" -o "$@"

$(OBJ_DIR)/tests/%.o: tests/%.cpp | $(BUI_STAMP)
	@mkdir -p "$(dir $@)"
	$(CXX) $(ALL_CXXFLAGS) $(CPPFLAGS) -MMD -MP -c "$<" -o "$@"

$(BIN): $(ALL_OBJ) $(BUI_STAMP)
	@mkdir -p "$(dir $@)"
	$(CXX) $(ALL_CXXFLAGS) $(ALL_OBJ) $(LDLIBS) $(WAYLAND_COMPAT_LDFLAGS) -o "$@"

$(STATIC_BIN): $(ALL_OBJ) $(BUI_STAMP)
	@mkdir -p "$(dir $@)"
	$(CXX) $(ALL_CXXFLAGS) -static $(ALL_OBJ) $(LDLIBS) $(WAYLAND_COMPAT_LDFLAGS) -s -o "$@"

$(TEST_BIN): $(TEST_OBJ) $(LIB_OBJ) $(BUI_STAMP)
	$(CXX) $(ALL_CXXFLAGS) $(TEST_OBJ) $(LIB_OBJ) $(LDLIBS) $(WAYLAND_COMPAT_LDFLAGS) -o "$@"

test: $(TEST_BIN)
	"$(TEST_BIN)"

test-sanitize:
	$(MAKE) clean
	$(MAKE) CXXFLAGS="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer" test
	$(MAKE) clean

run: $(BIN)
	"$(BIN)"

list: $(BIN)
	"$(BIN)" --list

install: $(BIN)
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 755 "$(BIN)" "$(DESTDIR)$(BINDIR)/bui-pie-launcher"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/bui-pie-launcher"

update-bui:
	@if [[ -d "$(BUI_DIR)/.git" ]]; then \
	  ref="$(BUI_REF)"; [[ -n "$$ref" ]] || ref=HEAD; \
	  git -C "$(BUI_DIR)" fetch --depth 1 origin "$$ref" && \
	  git -C "$(BUI_DIR)" checkout --detach FETCH_HEAD; \
	else \
	  echo "BUI source at $(BUI_DIR) is not a git checkout; remove it or set BUI_DIR"; \
	  exit 1; \
	fi
	@rm -f "$(BUI_STAMP)"
	@$(MAKE) --no-print-directory all

clean:
	rm -rf "$(OBJ_DIR)" "$(TEST_BIN)" "$(BIN)" "$(STATIC_BIN)"

distclean: clean
	rm -rf "$(ROOT)/.build" "$(ROOT)/.deps" "$(ROOT)/bin"

-include $(DEPS)
