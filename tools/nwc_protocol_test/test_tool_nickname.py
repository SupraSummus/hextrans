#!/usr/bin/env python3
# Two NWC_TOOL commands from a peer that unlocked a player but never
# sent NWC_NICK.  nwc_tool_t::clone records the peer in
# company_active_clients; the second append_unique compares two
# connection_info_t whose nickname is still NULL.

import unittest

from . import wire
from .test_tool import command


class ToolNicknameTest(wire.ServerTestCase, unittest.TestCase):

    def test_two_commands_without_nickname(self):
        pkts = command(self.srv, "TOOL_REMOVER", pos_x=8, pos_y=8)
        wire.assert_heartbeat(self.srv, *pkts, pkts[-1])
