#!/usr/bin/env python3
# Two NWC_TOOL commands from a peer that never sent NWC_NICK
# (TODO.md, "Two tool commands before NWC_NICK").

import unittest

from . import wire
from .test_tool import command


class ToolNicknameTest(wire.ServerTestCase, unittest.TestCase):

    def test_two_commands_without_nickname(self):
        pkts = command(self.srv, "TOOL_REMOVER", pos_x=8, pos_y=8)
        wire.assert_crashes(
            self.srv, *pkts, pkts[-1],
            report=r"network_socket_list\.cc:.*runtime error: "
                   r"null pointer passed as argument 1")
