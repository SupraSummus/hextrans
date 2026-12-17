#!/usr/bin/env python3
# NWC_TOOL with TOOL_SCHEDULE_ADD / TOOL_SCHEDULE_INS.  These tools
# edit the schedule open in a client's schedule window; a tool sent
# over the network has no such schedule, and its parameter string must
# not be taken for one.

import unittest

from . import wire
from .test_tool import command


class ToolScheduleTest(wire.ServerTestCase, unittest.TestCase):

    def check_tool(self, tool: str) -> None:
        wire.assert_survives_run(self.srv, *command(
            self.srv, tool, pos_x=8, pos_y=8,
            default_param=b"A" * 64))

    def test_schedule_add(self):
        self.check_tool("TOOL_SCHEDULE_ADD")

    def test_schedule_ins(self):
        self.check_tool("TOOL_SCHEDULE_INS")
