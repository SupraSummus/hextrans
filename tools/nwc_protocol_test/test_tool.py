#!/usr/bin/env python3
# NWC_TOOL wire pin + tripwire for the forged-our_client_id crash in
# nwc_tool_t::clone (src/simutrans/network/network_cmd_ingame.cc).
# Pre-fix the wire-supplied our_client_id was fed straight into
# socket_list_t::get_client; 0xFFFFFFFF tripped vector_tpl bounds,
# any valid-other-slot id let the sender impersonate that client.
# The fix in network_command_t::read_from_packet now overrides
# our_client_id with the socket-derived id on the server side, so
# the wire value is informational only.

import struct
import unittest

from . import wire
from .test_auth_player import build as build_auth


PLAYER_UNOWNED = 15  # src/simutrans/simconst.h


# the tools the tests send, by the name the server logs them under
GENERAL_TOOL, SIMPLE_TOOL = 0x1000, 0x2000  # src/simutrans/tool/simmenu.h
TOOL = {
    "TOOL_REMOVER": GENERAL_TOOL | 1,
    "TOOL_RAISE_LAND": GENERAL_TOOL | 2,
    "TOOL_SETSLOPE": GENERAL_TOOL | 4,
    "TOOL_TRANSFORMER": GENERAL_TOOL | 8,
    "TOOL_SCHEDULE_ADD": GENERAL_TOOL | 12,
    "TOOL_SCHEDULE_INS": GENERAL_TOOL | 13,
    "TOOL_BUILD_WAY": GENERAL_TOOL | 14,
    "TOOL_BUILD_DEPOT": GENERAL_TOOL | 21,
    "TOOL_BUILD_LAND_CHAIN": GENERAL_TOOL | 23,
    "TOOL_CITY_CHAIN": GENERAL_TOOL | 24,
    "TOOL_HEADQUARTER": GENERAL_TOOL | 27,
    "TOOL_PLANT_GROUNDOBJ": GENERAL_TOOL | 44,
    "TOOL_PAUSE": SIMPLE_TOOL | 0,
    "TOOL_UNDO": SIMPLE_TOOL | 4,
    "TOOL_QUIT": SIMPLE_TOOL | 17,
    "TOOL_CHANGE_CONVOI": SIMPLE_TOOL | 24,
    "TOOL_CHANGE_LINE": SIMPLE_TOOL | 25,
    "TOOL_CHANGE_DEPOT": SIMPLE_TOOL | 26,
    "TOOL_RENAME": SIMPLE_TOOL | 31,
    "TOOL_LOAD_SCENARIO": SIMPLE_TOOL | 41,
    "TOOL_WORK_WORLD": SIMPLE_TOOL | 44,
}


# nwc_tool_t wire layout (NETWORK_VERSION=1), built per
# network_cmd_ingame.cc:nwc_tool_t::rdwr.
def build(*,
          our_client_id: int,
          tool_id: int = 0x1000,
          player_nr: int = 1,
          pos_x: int = 0,
          pos_y: int = 0,
          pos_z: int = 0,
          wt: int = -1,
          default_param: bytes = b"",
          init: bool = True,
          tool_client_id: int | None = None,
          flags: int = 0,
          callback_id: int = 0,
          sync_step: int = 0,
          map_counter: int = 0,
          exec_flag: bool = True,
          last_sync_step: int = 0,
          custom_data: bytes = b"") -> bytes:
    if tool_client_id is None:
        tool_client_id = our_client_id
    body = struct.pack("<I", our_client_id)                  # network_command_t
    body += struct.pack("<II", sync_step, map_counter)       # network_world_command_t
    body += struct.pack("<B", 1 if exec_flag else 0)         # network_broadcast_world_command_t
    body += struct.pack("<I", last_sync_step)                # nwc_tool_t
    body += struct.pack("<IIHHH", 0, 0, 0, 0, 0)             # checklist_t
    body += struct.pack("<B", player_nr & 0xFF)
    body += struct.pack("<hhb", pos_x, pos_y, pos_z)
    body += struct.pack("<Hh", tool_id, wt)
    body += struct.pack("<H", len(default_param)) + default_param
    body += struct.pack("<B", 1 if init else 0)
    body += struct.pack("<I", tool_client_id)
    body += struct.pack("<B", flags & 0xFF)
    body += struct.pack("<I", callback_id)
    body += custom_data
    return wire.pack_header(wire.NWC_TOOL, body)


