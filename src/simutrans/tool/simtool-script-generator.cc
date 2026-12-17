
#include "simtool.h"

#include "../tpl/vector_tpl.h"
#include "../simhalt.h"

#include "../dataobj/environment.h"
#include "../dataobj/koord3d.h"

#include "../descriptor/building_desc.h"
#include "../descriptor/ground_desc.h"

#include "../gui/messagebox.h"
#include "../gui/script_generator_frame.h"
#include "../gui/simwin.h"

#include "../obj/wayobj.h"
#include "../obj/bruecke.h"
#include "../obj/depot.h"
#include "../obj/gebaeude.h"
#include "../obj/signal.h"
#include "../obj/zeiger.h"

#include "../script/api_param.h"

#include "../sys/simsys.h"

#include "../world/simcity.h"
#include "../world/simworld.h"
#include "../world/simplan.h"


using script_api::coordinate_transform_t;


/**
 * The frame the generated script names tiles, directions, slopes and layouts
 * in: the map as scripts see it (coordinate_transform_t), with the tile
 * (0, 0) of the dragged rectangle at the height of the start as origin.  The
 * scripted tool replays it in that frame, whichever way the map is turned.
 * The rectangle is one of that frame, turned with the map
 * (footprint_t::rectangle), as the cursor of the scripted tool is.
 */
struct script_frame_t
{
	koord origin;
	sint8 z;
	footprint_t area;

	script_frame_t(koord start, koord end, sint8 z_) :
		z(z_),
		area(footprint_t::rectangle(start, end, coordinate_transform_t::get_rotation(), origin))
	{}

	/// @p pos in the frame
	koord3d offset(koord3d pos) const
	{
		koord d = pos.get_2d() - origin;
		coordinate_transform_t::vector_w2sq(d);
		return koord3d(d, pos.z - z);
	}

	bool contains(koord k) const { return area.contains(k - origin); }
};


void tool_generate_script_t::mark_tiles(player_t*, const koord3d& start, const koord3d& end)
{
	const script_frame_t frame(start.get_2d(), end.get_2d(), start.z);
	for (koord d : frame.area) {
		if (planquadrat_t* plan = welt->access(frame.origin + d)) {
			for (uint8 i = 0; i < plan->get_boden_count(); i++) {
				if (grund_t* gr = plan->get_boden_bei(i)) {
					if (gr->ist_karten_boden() || gr->get_pos().z > plan->get_boden_bei(0)->get_pos().z) {
						zeiger_t* marker = new zeiger_t(gr->get_pos(), NULL);
						const slope_t::type grund_hang = gr->get_grund_hang();
						marker->set_foreground_image(ground_desc_t::get_marker_image(grund_hang, false));
						marker->set_image(ground_desc_t::get_marker_image(grund_hang, true));
						marker->mark_image_dirty(marker->get_image(), 0);
						gr->obj_add(marker);
						marked.insert(marker);
					}
				}
			}
		}
	}
}


/// The tile and layout a script names building @p gb by, which stands with
/// its origin tile on @p pos: its layout and the origin of its footprint in
/// that layout, both as the script sees the map (tool_t::footprint_origin
/// turns them back).
static koord3d script_building(const script_frame_t& frame, const gebaeude_t* gb, koord3d pos, sint16& layout)
{
	const building_desc_t* desc = gb->get_tile()->get_desc();
	const uint8 script_layout = coordinate_transform_t::layout_w2sq(desc, gb->get_layout(), gb->get_facing());
	layout = script_layout;
	return frame.offset(pos + desc->get_turned_offset(script_layout, koord(0, 0), coordinate_transform_t::get_rotation()));
}


static void write_owner_at(player_t* pl, cbuffer_t& buf, const koord3d pos, const script_frame_t& frame)
{
	if (pl->is_public_service()) {
		if (const grund_t* gr = world()->lookup(pos)) {
			if (obj_t* obj = gr->obj_bei(0)) {
				if (obj->get_owner() != pl) {
					koord3d diff = frame.offset(pos);
					buf.printf("\thm_set_owner_tl(%hu,[%d,%d,%d])\n", obj->get_owner_nr(), diff.x, diff.y, diff.z);
				}
			}
		}
	}
}


