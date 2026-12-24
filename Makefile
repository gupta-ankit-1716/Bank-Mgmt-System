CXX        := g++

# Locate MySQL client headers/libs portably:
# 1) mysql_config on PATH (Linux packages, MySQL installer)
# 2) Homebrew's keg-only mysql-client on macOS (brew install mysql-client)
MYSQL_CONFIG := $(shell command -v mysql_config 2>/dev/null)
ifneq ($(MYSQL_CONFIG),)
MYSQL_INC  := $(shell $(MYSQL_CONFIG) --include)
MYSQL_LIBS := $(shell $(MYSQL_CONFIG) --libs)
else
BREW_MYSQL := $(shell brew --prefix mysql-client 2>/dev/null)
MYSQL_INC  := -I$(BREW_MYSQL)/include
MYSQL_LIBS := -L$(BREW_MYSQL)/lib -lmysqlclient -Wl,-rpath,$(BREW_MYSQL)/lib
endif

CXXFLAGS   := -std=c++17 -Wall -Wextra -MMD -MP -Iinclude $(MYSQL_INC)
LDFLAGS    := -lpthread $(MYSQL_LIBS)
SRC_DIR    := src
BUILD_DIR  := build
BIN_NAME   := bank_app

SRCS       := $(wildcard $(SRC_DIR)/*.cpp)
OBJS       := $(patsubst $(SRC_DIR)/%.cpp, $(BUILD_DIR)/%.o, $(SRCS))

all: $(BIN_NAME)

$(BIN_NAME): $(OBJS)
	$(CXX) $(OBJS) -o $(BIN_NAME) $(LDFLAGS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR) $(BIN_NAME)

run: all
	./$(BIN_NAME)

-include $(OBJS:.o=.d)

.PHONY: all clean run