def tool_packet(srv: wire.Server, tool: str, player_nr: int = 0,
                **fields) -> bytes:
    """`tool` as a client sends it, for the server to run and broadcast
    (exec 0): at the world's map_counter, in the phase the tool acts in,
    init for a simple tool and work for the others.  `fields` go to
    build()."""
    return build(our_client_id=0, exec_flag=False,
                 map_counter=wire.map_counter(srv),
                 tool_id=TOOL[tool], player_nr=player_nr,
                 init=bool(TOOL[tool] & SIMPLE_TOOL), **fields)


def command(srv: wire.Server, tool: str, **fields) -> tuple[bytes, ...]:
    """`tool` as player 0, after unlocking players 0 and 1, which have
    no password on the starter map (map editor tools act as the public
    player 1)."""
    return (build_auth(player_nr=0), build_auth(player_nr=1),
            tool_packet(srv, tool, **fields))


class ToolTest(wire.ServerTestCase, unittest.TestCase):

    def test_forged_client_id_does_not_crash(self):
        """Pre-auth NWC_TOOL with our_client_id=0xFFFFFFFF: server
        must absorb the packet and keep ticking, not trip vector_tpl
        bounds in socket_list_t::get_client."""
        wire.assert_heartbeat(self.srv, build(our_client_id=0xFFFFFFFF))

    def test_zero_client_id_does_not_crash(self):
        """Negative control: our_client_id=0 is the legitimate "no
        client" sentinel many clients send before NWC_READY."""
        wire.assert_heartbeat(self.srv, build(our_client_id=0))

    def test_handle_id_past_table_does_not_crash(self):
        """Rename of convoy 1024, one past the 1024 entries a fresh
        world's handle tables hold: the server must read the id as
        unbound, not index past the table."""
        wire.assert_survives_run(self.srv, *command(
            self.srv, "TOOL_RENAME", default_param=b"c1024,x"))

    def test_schedule_with_too_many_stops_is_refused(self):
        """A schedule holds at most 254 stops."""
        stops = b"5,5,0,0,0|" * 300
        wire.assert_refuses(self.srv, *command(
            self.srv, "TOOL_CHANGE_LINE",
            default_param=b"c,0,1,0,0|1|" + stops),
            said="too many entries!")

    def test_depot_leaves_convoy_on_the_road_alone(self):
        """A depot takes apart only a convoy that is in it, but it can
        copy one on the road, as the convoy window does."""
        def run(tool, param, **fields):
            wire.assert_survives_run(self.srv, *command(
                self.srv, tool, default_param=param, **fields))

        # tool_build_way_t: not the first click, start (5,5,0), not terraform only
        run("TOOL_BUILD_WAY", b"asphalt_road", pos_x=5, pos_y=12,
            custom_data=struct.pack("<BhhbB", 0, 5, 5, 0, 0))
        run("TOOL_BUILD_DEPOT", b"CarDepot", pos_x=5, pos_y=5)
        run("TOOL_CHANGE_DEPOT", b"a,5,5,0,0,Bus")
        run("TOOL_CHANGE_CONVOI", b"g,1,0|1|5,12,0,0,0|5,7,0,0,0|")
        run("TOOL_CHANGE_DEPOT", b"b,5,5,0,1,")
        wire.assert_refuses(self.srv, *command(
            self.srv, "TOOL_CHANGE_DEPOT", default_param=b"d,5,5,0,1,"),
            said="convoi 1 is not in depot")
        run("TOOL_CHANGE_DEPOT", b"c,5,5,0,1,")
        run("TOOL_CHANGE_CONVOI", b"n,2")
        self.assertNotIn("no convoy with id=2", self.srv.log())
