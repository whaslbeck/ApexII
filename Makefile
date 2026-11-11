CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Wpedantic -O2
CXX ?= c++
CXXFLAGS ?= -std=c++11 -Wall -Wextra -O2
CPPFLAGS ?=
LDFLAGS ?=
PKG_CONFIG ?= pkg-config

BUILD_DIR := build
SRC_DIR := src
UNAME_S := $(shell uname -s 2>/dev/null)

COMMON_OBJS := $(BUILD_DIR)/cpu6809.o $(BUILD_DIR)/util.o
APEXDIS_CORE_OBJS := $(BUILD_DIR)/apex_inline_detect.o $(BUILD_DIR)/apex_wpc_hooks.o $(BUILD_DIR)/apex_args.o $(BUILD_DIR)/apex_bits.o $(BUILD_DIR)/apex_card.o $(BUILD_DIR)/apex_adjnames.o $(BUILD_DIR)/apexdis.o $(BUILD_DIR)/apexdmd.o $(BUILD_DIR)/apexsprite.o $(BUILD_DIR)/apex_project.o $(BUILD_DIR)/apex_render.o $(BUILD_DIR)/apex_analysis.o $(BUILD_DIR)/apex_config.o $(BUILD_DIR)/apex_nvram.o $(COMMON_OBJS)
APEXDMD_OBJS := $(COMMON_OBJS) $(BUILD_DIR)/apex_analysis.o $(BUILD_DIR)/apex_config.o
APEXINI_OBJS := $(BUILD_DIR)/apexini.o $(BUILD_DIR)/apex_inline_detect.o $(BUILD_DIR)/apex_wpc_hooks.o $(BUILD_DIR)/apex_args.o $(BUILD_DIR)/apex_bits.o $(BUILD_DIR)/apex_card.o $(BUILD_DIR)/apex_adjnames.o $(BUILD_DIR)/apexdis.o $(BUILD_DIR)/apexdmd.o $(BUILD_DIR)/apexsprite.o $(BUILD_DIR)/apex_project.o $(BUILD_DIR)/apex_render.o $(BUILD_DIR)/apex_analysis.o $(BUILD_DIR)/apex_config.o $(BUILD_DIR)/apex_nvram.o $(COMMON_OBJS)
APEXMATCH_OBJS := $(BUILD_DIR)/apexmatch.o $(BUILD_DIR)/apex_match.o $(APEXDIS_CORE_OBJS)
APEXPATCH_OBJS := $(BUILD_DIR)/apexpatch.o $(BUILD_DIR)/apex_ips.o $(BUILD_DIR)/apex_patch.o $(BUILD_DIR)/apex_patch_report.o $(BUILD_DIR)/apex_patch_rebase.o $(BUILD_DIR)/apex_match.o $(BUILD_DIR)/apex_ramfind.o $(BUILD_DIR)/apex_snippet.o $(BUILD_DIR)/apex_png.o $(BUILD_DIR)/apex_asm.o $(APEXDIS_CORE_OBJS)
APEXCOMPARE_OBJS := $(BUILD_DIR)/apexcompare.o $(BUILD_DIR)/apex_compare.o $(BUILD_DIR)/apex_match.o $(APEXDIS_CORE_OBJS)

APEXIMGUI_SDL_CFLAGS := $(shell $(PKG_CONFIG) --cflags sdl2 2>/dev/null)
APEXIMGUI_SDL_LIBS := $(shell $(PKG_CONFIG) --libs sdl2 2>/dev/null)

APEXIMGUI_PLATFORM_LIBS :=
ifeq ($(OS),Windows_NT)
APEXIMGUI_GL_LIBS := -lopengl32
APEXIMGUI_PLATFORM_LIBS := -lws2_32   # Winsock, for the PinMAME remote-debugger client
else ifeq ($(UNAME_S),Darwin)
APEXIMGUI_GL_LIBS := -framework OpenGL
else
APEXIMGUI_GL_LIBS := $(shell $(PKG_CONFIG) --libs gl 2>/dev/null)
endif

