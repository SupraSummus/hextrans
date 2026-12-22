# Standalone self-test for the back-wall geometry and hide-test helpers
# in src/simutrans/ground/back_wall_geometry.h, built against the header,
# display/hex_proj.h and src/simutrans/dataobj/koord_hex.cc directly.
# Not wired into the main build.
#
#   make           # build ./hex_back_image_test
#   make run       # build and run the self-test
#   make clean

CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
INCLUDES ?= -I ../../src
SOURCES   = hex_back_image_test.cc ../../src/simutrans/dataobj/koord_hex.cc

hex_back_image_test: $(SOURCES) ../../src/simutrans/ground/back_wall_geometry.h ../../src/simutrans/ground/back_edge.h ../../src/simutrans/display/hex_proj.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $@ $(SOURCES)

.PHONY: run clean
run: hex_back_image_test
	./hex_back_image_test

clean:
	rm -f hex_back_image_test
