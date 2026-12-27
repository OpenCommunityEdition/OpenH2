/* ---------- headers */

#include "stdafx.h"

#include <map>

#include "ai/ai_scenario_definitions.h"
#include "ai/cl_engine.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "boost/shared_ptr.hpp"
#include "math/real_math.h"
#include "objects/object_types.h"
#include "sapien/animation_recorder_tool.h"
#include "sapien/area_visual_info.h"
#include "sapien/bit_vector.h"
#include "sapien/block_element_field_extractor.h"
#include "sapien/block_field_extractor.h"
#include "sapien/block_node_information_factory.h"
#include "sapien/cluster_data_field_extractor.h"
#include "sapien/clusterpaint_tool_implementation.h"
#include "sapien/create_tool_implementation.h"
#include "sapien/decal_picker.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_extractor_base.h"
#include "sapien/fire_point_picker.h"
#include "sapien/fog_cluster_palette_index_helper.h"
#include "sapien/game_object_collection_helpers.h"
#include "sapien/generic_cluster_palette_index_helper.h"
#include "sapien/generic_node_information_factory.h"
#include "sapien/generic_scenario_object_pickers.h"
#include "sapien/hierarchy_item_container.h"
#include "sapien/light_volume_picker.h"
#include "sapien/new_hierarchy_items.h"
#include "sapien/object_editing_message_board.h"
#include "sapien/object_picker_container_composite.h"
#include "sapien/scenario_block_field_extractor.h"
#include "sapien/scenario_environment_object_helpers.h"
#include "sapien/scenario_object_collection.h"
#include "sapien/scenario_object_node_helper.h"
#include "sapien/scenario_object_node_information_factory.h"
#include "sapien/squad_visual_info.h"
#include "sapien/tag_field_extractor.h"
#include "sapien/trigger_volume_picker.h"
#include "sapien/zone_visual_info.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

/* The node helper of a collection of objects in the blocks of the scenario. */
#define GET_OBJECT_HELPER(collection_helper) get_object_helper_internal(collection_helper, object_collection, object_picker)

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

/* ---------- globals */

static std::map<scenario_object_collection_helper *, boost::shared_ptr<scenario_object_node_helper> > object_helper_map;
static std::map<cluster_palette_index_helper *, boost::shared_ptr<node_information_helper> > cluster_palette_helper_map;

/* ---------- code */

long get_scenario_tag_index()
{
	return global_scenario_index;
}

void initialize_trigger_volume(void *element)
{
	scenario_trigger_volume *trigger_volume = (scenario_trigger_volume *)element;

	trigger_volume->type = 1;
	trigger_volume->bounding_box.forward = global_identity4x3->forward;
	trigger_volume->bounding_box.up = global_identity4x3->up;
	trigger_volume->bounding_box.extents.i = 1.0f;
	trigger_volume->bounding_box.extents.j = 1.0f;
	trigger_volume->bounding_box.extents.k = 1.0f;
}

