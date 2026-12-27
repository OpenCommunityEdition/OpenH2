/* ---------- headers */

#include "stdafx.h"

#include <map>
#include <set>

#include "ai/ai_flocks.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/cl_engine.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "boost/shared_ptr.hpp"
#include "decorators/decorators.h"
#include "math/real_math.h"
#include "objects/object_types.h"
#include "sapien/ai_flight_hint_picker.h"
#include "sapien/ai_hint_line_picker.h"
#include "sapien/ai_hint_parallelogram_picker.h"
#include "sapien/ai_hint_well_picker.h"
#include "sapien/animation_recorder_tool.h"
#include "sapien/area_visual_info.h"
#include "sapien/bit_vector.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/block_field_extractor.h"
#include "sapien/block_node_information_factory.h"
#include "sapien/create_tool_implementation.h"
#include "sapien/decal_picker.h"
#include "sapien/decorator_brush_options.h"
#include "sapien/decorator_decal_field_extractor.h"
#include "sapien/editor.h"
#include "sapien/editor_collision_plane_picker.h"
#include "sapien/editor_collision_planes.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_extractor_base.h"
#include "sapien/fire_point_picker.h"
#include "sapien/firing_position_field_extractor.h"
#include "sapien/game_object_collection_helpers.h"
#include "sapien/generic_node_information_factory.h"
#include "sapien/generic_scenario_object_pickers.h"
#include "sapien/hierarchy_item_container.h"
#include "sapien/light_volume_picker.h"
#include "sapien/new_hierarchy_items.h"
#include "sapien/object_editing_message_board.h"
#include "sapien/object_picker_container_composite.h"
#include "sapien/projection_volume_picker.h"
#include "sapien/scenario_block_field_extractor.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/scenario_object_node_helper.h"
#include "sapien/scenario_object_node_information_factory.h"
#include "sapien/scenario_object_placement_picker.h"
#include "sapien/single_block_element_field_extractor.h"
#include "sapien/spawn_data_picker.h"
#include "sapien/squad_visual_info.h"
#include "sapien/static_block_field_extractor.h"
#include "sapien/static_element_field_extractor.h"
#include "sapien/tag_field_extractor.h"
#include "sapien/trigger_volume_picker.h"
#include "sapien/zone_visual_info.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"

/* The declaration count of these headers gives the order of the /ZI temporaries in get_entire_hierarchy. */
#include "objects/object_scenario_definitions.h"
#include "main/game_preferences.h"
#include "tag_files/windows_file_wrappers.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\new_hierarchy_items.cpp"

/* The names of the nodes are strings of h2alang.dll in 2007. The identifiers are ours, the texts those of 2004. */
enum
{
	_string_node_mission = 0x1286, // Mission
	_string_node_objects = 0x1287, // Objects
	_string_node_devices = 0x1288, // Devices
	_string_node_machines = 0x1289, // Machines
	_string_node_controls = 0x128a, // Controls
	_string_node_light_fixtures = 0x128b, // Light fixtures
	_string_node_device_groups = 0x128c, // Device groups
	_string_node_scenery = 0x128d, // Scenery
	_string_node_crates = 0x128e, // Crates
	_string_node_sound_scenery = 0x128f, // Sound scenery
	_string_node_lighting_data = 0x1290, // Lighting Data
	_string_node_lights = 0x1291, // Lights
	_string_node_game_data = 0x1292, // Game Data
	_string_node_player_starting_points = 0x1293, // Player starting points
	_string_node_spawn_data = 0x1294, // Spawn data
	_string_node_respawn_zones = 0x1295, // Respawn zones
	_string_node_initial_spawn_zones = 0x1296, // Initial spawn zones
	_string_node_trigger_volumes = 0x1297, // Trigger Volumes
	_string_node_netgame_flags = 0x1298, // Netgame flags
	_string_node_netgame_equipment = 0x1299, // Netgame equipment
	_string_node_starting_profiles = 0x129a, // Starting profiles
	_string_node_decals = 0x129b, // Decals
	_string_node_comment_flags = 0x129c, // Comment flags
	_string_node_structure_data = 0x129d, // Structure Data
	_string_node_cluster_palettes = 0x129e, // Cluster palettes
	_string_node_background_sound_palette = 0x129f, // Background sound
	_string_node_sound_environment_palette = 0x12a0, // Sound environment
	_string_node_weather_palette = 0x12a1, // Weather
	_string_node_atmospheric_fog_palette = 0x12a2, // Atmospheric fog
	_string_node_cluster_points = 0x12a3, // Cluster Points
	_string_node_cluster_background_sounds = 0x12a4, // Background sound
	_string_node_cluster_sound_environments = 0x12a5, // Sound environment
	_string_node_cluster_weather = 0x12a6, // Weather
	_string_node_cluster_atmospheric_fog = 0x12a7, // Atmospheric fog
	_string_node_spherical_harmonic_lighting = 0x12a8, // Spherical harmonic lighting
	_string_node_lighting_points = 0x12a9, // Lighting points
	_string_node_decorator_brush = 0x12aa, // Decorator brush
	_string_node_projected_decals = 0x12ab, // Projected decals
	_string_node_pvs_debug = 0x12ac, // PVS debug
	_string_node_collision_planes = 0x12ad, // Collision planes
	_string_node_structure_painter = 0x12ae, // Structure painter
	_string_node_world_ruler = 0x12af, // World ruler
};