static void write_townhall_at(player_t */*pl*/, cbuffer_t& buf, const koord3d pos, const script_frame_t& frame)
{
	if (const grund_t* gr = world()->lookup(pos)) {
		if (const gebaeude_t* gb = gr->find<gebaeude_t>()) {
			if (gb->get_offset() == koord(0, 0)) {
				// we have a start tile here => more checks
				const building_desc_t* desc = gb->get_tile()->get_desc();
				if (gb->is_townhall()) {
					sint16 layout;
					const koord3d diff = script_building(frame, gb, pos, layout);
					buf.printf("\thm_city_tl(0,\"%s\",[%d,%d,%d],%d)\n", desc->get_name(), diff.x, diff.y, diff.z, layout);
				}
			}
		}
	}
}


static void write_house_at(player_t* pl, cbuffer_t& buf, const koord3d pos, const script_frame_t& frame)
{
	if (const grund_t* gr = world()->lookup(pos)) {
		if (const gebaeude_t* gb = gr->find<gebaeude_t>()) {
			if (gb->get_offset() == koord(0, 0)) {
				// we have a start tile here => more checks
				const building_desc_t* desc = gb->get_tile()->get_desc();
				if (!desc->is_transport_building()) {
					sint16 rotation;
					const koord3d diff = script_building(frame, gb, pos, rotation);
					if (pl->is_public_service()) {
						if (desc->is_headquarters()) {
							// skipping
						}
						else if (desc->is_factory()) {
							// buf.printf("\thm_factor_tl(0,\"%s\",[%d,%d,%d],%d)\n", desc->get_name(), diff.x, diff.y, diff.z, rotation);
						}
						else if (desc->is_attraction()) {
							buf.printf("\thm_house_tl(\"%s\",[%d,%d,%d],%d)\n", desc->get_name(), diff.x, diff.y, diff.z, rotation);
						}
						else if (gb->is_townhall()) {
							// has been hopefully already written ...
						}
						else if (desc->is_connected_with_town()) {
							buf.printf("\thm_house_tl(\"%s\",[%d,%d,%d],%d)\n", desc->get_name(), diff.x, diff.y, diff.z, rotation);
						}
					}
					else if (gb->get_owner() == pl) {
						if (desc->is_headquarters()) {
							// headquarter has a level instead desc
							buf.printf("\thm_headquarter_tl(%d,[%d,%d,%d],%d)\n", pl->get_headquarter_level(), diff.x, diff.y, diff.z, rotation);
						}
						else {
							buf.printf("\thm_house_tl(\"%s\",[%d,%d,%d],%d)\n", desc->get_name(), diff.x, diff.y, diff.z, rotation);
						}
					}
				}
			}
		}
	}
}


static void write_depot_at(player_t* pl, cbuffer_t& buf, const koord3d pos, const script_frame_t& frame)
{
	if (const grund_t* gr = world()->lookup(pos)) {
		if (const depot_t* obj = gr->get_depot()) {
			if (obj->get_owner() == pl) {
				const building_desc_t* desc = obj->get_tile()->get_desc();
				const koord3d diff = frame.offset(pos);
				buf.printf("\thm_depot_tl(\"%s\",[%d,%d,%d],%d)\n", desc->get_name(), diff.x, diff.y, diff.z, desc->get_finance_waytype());
			}
		}
	}
}


