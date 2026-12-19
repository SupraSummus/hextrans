#!/usr/bin/env python3
# Savegames a server must load.  A server sends its savegame to every
# client that joins, so a save that stops the game on load stops every
# client of that server too.

import socket
import unittest
from pathlib import Path

from . import wire


HERE = Path(__file__).resolve().parent


class SavegameTest(unittest.TestCase):

    def assert_runs(self, save: Path) -> None:
        """The port opens before the save is read; an NWC_STEP means
        the loaded world is running."""
        with wire.Server(save=save) as srv:
            with socket.create_connection(("127.0.0.1", srv.port),
                                          timeout=2.0) as s:
                ids = [i for i, _ in wire.read_packets(s, timeout=20.0)]
            self.assertIn(wire.NWC_STEP, ids, srv.read_stderr_tail())
            self.assertTrue(srv.alive(), srv.read_stderr_tail())

    def test_two_players_with_a_line_saved_with_id_zero(self):
        """Format 0.102.2, written by 102.2.1: two players each have a
        line saved with id 0, and simlinemgmt_t::rdwr gives each of
        them a handle at the top of the line table."""
        self.assert_runs(HERE / "two_lines_id_zero.sve")