inline cluster_palette_index_helper *create_cluster_palette_helper(short *offset)
{
	return new generic_cluster_palette_index_helper<short>(offset);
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

			_snprintf(point->name, sizeof(point->name) - 1, "p%d", used_numbers.first_set_flag());
			point->name[sizeof(point->name) - 1] = '\0';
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
	static boost::shared_ptr<scenario_object_picker_container> object_picker(new generic_scenario_object_picker_container(*object_collection));
	static boost::shared_ptr<trigger_volume_picker> volume_picker(new trigger_volume_picker(*object_collection));
	static boost::shared_ptr<fire_point_picker> firing_position_picker(new fire_point_picker(*object_collection));
	static boost::shared_ptr<light_volume_picker> light_picker(new light_volume_picker(*object_collection));
	static boost::shared_ptr<scenario_decal_picker> decal_picker(new scenario_decal_picker(*object_collection));
	static boost::shared_ptr<object_picker_container_composite> trigger_volume_composite_picker(new object_picker_container_composite(object_picker_composite_init().add_picker(volume_picker.get()).add_picker(object_picker.get())));
	static scenario_object_node_helper trigger_volume_node_helper(trigger_volume_helper, object_collection, trigger_volume_composite_picker);
	static scenario_object_node_helper firing_position_node_helper(firing_position_helper, object_collection, firing_position_picker);
	static scenario_object_node_helper light_volume_node_helper(light_volume_helper, object_collection, light_picker);
	static scenario_object_node_helper decal_node_helper(scenario_decal_helper, object_collection, decal_picker);
	static boost::shared_ptr<clusterpaint_tool_implementation> clusterpaint_tool(new clusterpaint_tool_implementation());
	static boost::shared_ptr<cluster_palette_index_helper> fog_palette_helper(new fog_cluster_palette_index_helper());
	static boost::shared_ptr<cluster_palette_index_helper> background_sound_palette_helper(create_cluster_palette_helper(&((structure_cluster *)NULL)->background_sound_palette_index));
	static boost::shared_ptr<cluster_palette_index_helper> sound_environment_palette_helper(create_cluster_palette_helper(&((structure_cluster *)NULL)->sound_environment_palette_index));
	static boost::shared_ptr<cluster_palette_index_helper> weather_palette_helper(create_cluster_palette_helper(&((structure_cluster *)NULL)->weather_palette_index));
	static boost::shared_ptr<animation_recorder_tool> animation_recorder(new animation_recorder_tool());
	static boost::shared_ptr<zone_visual_info> zone_visual(new zone_visual_info());
	static boost::shared_ptr<area_visual_info> area_visual(new area_visual_info());
	static boost::shared_ptr<squad_visual_info> squad_visual(new squad_visual_info());

	static generic_node_information_factory everything(
		node_factory_initialization_data().set_parent(NULL).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Everything").set_visual_type(0).set_edit_flags(0).set_node_tag('all '));

	static generic_node_information_factory mission(
		node_factory_initialization_data().set_parent(everything).set_view_types(3).set_extractor(new tag_field_extractor_factory(get_scenario_tag_index, SCENARIO_GROUP_TAG)).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Mission").set_visual_type(0).set_edit_flags(0).set_node_tag('miss'));

	static generic_node_information_factory objects(
		node_factory_initialization_data().set_parent(mission).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Objects").set_visual_type(0).set_edit_flags(0).set_node_tag('obj '));

	static generic_node_information_factory devices(
		node_factory_initialization_data().set_parent(objects).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Devices").set_visual_type(0).set_edit_flags(0).set_node_tag('devi'));

	static scenario_object_node_information_factory machines(
		GET_OBJECT_HELPER(scenario_object_helper),
		new scenario_block_field_extractor_factory(offsetof(scenario, machines), _object_type_machine, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Machines").set_visual_type(0).set_node_tag('mach'));

	static scenario_object_node_information_factory controls(
		GET_OBJECT_HELPER(scenario_object_helper),
		new scenario_block_field_extractor_factory(offsetof(scenario, controls), _object_type_control, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Controls").set_visual_type(0).set_node_tag('ctrl'));

	static scenario_object_node_information_factory light_fixtures(
		GET_OBJECT_HELPER(scenario_object_helper),
		new scenario_block_field_extractor_factory(offsetof(scenario, light_fixtures), _object_type_light_fixture, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Light fixtures").set_visual_type(0).set_node_tag('lifx'));

	static block_node_information_factory device_groups(
		new block_field_extractor_factory(3, offsetof(scenario, device_groups), NULL, NULL),
		node_factory_initialization_data().set_parent(devices).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Device groups").set_visual_type(0).set_edit_flags(0).set_node_tag('devg'));

	static generic_node_information_factory items(
		node_factory_initialization_data().set_parent(objects).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Items").set_visual_type(0).set_edit_flags(0).set_node_tag('item'));

	static scenario_object_node_information_factory equipment(
		GET_OBJECT_HELPER(scenario_object_helper),
		new scenario_block_field_extractor_factory(offsetof(scenario, equipment), _object_type_equipment, NULL),
		node_factory_initialization_data().set_parent(items).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Equipment").set_visual_type(0).set_node_tag('equi'));

	static scenario_object_node_information_factory weapons(
		GET_OBJECT_HELPER(scenario_object_helper),
		new scenario_block_field_extractor_factory(offsetof(scenario, weapons), _object_type_weapon, NULL),
		node_factory_initialization_data().set_parent(items).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Weapons").set_visual_type(0).set_node_tag('weap'));

	static generic_node_information_factory units(
		node_factory_initialization_data().set_parent(objects).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Units").set_visual_type(0).set_edit_flags(0).set_node_tag('unit'));

	static scenario_object_node_information_factory bipeds(
		GET_OBJECT_HELPER(scenario_biped_helper),
		new scenario_block_field_extractor_factory(offsetof(scenario, bipeds), _object_type_biped, NULL),
		node_factory_initialization_data().set_parent(units).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Bipeds").set_visual_type(0).set_node_tag('bipd'));

	static scenario_object_node_information_factory vehicles(
		GET_OBJECT_HELPER(scenario_object_helper),
		new scenario_block_field_extractor_factory(offsetof(scenario, vehicles), _object_type_vehicle, NULL),
		node_factory_initialization_data().set_parent(units).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Vehicles").set_visual_type(0).set_node_tag('vehi'));

	static scenario_object_node_information_factory scenery(
		GET_OBJECT_HELPER(scenario_object_helper),
		new scenario_block_field_extractor_factory(offsetof(scenario, scenery), _object_type_scenery, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Scenery").set_visual_type(0).set_node_tag('scen'));

	static scenario_object_node_information_factory sound_scenery(
		GET_OBJECT_HELPER(scenario_object_helper),
		new scenario_block_field_extractor_factory(offsetof(scenario, sound_scenery), _object_type_sound_scenery, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Sound scenery").set_visual_type(0).set_node_tag('sscn'));

	static scenario_object_node_information_factory environment_objects(
		GET_OBJECT_HELPER(scenario_environment_object_helper),
		new block_field_extractor_factory(6, offsetof(scenario, environment_objects), NULL, NULL),
		node_factory_initialization_data().set_parent(objects).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Environment objects").set_visual_type(0).set_node_tag('envo'));

	static generic_node_information_factory lighting_data(
		node_factory_initialization_data().set_parent(mission).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Lighting Data").set_visual_type(0).set_edit_flags(0).set_node_tag('ldat'));

	static scenario_object_node_information_factory lights(
		&light_volume_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, lights), NONE, 'ligh', NULL),
		node_factory_initialization_data().set_parent(lighting_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Lights").set_visual_type(0).set_node_tag('livl'));

	static generic_node_information_factory ai(
		node_factory_initialization_data().set_parent(mission).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("AI").set_visual_type(0).set_edit_flags(0).set_node_tag('aifl'));

	static block_node_information_factory squad_groups(
		new block_field_extractor_factory(3, offsetof(scenario, ai_squad_groups), NULL, NULL),
		node_factory_initialization_data().set_parent(ai).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Squad groups").set_visual_type(0).set_edit_flags(0).set_node_tag('sqgp'));

	static block_node_information_factory squads(
		new block_field_extractor_factory(3, offsetof(scenario, ai_squads), NULL, NULL),
		node_information_constant_data().set_node_name("Squads").set_visual_type(0).set_node_tag('sqad'),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xF).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(squad_visual),
		node_information_constant_data().set_node_name(NULL).set_visual_type(1).set_node_tag('sqad'));

	static scenario_object_node_information_factory starting_points(
		GET_OBJECT_HELPER(actor_starting_location_helper),
		new block_field_extractor_factory(0xE, offsetof(squad_definition, starting_locations), NULL, NULL),
		node_factory_initialization_data().set_parent(squads).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Starting points").set_visual_type(0).set_node_tag('aspt'));

	static block_node_information_factory zones(
		new block_field_extractor_factory(3, offsetof(scenario, ai_zones), NULL, NULL),
		node_information_constant_data().set_node_name("Zones").set_visual_type(0).set_node_tag('zone'),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xF).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(zone_visual),
		node_information_constant_data().set_node_name(NULL).set_visual_type(1).set_node_tag('zone'));

	static scenario_object_node_information_factory firing_positions(
		&firing_position_node_helper,
		new block_field_extractor_factory(0xE, offsetof(zone_definition, firing_points), NULL, NULL),
		node_factory_initialization_data().set_parent(zones).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Firing positions").set_visual_type(0).set_node_tag('frpt'));

	static block_node_information_factory areas(
		new block_field_extractor_factory(3, offsetof(zone_definition, areas), NULL, NULL),
		node_factory_initialization_data().set_parent(zones).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(area_visual),
		node_information_constant_data().set_node_name("Areas").set_visual_type(0).set_edit_flags(0).set_node_tag('area'));

	static block_node_information_factory orders(
		new block_field_extractor_factory(0x1B, offsetof(scenario, ai_orders), NULL, NULL),
		node_factory_initialization_data().set_parent(ai).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Orders").set_visual_type(0).set_edit_flags(1).set_node_tag('ordr'));

	static block_node_information_factory triggers(
		new block_field_extractor_factory(3, offsetof(scenario, ai_triggers), NULL, NULL),
		node_factory_initialization_data().set_parent(ai).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Triggers").set_visual_type(0).set_edit_flags(1).set_node_tag('aitr'));

	static block_node_information_factory script_data(
		new block_field_extractor_factory(3, offsetof(scenario, cs_script_data), NULL, NULL),
		node_information_constant_data().set_node_name("Script data").set_visual_type(0).set_node_tag('cssc'),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xF).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name(NULL).set_visual_type(1).set_node_tag('cssc'));

	static block_node_information_factory point_sets(
		new block_field_extractor_factory(3, offsetof(cs_script_data, point_sets), NULL, NULL),
		node_information_constant_data().set_node_name("Point sets").set_visual_type(0).set_node_tag('csps'),
		node_factory_initialization_data().set_parent(script_data).set_view_types(0xF).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name(NULL).set_visual_type(1).set_node_tag('csps'));

	static scenario_object_node_information_factory points(
		GET_OBJECT_HELPER(cs_point_helper),
		new block_field_extractor_factory(6, offsetof(cs_point_set, point_data), NULL, initialize_cs_point_name),
		node_factory_initialization_data().set_parent(point_sets).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Points").set_visual_type(0).set_node_tag('cspt'));

	static generic_node_information_factory ai_references(
		node_factory_initialization_data().set_parent(ai).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("References").set_visual_type(0).set_edit_flags(0).set_node_tag('airf'));

	static block_node_information_factory ai_animations(
		new block_field_extractor_factory(3, offsetof(scenario, ai_animation_references), NULL, NULL),
		node_factory_initialization_data().set_parent(ai_references).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Animations").set_visual_type(0).set_edit_flags(0).set_node_tag('aian'));

	static block_node_information_factory ai_scripts(
		new block_field_extractor_factory(3, offsetof(scenario, ai_script_references), NULL, NULL),
		node_factory_initialization_data().set_parent(ai_references).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Scripts").set_visual_type(0).set_edit_flags(0).set_node_tag('aisc'));

	static block_node_information_factory ai_recordings(
		new block_field_extractor_factory(3, offsetof(scenario, ai_recording_references), NULL, NULL),
		node_factory_initialization_data().set_parent(ai_references).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Recordings").set_visual_type(0).set_edit_flags(0).set_node_tag('airc'));

	static block_node_information_factory conversations(
		new block_field_extractor_factory(3, offsetof(scenario, ai_conversations), NULL, NULL),
		node_information_constant_data().set_node_name("Conversations").set_visual_type(0).set_node_tag('conv'),
		node_factory_initialization_data().set_parent(ai).set_view_types(0xF).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name(NULL).set_visual_type(1).set_node_tag('conv'));

	static block_node_information_factory participants(
		new block_field_extractor_factory(3, offsetof(ai_conversation, participants), NULL, NULL),
		node_factory_initialization_data().set_parent(conversations).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Participants").set_visual_type(0).set_edit_flags(0).set_node_tag('prtp'));

	static block_node_information_factory lines(
		new block_field_extractor_factory(3, offsetof(ai_conversation, lines), NULL, NULL),
		node_factory_initialization_data().set_parent(conversations).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Lines").set_visual_type(0).set_edit_flags(0).set_node_tag('line'));

	static generic_node_information_factory game_data(
		node_factory_initialization_data().set_parent(mission).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Game Data").set_visual_type(0).set_edit_flags(0).set_node_tag('gdat'));

	static scenario_object_node_information_factory player_starting_points(
		GET_OBJECT_HELPER(starting_position_helper),
		new block_field_extractor_factory(0xE, offsetof(scenario, players), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Player starting points").set_visual_type(0).set_node_tag('pstp'));

	static scenario_object_node_information_factory trigger_volumes(
		&trigger_volume_node_helper,
		new block_field_extractor_factory(6, offsetof(scenario, trigger_volumes), initialize_trigger_volume, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Trigger Volumes").set_visual_type(0).set_node_tag('trvl'));

	static block_node_information_factory recordings(
		new block_field_extractor_factory(2, offsetof(scenario, recorded_animations), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(animation_recorder).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Recordings").set_visual_type(0).set_edit_flags(0).set_node_tag('recd'));

	static scenario_object_node_information_factory flags(
		GET_OBJECT_HELPER(cutscene_flag_helper),
		new block_field_extractor_factory(0xE, offsetof(scenario, cutscene_flags), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Flags").set_visual_type(0).set_node_tag('cflg'));

	static block_node_information_factory camera_points(
		new block_field_extractor_factory(3, offsetof(scenario, cutscene_camera_points), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Camera points").set_visual_type(0).set_edit_flags(0).set_node_tag('cmpt'));

	static block_node_information_factory chapter_titles(
		new block_field_extractor_factory(3, offsetof(scenario, cutscene_chapter_titles), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Chapter titles").set_visual_type(0).set_edit_flags(0).set_node_tag('chap'));

	static scenario_object_node_information_factory netgame_flags(
		GET_OBJECT_HELPER(netgame_flag_helper),
		new block_field_extractor_factory(0xE, offsetof(scenario, netgame_flags), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Netgame flags").set_visual_type(0).set_node_tag('ntfl'));

	static scenario_object_node_information_factory netgame_equipment(
		GET_OBJECT_HELPER(netgame_equipment_helper),
		new block_field_extractor_factory(0xE, offsetof(scenario, netgame_equipment), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Netgame equipment").set_visual_type(0).set_node_tag('nteq'));

	static block_node_information_factory starting_profiles(
		new block_field_extractor_factory(3, offsetof(scenario, starting_profiles), NULL, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Starting profiles").set_visual_type(0).set_edit_flags(0).set_node_tag('stpr'));

	static scenario_object_node_information_factory decals(
		&decal_node_helper,
		new scenario_block_field_extractor_factory(offsetof(scenario, decals), NONE, NULL),
		node_factory_initialization_data().set_parent(game_data).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(create_tool),
		node_information_constant_data().set_node_name("Decals").set_visual_type(0).set_node_tag('decl'));

	static generic_node_information_factory structure_data(
		node_factory_initialization_data().set_parent(mission).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Structure Data").set_visual_type(0).set_edit_flags(0).set_node_tag('stru'));

	static generic_node_information_factory cluster_palettes(
		node_factory_initialization_data().set_parent(structure_data).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Cluster palettes").set_visual_type(0).set_edit_flags(0).set_node_tag('clpl'));

	static block_node_information_factory background_sound_palette(
		new block_field_extractor_factory(3, offsetof(scenario, background_sound_palette), NULL, NULL),
		node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Background sound").set_visual_type(0).set_edit_flags(0).set_node_tag('bksp'));

	static block_node_information_factory sound_environment_palette(
		new block_field_extractor_factory(3, offsetof(scenario, sound_environment_palette), NULL, NULL),
		node_factory_initialization_data().set_parent(cluster_palettes).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Sound environment").set_visual_type(0).set_edit_flags(0).set_node_tag('snep'));

	static generic_node_information_factory cluster_points(
		node_factory_initialization_data().set_parent(structure_data).set_view_types(3).set_extractor(new c_cluster_data_field_extractor_factory).set_user_interface(NULL),
		node_information_constant_data().set_node_name("Cluster Points").set_visual_type(0).set_edit_flags(0).set_node_tag('clpt'));

	static block_node_information_factory cluster_background_sounds(
		new block_field_extractor_factory(3, offsetof(scenario_cluster_data, background_sounds), NULL, NULL),
		node_factory_initialization_data().set_parent(cluster_points).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Background sound").set_visual_type(0).set_edit_flags(0).set_node_tag('bkst'));

	static block_node_information_factory cluster_sound_environments(
		new block_field_extractor_factory(3, offsetof(scenario_cluster_data, sound_environments), NULL, NULL),
		node_factory_initialization_data().set_parent(cluster_points).set_view_types(6).set_extractor(new block_element_field_extractor_factory()).set_user_interface(NULL).set_visual_info(NULL),
		node_information_constant_data().set_node_name("Sound environment").set_visual_type(0).set_edit_flags(0).set_node_tag('snpt'));

	static generic_node_information_factory pvs_debug(
		node_factory_initialization_data().set_parent(structure_data).set_view_types(3).set_extractor(null_extractor).set_user_interface(NULL),
		node_information_constant_data().set_node_name("PVS debug").set_visual_type(0).set_edit_flags(0).set_node_tag('pvs!'));

	return &everything;
}

new_hierarchy_item *create_hierarchy(WTL::CTreeViewCtrlEx &tree_view)
{
	hierarchy_item_container *hierarchy;

	initialize_field_editing_blackboard();
	initialize_object_editing_blackboard();

	hierarchy = new hierarchy_item_container(WTL::CTreeItem(TVI_ROOT, &tree_view), NULL, NULL, get_entire_hierarchy(), NONE, true);
	global_hierarchy_facade_interface->set_root_node_information(hierarchy->node_info.get());

	return hierarchy;
}

void destroy_hierarchy(new_hierarchy_item *hierarchy)
{
	delete hierarchy;
}
