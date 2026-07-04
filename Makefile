# Latency-tail harness build. Zero-warning policy: -Wall -Wextra -Werror.
CXX      ?= clang++
CXXFLAGS ?= -std=c++20 -O2 -march=native -Wall -Wextra -Werror -Isrc
LDLIBS   ?= -lcurl

BIN := bin
SRC := src

.PHONY: all test clean

all: $(BIN)/latbench

$(BIN)/latbench: $(SRC)/latbench.cpp $(SRC)/stats.hpp | $(BIN)
	$(CXX) $(CXXFLAGS) $(SRC)/latbench.cpp -o $@ $(LDLIBS)

$(BIN)/test_stats: tests/test_stats.cpp $(SRC)/stats.hpp | $(BIN)
	$(CXX) $(CXXFLAGS) tests/test_stats.cpp -o $@

test: $(BIN)/test_stats
	$(BIN)/test_stats

$(BIN):
	mkdir -p $(BIN)

clean:
	rm -rf $(BIN)
