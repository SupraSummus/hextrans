#!/usr/bin/env python3
# NWC_TOOL with a tool that acts on the machine, not on the game:
# quit, save or load a world, start a scenario.
# The server turns each down from a peer
# (`is_enforce_local_work`, read by `nwc_tool_t::clone`).

import unittest

from . import wire
from .test_tool import command


class ToolLocalTest(wire.ServerTestCase, unittest.TestCase):

    def assert_local(self, tool: str, param: bytes):
        wire.assert_refuses(
            self.srv, *command(self.srv, tool, default_param=param),
            said=f"tool_id={tool} runs only locally")

    def test_quit(self):
        self.assert_local("TOOL_QUIT", b"")

    def test_save_world(self):
        path = self.srv.userdir / "from-peer.sve"
        self.assert_local("TOOL_WORK_WORLD", b"s" + bytes(path))
        self.assertFalse(path.exists(), "server saved the game")

    def test_load_world(self):
        self.assert_local("TOOL_WORK_WORLD", b"l0save/empty.sve")

    def test_load_scenario(self):
        self.assert_local("TOOL_LOAD_SCENARIO", b"0,no-such-scenario")

