#!/usr/bin/env python3
# NWC_TOOL from a peer that holds a player, with a default_param or
# position the tool's own GUI never produces.  The tool must reject it,
# not read past the parameter, index a table with it, or use a NULL
# lookup result.

import unittest

from . import wire
from .test_tool import command

SLOPE_MAX_NUMBER = 4095  # slope_t::max_number, src/simutrans/dataobj/ribi.h


class ToolParamsTest(wire.ServerTestCase, unittest.TestCase):

    def assert_fails(self, tool: str, param: bytes, why: str,
                     pos=(8, 8, 0)) -> None:
        x, y, z = pos
        wire.assert_refuses(
            self.srv, *command(self.srv, tool, default_param=param,
                               pos_x=x, pos_y=y, pos_z=z),
            said=f"Tool {tool} failed with '{why}'")

    def test_setslope_negative_slope(self):
        self.assert_fails("TOOL_SETSLOPE", b"-1", "")

    def test_setslope_slope_past_the_table(self):
        self.assert_fails("TOOL_SETSLOPE", str(SLOPE_MAX_NUMBER + 1).encode(), "")

    def test_transformer_outside_the_map(self):
        self.assert_fails("TOOL_TRANSFORMER", b"", "", pos=(-1, -1, -1))

    # The chain tools read the parameter before they look at the ground,
    # so failing on the ground means they got past a one-letter parameter.
    def test_land_chain_one_letter_param(self):
        self.assert_fails("TOOL_BUILD_LAND_CHAIN", b"0", "No suitable ground!")

    def test_city_chain_one_letter_param(self):
        self.assert_fails("TOOL_CITY_CHAIN", b"0", "No suitable ground!")

    # still open (TODO.md, "`default_param` content that is not a length
    # problem")
    def test_plant_groundobj_unknown_name(self):
        wire.assert_crashes(
            self.srv, *command(self.srv, "TOOL_PLANT_GROUNDOBJ",
                               default_param=b"0,0,0",
                               pos_x=8, pos_y=8),
            report=r"simtool\.cc:.*runtime error: "
                   r"member call on null pointer of type 'groundobj_desc_t'")

    # still open, as above: Oelkraftwerk has two layouts, so the layout
    # letter '!' gives ('!'-'0') % 2 = -1, which wraps in uint8
    def test_land_chain_layout_letter_below_zero(self):
        wire.assert_crashes(
            self.srv, *command(self.srv, "TOOL_BUILD_LAND_CHAIN",
                               default_param=b"0!,Oelkraftwerk",
                               pos_x=8, pos_y=8),
            report=r"FATAL ERROR: building_tile_desc_t::get_tile\(\) - "
                   r"invalid request for l=")