// Number of build clicks that leave a sign facing @p d on a way with ribi
// @p way.  Mirrors the click sequence of tool_build_roadsign_t::place_sign_intern,
// whose helpers it asks for the order of the edges.
static uint8 sign_click_count(const roadsign_desc_t* desc, const ribi_t::ribi way, const ribi_t::ribi d)
{
	if (!ribi_t::is_single(d)) {
		// not directional, or a signal that still passes both ways
		return 1;
	}
	if (desc->is_signal_type()) {
		// first click: both ways, then the first edge, then the second edge
		uint8 cnt = 1;
		ribi_t::ribi cur = way;
		while (cur != d && cnt < 3) {
			cur = tool_build_roadsign_t::next_signal_dir(way, cur);
			cnt++;
		}
		return cnt;
	}
	if (desc->is_single_way() || desc->is_choose_sign()) {
		// first click: the first edge, the second click flips it
		return d == tool_build_roadsign_t::first_sign_dir(way) ? 1 : 2;
	}
	return 1;
}


// taking all roadsigns for now
static void write_sign_at(player_t* , cbuffer_t& buf, const koord3d pos, const script_frame_t& frame)
{
	const grund_t* gr = world()->lookup(pos);
	const weg_t* weg = gr ? gr->get_weg_nr(0) : NULL;
	if (!weg || (!weg->has_sign() && !weg->has_signal())) {
		return;
	}
	// now this tile should have a sign.
	roadsign_t* sign = NULL;
	if (signal_t* s = gr->find<signal_t>()) {
		sign = s;
	}
	else {
		// a sign should exists.
		sign = gr->find<roadsign_t>();
	}
	if (sign) {
		// now this pos has a stop.
		const uint8 cnt = sign_click_count(sign->get_desc(), weg->get_ribi_unmasked(), sign->get_dir());
		const koord3d diff = frame.offset(pos);
		buf.printf("\thm_sign_tl(\"%s\",%d,[%d,%d,%d],%d,%u)\n", sign->get_desc()->get_name(), cnt, diff.x, diff.y, diff.z,
			sign->get_desc()->get_waytype(),
			sign->get_desc()->is_traffic_light() ? 512 : sign->get_desc()->get_flags());
	}
}


static void write_ground_at(player_t* pl, cbuffer_t& buf, const koord3d pos, const script_frame_t& frame)
{
	const grund_t* gr = world()->lookup(pos);
	if (!gr || gr->is_water() || !gr->ist_karten_boden()) {
		return;
	}
	if (!pl->is_public_service()) {
		// only save used tiles unless public service
		if (gr->ist_natur() && gr->get_typ() == grund_t::boden) {
			// do not touch unless its supports an elevated way
			if (grund_t* el = world()->lookup(pos + koord3d(0, 0, world()->get_settings().get_way_height_clearance()))) {
				if (el->get_typ() != grund_t::monorailboden) {
					return;
				}
			}
			else {
				return;
			}
		}
		if (frame.z > pos.z && (gr->obj_count() == 0 || gr->obj_bei(0)->get_owner() != pl)) {
			// do not save tiles below the start unless is mine
			return;
		}
	}

	const koord3d pb = frame.offset(pos);
	slope_t::type slope = gr->get_grund_hang();
	coordinate_transform_t::slope_w2sq(slope);
	buf.printf("\thm_ground_tl(%d,[%d,%d,%d])\n", slope, pb.x, pb.y, pb.z);
}


