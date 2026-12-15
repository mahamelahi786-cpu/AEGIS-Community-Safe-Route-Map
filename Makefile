# Recipe lines start with '>' instead of a TAB (see .RECIPEPREFIX).
.RECIPEPREFIX = >

CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g -pthread -I.
HEADERS = $(wildcard server/*/*.h)
TESTS = $(wildcard tests/test_*.cpp)
TEST_BINS = $(patsubst tests/%.cpp,build/%,$(TESTS))

.PHONY: test server clean

# Build every tests/test_*.cpp with sanitizers and run it.
test: $(TEST_BINS)
> @for t in $(TEST_BINS); do echo "== $$t"; ./$$t || exit 1; done

build/test_%: tests/test_%.cpp $(HEADERS) tests/check.h
> @mkdir -p build
> $(CXX) $(CXXFLAGS) -fsanitize=address,undefined $< -o $@

server: build/aegis_server

build/aegis_server: server/main.cpp $(HEADERS)
> @mkdir -p build
> $(CXX) -std=c++17 -Wall -Wextra -O2 -pthread -I. $< -o $@

clean:
> rm -rf build