/* The node helper of a collection of objects in the blocks of the scenario. */
#define GET_OBJECT_HELPER(collection_helper) get_object_helper_internal(collection_helper, object_collection, object_picker)

/* The tags of the nodes are how the editor finds them, so each may be used once only. */
#define ADD_NODE_TAG(line, tag) \
	if (!node_tag_set.insert(tag).second) \
	{ \
		match_vassert(THIS_FILE, __LINE__Var + line, false, "using duplicate node in hierarchy tags... this will fuck up so much shit"); \
	}

/* ---------- types */

/* For the nodes that have no fields of their own. */
class null_field_extractor_factory : public field_extractor_factory
{
public:
	virtual field_information_extractor *create(field_information_extractor *parent)
	{
		field_information_extractor *extractor = new field_extractor_base(parent);

		if (parent)
		{
			parent->add_child_info(extractor);
		}

		return extractor;
	}
};

/* what the scenario keeps of the clusters of a structure, as structure_bsp_definitions.cpp has it */
struct scenario_cluster_data
{
	tag_reference structure_bsp;
	tag_block background_sounds;
	tag_block sound_environments;
	long structure_bsp_checksum;
	tag_block cluster_centroids;
	tag_block weather_properties;
	tag_block atmospheric_fog_properties;
};

/* the points of a structure that get light probes, as lightmaps.cpp has it */
struct scenario_structure_bsp_lighting
{
	tag_reference structure_bsp;
	tag_block lighting_points;
};

/* ---------- globals */

static std::map<scenario_object_collection_helper *, boost::shared_ptr<scenario_object_node_helper> > object_helper_map;

/* ---------- code */

long get_scenario_tag_index()
{
	return global_scenario_index;
}

long get_structure_bsp_element_index()
{
	return global_structure_bsp_index_get();
}

/* Nobody calls it: the name is a guess. */
long get_structure_bsp_tag_index()
{
	return global_structure_bsp_index_get() != NONE ? global_structure_bsp_tag_index_get() : NONE;
}

void initialize_trigger_volume(long index, void *element)
{
	scenario_trigger_volume *trigger_volume = (scenario_trigger_volume *)element;

	trigger_volume->forward = global_identity4x3->forward;
	trigger_volume->up = global_identity4x3->up;
	trigger_volume->extents.i = 1.0f;
	trigger_volume->extents.j = 1.0f;
	trigger_volume->extents.k = 1.0f;
}

/* Without the nodes of the AI nobody uses it, and nothing is left of it. */
void initialize_cs_point_name(tag_block *block, void *element)
{
}

static scenario_object_node_helper *get_object_helper_internal(boost::shared_ptr<scenario_object_collection_helper> &collection_helper, boost::shared_ptr<scenario_object_collection> &collection, const boost::shared_ptr<scenario_object_picker_container> &picker)
{
	match_line_base(293);
	boost::shared_ptr<scenario_object_node_helper> &helper = object_helper_map[collection_helper.get()];

	if (helper.get() == NULL)
	{
		boost::shared_ptr<scenario_object_node_helper> new_helper(new scenario_object_node_helper(collection_helper, collection, picker));

		helper.swap(new_helper);
	}

	match_assert(THIS_FILE, __LINE__Var + 9, helper.get());

	return helper.get();
}

