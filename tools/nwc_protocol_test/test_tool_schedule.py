#!/usr/bin/env python3
# NWC_TOOL with TOOL_SCHEDULE_ADD / TOOL_SCHEDULE_INS.  These tools
# edit the schedule open in a client's schedule window; a tool sent
# over the network has no such schedule, and its parameter string must
# not be taken for one.

import unittest

from . import wire
from .test_tool import build
from .test_auth_player import build as build_auth

GENERAL_TOOL = 0x1000
TOOL_SCHEDULE_ADD = 12 | GENERAL_TOOL
TOOL_SCHEDULE_INS = 13 | GENERAL_TOOL


class ToolScheduleTest(wire.ServerTestCase, unittest.TestCase):

    def check_tool(self, tool_id: int) -> None:
        # unlock player 0 (no password in the starter map) on this socket
        wire.assert_survives_run(self.srv, build_auth(player_nr=0), build(
            our_client_id=0, exec_flag=False,
            map_counter=wire.map_counter(self.srv),
            tool_id=tool_id, player_nr=0, pos_x=8, pos_y=8,
            init=False, default_param=b"A" * 64))

    def test_schedule_add(self):
        self.check_tool(TOOL_SCHEDULE_ADD)

    def test_schedule_ins(self):
        self.check_tool(TOOL_SCHEDULE_INS)
