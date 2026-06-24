# Cross-compile build for the Nexus addon DLL, using mingw-w64 from WSL/Linux
# instead of MSVC (see ../CLAUDE.md "Addon build & test workflow" for why this
# is safe: the Nexus/RTAPI/Mumble APIs are a clean C ABI, no STL crossing the
# addon<->host DLL boundary).
#
# Mirrors src/HeroesAscentGw2Nexus.vcxproj's x64|Release configuration:
# source list, preprocessor definitions, and include dirs were read directly
# out of the vcxproj, not guessed.

CXX      := x86_64-w64-mingw32-g++
TARGET   := HeroesAscentGw2Nexus.dll

SRC_DIR  := src
SOURCES  := \
	$(SRC_DIR)/ArcIntegration.cpp \
	$(SRC_DIR)/Globals.cpp \
	$(SRC_DIR)/HeroesAscent.cpp \
	$(SRC_DIR)/imgui/imgui.cpp \
	$(SRC_DIR)/imgui/imgui_demo.cpp \
	$(SRC_DIR)/imgui/imgui_draw.cpp \
	$(SRC_DIR)/imgui/imgui_tables.cpp \
	$(SRC_DIR)/imgui/imgui_widgets.cpp \
	$(SRC_DIR)/Localization.cpp \
	$(SRC_DIR)/logger.cpp \
	$(SRC_DIR)/MumbleLink.cpp \
	$(SRC_DIR)/Network.cpp \
	$(SRC_DIR)/PlayerData.cpp \
	$(SRC_DIR)/UIColors.cpp
# Note: the .vcxproj spells this "Logger.cpp" — the file on disk is
# lowercase "logger.cpp". MSVC/Windows is case-insensitive so it never
# mattered there; it matters here on a case-sensitive filesystem.

OBJECTS  := $(SOURCES:.cpp=.o)

INCLUDES := -Ibuild-shims -I$(SRC_DIR)/include -I$(SRC_DIR)/RTAPI -I$(SRC_DIR)
# -Ibuild-shims comes first: it holds case-mismatch shims (e.g. Windows.h ->
# windows.h) needed only because this is a case-sensitive filesystem; see
# build-shims/ for details. Must be searched before any other path.
# -I$(SRC_DIR) (src/ itself) isn't in the vcxproj's AdditionalIncludeDirectories
# but is needed here: MSVC's quoted-#include resolution walks back up the
# whole include chain to the original .cpp's directory as a fallback, while
# GCC only checks the directory of the file literally containing the
# #include. E.g. src/include/ArcIntegration.h does #include "nexus/Nexus.h"
# and relies on that MSVC-only fallback to find src/nexus/Nexus.h. Adding
# -Isrc here reproduces the same effective search path for GCC.

DEFINES  := -DNDEBUG -D_WINDOWS -D_USRDLL -DARCDPSCOMPASS_EXPORTS
# No WIN32 define: that's only set in the vcxproj's Win32(x86) configs, not
# x64 — and nothing in the active source branches on it (checked).

CXXFLAGS := -std=c++20 -Wall $(INCLUDES) $(DEFINES)

# Statically link the mingw runtime so the DLL doesn't depend on mingw
# runtime DLLs being present on the GW2 PC it gets copied to.
LDFLAGS  := -shared -static-libgcc -static-libstdc++ -static
LDLIBS   := -lwinhttp

.PHONY: all clean
all: $(SRC_DIR)/Logger.h $(SRC_DIR)/Mumble $(TARGET)
# Note: "all" must stay the first rule in this file — make's default goal
# (what plain `make` with no target builds) is the *first* rule encountered,
# not whichever one is named "all".

$(TARGET): $(OBJECTS)
	$(CXX) $(LDFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

# ArcIntegration.cpp/logger.cpp/HeroesAscent.cpp do #include "Logger.h"
# (capital L); the file on disk is lowercase "logger.h" — never mattered on
# Windows/NTFS's case-insensitive filesystem, matters here. Reproduce that
# tolerance with a symlink instead of patching the source.
$(SRC_DIR)/Logger.h:
	ln -sf logger.h $@

# MumbleLink.h does #include "Mumble/Mumble.h" — the submodule directory is
# actually lowercase "mumble" (git submodule path), same case-sensitivity
# story as Logger.h above, just at the directory level this time.
$(SRC_DIR)/Mumble:
	ln -sf mumble $@

clean:
	rm -f $(OBJECTS) $(TARGET) $(SRC_DIR)/Logger.h $(SRC_DIR)/Mumble