generic_node_information_factory *get_entire_hierarchy()
{
	match_line_base(312);
	static boost::shared_ptr<create_tool_implementation> create_tool(new create_tool_implementation());
	static boost::shared_ptr<field_extractor_factory> null_extractor(new null_field_extractor_factory());
	static boost::shared_ptr<scenario_object_collection> object_collection(new scenario_object_collection());
	static boost::shared_ptr<scenario_object_picker_container> object_picker(new generic_scenario_object_picker_container(*object_collection, false));
	static boost::shared_ptr<trigger_volume_picker> volume_picker(new trigger_volume_picker(*object_collection));
	static boost::shared_ptr<c_scenario_placement_object_picker> placement_object_picker(new c_scenario_placement_object_picker(*object_collection));
	static boost::shared_ptr<c_scenario_sound_scenery_picker> sound_scenery_picker(new c_scenario_sound_scenery_picker(*object_collection));
	static boost::shared_ptr<c_editor_collision_plane_picker> collision_plane_picker(new c_editor_collision_plane_picker());
	static boost::shared_ptr<c_spawn_area_picker> spawn_area_picker(new c_spawn_area_picker(*object_collection));
	static boost::shared_ptr<light_volume_picker> light_picker(new light_volume_picker(*object_collection));
	static boost::shared_ptr<scenario_decal_picker> decal_picker(new scenario_decal_picker(*object_collection));
	static boost::shared_ptr<c_projection_volume_picker> projection_volume_picker(new c_projection_volume_picker(*object_collection));
	static boost::shared_ptr<c_projection_volume_default_picker> projection_volume_default_picker(new c_projection_volume_default_picker(*object_collection, false));
	static boost::shared_ptr<object_picker_container_composite> projection_volume_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(projection_volume_picker.get()).add_default_picker(projection_volume_default_picker.get())));
	static boost::shared_ptr<object_picker_container_composite> trigger_volume_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(volume_picker.get()).add_default_picker(object_picker.get())));
	static boost::shared_ptr<object_picker_container_composite> object_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(placement_object_picker.get()).add_default_picker(object_picker.get())));
	static boost::shared_ptr<object_picker_container_composite> sound_scenery_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(sound_scenery_picker.get()).add_default_picker(object_picker.get())));
	static boost::shared_ptr<object_picker_container_composite> spawn_area_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(spawn_area_picker.get()).add_default_picker(object_picker.get())));
	static scenario_object_node_helper trigger_volume_node_helper(trigger_volume_helper, object_collection, trigger_volume_composite_picker);
	static scenario_object_node_helper object_node_helper(scenario_object_helper, object_collection, object_composite_picker);
	static scenario_object_node_helper sound_scenery_node_helper(scenario_object_helper, object_collection, sound_scenery_composite_picker);
	static scenario_object_node_helper spawn_zone_node_helper(static_spawn_zone_helper, object_collection, spawn_area_composite_picker);
	static scenario_object_node_helper light_volume_node_helper(light_volume_helper, object_collection, light_picker);
	static scenario_object_node_helper decal_node_helper(scenario_decal_helper, object_collection, decal_picker);
	static scenario_object_node_helper collision_plane_node_helper(editor_collision_plane_helper, object_collection, collision_plane_picker);
	static scenario_object_node_helper projected_decal_node_helper(decorator_projected_decal_helper, object_collection, projection_volume_composite_picker);
	static scenario_object_node_helper lighting_point_node_helper(generic_position_helper, object_collection, object_picker);
	static boost::shared_ptr<zone_visual_info> zone_visual(new zone_visual_info());
	static boost::shared_ptr<area_visual_info> area_visual(new area_visual_info());

	std::set<unsigned long> node_tag_set;

	ADD_NODE_TAG(64, 'miss')
	static generic_node_information_factory mission(
		node_factory_initialization_data().set_parent(NULL).set_view_types(5).set_extractor(new tag_field_extractor_factory(get_scenario_tag_index, SCENARIO_GROUP_TAG)).set_user_interface(NULL),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_mission)).set_visual_type(0).set_edit_flags(0).set_node_tag('miss'));

	ADD_NODE_TAG(67, 'obj ')
	static generic_node_information_factory objects(
		node_factory_initialization_data().set_parent(mission).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_objects)).set_visual_type(0).set_edit_flags(0).set_node_tag('obj '));

	ADD_NODE_TAG(68, 'devi')
	static generic_node_information_factory devices(
		node_factory_initialization_data().set_parent(objects).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_devices)).set_visual_type(0).set_edit_flags(0).set_node_tag('devi'));

	ADD_NODE_TAG(69, 'mach')
	static scenario_object_node_information_factory machines(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, machines), _object_type_machine, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_machines)).set_visual_type(0).set_node_tag('mach'));

	ADD_NODE_TAG(70, 'ctrl')
	static scenario_object_node_information_factory controls(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, controls), _object_type_control, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_controls)).set_visual_type(0).set_node_tag('ctrl'));

	ADD_NODE_TAG(71, 'lifx')
	static scenario_object_node_information_factory light_fixtures(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, light_fixtures), _object_type_light_fixture, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_light_fixtures)).set_visual_type(0).set_node_tag('lifx'));

	ADD_NODE_TAG(72, 'devg')
	static block_node_information_factory device_groups(
		new block_field_extractor_factory(3, offsetof(scenario, device_groups), NULL, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_device_groups)).set_visual_type(0).set_edit_flags(0).set_node_tag('devg'));

	ADD_NODE_TAG(73, 'scen')
	static scenario_object_node_information_factory scenery(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, scenery), _object_type_scenery, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_scenery)).set_visual_type(0).set_node_tag('scen'));

	ADD_NODE_TAG(74, 'blok')
	static scenario_object_node_information_factory crates(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, crates), _object_type_crate, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_crates)).set_visual_type(0).set_node_tag('blok'));

	ADD_NODE_TAG(75, 'sscn')
	static scenario_object_node_information_factory sound_scenery(
		&sound_scenery_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, sound_scenery), _object_type_sound_scenery, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_sound_scenery)).set_visual_type(0).set_node_tag('sscn'));

	ADD_NODE_TAG(78, 'ldat')
	static generic_node_information_factory lighting_data(
		node_factory_initialization_data().set_parent(mission).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_lighting_data)).set_visual_type(0).set_edit_flags(0).set_node_tag('ldat'));

	ADD_NODE_TAG(79, 'livl')
	static scenario_object_node_information_factory lights(
		&light_volume_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, lights), NONE, 'ligh', NULL),
		node_factory_initialization_data().set_parent(lighting_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_lights)).set_visual_type(0).set_node_tag('livl'));

	ADD_NODE_TAG(82, 'gdat')
	static generic_node_information_factory game_data(
		node_factory_initialization_data().set_parent(mission).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_game_data)).set_visual_type(0).set_edit_flags(0).set_node_tag('gdat'));

	ADD_NODE_TAG(83, 'pstp')
	static scenario_object_node_information_factory player_starting_points(
		GET_OBJECT_HELPER(starting_position_helper),
		new block_field_extractor_factory(14, offsetof(scenario, players), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_player_starting_points)).set_visual_type(0).set_node_tag('pstp'));

	ADD_NODE_TAG(84, 'spdt')
	static generic_node_information_factory spawn_data(
		node_factory_initialization_data().set_parent(game_data).set_view_types(5).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(scenario, spawn_data), NULL)).set_user_interface(NULL),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_spawn_data)).set_visual_type(0).set_edit_flags(0).set_node_tag('spdt'));

	ADD_NODE_TAG(85, 'ispz')
	static scenario_object_node_information_factory respawn_zones(
		&spawn_zone_node_helper,
		new block_field_extractor_factory(14, offsetof(s_scenario_spawn_data, scenario_respawn_zones), NULL, NULL),
		node_factory_initialization_data().set_parent(spawn_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_respawn_zones)).set_visual_type(0).set_node_tag('ispz'));

	ADD_NODE_TAG(86, 'rspz')
	static scenario_object_node_information_factory initial_spawn_zones(
		&spawn_zone_node_helper,
		new block_field_extractor_factory(14, offsetof(s_scenario_spawn_data, scenario_initial_spawn_zones), NULL, NULL),
		node_factory_initialization_data().set_parent(spawn_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_initial_spawn_zones)).set_visual_type(0).set_node_tag('rspz'));

	ADD_NODE_TAG(87, 'trvl')
	static scenario_object_node_information_factory trigger_volumes(
		&trigger_volume_node_helper,
		new block_field_extractor_factory(6, offsetof(scenario, trigger_volumes), initialize_trigger_volume, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_trigger_volumes)).set_visual_type(0).set_node_tag('trvl'));

	ADD_NODE_TAG(88, 'ntfl')
	static scenario_object_node_information_factory netgame_flags(
		GET_OBJECT_HELPER(netgame_flag_helper),
		new block_field_extractor_factory(14, offsetof(scenario, netgame_flags), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_netgame_flags)).set_visual_type(0).set_node_tag('ntfl'));

	ADD_NODE_TAG(89, 'nteq')
	static scenario_object_node_information_factory netgame_equipment(
		GET_OBJECT_HELPER(netgame_equipment_helper),
		new block_field_extractor_factory(14, offsetof(scenario, netgame_equipment), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_netgame_equipment)).set_visual_type(0).set_node_tag('nteq'));

	ADD_NODE_TAG(90, 'stpr')
	static block_node_information_factory starting_profiles(
		new block_field_extractor_factory(3, offsetof(scenario, starting_profiles), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_starting_profiles)).set_visual_type(0).set_edit_flags(0).set_node_tag('stpr'));

	ADD_NODE_TAG(91, 'decl')
	static scenario_object_node_information_factory decals(
		&decal_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, decals), NONE, 'deca', NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_decals)).set_visual_type(0).set_node_tag('decl'));

	ADD_NODE_TAG(92, '/**/')
	static scenario_object_node_information_factory comment_flags(
		GET_OBJECT_HELPER(editor_comment_helper),
		new block_field_extractor_factory(14, offsetof(scenario, comments), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_comment_flags)).set_visual_type(0).set_node_tag('/**/'));

	/* without a view there is no structure to work on */
	if (!editor_globals.no_render)
	{
		ADD_NODE_TAG(97, 'stru')
		static generic_node_information_factory structure_data(
			node_factory_initialization_data().set_parent(mission).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_structure_data)).set_visual_type(0).set_edit_flags(0).set_node_tag('stru'));

		ADD_NODE_TAG(98, 'clpl')
		static generic_node_information_factory cluster_palettes(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_cluster_palettes)).set_visual_type(0).set_edit_flags(0).set_node_tag('clpl'));

		ADD_NODE_TAG(99, 'bksp')
		static block_node_information_factory background_sound_palette(
			new block_field_extractor_factory(3, offsetof(scenario, background_sound_palette), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_background_sound_palette)).set_visual_type(0).set_edit_flags(0).set_node_tag('bksp'));

		ADD_NODE_TAG(100, 'snep')
		static block_node_information_factory sound_environment_palette(
			new block_field_extractor_factory(3, offsetof(scenario, sound_environment_palette), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_sound_environment_palette)).set_visual_type(0).set_edit_flags(0).set_node_tag('snep'));

		ADD_NODE_TAG(101, 'wtrp')
		static block_node_information_factory weather_palette(
			new block_field_extractor_factory(3, offsetof(scenario, weather_palette), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_weather_palette)).set_visual_type(0).set_edit_flags(0).set_node_tag('wtrp'));

		ADD_NODE_TAG(102, 'fogp')
		static block_node_information_factory atmospheric_fog_palette(
			new block_field_extractor_factory(3, offsetof(scenario, atmospheric_fog_palette), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_atmospheric_fog_palette)).set_visual_type(0).set_edit_flags(1).set_node_tag('fogp'));

		ADD_NODE_TAG(103, 'clpt')
		static generic_node_information_factory cluster_points(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(6).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(scenario, cluster_data), get_structure_bsp_element_index)).set_user_interface(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_cluster_points)).set_visual_type(0).set_edit_flags(0).set_node_tag('clpt'));

		ADD_NODE_TAG(104, 'bkst')
		static block_node_information_factory cluster_background_sounds(
			new block_field_extractor_factory(0, offsetof(scenario_cluster_data, background_sounds), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_points).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_cluster_background_sounds)).set_visual_type(0).set_edit_flags(0).set_node_tag('bkst'));

		ADD_NODE_TAG(105, 'snpt')
		static block_node_information_factory cluster_sound_environments(
			new block_field_extractor_factory(0, offsetof(scenario_cluster_data, sound_environments), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_points).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_cluster_sound_environments)).set_visual_type(0).set_edit_flags(0).set_node_tag('snpt'));

		ADD_NODE_TAG(106, 'wtpt')
		static block_node_information_factory cluster_weather(
			new block_field_extractor_factory(0, offsetof(scenario_cluster_data, weather_properties), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_points).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_cluster_weather)).set_visual_type(0).set_edit_flags(0).set_node_tag('wtpt'));

		ADD_NODE_TAG(107, 'fgpt')
		static block_node_information_factory cluster_atmospheric_fog(
			new block_field_extractor_factory(0, offsetof(scenario_cluster_data, atmospheric_fog_properties), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_points).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_cluster_atmospheric_fog)).set_visual_type(0).set_edit_flags(0).set_node_tag('fgpt'));

		ADD_NODE_TAG(108, 'shl!')
		static generic_node_information_factory spherical_harmonic_lighting(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(6).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(scenario, structure_bsp_lighting), get_structure_bsp_element_index)).set_user_interface(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_spherical_harmonic_lighting)).set_visual_type(0).set_edit_flags(0).set_node_tag('shl!'));

		ADD_NODE_TAG(109, 'slpt')
		static scenario_object_node_information_factory lighting_points(
			&lighting_point_node_helper,
			new block_field_extractor_factory(14, offsetof(scenario_structure_bsp_lighting, lighting_points), NULL, NULL),
			node_factory_initialization_data().set_parent(spherical_harmonic_lighting).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_lighting_points)).set_visual_type(0).set_node_tag('slpt'));

		ADD_NODE_TAG(110, 'deco')
		static generic_node_information_factory decorator_brush(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(new c_static_element_field_extractor_factory(&g_decorator_paint_options, g_decorator_paint_options_fields, decorator_paint_option_can_be_displayed)).set_user_interface(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_decorator_brush)).set_visual_type(0).set_edit_flags(0).set_node_tag('deco'));

		ADD_NODE_TAG(111, 'dcpx')
		static generic_node_information_factory decorator_placement(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(1).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(scenario, decorators), NULL)).set_user_interface(NULL),
			node_information_constant_data().set_node_name("").set_visual_type(NONE).set_edit_flags(0).set_node_tag('dcpx'));

		ADD_NODE_TAG(112, 'prdc')
		static scenario_object_node_information_factory projected_decals(
			&projected_decal_node_helper,
			new c_decorator_decal_field_extractor_factory(6, c_decorator_placement_definition::get_decal_block_offset(), NULL, NULL),
			node_factory_initialization_data().set_parent(decorator_placement).set_view_types(0xE4).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_projected_decals)).set_visual_type(0).set_node_tag('prdc'));

		ADD_NODE_TAG(113, 'pvs!')
		static generic_node_information_factory pvs_debug(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_pvs_debug)).set_visual_type(0).set_edit_flags(0).set_node_tag('pvs!'));

		ADD_NODE_TAG(114, 'colp')
		static scenario_object_node_information_factory collision_planes(
			&collision_plane_node_helper,
			new static_block_field_extractor_factory(14, &editor_collision_planes),
			node_factory_initialization_data().set_parent(structure_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_collision_planes)).set_visual_type(0).set_node_tag('colp'));

		ADD_NODE_TAG(115, 'hehe')
		static generic_node_information_factory structure_painter(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_structure_painter)).set_visual_type(0).set_edit_flags(0).set_node_tag('hehe'));

		ADD_NODE_TAG(116, 'rul!')
		static generic_node_information_factory world_ruler(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name(MAKEINTRESOURCEA(_string_node_world_ruler)).set_visual_type(0).set_edit_flags(0).set_node_tag('rul!'));
	}

	return &mission;
}

new_hierarchy_item *create_hierarchy(WTL::CTreeViewCtrlEx &tree_view)
{
	hierarchy_item_container *hierarchy;

	initialize_field_editing_blackboard();
	initialize_object_editing_blackboard();

	hierarchy = new hierarchy_item_container(WTL::CTreeItem(TVI_ROOT, &tree_view), NULL, NULL, get_entire_hierarchy(), 0x17F, true, TVI_LAST);
	global_hierarchy_facade_interface->set_root_node_information(hierarchy->node_info.get());

	return hierarchy;
}

void destroy_hierarchy(new_hierarchy_item *hierarchy)
{
	delete hierarchy;
}
