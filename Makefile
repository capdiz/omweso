# Set compiler for our OMWESO game
CC = gcc
CXX = g++

# CFLAGS
# -D_DEFAULT_SOURCE exposes POSIX functions like usleep() when using -std=c11
CFLAGS = -Wall -Wextra -pedantic -g -O0 -Isrc -std=c11 -D_DEFAULT_SOURCE
CXXFLAGS = -Wall -Wextra -g -O0 -std=c++17 \
	   -I$(GAME_DIR) \
	   -I$(IMGUI_DIR) \
	   -I$(RLIMGUI_DIR)

LDFLAGS =

RAYLIB_FLAGS = -lraylib -lm -lpthread -ldl -lrt -lX11

# Directories
BINDIR		= bin
GAME_DIR	= src
SERVER_DIR	= http_server/src
CLIENT_DIR      = client
DESKTOP_DIR	= client

EXTERNAL_DIR = external
IMGUI_DIR    = $(EXTERNAL_DIR)/imgui
RLIMGUI_DIR  = $(EXTERNAL_DIR)/rlImGui

# Executables
GAME_BIN	= $(BINDIR)/omweso
CLIENT_BIN      = $(BINDIR)/client
SERVER_BIN	= $(BINDIR)/http_server
TEST_BIN        = $(BINDIR)/engine_test
VISUAL_BIN      = $(BINDIR)/visual_debug
DESKTOP_BIN	= $(BINDIR)/omweso_desktop

