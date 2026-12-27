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

/* ---------- constants */

#define THIS_FILE ".\\new_hierarchy_items.cpp"

enum
{
	/* in an argument list the compiler takes the name of the member for the structure of the same name */
	k_script_data_block_offset = offsetof(scenario, cs_script_data)
};

/* The node helper of a collection of objects in the blocks of the scenario. */
#define GET_OBJECT_HELPER(collection_helper) get_object_helper_internal(collection_helper, object_collection, object_picker)

/* The tags of the nodes are how the editor finds them, so each may be used once only. */
#define ADD_NODE_TAG(line, tag) match_vassert(THIS_FILE, line, node_tags.insert(tag).second, "using duplicate node in hierarchy tags... this will fuck up so much shit")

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

void initialize_trigger_volume(long index, void *element)
{
	scenario_trigger_volume *trigger_volume = (scenario_trigger_volume *)element;

	trigger_volume->forward = global_identity4x3->forward;
	trigger_volume->up = global_identity4x3->up;
	trigger_volume->extents.i = 1.0f;
	trigger_volume->extents.j = 1.0f;
	trigger_volume->extents.k = 1.0f;
}

/* Names a new point after the first number that no other point of the set has. */
void initialize_cs_point_name(tag_block *block, void *element)
{
	if (block && block->count)
	{
		byte *last_element = (byte *)tag_block_get_element(block, block->count - 1);

		if ((byte *)block->address <= (byte *)element && (byte *)element <= last_element)
		{
			cs_point *point = (cs_point *)element;
			long point_index = ((unsigned long)element - (unsigned long)block->address) / sizeof(cs_point);
			bit_vector used_numbers;

			used_numbers.resize(block->count);

			for (long index = 0; index < block->count; index++)
			{
				if (index != point_index)
				{
					cs_point *other_point = TAG_BLOCK_GET_ELEMENT(block, index, cs_point);
					long number;

					if (sscanf(other_point->name, "p%d", &number))
					{
						if (PIN(number, 0, block->count - 1) == number)
						{
							used_numbers.set_flag(number, true);
						}
					}
				}
			}

			used_numbers.toggle_range(0, block->count - 1);

			csnzprintf(point->name, sizeof(point->name), "p%d", used_numbers.first_set_flag());
		}
	}
}

static scenario_object_node_helper *get_object_helper_internal(boost::shared_ptr<scenario_object_collection_helper> &collection_helper, boost::shared_ptr<scenario_object_collection> &collection, const boost::shared_ptr<scenario_object_picker_container> &picker)
{
	boost::shared_ptr<scenario_object_node_helper> &helper = object_helper_map[collection_helper.get()];

	if (helper.get() == NULL)
	{
		boost::shared_ptr<scenario_object_node_helper> new_helper(new scenario_object_node_helper(collection_helper, collection, picker));

		helper.swap(new_helper);
	}

	return helper.get();
}

