#!/usr/bin/env python3
# NWC_TOOL naming no player, from a peer that has unlocked none.
# player_nr = PLAYER_UNOWNED, or any number past it, skips the unlock
# check in nwc_tool_t::clone, and do_command then called the tool with
# player == NULL.  Only TOOL_ADD_MESSAGE may come from nobody.
# Each packet goes to a fresh server, so one crash fails one case only.

import unittest

from . import wire
from .test_tool import PLAYER_UNOWNED, tool_packet

# tools that crashed the server
TOOLS = ["TOOL_RAISE_LAND", "TOOL_SETSLOPE", "TOOL_HEADQUARTER",
         "TOOL_PAUSE", "TOOL_UNDO"]


class ToolPlayerTest(unittest.TestCase):

    def check_tools(self, player_nr: int) -> None:
        for tool in TOOLS:
            with self.subTest(tool=tool), wire.Server() as srv:
                # SETSLOPE reads its slope from default_param
                wire.assert_refuses(
                    srv, tool_packet(srv, tool, player_nr=player_nr,
                                     pos_x=8, pos_y=8, default_param=b"1"),
                    said=f"sent tool_id={tool} without a player")

    def test_unowned_player(self):
        self.check_tools(PLAYER_UNOWNED)

    def test_out_of_range_player(self):
        self.check_tools(0xFF)
