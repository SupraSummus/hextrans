#!/usr/bin/env python3
# NWC_SCENARIO_RULES carries each rule of a scenario to the clients, which
# refuse a forbidden tool themselves.  rules.clear() and clear_player()
# once emptied the lists on the server only, so clients went on refusing.

import socket
import struct
import unittest

from . import wire

# Forbids and clears over and over, for a client connecting at any time.
# A rule takes effect on the server when its command comes round, after the
# sleeps.
SCENARIO = """
function get_rule_text(pl) { return "" }
function is_scenario_completed(pl)
{
	rules.forbid_tool(0, tool_build_way)
	rules.forbid_way_tool_rect(player_all, tool_build_way, wt_road, "", coord(1, 1), coord(2, 2), "no")
	sleep()
	sleep()
	%s
	sleep()
	sleep()
	return 0
}
"""


class ScenarioRulesTest(unittest.TestCase):

    def check_cleared(self, clear: str, players: set[int]) -> None:
        with wire.Server(scenario=SCENARIO % clear) as srv:
            with socket.create_connection(("127.0.0.1", srv.port),
                                          timeout=2.0) as s:
                packets = wire.read_packets(s, timeout=5.0, max_packets=200)
            # rule, then forbid and player_nr
            sent = {struct.unpack("<?H", body[-3:])
                    for pkt_id, body in packets
                    if pkt_id == wire.NWC_SCENARIO_RULES}
            self.assertEqual({nr for forbid, nr in sent if forbid}, {0, 15},
                             srv.read_stderr_tail())
            self.assertEqual({nr for forbid, nr in sent if not forbid}, players)

    def test_clear(self):
        self.check_cleared("rules.clear()", {0, 15})

    def test_clear_player(self):
        self.check_cleared("rules.clear_player(0)", {0})