generic_node_information_factory *get_entire_hierarchy()
{
	static boost::shared_ptr<create_tool_implementation> create_tool(new create_tool_implementation());
	static boost::shared_ptr<field_extractor_factory> null_extractor(new null_field_extractor_factory());
	static boost::shared_ptr<scenario_object_collection> object_collection(new scenario_object_collection());
	static boost::shared_ptr<scenario_object_picker_container> object_picker(new generic_scenario_object_picker_container(*object_collection, false));
	static boost::shared_ptr<trigger_volume_picker> volume_picker(new trigger_volume_picker(*object_collection));
	static boost::shared_ptr<c_scenario_placement_object_picker> placement_object_picker(new c_scenario_placement_object_picker(*object_collection));
	static boost::shared_ptr<c_scenario_sound_scenery_picker> sound_scenery_picker(new c_scenario_sound_scenery_picker(*object_collection));
	static boost::shared_ptr<fire_point_picker> firing_position_picker(new fire_point_picker(*object_collection));
	static boost::shared_ptr<c_editor_collision_plane_picker> collision_plane_picker(new c_editor_collision_plane_picker());
	static boost::shared_ptr<c_spawn_area_picker> spawn_area_picker(new c_spawn_area_picker(*object_collection));
	static boost::shared_ptr<light_volume_picker> light_picker(new light_volume_picker(*object_collection));
	static boost::shared_ptr<scenario_decal_picker> decal_picker(new scenario_decal_picker(*object_collection));
	static boost::shared_ptr<c_ai_hint_quad_picker> jump_hint_picker(new c_ai_hint_quad_picker(*object_collection));
	static boost::shared_ptr<c_ai_hint_line_picker> climb_hint_picker(new c_ai_hint_line_picker(*object_collection));
	static boost::shared_ptr<c_ai_hint_well_picker> well_hint_picker(new c_ai_hint_well_picker(*object_collection));
	static boost::shared_ptr<c_ai_flight_hint_picker> flight_hint_picker(new c_ai_flight_hint_picker(*object_collection));
	static boost::shared_ptr<c_projection_volume_picker> projection_volume_picker(new c_projection_volume_picker(*object_collection));
	static boost::shared_ptr<c_projection_volume_default_picker> projection_volume_default_picker(new c_projection_volume_default_picker(*object_collection, false));
	static boost::shared_ptr<object_picker_container_composite> projection_volume_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(projection_volume_picker.get()).add_default_picker(projection_volume_default_picker.get())));
	static boost::shared_ptr<object_picker_container_composite> trigger_volume_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(volume_picker.get()).add_default_picker(object_picker.get())));
	static boost::shared_ptr<object_picker_container_composite> object_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(placement_object_picker.get()).add_default_picker(object_picker.get())));
	static boost::shared_ptr<object_picker_container_composite> sound_scenery_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(sound_scenery_picker.get()).add_default_picker(object_picker.get())));
	static boost::shared_ptr<object_picker_container_composite> spawn_area_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(spawn_area_picker.get()).add_default_picker(object_picker.get())));
	static scenario_object_node_helper trigger_volume_node_helper(trigger_volume_helper, object_collection, trigger_volume_composite_picker);
	static scenario_object_node_helper object_node_helper(scenario_object_helper, object_collection, object_composite_picker);
	static scenario_object_node_helper biped_node_helper(scenario_biped_helper, object_collection, object_composite_picker);
	static scenario_object_node_helper sound_scenery_node_helper(scenario_object_helper, object_collection, sound_scenery_composite_picker);
	static scenario_object_node_helper spawn_zone_node_helper(static_spawn_zone_helper, object_collection, spawn_area_composite_picker);
	static scenario_object_node_helper firing_position_node_helper(firing_position_helper, object_collection, firing_position_picker);
	static scenario_object_node_helper light_volume_node_helper(light_volume_helper, object_collection, light_picker);
	static scenario_object_node_helper decal_node_helper(scenario_decal_helper, object_collection, decal_picker);
	static scenario_object_node_helper jump_hint_node_helper(ai_hint_parallelogram_helper, object_collection, jump_hint_picker);
	static scenario_object_node_helper climb_hint_node_helper(ai_hint_line_segment_helper, object_collection, climb_hint_picker);
	static scenario_object_node_helper well_hint_node_helper(ai_hint_well_helper, object_collection, well_hint_picker);
	static scenario_object_node_helper flight_hint_node_helper(ai_hint_flight_helper, object_collection, flight_hint_picker);
	static scenario_object_node_helper collision_plane_node_helper(editor_collision_plane_helper, object_collection, collision_plane_picker);
	static scenario_object_node_helper projected_decal_node_helper(decorator_projected_decal_helper, object_collection, projection_volume_composite_picker);
	static scenario_object_node_helper lighting_point_node_helper(generic_position_helper, object_collection, object_picker);
	static scenario_object_node_helper flock_source_node_helper(flock_source_helper, object_collection, object_picker);
	static scenario_object_node_helper flock_sink_node_helper(flock_sink_helper, object_collection, object_picker);
	static boost::shared_ptr<animation_recorder_tool> animation_recorder(new animation_recorder_tool());
	static boost::shared_ptr<zone_visual_info> zone_visual(new zone_visual_info());
	static boost::shared_ptr<area_visual_info> area_visual(new area_visual_info());
	static boost::shared_ptr<squad_visual_info> squad_visual(new squad_visual_info());

	std::set<unsigned long> node_tags;

	ADD_NODE_TAG(436, 'miss');
	static generic_node_information_factory mission(
		node_factory_initialization_data().set_parent(NULL).set_view_types(5).set_extractor(new tag_field_extractor_factory(get_scenario_tag_index, SCENARIO_GROUP_TAG)).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Mission").set_visual_type(0).set_edit_flags(0).set_node_tag('miss'));

	ADD_NODE_TAG(442, 'obj ');
	static generic_node_information_factory objects(
		node_factory_initialization_data().set_parent(mission).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Objects").set_visual_type(0).set_edit_flags(0).set_node_tag('obj '));

	ADD_NODE_TAG(443, 'devi');
	static generic_node_information_factory devices(
		node_factory_initialization_data().set_parent(objects).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Devices").set_visual_type(0).set_edit_flags(0).set_node_tag('devi'));

	ADD_NODE_TAG(444, 'mach');
	static scenario_object_node_information_factory machines(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, machines), _object_type_machine, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Machines").set_visual_type(0).set_node_tag('mach'));

	ADD_NODE_TAG(445, 'ctrl');
	static scenario_object_node_information_factory controls(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, controls), _object_type_control, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Controls").set_visual_type(0).set_node_tag('ctrl'));

	ADD_NODE_TAG(446, 'lifx');
	static scenario_object_node_information_factory light_fixtures(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, light_fixtures), _object_type_light_fixture, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Light fixtures").set_visual_type(0).set_node_tag('lifx'));

	ADD_NODE_TAG(447, 'devg');
	static block_node_information_factory device_groups(
		new block_field_extractor_factory(3, offsetof(scenario, device_groups), NULL, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Device groups").set_visual_type(0).set_edit_flags(0).set_node_tag('devg'));

	ADD_NODE_TAG(449, 'item');
	static generic_node_information_factory items(
		node_factory_initialization_data().set_parent(objects).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Items").set_visual_type(0).set_edit_flags(0).set_node_tag('item'));

	ADD_NODE_TAG(450, 'equi');
	static scenario_object_node_information_factory equipment(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, equipment), _object_type_equipment, NULL),
		node_factory_initialization_data().set_parent(items).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Equipment").set_visual_type(0).set_node_tag('equi'));

	ADD_NODE_TAG(451, 'weap');
	static scenario_object_node_information_factory weapons(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, weapons), _object_type_weapon, NULL),
		node_factory_initialization_data().set_parent(items).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Weapons").set_visual_type(0).set_node_tag('weap'));

	ADD_NODE_TAG(453, 'unit');
	static generic_node_information_factory units(
		node_factory_initialization_data().set_parent(objects).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Units").set_visual_type(0).set_edit_flags(0).set_node_tag('unit'));

	ADD_NODE_TAG(454, 'bipd');
	static scenario_object_node_information_factory bipeds(
		&biped_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, bipeds), _object_type_biped, NULL),
		node_factory_initialization_data().set_parent(units).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Bipeds").set_visual_type(0).set_node_tag('bipd'));

	ADD_NODE_TAG(455, 'vehi');
	static scenario_object_node_information_factory vehicles(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, vehicles), _object_type_vehicle, NULL),
		node_factory_initialization_data().set_parent(units).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Vehicles").set_visual_type(0).set_node_tag('vehi'));

	ADD_NODE_TAG(457, 'scen');
	static scenario_object_node_information_factory scenery(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, scenery), _object_type_scenery, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Scenery").set_visual_type(0).set_node_tag('scen'));

	ADD_NODE_TAG(458, 'blok');
	static scenario_object_node_information_factory crates(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, crates), _object_type_crate, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Crates").set_visual_type(0).set_node_tag('blok'));

	ADD_NODE_TAG(459, 'crea');
	static scenario_object_node_information_factory creatures(
		&object_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, creatures), _object_type_creature, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Creatures").set_visual_type(0).set_node_tag('crea'));

	ADD_NODE_TAG(460, 'sscn');
	static scenario_object_node_information_factory sound_scenery(
		&sound_scenery_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, sound_scenery), _object_type_sound_scenery, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Sound scenery").set_visual_type(0).set_node_tag('sscn'));

	ADD_NODE_TAG(462, 'ldat');
	static generic_node_information_factory lighting_data(
		node_factory_initialization_data().set_parent(mission).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Lighting Data").set_visual_type(0).set_edit_flags(0).set_node_tag('ldat'));

	ADD_NODE_TAG(463, 'livl');
	static scenario_object_node_information_factory lights(
		&light_volume_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, lights), NONE, 'ligh', NULL),
		node_factory_initialization_data().set_parent(lighting_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Lights").set_visual_type(0).set_node_tag('livl'));

	ADD_NODE_TAG(465, 'aifl');
	static generic_node_information_factory ai(
		node_factory_initialization_data().set_parent(mission).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("AI").set_visual_type(0).set_edit_flags(0).set_node_tag('aifl'));

	ADD_NODE_TAG(466, 'sqgp');
	static block_node_information_factory squad_groups(
		new block_field_extractor_factory(3, offsetof(scenario, ai_squad_groups), NULL, NULL),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Squad groups").set_visual_type(0).set_edit_flags(0).set_node_tag('sqgp'));

	ADD_NODE_TAG(468, 'sqad');
	static block_node_information_factory squads(
		new block_field_extractor_factory(3, offsetof(scenario, ai_squads), NULL, NULL),
		node_information_constant_data().set_node_name("Squads").set_visual_type(0).set_node_tag('sqad'),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xFD).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(squad_visual),
		node_information_constant_data().set_node_name(NULL).set_visual_type(1).set_node_tag('sqad'));

	ADD_NODE_TAG(469, 'aspt');
	static scenario_object_node_information_factory starting_points(
		GET_OBJECT_HELPER(actor_starting_location_helper),
		new block_field_extractor_factory(14, offsetof(squad_definition, starting_locations), NULL, NULL),
		node_factory_initialization_data().set_parent(squads).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Starting points").set_visual_type(0).set_node_tag('aspt'));

	ADD_NODE_TAG(471, 'zone');
	static block_node_information_factory zones(
		new block_field_extractor_factory(3, offsetof(scenario, ai_zones), NULL, NULL),
		node_information_constant_data().set_node_name("Zones").set_visual_type(0).set_node_tag('zone'),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xFD).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(zone_visual),
		node_information_constant_data().set_node_name(NULL).set_visual_type(1).set_node_tag('zone'));

	ADD_NODE_TAG(472, 'frpt');
	static scenario_object_node_information_factory firing_positions(
		&firing_position_node_helper,
		new c_firing_position_field_extractor_factory(14, offsetof(zone_definition, firing_points), NULL, NULL),
		node_factory_initialization_data().set_parent(zones).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Firing positions").set_visual_type(0).set_node_tag('frpt'));

	ADD_NODE_TAG(473, 'area');
	static block_node_information_factory areas(
		new block_field_extractor_factory(3, offsetof(zone_definition, areas), NULL, NULL),
		node_factory_initialization_data().set_parent(zones).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(area_visual),
		node_information_constant_data().set_node_name("Areas").set_visual_type(0).set_edit_flags(0).set_node_tag('area'));

	ADD_NODE_TAG(475, 'ordr');
	static block_node_information_factory orders(
		new block_field_extractor_factory(27, offsetof(scenario, ai_orders), NULL, NULL),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Orders").set_visual_type(0).set_edit_flags(1).set_node_tag('ordr'));

	ADD_NODE_TAG(477, 'aitr');
	static block_node_information_factory triggers(
		new block_field_extractor_factory(3, offsetof(scenario, ai_triggers), NULL, NULL),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Triggers").set_visual_type(0).set_edit_flags(1).set_node_tag('aitr'));

	ADD_NODE_TAG(479, 'cssc');
	static generic_node_information_factory script_data(
		node_factory_initialization_data().set_parent(ai).set_view_types(5).set_extractor(new c_single_block_element_field_extractor_factory(k_script_data_block_offset, NULL)).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Script data").set_visual_type(0).set_edit_flags(0).set_node_tag('cssc'));

	ADD_NODE_TAG(480, 'csps');
	static block_node_information_factory point_sets(
		new block_field_extractor_factory(3, offsetof(cs_script_data, point_sets), NULL, NULL),
		node_information_constant_data().set_node_name("Point sets").set_visual_type(0).set_node_tag('csps'),
		node_factory_initialization_data().set_parent(script_data).set_view_types(0xFD).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name(NULL).set_visual_type(1).set_node_tag('csps'));

	ADD_NODE_TAG(481, 'cspt');
	static scenario_object_node_information_factory points(
		GET_OBJECT_HELPER(cs_point_helper),
		new block_field_extractor_factory(6, offsetof(cs_point_set, point_data), NULL, initialize_cs_point_name),
		node_factory_initialization_data().set_parent(point_sets).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Points").set_visual_type(0).set_node_tag('cspt'));

	ADD_NODE_TAG(483, 'mscn');
	static block_node_information_factory scenes(
		new block_field_extractor_factory(27, offsetof(scenario, ai_mission_dialogue_scenes), NULL, NULL),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Scenes").set_visual_type(0).set_edit_flags(1).set_node_tag('mscn'));

	ADD_NODE_TAG(490, 'airf');
	static generic_node_information_factory ai_references(
		node_factory_initialization_data().set_parent(ai).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("References").set_visual_type(0).set_edit_flags(0).set_node_tag('airf'));

	ADD_NODE_TAG(491, 'aian');
	static block_node_information_factory ai_animations(
		new block_field_extractor_factory(3, offsetof(scenario, ai_animation_references), NULL, NULL),
		node_factory_initialization_data().set_parent(ai_references).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Animations").set_visual_type(0).set_edit_flags(0).set_node_tag('aian'));

	ADD_NODE_TAG(492, 'aisc');
	static block_node_information_factory ai_scripts(
		new block_field_extractor_factory(3, offsetof(scenario, ai_script_references), NULL, NULL),
		node_factory_initialization_data().set_parent(ai_references).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Scripts").set_visual_type(0).set_edit_flags(0).set_node_tag('aisc'));

	ADD_NODE_TAG(493, 'airc');
	static block_node_information_factory ai_recordings(
		new block_field_extractor_factory(3, offsetof(scenario, ai_recording_references), NULL, NULL),
		node_factory_initialization_data().set_parent(ai_references).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Recordings").set_visual_type(0).set_edit_flags(0).set_node_tag('airc'));

	ADD_NODE_TAG(501, 'aipt');
	static generic_node_information_factory pathfinding(
		node_factory_initialization_data().set_parent(ai).set_view_types(6).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(scenario, ai_pathfinding_data), get_structure_bsp_element_index)).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Pathfinding data").set_visual_type(0).set_edit_flags(0).set_node_tag('aipt'));

	ADD_NODE_TAG(502, 'ptht');
	static generic_node_information_factory hints(
		node_factory_initialization_data().set_parent(pathfinding).set_view_types(5).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(pathfinding_data, user_hints), NULL)).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Hints").set_visual_type(0).set_edit_flags(0).set_node_tag('ptht'));

	ADD_NODE_TAG(503, 'well');
	static scenario_object_node_information_factory well_hints(
		&well_hint_node_helper,
		new block_field_extractor_factory(14, offsetof(user_hint_data, well_hints), NULL, NULL),
		node_factory_initialization_data().set_parent(hints).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Well hints").set_visual_type(0).set_node_tag('well'));

	ADD_NODE_TAG(504, 'jmht');
	static scenario_object_node_information_factory jump_hints(
		&jump_hint_node_helper,
		new block_field_extractor_factory(14, offsetof(user_hint_data, jump_hints), NULL, NULL),
		node_factory_initialization_data().set_parent(hints).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Jump hints").set_visual_type(0).set_node_tag('jmht'));

	ADD_NODE_TAG(505, 'clht');
	static scenario_object_node_information_factory climb_hints(
		&climb_hint_node_helper,
		new block_field_extractor_factory(14, offsetof(user_hint_data, climb_hints), NULL, NULL),
		node_factory_initialization_data().set_parent(hints).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Climb hints").set_visual_type(0).set_node_tag('clht'));

	ADD_NODE_TAG(506, 'fly!');
	static scenario_object_node_information_factory flight_hints(
		&flight_hint_node_helper,
		new block_field_extractor_factory(14, offsetof(user_hint_data, flight_hints), NULL, NULL),
		node_factory_initialization_data().set_parent(hints).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Flight hints").set_visual_type(0).set_node_tag('fly!'));

	ADD_NODE_TAG(508, 'flok');
	static block_node_information_factory flocks(
		new block_field_extractor_factory(3, offsetof(scenario, ai_flocks), NULL, NULL),
		node_information_constant_data().set_node_name("Flocks").set_visual_type(0).set_node_tag('flok'),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xFD).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name(NULL).set_visual_type(1).set_node_tag('flok'));

	ADD_NODE_TAG(509, 'flsr');
	static scenario_object_node_information_factory flock_sources(
		&flock_source_node_helper,
		new block_field_extractor_factory(14, offsetof(flock_definition, sources), NULL, NULL),
		node_factory_initialization_data().set_parent(flocks).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Sources").set_visual_type(0).set_node_tag('flsr'));

	ADD_NODE_TAG(510, 'flsn');
	static scenario_object_node_information_factory flock_sinks(
		&flock_sink_node_helper,
		new block_field_extractor_factory(14, offsetof(flock_definition, sinks), NULL, NULL),
		node_factory_initialization_data().set_parent(flocks).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Sinks").set_visual_type(0).set_node_tag('flsn'));

	ADD_NODE_TAG(512, 'gdat');
	static generic_node_information_factory game_data(
		node_factory_initialization_data().set_parent(mission).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Game Data").set_visual_type(0).set_edit_flags(0).set_node_tag('gdat'));

	ADD_NODE_TAG(513, 'pstp');
	static scenario_object_node_information_factory player_starting_points(
		GET_OBJECT_HELPER(starting_position_helper),
		new block_field_extractor_factory(14, offsetof(scenario, players), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Player starting points").set_visual_type(0).set_node_tag('pstp'));

	ADD_NODE_TAG(514, 'spdt');
	static generic_node_information_factory spawn_data(
		node_factory_initialization_data().set_parent(game_data).set_view_types(5).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(scenario, spawn_data), NULL)).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Spawn data").set_visual_type(0).set_edit_flags(0).set_node_tag('spdt'));

	ADD_NODE_TAG(515, 'ispz');
	static scenario_object_node_information_factory respawn_zones(
		&spawn_zone_node_helper,
		new block_field_extractor_factory(14, offsetof(s_scenario_spawn_data, scenario_respawn_zones), NULL, NULL),
		node_factory_initialization_data().set_parent(spawn_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Respawn zones").set_visual_type(0).set_node_tag('ispz'));

	ADD_NODE_TAG(516, 'rspz');
	static scenario_object_node_information_factory initial_spawn_zones(
		&spawn_zone_node_helper,
		new block_field_extractor_factory(14, offsetof(s_scenario_spawn_data, scenario_initial_spawn_zones), NULL, NULL),
		node_factory_initialization_data().set_parent(spawn_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Initial spawn zones").set_visual_type(0).set_node_tag('rspz'));

	ADD_NODE_TAG(517, 'trvl');
	static scenario_object_node_information_factory trigger_volumes(
		&trigger_volume_node_helper,
		new block_field_extractor_factory(6, offsetof(scenario, trigger_volumes), initialize_trigger_volume, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Trigger Volumes").set_visual_type(0).set_node_tag('trvl'));

	ADD_NODE_TAG(518, 'recd');
	static block_node_information_factory recordings(
		new block_field_extractor_factory(2, offsetof(scenario, recorded_animations), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(animation_recorder).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Recordings").set_visual_type(0).set_edit_flags(0).set_node_tag('recd'));

	ADD_NODE_TAG(519, 'cflg');
	static scenario_object_node_information_factory flags(
		GET_OBJECT_HELPER(cutscene_flag_helper),
		new block_field_extractor_factory(14, offsetof(scenario, cutscene_flags), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Flags").set_visual_type(0).set_node_tag('cflg'));

	ADD_NODE_TAG(520, 'cmpt');
	static block_node_information_factory camera_points(
		new block_field_extractor_factory(3, offsetof(scenario, cutscene_camera_points), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Camera points").set_visual_type(0).set_edit_flags(0).set_node_tag('cmpt'));

	ADD_NODE_TAG(521, 'chap');
	static block_node_information_factory chapter_titles(
		new block_field_extractor_factory(3, offsetof(scenario, cutscene_chapter_titles), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Chapter titles").set_visual_type(0).set_edit_flags(0).set_node_tag('chap'));

	ADD_NODE_TAG(522, 'ntfl');
	static scenario_object_node_information_factory netgame_flags(
		GET_OBJECT_HELPER(netgame_flag_helper),
		new block_field_extractor_factory(14, offsetof(scenario, netgame_flags), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Netgame flags").set_visual_type(0).set_node_tag('ntfl'));

	ADD_NODE_TAG(523, 'nteq');
	static scenario_object_node_information_factory netgame_equipment(
		GET_OBJECT_HELPER(netgame_equipment_helper),
		new block_field_extractor_factory(14, offsetof(scenario, netgame_equipment), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Netgame equipment").set_visual_type(0).set_node_tag('nteq'));

	ADD_NODE_TAG(524, 'stpr');
	static block_node_information_factory starting_profiles(
		new block_field_extractor_factory(3, offsetof(scenario, starting_profiles), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Starting profiles").set_visual_type(0).set_edit_flags(0).set_node_tag('stpr'));

	ADD_NODE_TAG(525, 'decl');
	static scenario_object_node_information_factory decals(
		&decal_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, decals), NONE, 'deca', NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Decals").set_visual_type(0).set_node_tag('decl'));

	ADD_NODE_TAG(526, 'play');
	static generic_node_information_factory player_simulation(
		node_factory_initialization_data().set_parent(game_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Player simulation").set_visual_type(0).set_edit_flags(0).set_node_tag('play'));

	ADD_NODE_TAG(527, '/**/');
	static scenario_object_node_information_factory comment_flags(
		GET_OBJECT_HELPER(editor_comment_helper),
		new block_field_extractor_factory(14, offsetof(scenario, comments), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Comment flags").set_visual_type(0).set_node_tag('/**/'));

	/* without a view there is no structure to work on */
	if (!editor_globals.no_render)
	{
		ADD_NODE_TAG(532, 'stru');
		static generic_node_information_factory structure_data(
			node_factory_initialization_data().set_parent(mission).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name("Structure Data").set_visual_type(0).set_edit_flags(0).set_node_tag('stru'));

		ADD_NODE_TAG(533, 'clpl');
		static generic_node_information_factory cluster_palettes(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name("Cluster palettes").set_visual_type(0).set_edit_flags(0).set_node_tag('clpl'));

		ADD_NODE_TAG(534, 'bksp');
		static block_node_information_factory background_sound_palette(
			new block_field_extractor_factory(3, offsetof(scenario, background_sound_palette), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name("Background sound").set_visual_type(0).set_edit_flags(0).set_node_tag('bksp'));

		ADD_NODE_TAG(535, 'snep');
		static block_node_information_factory sound_environment_palette(
			new block_field_extractor_factory(3, offsetof(scenario, sound_environment_palette), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name("Sound environment").set_visual_type(0).set_edit_flags(0).set_node_tag('snep'));

		ADD_NODE_TAG(536, 'wtrp');
		static block_node_information_factory weather_palette(
			new block_field_extractor_factory(3, offsetof(scenario, weather_palette), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name("Weather").set_visual_type(0).set_edit_flags(0).set_node_tag('wtrp'));

		ADD_NODE_TAG(537, 'fogp');
		static block_node_information_factory atmospheric_fog_palette(
			new block_field_extractor_factory(3, offsetof(scenario, atmospheric_fog_palette), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name("Atmospheric fog").set_visual_type(0).set_edit_flags(1).set_node_tag('fogp'));

		ADD_NODE_TAG(539, 'clpt');
		static generic_node_information_factory cluster_points(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(6).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(scenario, cluster_data), get_structure_bsp_element_index)).set_user_interface(NULL),
			node_information_constant_data().set_node_name("Cluster Points").set_visual_type(0).set_edit_flags(0).set_node_tag('clpt'));

		ADD_NODE_TAG(540, 'bkst');
		static block_node_information_factory cluster_background_sounds(
			new block_field_extractor_factory(0, offsetof(scenario_cluster_data, background_sounds), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_points).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name("Background sound").set_visual_type(0).set_edit_flags(0).set_node_tag('bkst'));

		ADD_NODE_TAG(541, 'snpt');
		static block_node_information_factory cluster_sound_environments(
			new block_field_extractor_factory(0, offsetof(scenario_cluster_data, sound_environments), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_points).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name("Sound environment").set_visual_type(0).set_edit_flags(0).set_node_tag('snpt'));

		ADD_NODE_TAG(542, 'wtpt');
		static block_node_information_factory cluster_weather(
			new block_field_extractor_factory(0, offsetof(scenario_cluster_data, weather_properties), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_points).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name("Weather").set_visual_type(0).set_edit_flags(0).set_node_tag('wtpt'));

		ADD_NODE_TAG(543, 'fgpt');
		static block_node_information_factory cluster_atmospheric_fog(
			new block_field_extractor_factory(0, offsetof(scenario_cluster_data, atmospheric_fog_properties), NULL, NULL),
			node_factory_initialization_data().set_parent(cluster_points).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
			node_information_constant_data().set_node_name("Atmospheric fog").set_visual_type(0).set_edit_flags(0).set_node_tag('fgpt'));

		ADD_NODE_TAG(545, 'shl!');
		static generic_node_information_factory spherical_harmonic_lighting(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(6).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(scenario, structure_bsp_lighting), get_structure_bsp_element_index)).set_user_interface(NULL),
			node_information_constant_data().set_node_name("Spherical harmonic lighting").set_visual_type(0).set_edit_flags(0).set_node_tag('shl!'));

		ADD_NODE_TAG(546, 'slpt');
		static scenario_object_node_information_factory lighting_points(
			&lighting_point_node_helper,
			new block_field_extractor_factory(14, offsetof(scenario_structure_bsp_lighting, lighting_points), NULL, NULL),
			node_factory_initialization_data().set_parent(spherical_harmonic_lighting).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
			node_information_constant_data().set_node_name("Lighting points").set_visual_type(0).set_node_tag('slpt'));

		ADD_NODE_TAG(548, 'deco');
		static generic_node_information_factory decorator_brush(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(new c_static_element_field_extractor_factory(&g_decorator_paint_options, g_decorator_paint_options_fields, decorator_paint_option_can_be_displayed)).set_user_interface(NULL),
			node_information_constant_data().set_node_name("Decorator brush").set_visual_type(0).set_edit_flags(0).set_node_tag('deco'));

		ADD_NODE_TAG(549, 'dcpx');
		static generic_node_information_factory decorator_placement(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(1).set_extractor(new c_single_block_element_field_extractor_factory(offsetof(scenario, decorators), NULL)).set_user_interface(NULL),
			node_information_constant_data().set_node_name("").set_visual_type(NONE).set_edit_flags(0).set_node_tag('dcpx'));

		ADD_NODE_TAG(550, 'prdc');
		static scenario_object_node_information_factory projected_decals(
			&projected_decal_node_helper,
			new c_decorator_decal_field_extractor_factory(6, c_decorator_placement_definition::get_decal_block_offset(), NULL, NULL),
			node_factory_initialization_data().set_parent(decorator_placement).set_view_types(0xE4).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
			node_information_constant_data().set_node_name("Projected decals").set_visual_type(0).set_node_tag('prdc'));

		ADD_NODE_TAG(552, 'pvs!');
		static generic_node_information_factory pvs_debug(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name("PVS debug").set_visual_type(0).set_edit_flags(0).set_node_tag('pvs!'));

		ADD_NODE_TAG(559, 'colp');
		static scenario_object_node_information_factory collision_planes(
			&collision_plane_node_helper,
			new static_block_field_extractor_factory(14, &editor_collision_planes),
			node_factory_initialization_data().set_parent(structure_data).set_view_types(0xEC).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
			node_information_constant_data().set_node_name("Collision planes").set_visual_type(0).set_node_tag('colp'));

		ADD_NODE_TAG(561, 'hehe');
		static generic_node_information_factory structure_painter(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name("Structure painter").set_visual_type(0).set_edit_flags(0).set_node_tag('hehe'));

		ADD_NODE_TAG(562, 'pth!');
		static generic_node_information_factory pathfinding_debug(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name("Pathfinding debug").set_visual_type(0).set_edit_flags(0).set_node_tag('pth!'));

		ADD_NODE_TAG(563, 'rul!');
		static generic_node_information_factory world_ruler(
			node_factory_initialization_data().set_parent(structure_data).set_view_types(5).set_extractor(null_extractor).set_user_interface(NULL),
			node_information_constant_data().set_node_name("World ruler").set_visual_type(0).set_edit_flags(0).set_node_tag('rul!'));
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
