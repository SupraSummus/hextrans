#
# This file is part of the Simutrans project under the artistic licence.
# (see licence.txt)
#

# Coverage-guided fuzz harnesses, built and run by tools/fuzz.sh
# (afl-clang-fast links -fsanitize=fuzzer to the AFL++ driver).
# fuzz_nettool reuses the NETTOOL source
# subset (parser-only, no karte_t/game-state dependencies).  fuzz_pak
# inherits the simutrans target's full source list — the descriptor
# readers self-register via static initialisers, so the type table is
# only populated when all of them link.

add_executable(fuzz_nettool
	fuzz_nettool.cc
)

target_compile_options(fuzz_nettool PRIVATE ${SIMUTRANS_COMMON_COMPILE_OPTIONS})
target_compile_definitions(fuzz_nettool PRIVATE NETTOOL=1 COLOUR_DEPTH=0)
target_compile_definitions(fuzz_nettool PRIVATE MSG_LEVEL=${SIMUTRANS_MSG_LEVEL})

if (SIMUTRANS_USE_SYSLOG)
	target_compile_definitions(fuzz_nettool PRIVATE SYSLOG=1)
endif ()

if (SIMUTRANS_USE_IP4_ONLY)
	target_compile_definitions(fuzz_nettool PRIVATE USE_IP4_ONLY=1)
endif ()

# Mirror nettool's source list — parser-only subset of simutrans,
# defined with NETTOOL=1.
target_sources(fuzz_nettool PRIVATE
	../simutrans/dataobj/freelist.cc
	../simutrans/network/memory_rw.cc
	../simutrans/network/network_address.cc
	../simutrans/network/network_cmd.cc
	../simutrans/network/network_packet.cc
	../simutrans/network/network_socket_list.cc
	../simutrans/simdebug.cc
	../simutrans/simmem.cc
	../simutrans/utils/cbuffer.cc
	../simutrans/utils/simstring.cc
	../simutrans/utils/fetchopt.cc
	../simutrans/utils/sha1.cc
	../simutrans/utils/sha1_hash.cc
	../simutrans/utils/log.cc
	../simutrans/network/network.cc
	../simutrans/network/network_file_transfer.cc
)

target_link_options(fuzz_nettool PRIVATE -fsanitize=fuzzer)
target_compile_options(fuzz_nettool PRIVATE -fsanitize=fuzzer-no-link)


#
# fuzz_pak: descriptor-tree reader, driven through the same FILE* path
# the in-game pakset loader uses (fmemopen wraps the fuzz bytes,
# `load_pak_from_fp` consumes them).  See fuzz_pak.cc.
#
# The harness needs the *real* registry of `obj_reader_t` subclasses —
# they self-register at static init via OBJ_READER_DEF — which means
# linking the full simutrans source set.  Rather than duplicate the
# list, we inherit it from the simutrans target (already populated by
# this point in configure) with the headless backend, and skip simsys main() via SIMUTRANS_NO_MAIN so the fuzz
# driver's main wins at link time.

if (NOT SIMUTRANS_BACKEND STREQUAL "none")
	# fuzz_pak inherits the simutrans target's source set, which under
	# a graphical backend pulls in simsys_s2/simsys_w with their own
	# main() — SIMUTRANS_NO_MAIN only papers over simsys_posix.  Skip
	# fuzz_pak in that case; fuzz_nettool is unaffected.
	message(STATUS "fuzz_pak: skipped (requires SIMUTRANS_BACKEND=none)")
	return ()
endif ()

get_target_property(_SIM_SOURCES   simutrans SOURCES)
get_target_property(_SIM_INCLUDES  simutrans INCLUDE_DIRECTORIES)
get_target_property(_SIM_DEFS      simutrans COMPILE_DEFINITIONS)
get_target_property(_SIM_OPTS      simutrans COMPILE_OPTIONS)
get_target_property(_SIM_LIBS      simutrans LINK_LIBRARIES)

# Sources in SimutransSourceList.cmake are stored relative to the root
# CMakeLists (where they were added).  Re-rooting them to absolute
# paths keeps the build sane when target_sources is replayed from
# src/fuzz here.
set(_SIM_SOURCES_ABS "")
foreach (_src IN LISTS _SIM_SOURCES)
	# Headers carry HEADER_FILE_ONLY on the simutrans target (e.g.
	# the generated revision.h); inheriting that property cleanly is
	# fiddly, and they don't need to be in our source list anyway —
	# the corresponding .cc files reach them via the include path.
	if (_src MATCHES "\\.(h|hpp)$")
		continue ()
	endif ()
	if (IS_ABSOLUTE "${_src}")
		list(APPEND _SIM_SOURCES_ABS "${_src}")
	else ()
		list(APPEND _SIM_SOURCES_ABS "${CMAKE_SOURCE_DIR}/${_src}")
	endif ()
endforeach ()

add_executable(fuzz_pak
	fuzz_pak.cc
)

