# Fallback for machines without CMake. Packaging requires CMake.
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wpedantic
VERSION := $(shell cat VERSION)
LIB = $(filter-out src/main.cpp,$(wildcard src/*.cpp))
HEADERS = $(wildcard include/parallax/*.hpp)

parallax-chess: src/main.cpp $(LIB) $(HEADERS) VERSION
	$(CXX) $(CXXFLAGS) -Iinclude -DPARALLAX_VERSION='"$(VERSION)"' src/main.cpp $(LIB) -o $@

parallax-tests: tests/tests.cpp $(LIB) $(HEADERS)
	$(CXX) $(CXXFLAGS) -Iinclude tests/tests.cpp $(LIB) -o $@

test: parallax-tests
	./parallax-tests

clean:
	rm -f parallax-chess parallax-tests

.PHONY: test clean
