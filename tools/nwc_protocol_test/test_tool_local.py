#!/usr/bin/env python3
# NWC_TOOL with a tool that acts on the machine, not on the game.
# The server still runs them for a peer (TODO.md, "World-lifecycle
# tools over the wire"); each test states what the tool did.

import unittest

from . import wire
from .test_tool import command


class ToolLocalTest(wire.ServerTestCase, unittest.TestCase):

    def test_quit(self):
        wire.send_and_wait(self.srv, *command(self.srv, "TOOL_QUIT"),
                           until=lambda: self.srv.proc.poll() is not None)
        self.assertEqual(self.srv.proc.returncode, 0, "server did not quit")

    def test_save_world(self):
        path = self.srv.userdir / "from-peer.sve"
        self.assertTrue(
            wire.send_and_wait(self.srv, *command(
                self.srv, "TOOL_WORK_WORLD", default_param=b"s" + bytes(path)),
                until=path.exists),
            "server did not save the game")

    def test_load_world(self):
        wire.assert_says(
            self.srv, *command(self.srv, "TOOL_WORK_WORLD",
                               default_param=b"l0save/empty.sve"),
            said="loaded savegame")

    def test_load_scenario(self):
        wire.assert_says(
            self.srv, *command(self.srv, "TOOL_LOAD_SCENARIO",
                               default_param=b"0,no-such-scenario"),
            said="could not load script file no-such-scenario")