# Source & Object files
GAME_SRCS	= $(wildcard $(GAME_DIR)/*.c)
SERVER_SRCS	= $(wildcard $(SERVER_DIR)/*.c)
CLIENT_SRCS     = $(wildcard $(CLIENT_DIR)/*.c)

TEST_SRC        = tests/omweso_engine_test.c
VISUAL_SRC      = tests/visual_debug.c
DESKTOP_SRC     = $(DESKTOP_DIR)/main.cpp

# ==========================
# ENGINE OBJECTS (FIXED)
# ==========================
# 1. Get all src/*.c files except omweso.c (which has its own main)
ENGINE_SRCS = $(filter-out $(GAME_DIR)/omweso.c, $(GAME_SRCS))

# 2. Ensure ai_engine.c is included if it exists
ifneq ($(wildcard $(GAME_DIR)/ai_engine.c),)
	ENGINE_SRCS += $(GAME_DIR)/ai_engine.c
endif

# 3. Remove duplicates safely
ENGINE_SRCS := $(sort $(ENGINE_SRCS))

# 4. Convert .c to .o CORRECTLY
ENGINE_OBJS := $(ENGINE_SRCS:.c=.o)

# ==========================
# IMGUI / DESKTOP OBJECTS
# ==========================
IMGUI_SRCS = \
	     $(IMGUI_DIR)/imgui.cpp \
	     $(IMGUI_DIR)/imgui_draw.cpp \
	     $(IMGUI_DIR)/imgui_tables.cpp \
	     $(IMGUI_DIR)/imgui_widgets.cpp

RLIMGUI_SRC = $(RLIMGUI_DIR)/rlImGui.cpp

IMGUI_OBJS = $(IMGUI_SRCS:.cpp=.o) $(RLIMGUI_SRC:.cpp=.o)
DESKTOP_OBJ = $(DESKTOP_SRC:.cpp=.o)

# Check whether the desktop client can be built.
DESKTOP_AVAILABLE = $(and \
		    $(wildcard $(DESKTOP_SRC)), \
		    $(wildcard $(IMGUI_DIR)/imgui.cpp), \
		    $(wildcard $(RLIMGUI_DIR)/rlImGui.cpp))
	
ALL_TARGETS = $(GAME_BIN) $(CLIENT_BIN) $(SERVER_BIN) $(TEST_BIN) $(VISUAL_BIN)

ifneq ($(DESKTOP_AVAILABLE),)
	ALL_TARGETS += $(DESKTOP_BIN)
endif

# PHONY
.PHONY: all clean dirs desktop game client server visual test

# Default: build 
all: dirs $(ALL_TARGETS)

# Create output directory
dirs:
	@mkdir -p $(BINDIR)

# ==========================
# GAME TARGET
# ==========================
ifeq ($(strip $(GAME_SRCS)),)
  $(warning No .c files found in $(GAME_DIR). Skipping omweso build.)
$(GAME_BIN):
	@echo "Nothing to build for omweso"
else
GAME_OBJS = $(GAME_SRCS:.c=.o)

$(GAME_BIN) : $(GAME_OBJS) | dirs
	$(CC) $(CFLAGS) $(GAME_OBJS) -o $@ $(LDFLAGS)
endif

# =========================
# SERVER TARGET
# =========================
ifeq ($(strip $(SERVER_SRCS)),)
  $(warning No .c files found in $(SERVER_DIR). Skipping http_server build.)
$(SERVER_BIN):
	@echo "Nothing to build for http_server"
else
SERVER_OBJS	= $(SERVER_SRCS:.c=.o)

$(SERVER_BIN): $(SERVER_OBJS) $(ENGINE_OBJS) | dirs
	$(CC) $(CFLAGS) $(SERVER_OBJS) $(ENGINE_OBJS) -o $@ $(LDFLAGS)
endif

# =========================
# NCURSES CLIENT TARGET
# =========================
ifeq ($(strip $(CLIENT_SRCS)),)
	$(warning No .c files found in $(CLIENT_DIR). Skipping client build.)
$(CLIENT_BIN):
	@echo "Nothing to build for omweso client"
else
CLIENT_OBJS  = $(CLIENT_SRCS:.c=.o)

$(CLIENT_BIN): $(CLIENT_OBJS) | dirs
	$(CC) $(CFLAGS) $(CLIENT_OBJS) -o $@ $(LDFLAGS) -lncurses
endif

# ========================
# ENGINE TEST TARGET
# ========================
$(TEST_BIN): $(TEST_SRC) $(ENGINE_OBJS) | dirs
	$(CC) $(CFLAGS) $(TEST_SRC) $(ENGINE_OBJS) -o $@ $(LDFLAGS)

# =======================
# RAYLIB VISUAL DEBUGGER TARGET
# =======================
$(VISUAL_BIN): $(VISUAL_SRC) $(ENGINE_OBJS) | dirs
	$(CC) $(CFLAGS) $(VISUAL_SRC) $(ENGINE_OBJS) -o $@ $(LDFLAGS) $(RAYLIB_FLAGS)

# =====================
# DEAR IMGUI DESKTOP CLIENT TARGET
# =====================
ifneq ($(DESKTOP_AVAILABLE),)
$(DESKTOP_BIN): $(DESKTOP_OBJ) $(IMGUI_OBJS) $(ENGINE_OBJS) | dirs
	$(CXX) $(CXXFLAGS) $(DESKTOP_OBJ) $(IMGUI_OBJS) $(ENGINE_OBJS) -o $@ $(LDFLAGS) $(RAYLIB_FLAGS)

desktop: $(DESKTOP_BIN)
else 
desktop:
	@echo ""
	@echo "Desktop client cannot be built yet."
	@echo "Make sure these exist:"
	@echo "  $(DESKTOP_SRC)"
	@echo "  $(IMGUI_DIR)/imgui.cpp"
	@echo "  $(RLIMGUI_DIR)/rlImGui.cpp"
	@echo ""
endif

# =======================
# Convenience Targets
# =======================
game: $(GAME_BIN)
client: $(CLIENT_BIN)
server: $(SERVER_BIN)
visual: $(VISUAL_BIN)
test: $(TEST_BIN)

# Pattern rule: compile any .c to .o in the same directory
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean build artifacts
clean:
	rm -f $(GAME_OBJS) $(SERVER_OBJS) $(ENGINE_OBJS) $(CLIENT_OBJS) \
	      $(IMGUI_OBJS) $(DESKTOP_OBJ) \
	      $(GAME_BIN) $(CLIENT_BIN) $(SERVER_BIN) $(TEST_BIN) \
	      $(VISUAL_BIN) $(DESKTOP_BIN)
