CXX        := g++
MYSQL_INC  := -I/Users/ankitgupta/homebrew/opt/mysql-client/include
MYSQL_LIBS := -L/Users/ankitgupta/homebrew/opt/mysql-client/lib -lmysqlclient -Wl,-rpath,/Users/ankitgupta/homebrew/opt/mysql-client/lib


CXXFLAGS   := -std=c++17 -Wall -Wextra -Iinclude $(MYSQL_INC)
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

.PHONY: all clean run