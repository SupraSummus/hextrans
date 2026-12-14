#!/usr/bin/env python3
# NWC_TOOL with a tool that acts on the machine rather than on the game
# (TOOL_QUIT, TOOL_WORK_WORLD, TOOL_LOAD_SCENARIO: tool_t::is_local_only).
# A client runs these itself and never sends them (karte_t::set_tool_api),
# so the server must not clone and broadcast them when a peer does.

import socket
import struct
import unittest

from . import wire
from .test_tool import build

GENERAL_TOOL = 0x1000
SIMPLE_TOOL = 0x2000
TOOL_ADD_MESSAGE = 45 | GENERAL_TOOL
TOOL_QUIT = 17 | SIMPLE_TOOL
TOOL_WORK_WORLD = 44 | SIMPLE_TOOL
PLAYER_UNOWNED = 15

# a chat message with no text: the server broadcasts it and it does nothing
BARRIER = dict(tool_id=TOOL_ADD_MESSAGE, init=False)


def packets(sock: socket.socket):
    """Whole packets from `sock` as (packet_id, body)."""
    buf = b""
    while chunk := sock.recv(4096):
        buf += chunk
        while len(buf) >= wire.HEADER_SIZE:
            size, _, pkt_id = struct.unpack_from("<HHH", buf)
            if len(buf) < size:
                break
            yield pkt_id, buf[wire.HEADER_SIZE:size]
            buf = buf[size:]


def broadcast(srv: wire.Server, *commands: dict) -> list[int]:
    """Send `commands` as a peer that has not authenticated, then BARRIER,
    and return those of their tool ids the server broadcasts
    until its world has stepped past BARRIER,
    by which time it has refused or run every command."""
    with socket.create_connection(("127.0.0.1", srv.port), timeout=5.0) as s:
        received = packets(s)
        # a world command needs the map_counter of the NWC_STEP heartbeat;
        # exec=0 makes the server clone and broadcast it itself;
        # PLAYER_UNOWNED needs no unlocked player
        map_counter = next(struct.unpack_from("<I", body, 8)[0]
                           for pkt_id, body in received
                           if pkt_id == wire.NWC_STEP)
        s.sendall(b"".join(
            build(our_client_id=0, exec_flag=False, player_nr=PLAYER_UNOWNED,
                  map_counter=map_counter, **command)
            for command in commands + (BARRIER,)))
        tool_ids, barrier_step = [], None
        for pkt_id, body in received:
            if pkt_id not in (wire.NWC_TOOL, wire.NWC_STEP):
                continue
            sync_step = struct.unpack_from("<I", body, 4)[0]
            if pkt_id == wire.NWC_TOOL:
                tool_id = struct.unpack_from("<H", body, 37)[0]
                if tool_id == TOOL_ADD_MESSAGE:
                    barrier_step = sync_step
                elif any(c["tool_id"] == tool_id for c in commands):
                    tool_ids.append(tool_id)
            elif barrier_step is not None and sync_step > barrier_step:
                return tool_ids
    raise AssertionError("server closed the connection; stderr tail:\n"
                         + srv.read_stderr_tail())


class ToolLocalTest(wire.ServerTestCase, unittest.TestCase):

    def test_save_world_is_refused(self):
        """TOOL_WORK_WORLD "s<file>" from a peer must not save a game."""
        target = self.srv.userdir / "from_peer.sve"
        save = b"s" + str(target).encode()
        self.assertEqual(broadcast(self.srv, *(
            dict(tool_id=TOOL_WORK_WORLD, init=init, default_param=save)
            for init in (True, False))), [])
        self.assertFalse(target.exists(), "server saved a game for a peer")

    def test_quit_is_refused(self):
        self.assertEqual(broadcast(self.srv, *(
            dict(tool_id=TOOL_QUIT, init=init)
            for init in (True, False))), [])
