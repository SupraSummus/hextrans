# Standalone self-test for the junction rule in
# src/simutrans/vehicle/junction.h.  Not wired into the main build.
#
#   make           # build ./hex_junction_test
#   make run       # build and run the self-test
#   make clean

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
INCLUDES ?= -I ../../src
SOURCES   = hex_junction_test.cc
HEADERS   = ../../src/simutrans/vehicle/junction.h \
            ../../src/simutrans/dataobj/ribi.h

hex_junction_test: $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ $(SOURCES)

.PHONY: run clean
run: hex_junction_test
	./hex_junction_test

clean:
	rm -f hex_junction_test
