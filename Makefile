# Recipe lines start with '>' instead of a TAB (see .RECIPEPREFIX).
.RECIPEPREFIX = >

CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g -pthread -I.
LDLIBS = -lcrypto
HEADERS = $(wildcard server/*/*.h)
TESTS = $(wildcard tests/test_*.cpp)
TEST_BINS = $(patsubst tests/%.cpp,build/%,$(TESTS))

.PHONY: test server tools clean

# Build every tests/test_*.cpp with sanitizers and run all of them.
# A failing test does not stop the others; the exit code is 1 if any failed.
test: $(TEST_BINS)
> @fail=0; for t in $(TEST_BINS); do echo "== $$t"; ./$$t || fail=1; done; \
>  if [ $$fail -eq 0 ]; then echo "ALL TESTS PASSED"; else echo "SOME TESTS FAILED"; fi; exit $$fail

build/test_%: tests/test_%.cpp $(HEADERS) tests/check.h
> @mkdir -p build
> $(CXX) $(CXXFLAGS) -fsanitize=address,undefined $< -o $@ $(LDLIBS)

server: build/aegis_server

build/aegis_server: server/main.cpp $(HEADERS)
> @mkdir -p build
> $(CXX) -std=c++17 -Wall -Wextra -O2 -pthread -I. $< -o $@ $(LDLIBS)

# Tools such as the city generator.
tools: build/gen_city

build/gen_city: tools/gen_city.cpp $(HEADERS)
> @mkdir -p build
> $(CXX) $(CXXFLAGS) $< -o $@

clean:
> rm -rf build