// we only write bridges inside the marked area (ignoring ownership)
static void write_command_bridges(player_t*, cbuffer_t& buf, const script_frame_t& frame)
{
	vector_tpl<koord3d> all_bridgepos;
	karte_t* welt = world();
	for (koord d : frame.area) {
		if (grund_t* gr = welt->lookup_kartenboden(frame.origin + d)) {
			if (gr->ist_bruecke()) {
				koord3d bstart = gr->get_pos();
				bruecke_t* br = gr->find<bruecke_t>();
				assert(br);
				if (all_bridgepos.is_contained(bstart)) {
					// already handled
					continue;
				}
				all_bridgepos.append(bstart);

				// find end of bridge
				koord zv = (gr->get_grund_hang() != slope_t::flat) ? -koord(gr->get_grund_hang()) : koord(gr->get_weg_hang());
				koord3d checkpos(zv,slope_t::max_diff(max(gr->get_weg_hang(),gr->get_grund_hang())));
				checkpos += bstart;
				bstart = frame.offset(bstart);
				while(frame.contains(checkpos.get_2d())) {
					gr = welt->lookup(checkpos);
					if (!gr) {
						// nothing here => must be the end
						gr = welt->lookup_kartenboden(checkpos.get_2d());
						if (gr) {
							koord3d bend = gr->get_pos();
							all_bridgepos.append(bend);
							bend = frame.offset(bend);
							// write bridge building command
							buf.printf("\thm_bridge_tl(\"%s\",[%d,%d,%d],[%d,%d,%d],%d)\n", br->get_desc()->get_name(), bstart.x, bstart.y, bstart.z, bend.x, bend.y, bend.z, br->get_waytype());
						}
						// or the end of the map ...
						break;
					}
					else if (!gr->ist_auf_bruecke()) {
						koord3d bend = gr->get_pos();
						all_bridgepos.append(bend);
						bend = frame.offset(bend);
						// write bridge building command
						buf.printf("\thm_bridge_tl(\"%s\",[%d,%d,%d],[%d,%d,%d],%d)\n", br->get_desc()->get_name(), bstart.x, bstart.y, bstart.z, bend.x, bend.y, bend.z, br->get_waytype());
						break;
					}
					checkpos += zv;
				}
			}
		}
	}
}


// since the building order is important, we build the station in the same tile order as the original
// May be still fail if there have been connecting tiles that have been deleted ...
static void write_command_halt(player_t* pl, cbuffer_t& buf, const script_frame_t& frame)
{
	vector_tpl<halthandle_t> all_halt;
	karte_t *welt = world();
	for (koord d : frame.area) {
		if (planquadrat_t* plan = welt->access(frame.origin + d)) {
			for (uint8 i = 0; i < plan->get_boden_count(); i++) {
				halthandle_t h = plan->get_boden_bei(i)->get_halt();
				if (h.is_bound()  &&  h->can_use_halt(pl)) {
					all_halt.append_unique(h);
				}
			}
		}
	}
	for (const halthandle_t &halt : all_halt) {
		for (const haltestelle_t::tile_t& t : halt->get_tiles()) {
			if (frame.contains(t.grund->get_pos().get_2d())) {
				if (const gebaeude_t* gb = t.grund->find<gebaeude_t>()) {
					if (gb->get_offset() == koord(0, 0)) {
						// only for left top tile save
						const building_desc_t* desc = gb->get_tile()->get_desc();
						sint16 rotation;
						const koord3d diff = script_building(frame, gb, t.grund->get_pos(), rotation);
						buf.printf("\thm_station_tl(\"%s\",[%d,%d,%d],%d,%d,%d)\n", desc->get_name(), diff.x, diff.y, diff.z, gb->get_waytype(), rotation, desc->get_type());
					}
				}
			}
		}
	}
}


static void write_command(player_t *pl, cbuffer_t& buf, void (*func)(player_t*, cbuffer_t&, const koord3d, const script_frame_t&), const script_frame_t& frame)
{
	karte_t* welt = world();
	for (koord d : frame.area) {
		if (planquadrat_t* plan = welt->access(frame.origin + d)) {
			for (uint8 i = 0; i < plan->get_boden_count(); i++) {
				if (grund_t* gr = plan->get_boden_bei(i)) {
					if (!gr->ist_im_tunnel()) {
						func(pl, buf, plan->get_boden_bei(i)->get_pos(), frame);
					}
				}
			}
		}
	}
}


// for functions which need concatenation
class write_path_command_t {
protected:
	struct {
		koord3d start;
		koord3d end;
		const char* desc_name;
		waytype_t way_type;
		sint16 system_type;
	} typedef script_cmd;
	vector_tpl<script_cmd> commands;

	const player_t* player;

	cbuffer_t& buf;

	const char* cmd_str;

	const script_frame_t& frame;

