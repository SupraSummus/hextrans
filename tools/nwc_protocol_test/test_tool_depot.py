#!/usr/bin/env python3
# TOOL_CHANGE_DEPOT: convoys that are not in the depot, and vehicles
# taken off a convoy.

import struct
import unittest

from . import wire
from .test_chg_player import build as build_chg_player
from .test_tool import command


class ToolDepotTest(wire.ServerTestCase, unittest.TestCase):

    def run_tool(self, tool: str, param: bytes, **fields) -> None:
        wire.assert_survives_run(self.srv, *command(
            self.srv, tool, default_param=param, **fields))

    def build_depot(self, x: int, player_nr: int = 0) -> None:
        """A depot at (x,5) on a road to (x,12)."""
        # tool_build_way_t: not the first click, start, not terraform only
        self.run_tool("TOOL_BUILD_WAY", b"asphalt_road", player_nr=player_nr,
                      pos_x=x, pos_y=12,
                      custom_data=struct.pack("<BhhbB", 0, x, 5, 0, 0))
        self.run_tool("TOOL_BUILD_DEPOT", b"CarDepot", player_nr=player_nr,
                      pos_x=x, pos_y=5)

    def convoy_exists(self, convoy_id: int) -> bool:
        self.run_tool("TOOL_CHANGE_CONVOI", b"n,%d" % convoy_id)
        return f"no convoy with id={convoy_id}" not in self.srv.log()

    def test_convoy_on_the_road(self):
        """A depot cannot take it apart, but can copy it, as the convoy
        window does."""
        self.build_depot(x=5)
        self.run_tool("TOOL_CHANGE_DEPOT", b"a,5,5,0,0,Bus")
        self.run_tool("TOOL_CHANGE_CONVOI", b"g,1,0|1|5,12,0,0,0|5,7,0,0,0|")
        self.run_tool("TOOL_CHANGE_DEPOT", b"b,5,5,0,1,")
        wire.assert_refuses(self.srv, *command(
            self.srv, "TOOL_CHANGE_DEPOT", default_param=b"d,5,5,0,1,"),
            said="convoi 1 is not in depot")
        self.run_tool("TOOL_CHANGE_DEPOT", b"c,5,5,0,1,")
        self.assertTrue(self.convoy_exists(2))

    def test_convoy_of_another_company(self):
        """A depot does not copy it."""
        self.build_depot(x=5)
        self.run_tool("TOOL_CHANGE_DEPOT", b"a,5,5,0,0,Bus")
        self.assertTrue(self.convoy_exists(1))
        # karte_t::new_player, player_t::HUMAN
        wire.assert_survives_run(self.srv, build_chg_player(
            cmd=1, player_nr=2, param=1, map_counter=wire.map_counter(self.srv)))
        self.build_depot(x=8, player_nr=2)
        self.run_tool("TOOL_CHANGE_DEPOT", b"c,8,5,0,1,", player_nr=2)
        self.assertNotIn("no depot found", self.srv.log())
        self.assertFalse(self.convoy_exists(2))

    def test_remove_coupled(self):
        """The halves of an articulated bus leave together,
        whichever is named, and the bus in front of them stays."""
        self.build_depot(x=5)
        self.run_tool("TOOL_CHANGE_DEPOT", b"a,5,5,0,0,Bus")
        for remove in (b"r,5,5,0,1,1", b"r,5,5,0,1,2", b"R,5,5,0,1,2"):
            # buys both halves, as vehicles 1 and 2
            self.run_tool("TOOL_CHANGE_DEPOT", b"a,5,5,0,1,Gelenkbus_Front")
            self.run_tool("TOOL_CHANGE_DEPOT", remove)
        self.assertTrue(self.convoy_exists(1))
        self.run_tool("TOOL_CHANGE_DEPOT", b"r,5,5,0,1,0")
        self.assertFalse(self.convoy_exists(1))

    def test_remove_negative_number(self):
        self.build_depot(x=5)
        self.run_tool("TOOL_CHANGE_DEPOT", b"a,5,5,0,0,Bus")
        self.run_tool("TOOL_CHANGE_DEPOT", b"r,5,5,0,1,-1")
        self.assertTrue(self.convoy_exists(1))
