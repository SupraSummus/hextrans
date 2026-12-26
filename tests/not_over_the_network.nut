//
// This file is part of the Simutrans project under the Artistic License.
// (see LICENSE.txt)
//


//
// tests that a client of a network game (tools/test.py --net) cannot play
//

not_over_the_network <- [
	// debug.*, aitest_*, citytest_* and sroute_* change the client's world alone, or refuse
	test_back_wall_tunnel_mouth_sliced_view,
	test_building_save_check_turns_layout_without_images,
	test_building_rotate_in_place,
	test_building_cells_townhall,
	test_building_cells_town_grows,
	test_building_cells_house,
	test_building_cells_station_extension,
	test_city_road_beside_terminal_stored_side,
	test_city_cityroad_along_all_axes,
	test_city_road_chord_on_valley_tile,
	test_city_road_no_bend_under_powerline,
	test_city_road_joins_slope_across,
	test_city_place_2x2_on_all_axes,
	test_factory_on_cells,
	test_factory_chain_on_cells,
	test_factory_free_corners,
	test_factory_smoke_in_six_layouts,
	test_halt_build_harbour_line,
	test_halt_through_stop_platform_sides,
	test_halt_through_stop_turned,
	test_halt_station_extension_two_layouts_six_sides,
	test_map_shape_no_water_factory_off_map,
	test_map_shape_enlarge_dialog,
	test_sign_oneway_ne_sw_art_left,
	test_sign_signal_ne_sw_art_left,
	test_sign_trafficlight_ne_sw_art_left,
	test_terraform_flatten_beside_water,
	test_terraform_lower_beside_lake,
	test_terraform_beside_set_slope,
	test_terraform_beside_flattened_shore,
	test_way_bridge_preview_height,
	test_way_tunnel_mouth_height_clearance,
	test_way_tunnel_planner_rotated_map,
	test_schedule_route_rotate,
	test_ai_site_harbour_all_faces,
	test_ai_site_harbour_search_window_is_a_disc,
	test_ai_site_harbour_run_length_after_ne_sw_shore,
	test_ai_site_harbour_second_direction,
	test_ai_site_random_dock_length_limit,
	test_ai_site_airport_turns_to_town,
	test_world_rotate_roundtrip,
	test_world_rotate_house_turned,
	test_map_shape_enlarge,
	test_map_shape_enlarge_cities,
	// so does generate_goods
	test_transport_generate_pax_walked,
	test_transport_generate_pax_no_route,
	test_transport_pax_valid_route,
	test_transport_mail_valid_route,
	test_transport_freight_valid_route,
	// the rules are the server's: tools/nwc_protocol_test/test_scenario_rules.py
	test_scenario_rules_allow_forbid_way_tool,
	test_scenario_rules_allow_forbid_way_tool_rect,
	test_scenario_rules_way_tool_rect_turned,
	test_scenario_rules_allow_forbid_way_tool_cube,
	test_scenario_rules_allow_forbid_tool_stacked_rect,
	test_scenario_rules_allow_forbid_tool_stacked_cube,
	test_way_road_build_terraform_forbidden_by_scenario,
	// only the server starts a scripted AI
	test_ai_scripted_fixture_start_dispatched,
	test_ai_scripted_shipped_sqai_smoke,
	test_ai_scripted_sqai_road_all_directions,
	test_ai_scripted_attach_missing_ai_fails,
	test_ai_scripted_attach_empty_name_fails,
	test_ai_scripted_attach_network_policy,
	test_ai_scripted_attach_server_succeeds,
	test_ai_scripted_network_state_restored,
	test_ai_scripted_slot_allocation_skips_occupied,
	// expects the world to stand still between two commands
	test_city_change_size_to_minimum,
	test_factory_build_pp,
	// too slow, or its steps too coarse, without -fast
	test_air_takeoff_sidestep_towards_target,
	test_sign_trafficlight_removal_follows_junction,
	test_slope_set_near_map_border,
	test_terraform_raise_lower_land_below_way,
	test_terraform_beside_road_in_use,
	test_terraform_beside_reserved_track,
	test_transport_buses_pass_on_bends,
	test_vehicle_tile_length_all_hex_directions,
	test_vehicle_tile_length_bends,
]
