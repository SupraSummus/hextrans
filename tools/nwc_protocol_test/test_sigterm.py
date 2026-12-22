#!/usr/bin/env python3
# SIGTERM reaches the game as TOOL_QUIT, a tool that runs only locally:
# the server must run it itself, as `nwc_tool_t::clone` refuses it.

import signal
import subprocess
import unittest

from . import wire


class SigtermTest(wire.ServerTestCase, unittest.TestCase):

    def test_server_exits(self):
        self.srv.proc.send_signal(signal.SIGTERM)
        try:
            code = self.srv.proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            self.fail("server still runs 5s after SIGTERM; stderr tail:\n"
                      + self.srv.read_stderr_tail())
        self.assertEqual(code, 0, self.srv.read_stderr_tail())