APEXIMGUI_CPPFLAGS := $(CPPFLAGS) -I$(SRC_DIR) -Ithird_party/imgui -Ithird_party/imgui/backends -Ithird_party/ImGuiFileDialog $(APEXIMGUI_SDL_CFLAGS) -pthread
APEXIMGUI_LDLIBS := $(APEXIMGUI_SDL_LIBS) $(APEXIMGUI_GL_LIBS) $(APEXIMGUI_PLATFORM_LIBS) -pthread
APEXIMGUI_OBJS := $(BUILD_DIR)/apeximgui.o \
	$(BUILD_DIR)/apeximgui_data.o \
	$(BUILD_DIR)/apeximgui_analysis.o \
	$(BUILD_DIR)/apeximgui_views.o \
	$(BUILD_DIR)/apeximgui_views_compare.o \
	$(BUILD_DIR)/apeximgui_views_scan.o \
	$(BUILD_DIR)/apeximgui_views_insight.o \
	$(BUILD_DIR)/apeximgui_views_media.o \
	$(BUILD_DIR)/apeximgui_keys.o \
	$(BUILD_DIR)/apeximgui_patch.o \
	$(BUILD_DIR)/apex_patch.o \
	$(BUILD_DIR)/apex_patch_report.o \
	$(BUILD_DIR)/apex_snippet.o \
	$(BUILD_DIR)/apex_ramfind.o \
	$(BUILD_DIR)/apex_patch_rebase.o \
	$(BUILD_DIR)/apex_png.o \
	$(BUILD_DIR)/apex_ips.o \
	$(BUILD_DIR)/apex_asm.o \
	$(BUILD_DIR)/apex_pinmame.o \
	$(BUILD_DIR)/apex_imgexport.o \
	$(BUILD_DIR)/apex_match.o \
	$(BUILD_DIR)/apex_compare.o \
	$(BUILD_DIR)/ImGuiFileDialog.o \
	$(BUILD_DIR)/imgui.o \
	$(BUILD_DIR)/imgui_draw.o \
	$(BUILD_DIR)/imgui_tables.o \
	$(BUILD_DIR)/imgui_widgets.o \
	$(BUILD_DIR)/imgui_demo.o \
	$(BUILD_DIR)/imgui_impl_sdl2.o \
	$(BUILD_DIR)/imgui_impl_opengl3.o \
	$(APEXDIS_CORE_OBJS)

.PHONY: all clean test apexcli windows windows-cli

all: $(BUILD_DIR)/apexdis $(BUILD_DIR)/apexasm $(BUILD_DIR)/apextab $(BUILD_DIR)/apeximgui $(BUILD_DIR)/apexdmd $(BUILD_DIR)/apexini $(BUILD_DIR)/apexmatch $(BUILD_DIR)/apexcompare $(BUILD_DIR)/apexpatch $(BUILD_DIR)/apexmeta $(BUILD_DIR)/project_api_test $(BUILD_DIR)/patch_api_test $(BUILD_DIR)/apexdmd_test $(BUILD_DIR)/apexsprite_test $(BUILD_DIR)/sprite_scope_test