	// A tile lists the edges towards its NW, N and NE neighbours in the
	// frame, so that every edge of the area is visited exactly once.
	static const uint8 num_dirs = 3;

	virtual void append_command(koord3d pos, const ribi_t::ribi(&dirs)[num_dirs]) = 0;
	virtual bool can_concatnate(script_cmd& a, script_cmd& b) = 0;

public:
	write_path_command_t(player_t* pl, cbuffer_t& b, const script_frame_t& f) :
		player(pl), buf(b), frame(f) { };

	void write() {
		const koord size = frame.area.size;
		for (sint8 z = 127; z > -127; z--) { // iterate for all height
			for (sint16 x = 0; x < size.x; x++) {
				for (sint16 y = 0; y < size.y; y++) {
					ribi_t::ribi dirs[num_dirs];
					dirs[0] = x > 0 ? ribi_t::northwest : ribi_t::none;
					dirs[1] = y > 0 ? ribi_t::north : ribi_t::none;
					dirs[2] = (x < size.x - 1 && y > 0) ? ribi_t::northeast : ribi_t::none;
					for (ribi_t::ribi& d : dirs) {
						coordinate_transform_t::ribi_sq2w(d);
					}
					append_command(koord3d(frame.origin + frame.area.at(x, y), z), dirs);
				}
			}
		}
		// concatenate the command
		while (!commands.empty()) {
			script_cmd cmd = commands.pop_back();
			bool adjacent_found = true;
			while (adjacent_found) {
				adjacent_found = false;
				for (uint32 i = 0; i < commands.get_count(); i++) {
					if (!can_concatnate(commands[i], cmd)) {
						continue;
					}
					if (cmd.end == commands[i].start) {
						cmd.end = commands[i].end;
						adjacent_found = true;
					}
					else if (cmd.start == commands[i].end) {
						cmd.start = commands[i].start;
						adjacent_found = true;
					}
					if (adjacent_found) {
						commands.remove_at(i);
						break;
					}
				}
			}
			// all adjacent entries were concatenated.
			if (cmd.system_type >= 0) {
				buf.printf("\t%s(\"%s\",[%d,%d,%d],[%d,%d,%d],%d,%d)\n", cmd_str, cmd.desc_name, cmd.start.x, cmd.start.y, cmd.start.z, cmd.end.x, cmd.end.y, cmd.end.z, cmd.way_type, cmd.system_type);
			}
			else {
				buf.printf("\t%s(\"%s\",[%d,%d,%d],[%d,%d,%d],%d)\n", cmd_str, cmd.desc_name, cmd.start.x, cmd.start.y, cmd.start.z, cmd.end.x, cmd.end.y, cmd.end.z, cmd.way_type);
			}
		}
	}
};

class write_way_command_t : public write_path_command_t {
protected:
	bool first_pass;
	waytype_t waytype;

	void append_command(koord3d pos, const ribi_t::ribi(&dirs)[num_dirs]) OVERRIDE
	{
		if (!first_pass && waytype != air_wt) {
			// only air needs two passes for correct order
			return;
		}
		const grund_t* gr = world()->lookup(pos);
		if (!gr) {
			return;
		}
		if (gr->ist_bruecke() && gr->find<bruecke_t>()->get_desc()->get_waytype() == waytype) {
			// bridge way part of desc
			return;
		}
		const weg_t* weg = gr->get_weg(waytype);
		if (!weg) {
			return;
		}
		koord3d pb = frame.offset(pos); // relative base pos
		if (gr->get_typ() == grund_t::monorailboden) {
			pb.z -= world()->get_settings().get_way_height_clearance();
		}
		for (uint8 i = 0; i < num_dirs; i++) {
			if (dirs[i] == ribi_t::none) {
				continue;
			}
			grund_t* to = NULL;
			gr->get_neighbour(to, waytype, dirs[i]);
			if (to) {
				if (const weg_t* to_weg = to->get_weg(waytype)) {
					const way_desc_t* d = weg->get_desc();
					if(waytype==air_wt) {
						if(first_pass) {
							if (weg->get_desc()->get_styp() + to_weg->get_desc()->get_styp() > 1) {
								// we connect in this round only to runways for one step
								continue;
							}
							if (to_weg->get_desc()->get_styp() == 0) {
								d = to_weg->get_desc();
							}
						}
						else if ((weg->get_desc()->get_styp() + to_weg->get_desc()->get_styp()) != 2) {
							// in second pass we keep on runway
							continue;
						}
					}
					koord3d tp = frame.offset(to->get_pos());
					if (to->get_typ() == grund_t::monorailboden) {
						tp = tp - koord3d(0, 0, world()->get_settings().get_way_height_clearance());
					}
					commands.append(script_cmd{ pb, tp, d->get_name(), d->get_waytype(), (sint16)d->get_styp() });
				}
			}
		}
	}

