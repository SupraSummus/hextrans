//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//


map.file = "empty-16x16.sve"

scenario.short_description = "Automated tests"
scenario.author = "ceeac"
scenario.version = "0.1"


//
// Includes
//

include("test_helpers")
include("all_tests")
include("not_over_the_network")
// rewritten by tools/test.py per run; committed default `[]` = full suite
// on map.file above.
include("filter")

// tools/test.py --map FILE runs on another fixture, e.g. the W x H x D
// hexagon tests/empty-hex-9x7x5.sve for the test_map_shape tests;
// "<attach>" (--net) plays on the map of the server the client has joined.
if (test_map_file != null) {
	map.file = test_map_file
}

// 60 degree steps to turn the map by before the tests; older hand-written
// filters do not set it
if (!("test_rotate_map" in getroottable())) {
	::test_rotate_map <- 0
}

if (test_filter_patterns.len() > 0) {
	local filtered = []
	foreach (t in all_tests) {
		local name = t.getinfos().name
		foreach (pat in test_filter_patterns) {
			// "=name" matches exactly, anything else as a substring
			if (pat == "=" + name  ||  (pat.slice(0, 1) != "="  &&  name.find(pat) != null)) {
				filtered.append(t)
				break
			}
		}
	}
	all_tests = filtered
	print("Filter active: " + all_tests.len() + " test(s) selected.")
}


if (test_map_file == "<attach>") {
	local selected = all_tests.len()
	all_tests = all_tests.filter(@(i, t) not_over_the_network.find(t) == null)
	print("Left out over the network: " + (selected - all_tests.len()) + " test(s).")
}


//
// test runner stuff
//

local num_tests_done = 0
local num_tests = all_tests.len()
local error_msg = null


function run_all_tests()
{
	num_tests_done = 0
	error_msg = null

	print("============================================================")
	print("== Running tests ... =======================================")
	print("============================================================")

	foreach (i,test_func in all_tests) {
		local func_name = test_func.getinfos().name
		print("[" + (num_tests_done+1) + "/" + num_tests + "] " + func_name)
		local rotation = debug.get_map_rotation()
		test_func() // run the test
		// the next test finds the map turned as this one found it, also
		// after TURN_TO_WORLD_FRAME
		local back = (rotation - debug.get_map_rotation() + 6) % 6
		if (back > 0  &&  !debug.rotate_map(back)) {
			throw "cannot rotate the map"
		}
		++num_tests_done
	}

	// in a network game, time for the hashes of the last command to be compared
	for (local i = 0; i < 12; ++i) {
		sleep()
	}
	print("Tests completed successfully.")
}


//
// Required for scenario
//

function get_rule_text(pl)
{
	return ttext("Don't touch.")
}


function get_goal_text(pl)
{
	return ttext("Wait for all tests to pass.")
}


function get_info_text(pl)
{
	if (error_msg != null) {
		// an error ocurred
		return error_msg
	}

	local msg = ttext("{ndone}/{ntests} completed.")
	msg.ndone = num_tests_done
	msg.ntests = num_tests
	return msg
}


function get_result_text(pl)
{
	return get_info_text(pl)
}


function is_tool_allowed(pl, tool_id, wt, name)
{
	return true
}


function start()
{
	// tools/test.py --rotate: the tests run on the turned map, which they
	// keep seeing unturned (see test_world_rotate)
	if (test_rotate_map > 0  &&  !debug.rotate_map(test_rotate_map)) {
		throw "cannot rotate the map"
	}
	// a client has to be let into the server's game before it can play
	sleep()
	run_all_tests()
}


function resume_game()
{
	run_all_tests()
}


function is_scenario_completed(pl)
{
	// nothing to win, and a client that kept a score of its own would differ from the server
	return 0
}