apexcli: $(BUILD_DIR)/apexdis $(BUILD_DIR)/apexasm $(BUILD_DIR)/apextab $(BUILD_DIR)/apexdmd $(BUILD_DIR)/apexini $(BUILD_DIR)/apexmatch $(BUILD_DIR)/apexcompare $(BUILD_DIR)/apexpatch $(BUILD_DIR)/apexmeta

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# Depend on all project headers: coarse but correct.  A struct-layout change in
# e.g. apex_config.h must rebuild every translation unit that includes it, or
# stale objects with a mismatched layout crash at runtime.
SRC_HEADERS := $(wildcard $(SRC_DIR)/*.h)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c $(SRC_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp $(SRC_HEADERS) | $(BUILD_DIR)
	$(CXX) $(APEXIMGUI_CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/imgui.o: third_party/imgui/imgui.cpp | $(BUILD_DIR)
	$(CXX) $(APEXIMGUI_CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/imgui_draw.o: third_party/imgui/imgui_draw.cpp | $(BUILD_DIR)
	$(CXX) $(APEXIMGUI_CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/imgui_tables.o: third_party/imgui/imgui_tables.cpp | $(BUILD_DIR)
	$(CXX) $(APEXIMGUI_CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/imgui_widgets.o: third_party/imgui/imgui_widgets.cpp | $(BUILD_DIR)
	$(CXX) $(APEXIMGUI_CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/imgui_demo.o: third_party/imgui/imgui_demo.cpp | $(BUILD_DIR)
	$(CXX) $(APEXIMGUI_CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/imgui_impl_%.o: third_party/imgui/backends/imgui_impl_%.cpp | $(BUILD_DIR)
	$(CXX) $(APEXIMGUI_CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/ImGuiFileDialog.o: third_party/ImGuiFileDialog/ImGuiFileDialog.cpp | $(BUILD_DIR)
	$(CXX) $(APEXIMGUI_CPPFLAGS) $(filter-out -std=%,$(CXXFLAGS)) -std=c++17 -c $< -o $@

$(BUILD_DIR)/project_api_test.o: tests/project_api_test.c $(SRC_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(SRC_DIR) -c $< -o $@

$(BUILD_DIR)/patch_api_test.o: tests/patch_api_test.c $(SRC_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(SRC_DIR) -c $< -o $@

$(BUILD_DIR)/apexdmd_test.o: tests/apexdmd_test.c $(SRC_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(SRC_DIR) -c $< -o $@

$(BUILD_DIR)/apexsprite_test.o: tests/apexsprite_test.c $(SRC_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(SRC_DIR) -c $< -o $@

$(BUILD_DIR)/sprite_scope_test.o: tests/sprite_scope_test.c $(SRC_HEADERS) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -I$(SRC_DIR) -c $< -o $@

$(BUILD_DIR)/apexdis: $(BUILD_DIR)/apexdis_main.o $(APEXDIS_CORE_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/apeximgui: $(APEXIMGUI_OBJS)
	$(CXX) $(LDFLAGS) $^ $(APEXIMGUI_LDLIBS) -o $@

$(BUILD_DIR)/apexdmd: $(BUILD_DIR)/apexdmd_main.o $(BUILD_DIR)/apexdmd.o $(APEXDMD_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/project_api_test: $(BUILD_DIR)/project_api_test.o $(APEXDIS_CORE_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/patch_api_test: $(BUILD_DIR)/patch_api_test.o $(BUILD_DIR)/apex_patch.o $(BUILD_DIR)/apex_patch_report.o $(BUILD_DIR)/apex_patch_rebase.o $(BUILD_DIR)/apex_match.o $(BUILD_DIR)/apex_ramfind.o $(BUILD_DIR)/apex_snippet.o $(BUILD_DIR)/apex_png.o $(BUILD_DIR)/apex_asm.o $(APEXDIS_CORE_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/apexdmd_test: $(BUILD_DIR)/apexdmd_test.o $(BUILD_DIR)/apexdmd.o $(COMMON_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/apexsprite_test: $(BUILD_DIR)/apexsprite_test.o $(BUILD_DIR)/apexsprite.o
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/sprite_scope_test: $(BUILD_DIR)/sprite_scope_test.o $(APEXDIS_CORE_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/apexini: $(APEXINI_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/apexasm: $(BUILD_DIR)/apexasm.o $(BUILD_DIR)/apex_asm.o $(COMMON_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/apexmatch: $(APEXMATCH_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/apexcompare: $(APEXCOMPARE_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/apexpatch: $(APEXPATCH_OBJS)
	$(CC) $(LDFLAGS) $^ -o $@

$(BUILD_DIR)/apexmeta: $(BUILD_DIR)/apexmeta.o
	$(CC) $(LDFLAGS) $^ -o $@

test: all
	./tests/roundtrip.sh

# Cross-compile the Windows executables on Linux with MinGW-w64 into build-win/
# (`apt install mingw-w64`).  Everything is linked statically, so the .exe
# files need no MinGW / SDL2 DLLs.  The SDL2 MinGW development package is
# downloaded once into $(WIN_DEPS_DIR); point WIN_SDL2_DIR at an existing
# <SDL2>/x86_64-w64-mingw32 directory to use your own copy instead.
WIN_HOST ?= x86_64-w64-mingw32
WIN_BUILD_DIR ?= build-win
WIN_DEPS_DIR ?= tmp/win-deps
WIN_SDL2_VERSION ?= 2.30.9
WIN_SDL2_URL ?= https://github.com/libsdl-org/SDL/releases/download/release-$(WIN_SDL2_VERSION)/SDL2-devel-$(WIN_SDL2_VERSION)-mingw.tar.gz
WIN_SDL2_DIR ?= $(WIN_DEPS_DIR)/SDL2-$(WIN_SDL2_VERSION)/$(WIN_HOST)
WIN_SDL2_STATIC_LIBS := -lmingw32 -mwindows -lSDL2main $(WIN_SDL2_DIR)/lib/libSDL2.a -lm -lkernel32 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32 -ldinput8
# -Wno-format: MinGW's printf is C99-capable (__mingw_printf), but gcc checks
# the format against the MS runtime and flags every %zu.  The native build
# still reports real format errors.
WIN_MAKE_ARGS = BUILD_DIR=$(WIN_BUILD_DIR) OS=Windows_NT \
	CC=$(WIN_HOST)-gcc CXX=$(WIN_HOST)-g++ \
	CFLAGS="$(CFLAGS) -Wno-format" CXXFLAGS="$(CXXFLAGS) -Wno-format" \
	LDFLAGS="$(LDFLAGS) -static"

$(WIN_SDL2_DIR)/lib/libSDL2.a:
	mkdir -p $(WIN_DEPS_DIR)
	curl -fsSL $(WIN_SDL2_URL) | tar -xz -C $(WIN_DEPS_DIR)
	@test -f $@ || { echo "SDL2 MinGW package not found at $(WIN_SDL2_DIR)"; exit 1; }

windows: $(WIN_SDL2_DIR)/lib/libSDL2.a
	$(MAKE) all $(WIN_MAKE_ARGS) \
		APEXIMGUI_SDL_CFLAGS="-I$(WIN_SDL2_DIR)/include/SDL2 -Dmain=SDL_main" \
		APEXIMGUI_SDL_LIBS="-L$(WIN_SDL2_DIR)/lib $(WIN_SDL2_STATIC_LIBS)"

# CLI tools only: no SDL2 needed.
windows-cli:
	$(MAKE) apexcli $(WIN_MAKE_ARGS)

clean:
	rm -rf $(BUILD_DIR) $(WIN_BUILD_DIR) out