	bool can_concatnate(script_cmd& a, script_cmd& b) OVERRIDE
	{
		return strcmp(a.desc_name, b.desc_name) == 0  &&  ribi_type(a.start, a.end) == ribi_type(b.start, b.end);
	}

public:
	write_way_command_t(player_t* pl, cbuffer_t& b, const script_frame_t& f, bool fp, waytype_t wt) :
		write_path_command_t(pl, b, f)
	{
		cmd_str = "hm_way_tl";
		first_pass = fp;
		waytype = wt;
	}
};


class write_wayobj_command_t : public write_path_command_t {
protected:
	void append_command(koord3d pos, const ribi_t::ribi(&dirs)[num_dirs]) OVERRIDE
	{
		const grund_t* gr = world()->lookup(pos);
		const weg_t* weg0 = gr ? gr->get_weg_nr(0) : NULL;
		const wayobj_t* wayobj = weg0 ? gr->get_wayobj(weg0->get_waytype()) : NULL;
		if (!wayobj) {
			return;
		}
		const waytype_t type = weg0->get_waytype();
		for (uint8 i = 0; i < num_dirs; i++) {
			if (dirs[i] == ribi_t::none) {
				continue;
			}
			grund_t* to = NULL;
			gr->get_neighbour(to, type, dirs[i]);
			const wayobj_t* t_obj = to ? to->get_wayobj(type) : NULL;
			if (t_obj && t_obj->get_desc() == wayobj->get_desc()) {
				commands.append(script_cmd{ frame.offset(pos), frame.offset(to->get_pos()), wayobj->get_desc()->get_name(), wayobj->get_waytype(),-1 });
			}
		}
	}

	bool can_concatnate(script_cmd& a, script_cmd& b) OVERRIDE
	{
		return strcmp(a.desc_name, b.desc_name) == 0;
	}

public:
	write_wayobj_command_t(player_t *pl, cbuffer_t& b, const script_frame_t& f) :
		write_path_command_t(pl, b, f)
	{
		cmd_str = "hm_wayobj_tl";
	}
};