# The headless build skips the pixels of an image, which a player's build
# reads.  So this harness takes the software renderer, which loads images
# without a display, as src/bench does.
set(_PAK_SOURCES ${_SIM_SOURCES_ABS})
list(FILTER _PAK_SOURCES EXCLUDE REGEX "/simgraph0\\.cc$")
list(APPEND _PAK_SOURCES
	${CMAKE_SOURCE_DIR}/src/simutrans/display/simgraph16.cc
	${CMAKE_SOURCE_DIR}/src/simutrans/display/imagemanager16.cc
)
set(_PAK_DEFS ${_SIM_DEFS})
list(REMOVE_ITEM _PAK_DEFS COLOUR_DEPTH=0)
list(APPEND _PAK_DEFS COLOUR_DEPTH=16 SIMSYS_POSIX_ALLOW_COLOUR_DEPTH=1)

target_sources(fuzz_pak PRIVATE ${_PAK_SOURCES})
target_include_directories(fuzz_pak PRIVATE ${_SIM_INCLUDES})
# TRACK_DESCRIPTORS compiles in the per-iteration descriptor teardown
# (obj_desc_t gains a virtual dtor; operator new/delete feed a tracking
# table freed by free_all_descriptors).  Always on for this target so the
# leak baseline stays clean regardless of the engine build option.
target_compile_definitions(fuzz_pak PRIVATE ${_PAK_DEFS} SIMUTRANS_NO_MAIN=1 TRACK_DESCRIPTORS=1)
target_compile_options(fuzz_pak PRIVATE ${_SIM_OPTS})
find_package(Freetype REQUIRED) # for the fonts of the software renderer
target_link_libraries(fuzz_pak PRIVATE ${_SIM_LIBS} Freetype::Freetype)

# Match simutrans's revision header generator.
if (TARGET svnheader)
	add_dependencies(fuzz_pak svnheader)
endif ()

target_link_options(fuzz_pak PRIVATE -fsanitize=fuzzer)
target_compile_options(fuzz_pak PRIVATE -fsanitize=fuzzer-no-link)

# TRACK_DESCRIPTORS also gives obj_desc_t a vtable, so UBSAN reports a
# descriptor used as the wrong type.


#
# The harnesses below compile the engine with the simutrans target's flags
# unchanged, so they share one copy of its objects.  Same full-source
# inheritance as fuzz_pak, and the SIMUTRANS_BACKEND=none guard above.
#
add_library(fuzz_simutrans OBJECT ${_SIM_SOURCES_ABS})
target_include_directories(fuzz_simutrans PUBLIC ${_SIM_INCLUDES})
target_compile_definitions(fuzz_simutrans PUBLIC ${_SIM_DEFS} SIMUTRANS_NO_MAIN=1)
target_compile_options(fuzz_simutrans PUBLIC ${_SIM_OPTS} -fsanitize=fuzzer-no-link)
target_link_libraries(fuzz_simutrans PUBLIC ${_SIM_LIBS})
target_link_options(fuzz_simutrans INTERFACE -fsanitize=fuzzer)
# An object library does not hand on the objects of the object libraries
# it links (simusquirrel), only their usage requirements.
target_sources(fuzz_simutrans INTERFACE $<TARGET_OBJECTS:simusquirrel>)

if (TARGET svnheader)
	add_dependencies(fuzz_simutrans svnheader)
endif ()

# fuzz_command: network *command handling* (post-parse).  Stands the
# engine and a world up once, then drives a fuzzed sequence of
# nwc_tool_t commands through do_command, one input per process.
add_executable(fuzz_command fuzz_command.cc fuzz_actions.cc fuzz_engine.cc)
target_link_libraries(fuzz_command PRIVATE fuzz_simutrans)

# fuzz_rotation: the rotation check of world/rotation_check.h on a
# fuzzed sequence of actions, decoded as fuzz_command decodes them.
add_executable(fuzz_rotation fuzz_rotation.cc fuzz_actions.cc fuzz_engine.cc)
target_link_libraries(fuzz_rotation PRIVATE fuzz_simutrans)

# fuzz_command_preauth: pre-auth wire surface for ingame commands.
# Same socketpair → packet_t::recv() shape as fuzz_nettool, but with the
# full source set so the dispatch reaches the nwc_tool_t /
# nwc_chg_player_t / nwc_scenario_* types outside NETTOOL=1, and so it
# can call nwc_tool_t::init_tool() to fire create_tool plus the per-tool
# rdwr_custom_data overrides.
add_executable(fuzz_command_preauth fuzz_command_preauth.cc)
target_link_libraries(fuzz_command_preauth PRIVATE fuzz_simutrans)

# fuzz_savegame: karte_t::load on a whole save file.  See fuzz_savegame.cc.
add_executable(fuzz_savegame fuzz_savegame.cc fuzz_engine.cc)
target_link_libraries(fuzz_savegame PRIVATE fuzz_simutrans)
