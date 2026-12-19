/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef TOOL_TOOL_ACTION_H
#define TOOL_TOOL_ACTION_H


#include <string>
#include <vector>

#include "simmenu.h"
#include "../dataobj/koord.h"
#include "../dataobj/ribi.h"
#include "../simtypes.h"


/**
 * One tool a player picks and clicks with.
 * The clicks are steps from map_shape_t::get_centre,
 * so a sequence of actions reads the same on any map and in any rotation.
 */
struct tool_action_t
{
	uint16 tool_id;
	std::string param;           ///< the tool's default_param, empty for none
	std::vector<koord> clicks;   ///< one, or two for a tool that drags
	hex_corner_t::type corner = hex_corner_t::NW;
	uint8 modifiers = 0;         ///< tool_t::WFL_SHIFT | WFL_CTRL
	uint8 player = 0;

	/// The tool picked, with its parameter, corner and modifiers;
	/// it reads the parameter from this action, which has to outlive it.
	/// The caller adds how the tool is called, as a script or a client.
	tool_t *pick() const
	{
		tool_t *tool = create_tool( tool_id );
		tool->set_default_param( param.empty() ? NULL : param.c_str() );
		tool->set_cursor_corner( corner );
		tool->flags = modifiers;
		return tool;
	}
};


#endif
