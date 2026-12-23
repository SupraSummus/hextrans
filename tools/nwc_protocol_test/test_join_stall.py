#!/usr/bin/env python3
# The server sends the savegame to a joining client from its only thread.
# A client that stopped reading (lost connection, suspended laptop)
# used to block it in send(), which stopped the game for everybody.

import socket
import struct
import time
import unittest

from . import wire


class JoinStallTest(unittest.TestCase):

    def test_client_stops_reading(self):
        # The savegame must not fit into the TCP buffers.  Uncompressed it
        # has 240 kB; small segments keep the server's send buffer small.
        srv = self.enterContext(wire.Server(simuconf="saveformat = binary\n"))
        stalled = self.enterContext(socket.socket())
        stalled.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
        stalled.setsockopt(socket.IPPROTO_TCP, socket.TCP_MAXSEG, 1400)
        stalled.connect(("127.0.0.1", srv.port))
        stalled.sendall(wire.pack_header(
            wire.NWC_JOIN, struct.pack("<IH4sIB", 0, 4, b"slow", 0, 0)))

        deadline = time.monotonic() + 20.0
        while "send game failed" not in srv.log():
            self.assertLess(time.monotonic(), deadline, "server is stuck")
            time.sleep(0.2)
        with socket.create_connection(("127.0.0.1", srv.port), 2.0) as s:
            wire.join(s)