char const* tool_generate_script_t::build_script(player_t* pl, const koord3d& s, const koord3d& end, cbuffer_t& generated_script_buf, koord& area)
{
	grund_t * gr = world()->lookup_kartenboden(s.get_2d());
	if(!gr) {
		// not on the map
		return "";
	}
	const koord3d start = gr->get_pos();

	const script_frame_t frame(start.get_2d(), end == koord3d::invalid ? start.get_2d() : end.get_2d(), start.z);
	area = frame.area.size;

	generated_script_buf.printf("// automated rebuild scrip with size (%d,%d)\n\n", area.x, area.y); // comment
	generated_script_buf.append("include(\"hm_toolkit_v3\")\n\nfunction hm_build() {\n"); // header

	int cmdlen = generated_script_buf.len();

	if (pl->is_public_service()) {
		// ensure this is run by public service
		generated_script_buf.append("\tif(this.player.nr != 1) {\n\t\treturn \"Must be run as public player!\"\n\t}\n\n");
	}
	write_command(pl, generated_script_buf, write_ground_at, frame); // write all used tiles
	if (pl->is_public_service()) {
		write_command(pl, generated_script_buf, write_townhall_at, frame);
	}
	write_command_bridges(pl, generated_script_buf, frame);
	write_way_command_t(pl, generated_script_buf, frame, true, road_wt).write();
	write_way_command_t(pl, generated_script_buf, frame, true, track_wt).write();
	write_way_command_t(pl, generated_script_buf, frame, true, water_wt).write();
	write_way_command_t(pl, generated_script_buf, frame, true, monorail_wt).write();
	write_way_command_t(pl, generated_script_buf, frame, true, maglev_wt).write();
	write_way_command_t(pl, generated_script_buf, frame, true, narrowgauge_wt).write();
	write_way_command_t(pl, generated_script_buf, frame, true, air_wt).write();
	write_way_command_t(pl, generated_script_buf, frame, false, air_wt).write();
	write_way_command_t(pl, generated_script_buf, frame, true, decoration_wt).write();
	write_wayobj_command_t(pl, generated_script_buf, frame).write();
	write_command_halt(pl, generated_script_buf, frame);
	write_command(pl, generated_script_buf, write_depot_at, frame);
	write_command(pl, generated_script_buf, write_sign_at, frame);
	write_command(pl, generated_script_buf, write_house_at, frame);
	if (pl->is_public_service()) {
		write_command(pl, generated_script_buf, write_owner_at, frame);
	}

	if (cmdlen == generated_script_buf.len()) {
		// nothing to export
		generated_script_buf.clear();
		return NULL;
	}

	generated_script_buf.append("}\n"); // footer
	return NULL;
}


char const* tool_generate_script_t::do_work(player_t* pl, const koord3d& s, const koord3d& end)
{
	cbuffer_t generated_script_buf;
	koord area;
	if (const char* err = build_script(pl, s, end, generated_script_buf, area)) {
		return err;
	}
	if (generated_script_buf.len() == 0) {
		return NULL;
	}

	cbuffer_t dir_buf;
	dir_buf.printf("%saddons%s%stool%s", env_t::user_dir, PATH_SEPARATOR, env_t::pak_name.c_str(), PATH_SEPARATOR);
	dr_mkdir(dir_buf.get_str());

	create_win(new script_generator_frame_t(this, dir_buf.get_str(), generated_script_buf, area ), w_info, magic_script_generator);

	if (can_use_gui()  &&  pl == welt->get_active_player()) {
		welt->set_tool(general_tool[TOOL_QUERY], pl);
	}

	return NULL;
}


bool tool_generate_script_t::save_script(const char* fullpath, const char *command, koord area) const
{
	dr_mkdir(fullpath);
	cbuffer_t fname;
	cbuffer_t short_name;
	if (const char* p = strrchr(fullpath, *PATH_SEPARATOR)) {
		short_name.append(p + 1);
	}

	fname.printf("%s%stool.nut",fullpath, PATH_SEPARATOR);
	if (FILE* file = dr_fopen(fname, "w")) {
		fprintf(file, "%s", command);
		fclose(file);
		fname.clear();
		fname.printf("%s%sdescription.tab", fullpath, PATH_SEPARATOR);
		if ((file = dr_fopen(fname, "w"))) {
			fprintf(file, "title=Building %s\n", short_name.get_str());
			fprintf(file, "cursor_area=%d,%d\n", area.x, area.y);
			fprintf(file, "type=one_click\ntooltip=Building %s created by Simutrans\nrestart=1\nicon=BuilderScript\n", short_name.get_str());
			fclose(file);
		}
		create_win(new news_img("The generated script was saved!\n"), w_time_delete, magic_none);
		return true;
	}
	dbg->error("tool_generate_script_t::save_script()", "cannot save file %s", fullpath);
	create_win(new news_img("The script cannot be saved!\n"), w_time_delete, magic_none);
	return false;
}
