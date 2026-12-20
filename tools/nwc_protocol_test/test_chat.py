#!/usr/bin/env python3
# NWC_CHAT as a slot with no company, which the join unlocks.  The
# server crashes naming the slot's company in its chat log; the fix
# is posted upstream (forum topic 24190).

import struct
import unittest

from . import wire


# nwc_chat_t wire layout, per network_cmd_ingame.cc:nwc_chat_t::rdwr.
def build(*, our_client_id: int, player_nr: int, message: bytes) -> bytes:
    body = struct.pack("<I", our_client_id)
    body += struct.pack("<H", len(message)) + message
    body += struct.pack("<B", player_nr)
    body += struct.pack("<H", 0) * 2                         # clientname, destination
    body += struct.pack("<Bhh", 0, -1, -1)                   # channel_nr, pos
    return wire.pack_header(wire.NWC_CHAT, body)


class ChatTest(wire.ServerTestCase, unittest.TestCase):

    def test_chat_as_empty_slot(self):
        """Slot 5 has no company on the starter map."""
        wire.assert_crashes(
            self.srv, build(our_client_id=0, player_nr=5, message=b"hello"),
            joined=True,
            report=r"network_cmd_ingame\.cc:.*runtime error: "
                   r"member call on null pointer of type 'player_t'")


if __name__ == "__main__":
    unittest.main()
