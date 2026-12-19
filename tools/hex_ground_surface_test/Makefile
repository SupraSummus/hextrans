# Standalone self-test for the drawn ground height in
# src/simutrans/ground/ground_surface.h.  Not wired into the main build.
#
#   make           # build ./hex_ground_surface_test
#   make run       # build and run the self-test
#   make clean

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
INCLUDES ?= -I ../../src

hex_ground_surface_test: hex_ground_surface_test.cc ../../src/simutrans/ground/ground_surface.h ../../src/simutrans/dataobj/ribi.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ hex_ground_surface_test.cc

.PHONY: run clean
run: hex_ground_surface_test
	./hex_ground_surface_test

clean:
	rm -f hex_ground_surface_test
