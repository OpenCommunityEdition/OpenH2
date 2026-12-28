/*
FIRST_PERSON_WEAPONS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_definitions.h"
#include "animations/animation_id.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: first-person definitions can share blocks in tag memory. */
#include "cache/cache_file_tag_blocks.h"
#endif
#include "cache/predicted_resources.h"
#include "camera/director.h"
#include "cseries/cseries_errors.h"
#include "cutscene/cinematics.h"
#include "effects/effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\first_person_weapons.cpp"

enum e_first_person_weapons
{
	k_first_person_primary_weapon = 0,
	k_first_person_secondary_weapon,
	k_first_person_max_weapons
};

enum
{
	k_first_person_status_line_count = 12,
	k_first_person_predict_ticks = 30,
	k_first_person_automatic_firing_ticks = 4,
	k_needler_reload_start_ticks = 44
};

enum
{
	_weapon_visible_bit = 0,
	_weapon_node_table_valid_bit,
	_arm_node_table_valid_bit
};

enum
{
	_first_person_facing_valid_bit = 0,
	_first_person_node_orientations_valid_bit,
	_first_person_camera_matrix_ready_bit
};

/* The poses in the frames of the "overlays" animation. */
enum
{
	_first_person_overlay_move_forward = 0,
	_first_person_overlay_move_backward,
	_first_person_overlay_move_right,
	_first_person_overlay_move_left,
	_first_person_overlay_turn_left,
	_first_person_overlay_turn_right,
	_first_person_overlay_turn_up,
	_first_person_overlay_turn_down,
	_first_person_overlay_firing_push_back,
	k_first_person_overlays_frame_count
};

/* ---------- types */

struct first_person_weapon_data
{
	unsigned long flags;
	long weapon_index;
	c_animation_manager animation_manager;
	c_animation_channel moving_channel;
	c_animation_channel jitter_channel;
	c_animation_id pitch_and_turn_id;
	c_animation_id overlays_id;
	c_animation_id ammunition_id;
	real firing_push_back;
	real firing_push_back_velocity;
	short ticks_idle;
	short ticks_until_pose;
	short ticks_until_predict;
	short ticks_until_automatic_firing_may_stop;
	long weapon_node_remapping_table_count;
	long hands_node_remapping_table_count;
	long weapon_node_remapping_table[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
	long hands_node_remapping_table[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
	short weapon_root_node_index;
	short opposite_hand_node_index;
	long node_orientations_count;
	long node_matrices_count;
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
	long current_sound_index;
	short current_sound_state; /* too small for the string id of the state it is compared with */
};

struct first_person_weapon
{
	unsigned long flags;
	long unit_index;
	e_player_character_type player_character_type;
	first_person_weapon_data weapon[k_first_person_max_weapons];
	c_interpolator_control overlay_interpolator;
	real_vector2d position;
	real_vector2d position_velocity;
	real_vector2d turning;
	real_vector2d turning_velocity;
	real_euler_angles2d facing_angles;
	real_euler_angles2d facing_angles_delta;
	real_matrix4x3 estimated_root_matrix;
	long camera_control_node;
	real_matrix4x3 camera_control_offset_matrix;
};

struct s_weapon_orientations
{
	real_orientation node_orientations[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
	real_orientation original_node_orientations[MAXIMUM_NODES_PER_FIRST_PERSON_MODEL];
};

struct s_first_person_orientations
{
	s_weapon_orientations weapon_orientations[k_first_person_max_weapons];
};

/* ---------- prototypes */

void first_person_weapons_reset(void);
static first_person_weapon *first_person_weapon_get(long user_index);
static first_person_weapon_data *first_person_weapon_get_weapon_data(first_person_weapon *first_person_weapon, long weapon_slot);
static long first_person_weapon_get_weapon_slot(long user_index, long weapon_index);
static s_weapon_orientations *first_person_get_weapon_orientations(long user_index, long weapon_slot);
static string_id first_person_weapon_get_weapon_class_name(long user_index);
static void handle_first_person_animation_event_callback(
	long user_index,
	real frame_time,
	s_animation_key_event const *key_event,
	long weapon_slot);
static void first_person_weapon_update(long user_index);
static void first_person_weapon_build_model(
	long object_index,
	long render_model_index,
	unsigned long flags,
	real_matrix4x3 const *root_matrix,
	long animation_graph_node_count,
	real_matrix4x3 const *animation_graph_node_matrices,
	long *model_node_indices_to_animation_node_indices,
	render_first_person_model *model);
static void first_person_weapon_next_state(long user_index, long weapon_slot);
static void first_person_weapon_set_state(long user_index, long weapon_slot, string_id new_state, bool reset_sounds);
static void first_person_weapon_start_interpolation(long user_index, long weapon_slot, real interpolation_time);
static void first_person_weapon_reset_interpolation(long user_index, long weapon_slot);
static void first_person_weapon_build_node_matrices(long user_index, long weapon_slot);
static void first_person_weapon_switch_weapons(long user_index, long weapon_slot);
static void first_person_weapon_set_visibility(long user_index, long weapon_slot, bool visible);
static void first_person_weapon_set_weapon(long user_index, long weapon_slot, long weapon_index);
static void model_remap_node_matrices_to_match_animation_graph(
	long model_index,
	real_matrix4x3 const *root_matrix,
	real_matrix4x3 *model_node_matrices,
	long model_node_matrix_max_count,
	real_matrix4x3 const *animation_graph_node_matrices,
	long *model_node_indices_to_animation_node_indices);
static void first_person_weapon_predict(long user_index, long weapon_slot);
static string_id first_person_weapon_state_from_message(short message_type);
static void first_person_weapon_update_status_lines(long user_index);
static void process_first_person_weapon_ik(
	long user_index,
	render_first_person_model *first_person_arms_model,
	render_first_person_model *first_person_weapon_model);

/* ---------- globals */

bool debug_first_person_weapons = false;
bool debug_first_person_models = false;
bool debug_first_person_hide_base = false;
bool debug_first_person_hide_movement = false;
bool debug_first_person_hide_jitter = false;
bool debug_first_person_hide_overlay = false;
bool debug_first_person_hide_pitch_turn = false;
bool debug_first_person_hide_ammo = false;
static first_person_weapon *first_person_weapons;
static s_first_person_orientations *first_person_weapon_orientations;
s_status_line g_first_person_weapon_status[k_first_person_status_line_count];

/* ---------- code */

#ifdef OPENH2_NATIVE
/* port: only first-person references use the smaller remapping and orientation arrays. */
static bool first_person_weapon_model_valid(long index, unsigned long group_tag)
{
	if (index == NONE)
		return true;
	cache_file_tags_header const *tags = cache_file_globals_get_tags_header();
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
	if (absolute_index < 0 || absolute_index >= tags->tag_count)
		return false;
	cache_file_tag_instance const &instance = tags->tag_instances[absolute_index];
	if (instance.tag_index != index || instance.group_tag != group_tag || !instance.base_address)
		return false;

	if (group_tag == MODEL_ANIMATION_GRAPH_TAG)
	{
		c_model_animation_graph const *graph = (c_model_animation_graph const *)instance.base_address;
		return instance.size >= (long)sizeof(*graph) && !((unsigned long)graph % alignof(c_model_animation_graph)) &&
			graph->resources.node_list.count > 0 && graph->resources.node_list.count <= MAXIMUM_NODES_PER_FIRST_PERSON_MODEL;
	}

	render_model_definition const *model = (render_model_definition const *)instance.base_address;
	return instance.size >= (long)sizeof(*model) && !((unsigned long)model % alignof(render_model_definition)) &&
		model->nodes.count > 0 && model->nodes.count <= MAXIMUM_NODES_PER_FIRST_PERSON_MODEL &&
		cache_file_tag_block_valid<render_model_node>(model->nodes);
}

bool first_person_weapon_nodes_valid(cache_file_tag_instance const *instance)
{
	if (!instance->base_address)
		return false;

	if (instance->group_tag == WEAPON_DEFINITION_TAG)
	{
		weapon_definition const *definition = (weapon_definition const *)instance->base_address;
		if (instance->size < (long)sizeof(*definition) || (unsigned long)definition % alignof(weapon_definition))
			return false;
		tag_block const &block = definition->weapon.interface_definition.first_person;
		if (!cache_file_tag_block_valid<weapon_first_person_interface_definition>(block))
			return false;
		for (long index = 0; index < block.count; index++)
		{
			weapon_first_person_interface_definition const *entry =
				TAG_BLOCK_GET_ELEMENT(&block, index, weapon_first_person_interface_definition const);
			if (!first_person_weapon_model_valid(entry->model.index, RENDER_MODEL_DEFINITION_TAG) ||
				!first_person_weapon_model_valid(entry->animations.index, MODEL_ANIMATION_GRAPH_TAG))
				return false;
		}
	}
	else if (instance->group_tag == GAME_GLOBALS_DEFINITION_TAG)
	{
		s_game_globals const *globals = (s_game_globals const *)instance->base_address;
		if (instance->size < (long)sizeof(*globals) || (unsigned long)globals % alignof(s_game_globals))
			return false;
		tag_block const &block = globals->player_representation;
		if (!cache_file_tag_block_valid<s_game_globals_player_representation>(block))
			return false;
		for (long index = 0; index < block.count; index++)
		{
			s_game_globals_player_representation const *representation =
				TAG_BLOCK_GET_ELEMENT(&block, index, s_game_globals_player_representation const);
			if (!first_person_weapon_model_valid(representation->first_person_hands.index, RENDER_MODEL_DEFINITION_TAG))
				return false;
		}
	}
	return true;
}
#endif

void first_person_weapons_initialize(void)
{
	first_person_weapons = (first_person_weapon *)game_state_malloc(
		"first person weapons",
		NULL,
		sizeof(first_person_weapon) * k_number_of_users);
	first_person_weapon_orientations = (s_first_person_orientations *)game_state_malloc_aligned(
		"first person weapon orientations",
		NULL,
		sizeof(s_first_person_orientations) * k_number_of_users,
		4);
	match_assert(THIS_FILE, 285, first_person_weapons);
	status_lines_initialize(
		g_first_person_weapon_status,
		&debug_first_person_weapons,
		k_first_person_status_line_count);
}

void first_person_weapons_dispose(void)
{
}

void first_person_weapons_initialize_for_new_map(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		first_person_weapon *fp_weapon = first_person_weapon_get(user_index);
		csmemset(fp_weapon, 0, sizeof(first_person_weapon));
		fp_weapon->unit_index = NONE;
		fp_weapon->player_character_type = _player_character_type_none;
		fp_weapon->camera_control_node = NONE;
		fp_weapon->estimated_root_matrix = *global_identity4x3;

		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);
			weapon_data->weapon_index = NONE;
			weapon_data->current_sound_index = NONE;
			weapon_data->current_sound_state = NONE;
			weapon_data->animation_manager.initialize();
			weapon_data->moving_channel.initialize();
			weapon_data->jitter_channel.initialize();
			weapon_data->overlays_id.clear();
			weapon_data->ammunition_id.clear();
			weapon_data->pitch_and_turn_id.clear();
		}

		fp_weapon->overlay_interpolator.disable();
		fp_weapon->overlay_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
	}
}

void first_person_weapons_dispose_from_old_map(void)
{
	first_person_weapons_reset();
}

void first_person_weapons_reset(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		first_person_weapon_detach_unit(user_index);
	}
}

void first_person_weapons_reset_animations(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);

		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

			weapon_data->animation_manager.update_animation_channel_on_graph_change(
				&weapon_data->moving_channel,
				_string_id_current,
				_string_id_current);
			weapon_data->animation_manager.update_animation_channel_on_graph_change(
				&weapon_data->jitter_channel,
				_string_id_current,
				_string_id_current);
			weapon_data->overlays_id = weapon_data->animation_manager.find_parallel_impulse_animation_id(
				_string_id_current,
				_string_id_current,
				_string_id_overlays);
			weapon_data->ammunition_id = weapon_data->animation_manager.find_parallel_impulse_animation_id(
				_string_id_current,
				_string_id_current,
				_string_id_ammunition);
			weapon_data->pitch_and_turn_id = weapon_data->animation_manager.find_parallel_impulse_animation_id(
				_string_id_current,
				_string_id_current,
				_string_id_pitch_and_turn);

			first_person_weapon_switch_weapons(user_index, weapon_slot);
		}
	}
}

void first_person_weapons_update(void)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		long player_index = player_index_from_user_index(user_index);
		if (player_index != NONE)
		{
			first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
			player_datum *player = player_get(player_index);
			e_player_character_type player_character_type = player->configuration.appearance.player_character_type;

			if (first_person_weapon->unit_index != player->unit_index || first_person_weapon->player_character_type != player_character_type)
			{
				first_person_weapon_new_unit(user_index, player->unit_index, player_character_type);
			}

			if (first_person_weapon->unit_index != NONE)
			{
				for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
				{
					first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

					if (weapon_data->weapon_index != unit_inventory_get_weapon(
						first_person_weapon->unit_index,
						unit_get(first_person_weapon->unit_index)->unit.current_weapon_set.weapon_indices[weapon_slot]))
					{
						first_person_weapon_switch_weapons(user_index, weapon_slot);
					}
				}

				first_person_weapon_update(user_index);
			}
		}
	}
}

long first_person_weapon_build_models(
	long user_index,
	long first_person_object_index,
	long maximum_model_count,
	render_first_person_model *models)
{
	long model_count = 0;

	if (!ice_cream_flavor_available(_ice_cream_flavor_blind) && user_index != NONE)
	{
		first_person_weapon *fp_weapon = first_person_weapon_get(user_index);
		bool weapons_are_visible = false;
		bool has_weapon = false;

		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);
			weapons_are_visible |= TEST_BIT(weapon_data->flags, _weapon_visible_bit);
			has_weapon |= weapon_data->weapon_index != NONE;
		}

		player_control_get_zoom_level(user_index);

		if (weapons_are_visible && has_weapon && fp_weapon->unit_index == first_person_object_index && fp_weapon->unit_index != NONE)
		{
			s_game_globals *game_globals = scenario_get_game_globals();
			if (fp_weapon->player_character_type >= 0 && fp_weapon->player_character_type < game_globals->player_representation.count)
			{
				s_game_globals_player_representation *player_representation = TAG_BLOCK_GET_ELEMENT(
					&game_globals->player_representation,
					fp_weapon->player_character_type,
					s_game_globals_player_representation);
				long arms_render_model_index = player_representation->first_person_hands.index;
				long body_model_index = player_representation->first_person_body.index;
				long object_render_model_index = NONE;
				long unit_node_count = 0;
				real_matrix4x3 *node_matrices = NULL;

				if (first_person_object_index != NONE)
				{
					object_datum *unit_object = object_get(first_person_object_index);
					object_definition *object_definition = object_definition_get(unit_object->definition_index);
					if (object_definition->object.model.index != NONE)
					{
						s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);
						if (model_definition->render_model.index != NONE)
						{
							object_render_model_index = model_definition->render_model.index;
							node_matrices = object_get_node_matrices(first_person_object_index, &unit_node_count);
						}
					}
				}

				real_matrix4x3 root_matrix;
				matrix4x3_from_point_and_vectors(&root_matrix, &render.camera.position, &render.camera.forward, &render.camera.up);

				if (TEST_BIT(fp_weapon->flags, _first_person_camera_matrix_ready_bit))
				{
					real_matrix4x3 inverse_camera_offset;
					matrix4x3_inverse(&fp_weapon->camera_control_offset_matrix, &inverse_camera_offset);
					matrix4x3_multiply(&root_matrix, &inverse_camera_offset, &root_matrix);
				}

				if (debug_first_person_models)
				{
					root_matrix = fp_weapon->estimated_root_matrix;
				}
				else
				{
					fp_weapon->estimated_root_matrix = root_matrix;
				}

				render_first_person_model *first_person_arms_model = &models[model_count++];
				for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
				{
					first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);
					if (TEST_BIT(weapon_data->flags, _weapon_visible_bit) &&
						weapon_data->weapon_index != NONE &&
						model_count < maximum_model_count &&
						TEST_BIT(weapon_data->flags, _arm_node_table_valid_bit) &&
						arms_render_model_index != NONE)
					{
						first_person_weapon_build_model(
							first_person_object_index,
							arms_render_model_index,
							1,
							&root_matrix,
							weapon_data->node_matrices_count,
							weapon_data->node_matrices,
							weapon_data->hands_node_remapping_table,
							first_person_arms_model);
					}
				}

				render_first_person_model *first_person_weapon_models = &models[model_count];
				for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
				{
					first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);
					if (TEST_BIT(weapon_data->flags, _weapon_visible_bit) && weapon_data->weapon_index != NONE)
					{
						weapon_datum *weapon = weapon_get(weapon_data->weapon_index);
						weapon_definition *definition = weapon_definition_get(weapon->definition_index);
						weapon_first_person_interface_definition *weapon_first_person = weapon_get_first_person_interface(definition, fp_weapon->player_character_type);
						long weapon_render_model_index = !weapon_first_person ? NONE : weapon_first_person->model.index;

						if (model_count < maximum_model_count &&
							TEST_BIT(weapon_data->flags, _weapon_node_table_valid_bit) &&
							weapon_render_model_index != NONE)
						{
							first_person_weapon_build_model(
								weapon_data->weapon_index,
								weapon_render_model_index,
								1,
								&root_matrix,
								NONE,
								weapon_data->node_matrices,
								weapon_data->weapon_node_remapping_table,
								&models[model_count++]);
						}
					}
				}

				if (model_count < maximum_model_count &&
					body_model_index != NONE &&
					object_render_model_index != NONE &&
					node_matrices != NULL)
				{
					render_model_definition *unit_render_model = render_model_definition_get(object_render_model_index);
					render_model_definition *body_render_model = render_model_definition_get(body_model_index);

					if (body_render_model->nodes.count == unit_render_model->nodes.count &&
						body_render_model->node_list_checksum == unit_render_model->node_list_checksum &&
						(body_render_model->dont_draw_over_cosine_angle == 0.0f ||
							body_render_model->dont_draw_over_cosine_angle > render.camera.forward.k))
					{
						first_person_weapon_build_model(
							first_person_object_index,
							body_model_index,
							0,
							NULL,
							unit_node_count,
							node_matrices,
							NULL,
							&models[model_count++]);
					}
				}

				process_first_person_weapon_ik(user_index, first_person_arms_model, first_person_weapon_models);
			}

			first_person_weapon_update_status_lines(user_index);
		}
	}

	match_assert(THIS_FILE, 689, model_count <= maximum_model_count);
	return model_count;
}

static void first_person_weapon_build_model(
	long object_index,
	long render_model_index,
	unsigned long flags,
	real_matrix4x3 const *root_matrix,
	long animation_graph_node_count,
	real_matrix4x3 const *animation_graph_node_matrices,
	long *model_node_indices_to_animation_node_indices,
	render_first_person_model *model)
{
	model->object_index = object_index;
	model->render_model_index = render_model_index;
	model->flags = flags;

	if (model_node_indices_to_animation_node_indices != NULL)
	{
		model_remap_node_matrices_to_match_animation_graph(
			render_model_index,
			root_matrix,
			model->node_matrices,
			MAXIMUM_NODES_PER_FIRST_PERSON_MODEL,
			animation_graph_node_matrices,
			model_node_indices_to_animation_node_indices);
	}
	else
	{
		match_assert(THIS_FILE, 458, animation_graph_node_count>0 && animation_graph_node_count<=MAXIMUM_NODES_PER_FIRST_PERSON_MODEL);
		if ((unsigned long)animation_graph_node_count > MAXIMUM_NODES_PER_FIRST_PERSON_MODEL)
		{
			match_vwarn(
				THIS_FILE,
				463,
				false,
				"too many nodes in the first-person model - must increase MAXIMUM_NODES_PER_FIRST_PERSON_MODEL and tell Bernie");
			animation_graph_node_count = MAXIMUM_NODES_PER_FIRST_PERSON_MODEL;
		}

		if (root_matrix != NULL)
		{
			for (long node_index = 0; node_index < animation_graph_node_count; node_index++)
			{
				matrix4x3_multiply(root_matrix, &animation_graph_node_matrices[node_index], &model->node_matrices[node_index]);
			}
		}
		else
		{
			csmemcpy(model->node_matrices, animation_graph_node_matrices, animation_graph_node_count * sizeof(real_matrix4x3));
		}
	}
}

long first_person_weapon_get_user_index(long weapon_index)
{
	long user_index;
	long found_user_index = NONE;

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
			if (weapon_index == weapon_data->weapon_index)
			{
				found_user_index = user_index;
				break;
			}
		}
	}

	return found_user_index;
}

bool first_person_weapon_is_visible(long user_index, long weapon_index)
{
	bool visible = false;

	if (user_index != NONE)
	{
		long weapon_slot = first_person_weapon_get_weapon_slot(user_index, weapon_index);
		if (weapon_slot != NONE)
		{
			struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
			visible = TEST_BIT(weapon_data->flags, _weapon_visible_bit);
		}
	}

	return visible;
}

bool first_person_weapon_validate_weapon_index(long user_index, long weapon_index)
{
	bool valid = false;

	if (user_index != NONE)
	{
		long weapon_slot = first_person_weapon_get_weapon_slot(user_index, weapon_index);
		if (weapon_slot != NONE)
		{
			valid = true;
		}
	}

	return valid;
}

short first_person_weapon_get_markers_by_string_id_render(
	long weapon_index,
	string_id name,
	object_marker *markers,
	short maximum_marker_count)
{
	long user_index = first_person_weapon_get_user_index(weapon_index);
	if (render.user_index == user_index)
	{
		return first_person_weapon_get_markers_by_string_id(weapon_index, name, markers, maximum_marker_count);
	}
	return 0;
}

short first_person_weapon_get_markers_by_string_id(
	long weapon_index,
	string_id name,
	object_marker *markers,
	short maximum_marker_count)
{
	short marker_count = 0;
	weapon_datum *weapon = weapon_try_and_get(weapon_index);

	if (weapon != NULL)
	{
		long user_index = first_person_weapon_get_user_index(weapon_index);
		if (user_index != NONE && director_get_perspective(user_index) == _director_perspective_first_person)
		{
			long weapon_slot = first_person_weapon_get_weapon_slot(user_index, weapon_index);
			if (weapon_slot != NONE)
			{
				struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
				first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

				if (name != _string_id_flashlight)
				{
					struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
					weapon_first_person_interface_definition *first_person_interface = weapon_get_first_person_interface(weapon_definition, first_person_weapon->player_character_type);

					if (first_person_interface)
					{
						long first_person_render_model_index = first_person_interface->model.index;
						long first_person_animation_graph_index = first_person_interface->animations.index;

						if (TEST_BIT(weapon_data->flags, _weapon_node_table_valid_bit) &&
							first_person_render_model_index != NONE &&
							first_person_animation_graph_index != NONE)
						{
							marker_count = (short)render_model_get_markers_by_name(
								first_person_render_model_index,
								name,
								NULL,
								weapon_data->weapon_node_remapping_table_count,
								weapon_data->weapon_node_remapping_table,
								MAXIMUM_NODES_PER_FIRST_PERSON_MODEL,
								weapon_data->node_matrices,
								false,
								markers,
								maximum_marker_count);
						}
					}
				}

				if (marker_count == 0 && name == _string_id_flashlight)
				{
					s_game_globals *game_globals = scenario_get_game_globals();
					s_game_globals_player_representation *representation = TAG_BLOCK_GET_ELEMENT(
						&game_globals->player_representation,
						first_person_weapon->player_character_type,
						s_game_globals_player_representation);
					long hands_render_model_index = representation->first_person_hands.index;

					if (TEST_BIT(weapon_data->flags, _arm_node_table_valid_bit) && hands_render_model_index != NONE)
					{
						marker_count = (short)render_model_get_markers_by_name(
							hands_render_model_index,
							name,
							NULL,
							weapon_data->hands_node_remapping_table_count,
							weapon_data->hands_node_remapping_table,
							MAXIMUM_NODES_PER_FIRST_PERSON_MODEL,
							weapon_data->node_matrices,
							false,
							markers,
							maximum_marker_count);
					}
				}

				for (long marker_index = 0; marker_index < marker_count; marker_index++)
				{
					matrix4x3_multiply(
						&first_person_weapon->estimated_root_matrix,
						&markers[marker_index].matrix,
						&markers[marker_index].matrix);
				}
			}
		}
	}

	return marker_count;
}

bool first_person_weapon_adjust_light(
	long object_index,
	string_id marker_name,
	real_point3d *position,
	real_vector3d *forward,
	real_vector3d *up)
{
	long parent_object_index = object_get_ultimate_parent(object_index);
	long user_index = player_index_from_unit_index(parent_object_index) == NONE
		? NONE
		: player_get(player_index_from_unit_index(parent_object_index))->user_index;
	bool adjusted = false;

	if (user_index != NONE)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		long weapon_slot = first_person_weapon_get_weapon_slot(user_index, object_index);
		if (weapon_slot == NONE)
		{
			weapon_slot = k_first_person_primary_weapon;
		}
		/* an original bug: weapon_slot is not used, so the light of the secondary weapon sits on the primary weapon */
		first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, k_first_person_primary_weapon);

		if (TEST_BIT(weapon_data->flags, _weapon_visible_bit))
		{
			object_marker marker;
			if (first_person_weapon_get_markers_by_string_id(weapon_data->weapon_index, marker_name, &marker, 1) != 0)
			{
				*position = marker.matrix.position;
				*forward = marker.matrix.forward;
				*up = marker.matrix.up;
				adjusted = true;
			}
		}
	}

	return adjusted;
}

real_matrix4x3 const *first_person_weapon_get_camera_relative_node_matrix(
	long user_index,
	long weapon_index,
	short node_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	long weapon_slot = first_person_weapon_get_weapon_slot(user_index, weapon_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
#ifdef DEBUG
	short node_count = weapon_data->animation_manager.get_node_count();
#endif

	match_assert(THIS_FILE, 984, node_index>=0 && node_index<node_count);
	match_assert(THIS_FILE, 987, node_index>=0 && node_index<MAXIMUM_NODES_PER_FIRST_PERSON_MODEL);
	return &weapon_data->node_matrices[node_index];
}

void first_person_weapon_get_worldspace_node_matrix(
	long user_index,
	long weapon_index,
	short node_index,
	real_matrix4x3 *node_matrix)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	long weapon_slot = first_person_weapon_get_weapon_slot(user_index, weapon_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
#ifdef DEBUG
	short node_count = weapon_data->animation_manager.get_node_count();
#endif

	match_assert(THIS_FILE, 1003, node_index>=0 && node_index<node_count);
	match_assert(THIS_FILE, 1006, node_index>=0 && node_index<MAXIMUM_NODES_PER_FIRST_PERSON_MODEL);
	match_assert(THIS_FILE, 1007, node_matrix);
	matrix4x3_multiply(&first_person_weapon->estimated_root_matrix, &weapon_data->node_matrices[node_index], node_matrix);
}

void first_person_weapon_apply_camera_effect(long user_index, real_matrix4x3 *camera_offset_matrix)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	if (first_person_weapon->camera_control_node != NONE && TEST_BIT(first_person_weapon->flags, _first_person_camera_matrix_ready_bit))
	{
		matrix4x3_multiply(camera_offset_matrix, &first_person_weapon->camera_control_offset_matrix, camera_offset_matrix);
	}
}

void first_person_weapons_handle_deleted_object(long object_index)
{
	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			if (first_person_weapon->weapon[weapon_slot].weapon_index == object_index)
			{
				first_person_weapon_switch_weapons(user_index, weapon_slot);
			}
		}

		match_assert(THIS_FILE, 1050, first_person_weapon->unit_index!=object_index);
	}
}

static first_person_weapon *first_person_weapon_get(long user_index)
{
	match_assert(THIS_FILE, 1061, user_index>=0 && user_index<k_number_of_users);
	return &first_person_weapons[user_index];
}

static first_person_weapon_data *first_person_weapon_get_weapon_data(struct first_person_weapon *first_person_weapon, long weapon_slot)
{
	match_assert(THIS_FILE, 1069, weapon_slot>=0 && weapon_slot<k_first_person_max_weapons);
	return &first_person_weapon->weapon[weapon_slot];
}

static long first_person_weapon_get_weapon_slot(long user_index, long weapon_index)
{
	long found_weapon_slot = NONE;

	if (user_index != NONE)
	{
		first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
			if (weapon_data->weapon_index == weapon_index)
			{
				found_weapon_slot = weapon_slot;
				break;
			}
		}
	}

	return found_weapon_slot;
}

void first_person_primary_animation_event_callback(long user_index, real frame_time, s_animation_key_event const *key_event)
{
	handle_first_person_animation_event_callback(user_index, frame_time, key_event, k_first_person_primary_weapon);
}

static void handle_first_person_animation_event_callback(
	long user_index,
	real frame_time,
	s_animation_key_event const *key_event,
	long weapon_slot)
{
	match_assert(THIS_FILE, 1496, user_index!=NONE);
	match_assert(THIS_FILE, 1497, key_event!=0);

	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	if (first_person_weapon != NULL &&
		key_event->type == _animation_event_sound_trigger &&
		key_event->sound_or_effect_index != NONE &&
		(director_get_perspective(user_index) == _director_perspective_first_person ||
			!TEST_BIT(key_event->flags, _key_event_first_person_only_bit)))
	{
		first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
		weapon_data->current_sound_index = object_impulse_sound_new(
			weapon_data->weapon_index,
			key_event->sound_or_effect_index,
			NONE,
			global_origin3d,
			global_forward3d,
			1.0f);
		weapon_data->current_sound_state = (short)weapon_data->animation_manager.get_state_name();
	}
}

void first_person_secondary_animation_event_callback(long user_index, real frame_time, s_animation_key_event const *key_event)
{
	handle_first_person_animation_event_callback(user_index, frame_time, key_event, k_first_person_secondary_weapon);
}

static void first_person_weapon_update(long user_index)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	if (first_person_weapon->unit_index != NONE)
	{
		unit_datum *unit = unit_get(first_person_weapon->unit_index);
		string_id weapon_class_name = first_person_weapon_get_weapon_class_name(user_index);

		real maximum_position_acceleration = 72.0f;
		real maximum_position_velocity = 15.0f;
		real maximum_turning_acceleration = 27.0f;
		real maximum_turning_velocity = 6.0f;

		first_person_weapon_data *primary_weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, k_first_person_primary_weapon);
		if (primary_weapon_data != NULL && primary_weapon_data->weapon_index != NONE)
		{
			weapon_datum *primary_weapon = weapon_get(primary_weapon_data->weapon_index);
			struct weapon_definition *weapon_definition = weapon_definition_get(primary_weapon->definition_index);

			if (weapon_definition->weapon.first_person_movement_max_acceleration != 0.0f)
			{
				maximum_position_acceleration = weapon_definition->weapon.first_person_movement_max_acceleration;
			}
			if (weapon_definition->weapon.first_person_movement_max_velocity != 0.0f)
			{
				maximum_position_velocity = weapon_definition->weapon.first_person_movement_max_velocity;
			}
			if (weapon_definition->weapon.first_person_turning_max_acceleration != 0.0f)
			{
				maximum_turning_acceleration = weapon_definition->weapon.first_person_turning_max_acceleration;
			}
			if (weapon_definition->weapon.first_person_turning_max_velocity != 0.0f)
			{
				maximum_turning_velocity = weapon_definition->weapon.first_person_turning_max_velocity;
			}
		}

		accelerate_to_position(
			&first_person_weapon->position.i,
			&first_person_weapon->position_velocity.i,
			unit->unit.throttle.i,
			game_tick_length(),
			maximum_position_acceleration,
			maximum_position_velocity,
			-1.0f,
			1.0f,
			false);
		accelerate_to_position(
			&first_person_weapon->position.j,
			&first_person_weapon->position_velocity.j,
			unit->unit.throttle.j,
			game_tick_length(),
			maximum_position_acceleration,
			maximum_position_velocity,
			-1.0f,
			1.0f,
			false);

		{
			real_vector2d turning;
			turning.i = PIN(first_person_weapon->facing_angles_delta.yaw / game_tick_length(), -1.0f, 1.0f);
			turning.j = PIN(-first_person_weapon->facing_angles_delta.pitch / game_tick_length(), -1.0f, 1.0f);

			accelerate_to_position(
				&first_person_weapon->turning.i,
				&first_person_weapon->turning_velocity.i,
				turning.i,
				game_tick_length(),
				maximum_turning_acceleration,
				maximum_turning_velocity,
				-1.0f,
				1.0f,
				false);
			accelerate_to_position(
				&first_person_weapon->turning.j,
				&first_person_weapon->turning_velocity.j,
				turning.j,
				game_tick_length(),
				maximum_turning_acceleration,
				maximum_turning_velocity,
				-1.0f,
				1.0f,
				false);
		}

		{
			real_euler_angles2d const *player_facing = player_control_get_facing_angles(user_index);
			match_assert(THIS_FILE, 1603, player_facing);

			if (TEST_BIT(first_person_weapon->flags, _first_person_facing_valid_bit))
			{
				first_person_weapon->facing_angles_delta.yaw = signed_angular_difference(first_person_weapon->facing_angles.yaw, player_facing->yaw);
				first_person_weapon->facing_angles_delta.pitch = signed_angular_difference(first_person_weapon->facing_angles.pitch, player_facing->pitch);
			}
			else
			{
				first_person_weapon->facing_angles_delta = *global_zero_angles2d;
			}
			first_person_weapon->facing_angles = *player_facing;
			SET_BIT(first_person_weapon->flags, _first_person_facing_valid_bit, true);
		}

		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

			if (weapon_data->ticks_until_automatic_firing_may_stop > 0)
			{
				weapon_data->ticks_until_automatic_firing_may_stop = weapon_data->ticks_until_automatic_firing_may_stop - 1;
			}

			{
				bool visible = false;
				if (first_person_weapon->unit_index != NONE && weapon_data->weapon_index != NONE)
				{
					visible = director_get_perspective(user_index) == _director_perspective_first_person;
					visible = visible && weapon_data->animation_manager.valid();
					if (debug_first_person_models)
					{
						visible = true;
					}
				}
				first_person_weapon_set_visibility(user_index, weapon_slot, visible);
			}

			if (weapon_data->weapon_index != NONE)
			{
				weapon_datum *weapon = weapon_get(weapon_data->weapon_index);
				{
					c_animation_channel const *state_channel = weapon_data->animation_manager.get_animation_channel();
					s_weapon_orientations *weapon_orientations = first_person_get_weapon_orientations(user_index, weapon_slot);

					if (weapon_data->animation_manager.update_state_animation(
							weapon_slot == k_first_person_primary_weapon ? first_person_primary_animation_event_callback : first_person_secondary_animation_event_callback,
							user_index,
							weapon_data->node_orientations_count,
							weapon_orientations->original_node_orientations,
							weapon_orientations->node_orientations))
					{
						unsigned long flags = state_channel->state_flags();
						if (TEST_BIT(flags, _animation_state_reached_last_frame_bit) ||
							TEST_BIT(flags, _animation_state_change_requested_bit))
						{
							first_person_weapon_next_state(user_index, weapon_slot);
						}
					}
				}

				{
					real throttle_magnitude = magnitude3d(&unit->unit.throttle);
					bool moving = throttle_magnitude > 0.1f;
					bool sprinting = moving && unit_is_sprinting(first_person_weapon->unit_index);
					if (unit_is_flying_through_air(first_person_weapon->unit_index))
					{
						moving = false;
						sprinting = false;
					}

					if (sprinting)
					{
						c_animation_id animation_id = weapon_data->animation_manager.find_parallel_impulse(_string_id_sprint);
						if (!animation_id.valid())
						{
							sprinting = false;
						}
					}

					if (weapon_data->moving_channel.valid())
					{
						if (moving && !sprinting)
						{
							real animation_speed = PIN(throttle_magnitude, 0.5f, 1.0f);
							weapon_data->moving_channel.set_playback_speed(animation_speed);
						}
						else if (moving || sprinting)
						{
							weapon_data->moving_channel.set_playback_speed(1.0f);
						}

						weapon_data->animation_manager.update_animation_channel(&weapon_data->moving_channel, NULL, 0);

						bool stop_animation = false;
						if (!moving && !sprinting)
						{
							stop_animation = true;
						}
						else
						{
							string_id impulse_name = weapon_data->moving_channel.get_impulse_name();
							if (sprinting && impulse_name != _string_id_sprint)
							{
								stop_animation = true;
							}
							else if (!sprinting && impulse_name == _string_id_sprint)
							{
								stop_animation = true;
							}
						}

						if (stop_animation)
						{
							weapon_data->moving_channel.reset();
							if (!moving && !sprinting && weapon_data->animation_manager.get_state_name() == _string_id_idle)
							{
								first_person_weapon_start_interpolation(user_index, weapon_slot, k_standard_interpolation_time);
							}
						}
					}

					if ((moving || sprinting) && !weapon_data->moving_channel.valid())
					{
						if (sprinting)
						{
							weapon_data->animation_manager.setup_animation_channel_by_parallel_impulse(
								&weapon_data->moving_channel,
								weapon_class_name,
								_string_id_current,
								_string_id_sprint,
								k_animation_playback_default_flags);
							first_person_weapon_start_interpolation(user_index, weapon_slot, k_standard_interpolation_time / 2.0f);
						}
						else if (moving)
						{
							weapon_data->animation_manager.setup_animation_channel_by_parallel_impulse(
								&weapon_data->moving_channel,
								weapon_class_name,
								_string_id_current,
								_string_id_moving,
								k_animation_playback_default_flags | FLAG(_animation_playback_delay_start_bit));
							first_person_weapon_start_interpolation(user_index, weapon_slot, k_standard_interpolation_time / 2.0f);
						}
					}
				}

				if (weapon_data->jitter_channel.valid())
				{
					if (weapon_data->animation_manager.get_state_name() == _string_id_overcharged)
					{
						weapon_data->animation_manager.setup_animation_channel_by_parallel_impulse(
							&weapon_data->jitter_channel,
							weapon_class_name,
							_string_id_current,
							_string_id_overcharged_jitter,
							k_animation_playback_default_flags | FLAG(_animation_playback_delay_start_bit));
						real animation_time = weapon_data->jitter_channel.get_animation_time();
						animation_time += 2.0f * game_tick_length() * (1.0f + weapon->weapon.overcharged);
						animation_time = fmod(animation_time, weapon_data->jitter_channel.get_animation_duration());
						weapon_data->jitter_channel.set_animation_time(animation_time);
					}
					else
					{
						weapon_data->jitter_channel.reset();
					}
				}

				{
					real const maximum_acceleration = 9.0f;
					real const maximum_velocity = 6.0f;
					accelerate_to_position(
						&weapon_data->firing_push_back,
						&weapon_data->firing_push_back_velocity,
						0.0f,
						game_tick_length(),
						maximum_acceleration,
						maximum_velocity,
						0.0f,
						1.0f,
						false);
				}
				if (weapon_data->firing_push_back == 1.0f)
				{
					weapon_data->firing_push_back_velocity = 0.0f;
				}

				weapon_data->animation_manager.update_interpolators();

				if (player_control_get_target_autoaim_level(user_index) == 0.0f &&
					player_control_get_zoom_level(user_index) == NONE &&
					weapon_data->firing_push_back == 0.0f &&
					first_person_weapon->position.i == 0.0f &&
					first_person_weapon->position.j == 0.0f &&
					first_person_weapon->turning.i == 0.0f &&
					first_person_weapon->turning.j == 0.0f)
				{
					if (weapon_data->animation_manager.get_state_name() == _string_id_idle)
					{
						s_game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(
							&scenario_get_game_globals()->player_information,
							0,
							s_game_globals_player_information);

						if (weapon_data->ticks_until_pose == 0)
						{
							real pose_time = _real_random_range(
								get_local_random_seed_address(),
								NULL,
								THIS_FILE,
								1840,
								player_information->first_person_idle_time_lower_bound,
								player_information->first_person_idle_time_upper_bound);
							weapon_data->ticks_until_pose = (short)game_seconds_to_ticks_round(pose_time);
						}

						weapon_data->ticks_idle = weapon_data->ticks_idle + 1;
						if (weapon_data->ticks_idle > weapon_data->ticks_until_pose)
						{
							weapon_data->ticks_until_pose = 0;
							if (_real_random(get_local_random_seed_address(), NULL, THIS_FILE, 1850) >= player_information->first_person_idle_skip_fraction)
							{
								first_person_weapon_set_state(user_index, weapon_slot, _string_id_posing, true);
							}
						}
					}
					else
					{
						weapon_data->ticks_idle = 0;
					}
				}
				else
				{
					weapon_data->ticks_idle = 0;
					if (weapon_data->animation_manager.get_state_name() == _string_id_posing)
					{
						first_person_weapon_set_state(user_index, weapon_slot, _string_id_idle, true);
					}
				}

				if (TEST_BIT(weapon_data->flags, _weapon_visible_bit))
				{
					first_person_weapon_build_node_matrices(user_index, weapon_slot);
				}
			}

			weapon_data->ticks_until_predict = weapon_data->ticks_until_predict - 1;
			if (weapon_data->ticks_until_predict <= 0 && !cinematic_in_progress())
			{
				first_person_weapon_predict(user_index, weapon_slot);
			}
		}

		if (!TEST_BIT(first_person_weapon->weapon[k_first_person_primary_weapon].flags, _weapon_visible_bit) &&
			!TEST_BIT(first_person_weapon->weapon[k_first_person_secondary_weapon].flags, _weapon_visible_bit))
		{
			SET_BIT(first_person_weapon->flags, _first_person_facing_valid_bit, false);
		}

		if (first_person_weapon->overlay_interpolator.enabled())
		{
			first_person_weapon->overlay_interpolator.update();
		}
	}
}

static s_weapon_orientations *first_person_get_weapon_orientations(long user_index, long weapon_slot)
{
	match_assert(THIS_FILE, 272, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 273, weapon_slot>=0 && weapon_slot<k_first_person_max_weapons);
	return &first_person_weapon_orientations[user_index].weapon_orientations[weapon_slot];
}

static string_id first_person_weapon_get_weapon_class_name(long user_index)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	string_id weapon_class = _string_id_any;

	if (first_person_weapon->unit_index != NONE && unit_is_dual_wielding(first_person_weapon->unit_index))
	{
		weapon_class = _string_id_dual;
	}

	return weapon_class;
}

static void first_person_weapon_next_state(long user_index, long weapon_slot)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
	weapon_datum *weapon = weapon_get(weapon_data->weapon_index);
	struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	string_id new_state = _string_id_invalid;
	bool reset_sounds = false;

	switch (weapon_data->animation_manager.get_state_name())
	{
	case _string_id_fire_1:
	case _string_id_fire_2:
		if (weapon_definition->weapon.flags.test(_weapon_loop_first_person_firing_animation_bit) && weapon_data->ticks_until_automatic_firing_may_stop > 0)
		{
		}
		else
		{
			new_state = _string_id_idle;
		}
		if (weapon_definition->weapon.weapon_type == _weapon_type_plasma_pistol && weapon_data->animation_manager.get_state_name() == _string_id_fire_2)
		{
			new_state = _string_id_overheated;
		}
		break;

	case _string_id_idle:
	case _string_id_melee:
	case _string_id_ready:
	case _string_id_posing:
	case _string_id_light_on:
	case _string_id_o_h_exit:
	case _string_id_light_off:
	case _string_id_misfire_1:
	case _string_id_misfire_2:
	case _string_id_reload_full:
	case _string_id_melee_lunge:
	case _string_id_reload_exit:
	case _string_id_reload_empty:
	case _string_id_melee_3rdhit:
	case _string_id_throw_grenade:
	case _string_id_melee_strike_1:
	case _string_id_melee_strike_2:
	case _string_id_melee_strike_3:
	case _string_id_melee_strike_4:
	case _string_id_melee_1sthit2idle:
	case _string_id_melee_2ndhit2idle:
	case _string_id_melee_lunge_airborne:
		new_state = _string_id_idle;
		break;

	case _string_id_melee_1sthit:
		new_state = _string_id_melee_1sthit2idle;
		break;

	case _string_id_melee_2ndhit:
		new_state = _string_id_melee_2ndhit2idle;
		break;

	case _string_id_melee_dash:
		new_state = _string_id_melee_lunge;
		break;

	case _string_id_melee_dash_airborne:
		new_state = _string_id_melee_lunge_airborne;
		break;

	case _string_id_overheating:
	case _string_id_throw_overheated:
	case _string_id_ready_overheated:
		new_state = _string_id_overheated;
		break;

	case _string_id_overheated:
		if (!unit_weapon_in_overheated_loop(first_person_weapon->unit_index, weapon_slot))
		{
			new_state = _string_id_o_h_exit;
		}
		break;

	case _string_id_put_away:
		weapon_data->animation_manager.pause_playback(true);
		break;

	case _string_id_reload_enter:
	case _string_id_reload_continue_full:
	case _string_id_reload_continue_empty:
		new_state = _string_id_reload_exit;
		break;
	}

	if (new_state != _string_id_invalid)
	{
		first_person_weapon_set_state(user_index, weapon_slot, new_state, reset_sounds);
	}
}

static void first_person_weapon_set_state(long user_index, long weapon_slot, string_id new_state, bool reset_sounds)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

	if (first_person_weapon->unit_index != NONE && weapon_data->weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_data->weapon_index);
		struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		string_id current_state = weapon_data->animation_manager.get_state_name();
		string_id weapon_class_name = first_person_weapon_get_weapon_class_name(user_index);

		switch (new_state)
		{
		case _string_id_ready:
			if (current_state == _string_id_ready)
			{
				new_state = _string_id_invalid;
			}
			break;

		case _string_id_ready_overheated:
			if (current_state == _string_id_ready_overheated)
			{
				new_state = _string_id_invalid;
			}
			break;

		case _string_id_light_on:
		case _string_id_light_off:
			if (current_state != _string_id_idle && current_state != _string_id_posing)
			{
				new_state = _string_id_invalid;
			}
			break;

		case _string_id_fire_1:
			if (current_state == _string_id_fire_1 && weapon_definition->weapon.flags.test(_weapon_loop_first_person_firing_animation_bit))
			{
				new_state = _string_id_invalid;
			}
			break;
		}

		if (new_state != _string_id_invalid)
		{
			bool reset_interpolation = false;
			real interpolation_time = k_standard_interpolation_time;

			switch (new_state)
			{
			case _string_id_ready:
			case _string_id_fire_1:
			case _string_id_fire_2:
			case _string_id_misfire_1:
			case _string_id_misfire_2:
			case _string_id_overheated:
			case _string_id_reload_exit:
			case _string_id_ready_overheated:
				interpolation_time = 0.0f;
				break;

			case _string_id_melee:
			case _string_id_reload_full:
			case _string_id_reload_empty:
			case _string_id_melee_1sthit:
			case _string_id_reload_enter:
			case _string_id_melee_strike_1:
			case _string_id_melee_strike_2:
			case _string_id_melee_strike_3:
			case _string_id_melee_strike_4:
				interpolation_time = k_standard_interpolation_time / 2.0f;
				break;
			}

			switch (new_state)
			{
			case _string_id_melee:
			case _string_id_ready:
			case _string_id_melee_1sthit:
			case _string_id_melee_2ndhit:
			case _string_id_melee_3rdhit:
			case _string_id_melee_strike_1:
			case _string_id_melee_strike_2:
			case _string_id_melee_strike_3:
			case _string_id_melee_strike_4:
			case _string_id_ready_overheated:
				reset_interpolation = true;
				break;
			}

			if (reset_interpolation)
			{
				first_person_weapon_reset_interpolation(user_index, weapon_slot);
			}

			if (interpolation_time > 0.0f)
			{
				first_person_weapon_start_interpolation(user_index, weapon_slot, interpolation_time);
			}

			unsigned long playback_flags = k_animation_playback_default_flags;
			if (weapon_class_name == _string_id_dual)
			{
				if (weapon_slot == k_first_person_primary_weapon)
				{
					playback_flags |= FLAG(_animation_playback_right_arm_sounds_allowed_bit);
				}
				else
				{
					playback_flags |= FLAG(_animation_playback_left_arm_sounds_allowed_bit);
				}
			}

			if (weapon_data->animation_manager.set_goal(
					_string_id_current,
					weapon_class_name,
					_string_id_default,
					new_state,
					FLAG(_allow_default_state_bit) | FLAG(_ignore_weapon_bit),
					playback_flags) &&
				reset_sounds &&
				weapon_data->current_sound_index != NONE &&
				weapon_data->current_sound_state != _string_id_overheating)
			{
				game_sound_impulse_stop(weapon_data->current_sound_index);
				weapon_data->current_sound_index = NONE;
				weapon_data->current_sound_state = NONE;
			}
		}
	}
}

static void first_person_weapon_start_interpolation(long user_index, long weapon_slot, real interpolation_time)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

	match_assert(THIS_FILE, 1455, interpolation_time>0.0f);

	if (TEST_BIT(first_person_weapon->flags, _first_person_node_orientations_valid_bit))
	{
		s_weapon_orientations *weapon_orientations = first_person_get_weapon_orientations(user_index, weapon_slot);
		csmemcpy(
			weapon_orientations->original_node_orientations,
			weapon_orientations->node_orientations,
			weapon_data->node_orientations_count * sizeof(real_orientation));

		if (interpolation_time >= weapon_data->animation_manager.animation_interpolator()->get_time_remaining())
		{
			weapon_data->animation_manager.animation_interpolator()->set_status(true, interpolation_time);
		}
	}
}

static void first_person_weapon_reset_interpolation(long user_index, long weapon_slot)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

	weapon_data->animation_manager.animation_interpolator()->disable();
}

static void first_person_weapon_build_node_matrices(long user_index, long weapon_slot)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);
	long weapon_index = weapon_data->weapon_index;

	if (weapon_index != NONE)
	{
		s_game_globals_player_representation *player_representation = TAG_BLOCK_GET_ELEMENT(
			&scenario_get_game_globals()->player_representation,
			first_person_weapon->player_character_type,
			s_game_globals_player_representation);
		weapon_datum *weapon = weapon_get(weapon_index);
		struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
		weapon_first_person_interface_definition *first_person_weapon_interface = weapon_get_first_person_interface(weapon_definition, first_person_weapon->player_character_type);

		match_assert(THIS_FILE, 1920, first_person_weapon_interface);

		render_model_definition *weapon_model = render_model_definition_get(first_person_weapon_interface->model.index);
		render_model_definition *hands_model = render_model_definition_get(player_representation->first_person_hands.index);
		c_animation_manager *animation_manager = &weapon_data->animation_manager;
		c_animation_channel temp_channel;

		if (weapon_data->weapon_node_remapping_table_count != weapon_model->nodes.count ||
			weapon_data->hands_node_remapping_table_count != hands_model->nodes.count)
		{
			first_person_weapon_switch_weapons(user_index, weapon_slot);
		}

		match_assert(THIS_FILE, 1933, TEST_BIT(weapon_data->flags, _weapon_node_table_valid_bit));
		match_assert(THIS_FILE, 1934, weapon_data->weapon_node_remapping_table_count==weapon_model->nodes.count);
		match_assert(THIS_FILE, 1936, TEST_BIT(weapon_data->flags, _arm_node_table_valid_bit));
		match_assert(THIS_FILE, 1937, weapon_data->hands_node_remapping_table_count==hands_model->nodes.count);

		weapon_data->node_orientations_count = weapon_data->animation_manager.get_node_count();
		s_weapon_orientations *weapon_orientations = first_person_get_weapon_orientations(user_index, weapon_slot);

		for (long orientation_index = 0; orientation_index < weapon_data->node_orientations_count; orientation_index++)
		{
			weapon_orientations->node_orientations[orientation_index] = *global_identity_orientation;
		}

		for (short model_node_index = 0; model_node_index < weapon_model->nodes.count; model_node_index++)
		{
			render_model_node *node = TAG_BLOCK_GET_ELEMENT(
				&weapon_model->nodes,
				model_node_index,
				render_model_node);
			short animation_graph_node_index = (short)weapon_data->weapon_node_remapping_table[model_node_index];
			if (animation_graph_node_index != NONE)
			{
				match_assert(
					THIS_FILE,
					1959,
					animation_graph_node_index>=0 && animation_graph_node_index<weapon_data->node_orientations_count);
				weapon_orientations->node_orientations[animation_graph_node_index].rotation = node->default_rotation;
				weapon_orientations->node_orientations[animation_graph_node_index].translation = node->default_translation;
				weapon_orientations->node_orientations[animation_graph_node_index].scale = 1.0f;
			}
		}

		for (short model_node_index = 0; model_node_index < hands_model->nodes.count; model_node_index++)
		{
			render_model_node *node = TAG_BLOCK_GET_ELEMENT(
				&hands_model->nodes,
				model_node_index,
				render_model_node);
			short animation_graph_node_index = (short)weapon_data->hands_node_remapping_table[model_node_index];
			if (animation_graph_node_index != NONE)
			{
				match_assert(
					THIS_FILE,
					1978,
					animation_graph_node_index>=0 && animation_graph_node_index<weapon_data->node_orientations_count);
				weapon_orientations->node_orientations[animation_graph_node_index].rotation = node->default_rotation;
				weapon_orientations->node_orientations[animation_graph_node_index].translation = node->default_translation;
				weapon_orientations->node_orientations[animation_graph_node_index].scale = 1.0f;
			}
		}

		if (weapon_data->animation_manager.valid())
		{
			bool enable_overlays = true;

			if (!debug_first_person_hide_base)
			{
				animation_manager->get_node_orientations(
					NULL,
					1.0f,
					NULL,
					weapon_data->node_orientations_count,
					weapon_orientations->node_orientations,
					NULL,
					0);
			}

			object_apply_function_overlay_node_orientations(
				weapon_index,
				weapon_model,
				animation_manager,
				NULL,
				weapon_data->node_orientations_count,
				weapon_orientations->node_orientations);

			c_model_animation const *state_anim = animation_manager->get_current_state_animation();
			if (state_anim != NULL && TEST_BIT(state_anim->playback_flags, _disable_weapon_aiming_screen_bit))
			{
				enable_overlays = false;
			}

			first_person_weapon->overlay_interpolator.set_status(enable_overlays, enable_overlays ? 0.4f : 0.2f);

			if (first_person_weapon->overlay_interpolator.enabled())
			{
				real overlay_application_rate = first_person_weapon->overlay_interpolator.get_ratio();
				if (overlay_application_rate > 0.0001f)
				{
					if (!debug_first_person_hide_movement && weapon_data->moving_channel.valid())
					{
						weapon_data->moving_channel.apply_weighted_node_orientations(
							NULL,
							overlay_application_rate,
							NULL,
							weapon_data->node_orientations_count,
							weapon_orientations->node_orientations,
							NULL,
							0);
					}

					if (!debug_first_person_hide_jitter && weapon_data->jitter_channel.valid())
					{
						weapon_data->jitter_channel.apply_weighted_node_orientations(
							NULL,
							(0.5f + weapon->weapon.overcharged) * overlay_application_rate,
							NULL,
							weapon_data->node_orientations_count,
							weapon_orientations->node_orientations,
							NULL,
							0);
					}

					bool pitch_and_turn_applied = false;
					if (!debug_first_person_hide_pitch_turn &&
						weapon_data->pitch_and_turn_id.valid() &&
						animation_manager->setup_animation_channel_by_index(
							&temp_channel,
							weapon_data->pitch_and_turn_id,
							0))
					{
						real yaw = first_person_weapon->turning.i;
						real pitch = first_person_weapon->facing_angles.pitch;
						temp_channel.apply_weighted_blend_screen_node_orientations(
							yaw,
							pitch,
							overlay_application_rate,
							NULL,
							weapon_data->node_orientations_count,
							weapon_orientations->node_orientations,
							NULL,
							0);
						pitch_and_turn_applied = true;
					}

					if (!debug_first_person_hide_overlay &&
						weapon_data->overlays_id.valid() &&
						animation_manager->setup_animation_channel_by_index(
							&temp_channel,
							weapon_data->overlays_id,
							0))
					{
						c_model_animation const *overlay_animation = temp_channel.get_animation();
						if (overlay_animation->get_frame_count() >= k_first_person_overlays_frame_count)
						{
							if (first_person_weapon->position.i > 0.0f)
							{
								temp_channel.set_frame_time(_first_person_overlay_move_forward);
								temp_channel.apply_weighted_node_orientations(
									NULL,
									overlay_application_rate * first_person_weapon->position.i,
									NULL,
									weapon_data->node_orientations_count,
									weapon_orientations->node_orientations,
									NULL,
									0);
							}
							else if (first_person_weapon->position.i < 0.0f)
							{
								temp_channel.set_frame_time(_first_person_overlay_move_backward);
								temp_channel.apply_weighted_node_orientations(
									NULL,
									-first_person_weapon->position.i * overlay_application_rate,
									NULL,
									weapon_data->node_orientations_count,
									weapon_orientations->node_orientations,
									NULL,
									0);
							}

							if (first_person_weapon->position.j > 0.0f)
							{
								temp_channel.set_frame_time(_first_person_overlay_move_left);
								temp_channel.apply_weighted_node_orientations(
									NULL,
									overlay_application_rate * first_person_weapon->position.j,
									NULL,
									weapon_data->node_orientations_count,
									weapon_orientations->node_orientations,
									NULL,
									0);
							}
							else if (first_person_weapon->position.j < 0.0f)
							{
								temp_channel.set_frame_time(_first_person_overlay_move_right);
								temp_channel.apply_weighted_node_orientations(
									NULL,
									-first_person_weapon->position.j * overlay_application_rate,
									NULL,
									weapon_data->node_orientations_count,
									weapon_orientations->node_orientations,
									NULL,
									0);
							}

							if (!pitch_and_turn_applied)
							{
								if (first_person_weapon->turning.i > 0.0f)
								{
									temp_channel.set_frame_time(_first_person_overlay_turn_left);
									temp_channel.apply_weighted_node_orientations(
										NULL,
										overlay_application_rate * first_person_weapon->turning.i,
										NULL,
										weapon_data->node_orientations_count,
										weapon_orientations->node_orientations,
										NULL,
										0);
								}
								else if (first_person_weapon->turning.i < 0.0f)
								{
									temp_channel.set_frame_time(_first_person_overlay_turn_right);
									temp_channel.apply_weighted_node_orientations(
										NULL,
										-first_person_weapon->turning.i * overlay_application_rate,
										NULL,
										weapon_data->node_orientations_count,
										weapon_orientations->node_orientations,
										NULL,
										0);
								}

								if (first_person_weapon->turning.j > 0.0f)
								{
									temp_channel.set_frame_time(_first_person_overlay_turn_down);
									temp_channel.apply_weighted_node_orientations(
										NULL,
										overlay_application_rate * first_person_weapon->turning.j,
										NULL,
										weapon_data->node_orientations_count,
										weapon_orientations->node_orientations,
										NULL,
										0);
								}
								else if (first_person_weapon->turning.j < 0.0f)
								{
									temp_channel.set_frame_time(_first_person_overlay_turn_up);
									temp_channel.apply_weighted_node_orientations(
										NULL,
										-first_person_weapon->turning.j * overlay_application_rate,
										NULL,
										weapon_data->node_orientations_count,
										weapon_orientations->node_orientations,
										NULL,
										0);
								}
							}

							if (weapon_data->firing_push_back > 0.0f)
							{
								temp_channel.set_frame_time(_first_person_overlay_firing_push_back);
								temp_channel.apply_weighted_node_orientations(
									NULL,
									overlay_application_rate * weapon_data->firing_push_back,
									NULL,
									weapon_data->node_orientations_count,
									weapon_orientations->node_orientations,
									NULL,
									0);
							}
						}
						else
						{
							error(
								_error_silent,
								"### first-person overlays animation has %d frames (needs to be %d)",
								overlay_animation->get_frame_count(),
								k_first_person_overlays_frame_count);
							weapon_data->overlays_id.clear();
						}
					}
				}
			}

			if (!debug_first_person_hide_ammo &&
				weapon_data->ammunition_id.valid() &&
				animation_manager->setup_animation_channel_by_index(
					&temp_channel,
					weapon_data->ammunition_id,
					0))
			{
				c_model_animation const *animation = temp_channel.get_animation();
				short rounds_loaded;

				if (weapon_definition->weapon.weapon_type == _weapon_type_needler &&
					(animation_manager->get_state_name() == _string_id_reload_empty ||
						animation_manager->get_state_name() == _string_id_reload_full))
				{
					rounds_loaded = weapon->weapon.magazines[0].rounds_loaded;
					short max_frame = weapon->weapon.magazines[0].original_time;
					short current_frame = max_frame - weapon->weapon.magazines[0].state_timer;
					if (current_frame >= k_needler_reload_start_ticks)
					{
						weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(
							&weapon_definition->weapon.magazines,
							0,
							weapon_magazine_definition);
						real delta = (real)(current_frame - k_needler_reload_start_ticks);
						real portion = CEILING(delta / 5.0f, 1.0f);
						short rounds_total = (short)weapon_get_rounds_total(weapon_index, 0, false);
						short rounds_when_reloaded = MIN(rounds_total, magazine_definition->rounds_loaded_maximum);
						real round_delta = (real)(rounds_when_reloaded - rounds_loaded);
						rounds_loaded += (short)(round_delta * portion);
					}
					temp_channel.set_frame_time((real)rounds_loaded);
					temp_channel.apply_node_orientations(
						NULL,
						NULL,
						weapon_data->node_orientations_count,
						weapon_orientations->node_orientations,
						NULL,
						0);
				}
				else
				{
					long rounds_to_show = PIN((long)weapon->weapon.magazines[0].rounds_loaded, 0, animation->get_frame_count() - 1);
					temp_channel.set_frame_time((real)rounds_to_show);
					temp_channel.apply_node_orientations(
						NULL,
						NULL,
						weapon_data->node_orientations_count,
						weapon_orientations->node_orientations,
						NULL,
						0);
				}
			}

			if (TEST_BIT(first_person_weapon->flags, _first_person_node_orientations_valid_bit) &&
				animation_manager->animation_interpolator()->enabled())
			{
				match_assert(
					THIS_FILE,
					2197,
					weapon_data->node_orientations_count==animation_manager->get_node_count());
				animation_manager->interpolate_node_orientations(
					(short)weapon_data->node_orientations_count,
					NULL,
					weapon_orientations->original_node_orientations,
					weapon_orientations->node_orientations);
			}
		}

		SET_BIT(first_person_weapon->flags, _first_person_node_orientations_valid_bit, true);

		real_matrix4x3 root_matrix;
		matrix4x3_translation(&root_matrix, &weapon_definition->weapon.first_person_weapon_offset);
		weapon_data->node_matrices_count = weapon_data->node_orientations_count;

		if (weapon_data->weapon_root_node_index != NONE && weapon_data->opposite_hand_node_index != NONE)
		{
			animation_manager->node_matrices_from_orientations_with_reparenting(
				weapon_data->node_matrices,
				weapon_orientations->node_orientations,
				&root_matrix,
				weapon_data->weapon_root_node_index,
				weapon_data->opposite_hand_node_index);
		}
		else
		{
			animation_manager->node_matrices_from_orientations(
				weapon_data->node_matrices,
				weapon_orientations->node_orientations,
				&root_matrix);
		}

		if (weapon_slot == k_first_person_primary_weapon)
		{
			if (first_person_weapon->camera_control_node != NONE)
			{
				first_person_weapon->camera_control_offset_matrix = weapon_data->node_matrices[first_person_weapon->camera_control_node];
				first_person_weapon->camera_control_offset_matrix.position.x -= weapon_definition->weapon.first_person_weapon_offset.x;
				first_person_weapon->camera_control_offset_matrix.position.y -= weapon_definition->weapon.first_person_weapon_offset.y;
				first_person_weapon->camera_control_offset_matrix.position.z -= weapon_definition->weapon.first_person_weapon_offset.z;
				SET_BIT(first_person_weapon->flags, _first_person_camera_matrix_ready_bit, true);
			}
			else
			{
				SET_BIT(first_person_weapon->flags, _first_person_camera_matrix_ready_bit, false);
			}
		}
	}
}

static void first_person_weapon_switch_weapons(long user_index, long weapon_slot)
{
	s_game_globals *globals = scenario_get_game_globals();
	first_person_weapon *fp_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);
	bool was_visible = TEST_BIT(weapon_data->flags, _weapon_visible_bit);

	if (was_visible)
	{
		first_person_weapon_set_visibility(user_index, weapon_slot, false);
	}

	first_person_weapon_set_weapon(user_index, weapon_slot, NONE);
	SET_BIT(fp_weapon->flags, _first_person_node_orientations_valid_bit, false);
	matrix4x3_identity(&fp_weapon->camera_control_offset_matrix);
	SET_BIT(fp_weapon->flags, _first_person_camera_matrix_ready_bit, false);
	weapon_data->node_matrices_count = 0;
	SET_BIT(weapon_data->flags, _arm_node_table_valid_bit, false);
	SET_BIT(weapon_data->flags, _weapon_node_table_valid_bit, false);

	if (fp_weapon->unit_index != NONE &&
		fp_weapon->player_character_type >= 0 &&
		fp_weapon->player_character_type < globals->player_representation.count)
	{
		s_game_globals_player_representation *representation = TAG_BLOCK_GET_ELEMENT(
			&globals->player_representation,
			fp_weapon->player_character_type,
			s_game_globals_player_representation);
		long weapon_index = unit_inventory_get_weapon(
			fp_weapon->unit_index,
			unit_get(fp_weapon->unit_index)->unit.current_weapon_set.weapon_indices[weapon_slot]);

		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
			weapon_first_person_interface_definition *first_person_interface = weapon_get_first_person_interface(weapon_definition, fp_weapon->player_character_type);

			if (first_person_interface)
			{
				if (first_person_interface->model.index != NONE &&
					first_person_interface->animations.index != NONE)
				{
					fp_weapon->overlay_interpolator.disable();
					weapon_data->animation_manager.reset_graph(first_person_interface->animations.index, NONE, false);

					if (weapon_slot == k_first_person_primary_weapon)
					{
						fp_weapon->camera_control_node = weapon_data->animation_manager.find_node(_string_id_camera_control);
					}

					if (representation->first_person_hands.index != NONE &&
						weapon_data->animation_manager.build_model_mapping_table(
							representation->first_person_hands.index,
							&weapon_data->hands_node_remapping_table_count,
							weapon_data->hands_node_remapping_table))
					{
						SET_BIT(weapon_data->flags, _arm_node_table_valid_bit, true);

						if (weapon_slot != k_first_person_primary_weapon)
						{
							long node_index;
							c_model_animation_graph const *graph = weapon_data->animation_manager.get_graph();
							for (node_index = 0; node_index < weapon_data->hands_node_remapping_table_count; node_index++)
							{
								long graph_node_index = weapon_data->hands_node_remapping_table[node_index];
								if (graph_node_index != NONE)
								{
									animation_graph_node *node = graph->get_node(graph_node_index);
									if (!TEST_BIT(node->model_flags, k_animation_node_model_left_arm_bit))
									{
										weapon_data->hands_node_remapping_table[node_index] = NONE;
									}
								}
							}
						}
					}

					if (weapon_data->animation_manager.build_model_mapping_table(
							first_person_interface->model.index,
							&weapon_data->weapon_node_remapping_table_count,
							weapon_data->weapon_node_remapping_table))
					{
						SET_BIT(weapon_data->flags, _weapon_node_table_valid_bit, true);
						weapon_data->weapon_root_node_index = NONE;
						weapon_data->opposite_hand_node_index = NONE;

						if (weapon_slot != k_first_person_primary_weapon && weapon_data->weapon_node_remapping_table_count != 0)
						{
							c_model_animation_graph const *graph = weapon_data->animation_manager.get_graph();
							long root_node_index = weapon_data->weapon_node_remapping_table[0];
							if (root_node_index != NONE)
							{
								animation_graph_node *node = graph->get_node(root_node_index);
								if (node->parent_node_index != NONE)
								{
									node = graph->get_node(node->parent_node_index);
									if (TEST_BIT(node->model_flags, k_animation_node_model_left_hand_bit))
									{
										weapon_data->opposite_hand_node_index = (short)graph->find_node_with_flags(FLAG(k_animation_node_model_right_hand_bit));
									}
									else
									{
										weapon_data->opposite_hand_node_index = (short)graph->find_node_with_flags(FLAG(k_animation_node_model_left_hand_bit));
									}

									if (weapon_data->opposite_hand_node_index != NONE)
									{
										weapon_data->weapon_root_node_index = (short)root_node_index;
									}
								}
							}
						}
					}

					if (TEST_BIT(weapon_data->flags, _weapon_node_table_valid_bit) &&
						TEST_BIT(weapon_data->flags, _arm_node_table_valid_bit))
					{
						string_id weapon_class = first_person_weapon_get_weapon_class_name(user_index);
						first_person_weapon_set_weapon(user_index, weapon_slot, weapon_index);
						weapon_data->firing_push_back = 0.0f;
						weapon_data->firing_push_back_velocity = 0.0f;
						weapon_data->ticks_idle = 0;
						first_person_weapon_set_state(user_index, weapon_slot, _string_id_idle, true);
						weapon_data->current_sound_index = NONE;
						weapon_data->current_sound_state = NONE;
						weapon_data->jitter_channel.reset();
						weapon_data->moving_channel.reset();
						weapon_data->overlays_id.clear();
						weapon_data->ammunition_id.clear();
						weapon_data->pitch_and_turn_id.clear();
						weapon_data->animation_manager.setup_animation_channel_by_parallel_impulse(
							&weapon_data->jitter_channel,
							weapon_class,
							_string_id_current,
							_string_id_overcharged_jitter,
							k_animation_playback_default_flags | FLAG(_animation_playback_delay_start_bit));
						weapon_data->overlays_id = weapon_data->animation_manager.find_parallel_impulse_animation_id(
							weapon_class,
							_string_id_current,
							_string_id_overlays);
						weapon_data->ammunition_id = weapon_data->animation_manager.find_parallel_impulse_animation_id(
							weapon_class,
							_string_id_current,
							_string_id_ammunition);
						weapon_data->pitch_and_turn_id = weapon_data->animation_manager.find_parallel_impulse_animation_id(
							weapon_class,
							_string_id_current,
							_string_id_pitch_and_turn);

						if (was_visible)
						{
							first_person_weapon_set_visibility(user_index, weapon_slot, true);
						}
					}
				}
			}
		}
	}

	first_person_weapon_predict(user_index, weapon_slot);
}

void first_person_weapon_detach_unit(long user_index)
{
	first_person_weapon_new_unit(user_index, NONE, _player_character_type_none);
}

void first_person_weapon_new_unit(long user_index, long unit_index, e_player_character_type character_type)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	if (first_person_weapon->unit_index != unit_index)
	{
		long weapon_slot;

		for (weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_set_visibility(user_index, weapon_slot, false);
		}

		SET_BIT(first_person_weapon->flags, _first_person_facing_valid_bit, false);
		first_person_weapon->unit_index = unit_index;
		first_person_weapon->player_character_type = character_type;

		for (weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_switch_weapons(user_index, weapon_slot);
		}
	}
}

static void first_person_weapon_set_visibility(long user_index, long weapon_slot, bool visible)
{
	struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

	if (visible != TEST_BIT(weapon_data->flags, _weapon_visible_bit))
	{
		if (visible)
		{
			match_assert(THIS_FILE, 2495, weapon_data->weapon_index!=NONE);
		}
		SET_BIT(weapon_data->flags, _weapon_visible_bit, visible);
	}
}

static void first_person_weapon_set_weapon(long user_index, long weapon_slot, long weapon_index)
{
	first_person_weapon *fp_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);

	if (weapon_index != weapon_data->weapon_index)
	{
		if (weapon_data->weapon_index != NONE)
		{
			effects_notify_first_person(user_index, weapon_data->weapon_index, false);
		}
		weapon_data->weapon_index = weapon_index;
		if (weapon_data->weapon_index != NONE)
		{
			effects_notify_first_person(user_index, weapon_data->weapon_index, true);
		}
	}
}

static void model_remap_node_matrices_to_match_animation_graph(
	long model_index,
	real_matrix4x3 const *root_matrix,
	real_matrix4x3 *model_node_matrices,
	long model_node_matrix_max_count,
	real_matrix4x3 const *animation_graph_node_matrices,
	long *model_node_indices_to_animation_node_indices)
{
	render_model_definition *model = render_model_definition_get(model_index);
	long model_node_matrix_count = model->nodes.count;

	if (model_node_matrix_count > model_node_matrix_max_count)
	{
		match_vwarn(
			THIS_FILE,
			2547,
			false,
			"too many nodes in the first-person model - must increase MAXIMUM_NODES_PER_FIRST_PERSON_MODEL and tell Bernie");
		model_node_matrix_count = model_node_matrix_max_count;
	}

	for (long model_node_matrix_index = 0; model_node_matrix_index < model_node_matrix_count; model_node_matrix_index++)
	{
		long graph_node_index = model_node_indices_to_animation_node_indices[model_node_matrix_index];
		if (graph_node_index != NONE)
		{
			if (root_matrix != NULL)
			{
				matrix4x3_multiply(root_matrix, &animation_graph_node_matrices[graph_node_index], &model_node_matrices[model_node_matrix_index]);
			}
			else
			{
				model_node_matrices[model_node_matrix_index] = animation_graph_node_matrices[graph_node_index];
			}
		}
	}
}

static void first_person_weapon_predict(long user_index, long weapon_slot)
{
	first_person_weapon *fp_weapon = first_person_weapon_get(user_index);
	first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(fp_weapon, weapon_slot);

	if (weapon_data->weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_data->weapon_index);
		weapon_definition *definition = weapon_definition_get(weapon->definition_index);
		predicted_resources_precache_all(&definition->weapon.predicted_resources);
	}
	weapon_data->ticks_until_predict = k_first_person_predict_ticks;
}

c_model_animation const *weapon_get_deterministic_first_person_animation(long weapon_index, string_id animation_name, long *out_sound_definition_index)
{
	c_model_animation const *result = NULL;
	weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
	long player_character_type = NONE;

	if (weapon->item.inventory_unit_index != NONE)
	{
		unit_datum *unit = unit_get(weapon->item.inventory_unit_index);
		if (unit->unit.player_index != NONE)
		{
			player_datum *player = player_get(unit->unit.player_index);
			player_character_type = player->configuration.appearance.player_character_type;
		}
	}

	if (player_character_type != NONE)
	{
		weapon_first_person_interface_definition *first_person_weapon_interface = weapon_get_first_person_interface(weapon_definition, player_character_type);

		if (first_person_weapon_interface && first_person_weapon_interface->animations.index != NONE)
		{
			c_animation_manager temporary_manager;
			if (temporary_manager.reset_graph(first_person_weapon_interface->animations.index, NONE, true))
			{
				string_id weapon_class = _string_id_current;
				if (weapon->item.inventory_unit_index != NONE && unit_is_dual_wielding(weapon->item.inventory_unit_index))
				{
					weapon_class = _string_id_dual;
				}
				result = temporary_manager.find_impulse_or_state_animation(weapon_class, _string_id_current, animation_name);
				if (result != NULL &&
					result->get_sound_reference_index() != NONE &&
					out_sound_definition_index != NULL)
				{
					*out_sound_definition_index = temporary_manager.get_sound_reference(result->get_sound_reference_index())->sound.index;
				}
			}
		}
	}

	return result;
}

short weapon_get_deterministic_first_person_animation_duration_ticks(long weapon_index, string_id animation_name, short mode)
{
	short result_ticks = 0;
	c_model_animation const *animation = weapon_get_deterministic_first_person_animation(weapon_index, animation_name, NULL);

	if (animation != NULL)
	{
		long animation_frame_count = animation->get_frame_count();
		long interruptable_frame_index = animation->find_first_key_of_type(_animation_frame_event_allow_interruption_bit);
		long duration_frames = 0;

		switch (mode)
		{
		case _first_person_animation_time_interruptable:
			if (interruptable_frame_index != NONE)
			{
				duration_frames = MIN(animation_frame_count, interruptable_frame_index);
			}
			else
			{
				duration_frames = animation_frame_count;
			}
			break;

		case _first_person_animation_time_end:
			duration_frames = animation_frame_count;
			break;

		case _first_person_animation_time_key:
			duration_frames = animation->get_primary_key_frame_index();
			break;

		case _first_person_animation_time_key_or_end:
			duration_frames = animation->get_primary_key_frame_index();
			if (duration_frames <= 0)
			{
				duration_frames = animation_frame_count;
			}
			break;

		default:
			match_unreachable(THIS_FILE, 2768);
			break;
		}

		if (duration_frames == NONE)
		{
			match_assert(THIS_FILE, 2773, mode==_first_person_animation_time_key);
			result_ticks = NONE;
		}
		else if (duration_frames > 0)
		{
			result_ticks = (short)game_seconds_to_ticks_round((real)duration_frames / k_animation_frames_per_second);
			result_ticks = MAX(result_ticks, 1);
		}
	}

	return result_ticks;
}

string_id weapon_get_deterministic_first_person_animation_from_message(long weapon_index, short message_type)
{
	return first_person_weapon_state_from_message(message_type);
}

static string_id first_person_weapon_state_from_message(short message_type)
{
	string_id new_state = _string_id_invalid;

	switch (message_type)
	{
	case _unit_message_weapon_idle:
		new_state = _string_id_idle;
		break;
	case _unit_message_weapon_primary_fire:
		new_state = _string_id_fire_1;
		break;
	case _unit_message_weapon_secondary_fire:
		new_state = _string_id_fire_2;
		break;
	case _unit_message_weapon_primary_misfire:
		new_state = _string_id_misfire_1;
		break;
	case _unit_message_weapon_secondary_misfire:
		new_state = _string_id_misfire_2;
		break;
	case _unit_message_weapon_light_on:
		new_state = _string_id_light_on;
		break;
	case _unit_message_weapon_light_off:
		new_state = _string_id_light_off;
		break;
	case _unit_message_weapon_reload_while_empty:
		new_state = _string_id_reload_empty;
		break;
	case _unit_message_weapon_reload_while_full:
		new_state = _string_id_reload_full;
		break;
	case _unit_message_weapon_charged:
		new_state = _string_id_overcharged;
		break;
	case _unit_message_weapon_overheating:
		new_state = _string_id_overheating;
		break;
	case _unit_message_weapon_overheated_exit:
		new_state = _string_id_o_h_exit;
		break;
	case _unit_message_weapon_reload_continuous_enter:
		new_state = _string_id_reload_enter;
		break;
	case _unit_message_weapon_reload_continuous_while_empty:
		new_state = _string_id_reload_continue_empty;
		break;
	case _unit_message_weapon_reload_continuous_while_full:
		new_state = _string_id_reload_continue_full;
		break;
	case _unit_message_weapon_reload_continuous_exit:
		new_state = _string_id_reload_exit;
		break;
	case _unit_message_melee:
		new_state = _string_id_melee;
		break;
	case _unit_message_put_away_primary:
		new_state = _string_id_put_away;
		break;
	case _unit_message_put_away_secondary:
		new_state = _string_id_put_away;
		break;
	case _unit_message_ready_primary:
		new_state = _string_id_ready;
		break;
	case _unit_message_ready_secondary:
		new_state = _string_id_ready;
		break;
	case _unit_message_ready_primary_overheated:
		new_state = _string_id_ready_overheated;
		break;
	case _unit_message_ready_secondary_overheated:
		new_state = _string_id_ready_overheated;
		break;
	case _unit_message_throw_grenade:
		new_state = _string_id_throw_grenade;
		break;
	case _unit_message_throw_grenade_overheated:
		new_state = _string_id_throw_overheated;
		break;
	case _unit_message_melee_1sthit:
		new_state = _string_id_melee_1sthit;
		break;
	case _unit_message_melee_1sthit2idle:
		new_state = _string_id_melee_1sthit2idle;
		break;
	case _unit_message_melee_2ndhit:
		new_state = _string_id_melee_2ndhit;
		break;
	case _unit_message_melee_2ndhit2idle:
		new_state = _string_id_melee_2ndhit2idle;
		break;
	case _unit_message_melee_3rdhit:
		new_state = _string_id_melee_3rdhit;
		break;
	case _unit_message_melee_strike_1:
		new_state = _string_id_melee_strike_1;
		break;
	case _unit_message_melee_strike_2:
		new_state = _string_id_melee_strike_2;
		break;
	case _unit_message_melee_strike_3:
		new_state = _string_id_melee_strike_3;
		break;
	case _unit_message_melee_strike_4:
		new_state = _string_id_melee_strike_4;
		break;
	case _unit_message_melee_dash:
		new_state = _string_id_melee_dash;
		break;
	case _unit_message_melee_lunge:
		new_state = _string_id_melee_lunge;
		break;
	case _unit_message_melee_dash_airborne:
		new_state = _string_id_melee_dash_airborne;
		break;
	case _unit_message_melee_lunge_airborne:
		new_state = _string_id_melee_lunge_airborne;
		break;
	}

	return new_state;
}

static void first_person_weapon_update_status_lines(long user_index)
{
	if (debug_first_person_weapons)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		for (long weapon_slot = 0; weapon_slot < k_first_person_max_weapons; weapon_slot++)
		{
			first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

			if (TEST_BIT(weapon_data->flags, _weapon_visible_bit))
			{
				char const *mode_string = string_id_get_string_const(weapon_data->animation_manager.get_mode_name());
				char const *state_string = string_id_get_string_const(weapon_data->animation_manager.get_state_name());
				char const *weapon_class_string = "~";
				char const *weapon_type_string = "~";

				status_lines_set_flags(g_first_person_weapon_status, _status_line_inhibit_drawing_bit, false, k_first_person_status_line_count);
				status_lines_set_flags(g_first_person_weapon_status, _status_line_left_justify_bit, true, k_first_person_status_line_count);
				status_lines_clear_text(g_first_person_weapon_status, k_first_person_status_line_count);

				g_first_person_weapon_status[0].text.print(" mode= %s:%s:%s:%s", mode_string, weapon_class_string, weapon_type_string, state_string);

				c_animation_channel const *current_channel = NULL;
				c_model_animation const *current_anim = NULL;

				current_channel = weapon_data->animation_manager.get_animation_channel();
				current_anim = current_channel->get_animation();
				if (current_anim != NULL)
				{
					g_first_person_weapon_status[1].text.print("base= %s, %.02f", current_anim->get_name(), current_channel->get_frame_time());
				}

				current_channel = &weapon_data->moving_channel;
				current_anim = current_channel->get_animation();
				if (current_anim != NULL)
				{
					g_first_person_weapon_status[2].text.print("move= %s, %.02f", current_anim->get_name(), current_channel->get_frame_time());
				}

				current_channel = &weapon_data->jitter_channel;
				current_anim = current_channel->get_animation();
				if (current_anim != NULL)
				{
					g_first_person_weapon_status[5].text.print("jitter= %s, %.02f", current_anim->get_name(), current_channel->get_frame_time());
				}

				current_anim = weapon_data->animation_manager.get_animation(weapon_data->overlays_id);
				if (current_anim != NULL)
				{
					g_first_person_weapon_status[3].text.print("overlay= %s", current_anim->get_name());
				}

				current_anim = weapon_data->animation_manager.get_animation(weapon_data->ammunition_id);
				if (current_anim != NULL)
				{
					g_first_person_weapon_status[4].text.print("ammo= %s", current_anim->get_name());
				}

				current_anim = weapon_data->animation_manager.get_animation(weapon_data->pitch_and_turn_id);
				if (current_anim != NULL)
				{
					g_first_person_weapon_status[6].text.print("pitch/turn= %s", current_anim->get_name());
				}

				g_first_person_weapon_status[7].text.print("pos= %.02f, %.02f", first_person_weapon->position.i, first_person_weapon->position.j);
				g_first_person_weapon_status[8].text.print("turn= %.02f, %.02f", first_person_weapon->turning.i, first_person_weapon->turning.j);
				real overlay_application_rate = first_person_weapon->overlay_interpolator.get_ratio();
				g_first_person_weapon_status[9].text.print("rate= %.02f", overlay_application_rate);
			}
			else
			{
				status_lines_set_flags(g_first_person_weapon_status, _status_line_inhibit_drawing_bit, false, k_first_person_status_line_count);
				status_lines_set_flags(g_first_person_weapon_status, _status_line_left_justify_bit, true, k_first_person_status_line_count);
			}
		}
	}
}

static void process_first_person_weapon_ik(
	long user_index,
	render_first_person_model *first_person_arms_model,
	render_first_person_model *first_person_weapon_model)
{
	first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
	if (first_person_weapon->unit_index != NONE)
	{
		first_person_weapon_data *primary_weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, k_first_person_primary_weapon);
		first_person_weapon_data *secondary_weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, k_first_person_secondary_weapon);

		if (TEST_BIT(primary_weapon_data->flags, _weapon_visible_bit) &&
			!TEST_BIT(secondary_weapon_data->flags, _weapon_visible_bit) &&
			primary_weapon_data->weapon_index != NONE &&
			!unit_is_dual_wielding(first_person_weapon->unit_index))
		{
			unit_datum *unit = unit_get(first_person_weapon->unit_index);
			s_unit_animation *unit_animation = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(first_person_weapon->unit_index, unit, &unit->unit.animation_storage);
			c_animation_manager *animation_manager = &primary_weapon_data->animation_manager;

			if (animation_manager->valid() && unit_animation->weapon_ik_interpolator.enabled())
			{
				real ik_scale = unit_animation->weapon_ik_interpolator.get_ratio();
				if (!realcmp(ik_scale, 0.0f))
				{
					ik_point_iterator iterator;
					while (animation_manager->find_next_weapon_ik_point(&iterator))
					{
						if (iterator.attach_to_marker_name != _string_id_invalid && iterator.attach_to_marker_name != _string_id_empty_string)
						{
							s_game_globals *game_globals = scenario_get_game_globals();
							if (first_person_weapon->player_character_type >= 0 && first_person_weapon->player_character_type < game_globals->player_representation.count)
							{
								s_game_globals_player_representation *representation = TAG_BLOCK_GET_ELEMENT(
									&game_globals->player_representation,
									first_person_weapon->player_character_type,
									s_game_globals_player_representation);
								long hands_model_index = representation->first_person_hands.index;
								weapon_datum *weapon = weapon_get(primary_weapon_data->weapon_index);
								struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);
								weapon_first_person_interface_definition *weapon_first_person = weapon_get_first_person_interface(weapon_definition, first_person_weapon->player_character_type);
								long weapon_model_index = !weapon_first_person ? NONE : weapon_first_person->model.index;

								if (hands_model_index != NONE && weapon_model_index != NONE)
								{
									render_model_definition *hands_render_model = render_model_definition_get(hands_model_index);
									render_model_definition *weapon_render_model = render_model_definition_get(weapon_model_index);
									long hands_marker_group_index = render_model_find_marker_group_by_name(hands_model_index, iterator.marker_name);
									long weapon_marker_group_index = render_model_find_marker_group_by_name(weapon_model_index, iterator.attach_to_marker_name);

									if (hands_marker_group_index != NONE && weapon_marker_group_index != NONE)
									{
										render_model_marker_group *hand_marker_group = TAG_BLOCK_GET_ELEMENT(
											&hands_render_model->marker_groups,
											hands_marker_group_index,
											render_model_marker_group);
										render_model_marker_group *weapon_marker_group = TAG_BLOCK_GET_ELEMENT(
											&weapon_render_model->marker_groups,
											weapon_marker_group_index,
											render_model_marker_group);

										if (hand_marker_group->markers.count > 0 && weapon_marker_group->markers.count > 0)
										{
											render_model_marker *hand_marker = TAG_BLOCK_GET_ELEMENT(
												&hand_marker_group->markers,
												0,
												render_model_marker);
											render_model_marker *weapon_marker = TAG_BLOCK_GET_ELEMENT(
												&weapon_marker_group->markers,
												0,
												render_model_marker);

											real_matrix4x3 hand_marker_node_matrix;
											real_matrix4x3 grip_marker_matrix;
											matrix4x3_from_point_and_quaternion(&hand_marker_node_matrix, &hand_marker->translation, &hand_marker->rotation);
											matrix4x3_from_point_and_quaternion(&grip_marker_matrix, &weapon_marker->translation, &weapon_marker->rotation);
											matrix4x3_multiply(&first_person_weapon_model->node_matrices[weapon_marker->node_index], &grip_marker_matrix, &grip_marker_matrix);

											render_model_apply_two_bone_ik(
												hands_model_index,
												hand_marker->node_index,
												&hand_marker_node_matrix,
												&grip_marker_matrix,
												ik_scale,
												hands_render_model->nodes.count,
												first_person_arms_model->node_matrices);
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
}

void first_person_weapon_handle_message(long user_index, long weapon_index, e_unit_messages unit_message, long weapon_slot)
{
	string_id new_state = first_person_weapon_state_from_message((short)unit_message);

	if (user_index != NONE)
	{
		struct first_person_weapon *first_person_weapon = first_person_weapon_get(user_index);
		first_person_weapon_data *weapon_data = first_person_weapon_get_weapon_data(first_person_weapon, weapon_slot);

		switch (unit_message)
		{
		case _unit_message_ready_primary:
		case _unit_message_ready_secondary:
		case _unit_message_unready_primary:
		case _unit_message_unready_secondary:
			for (long slot = 0; slot < k_first_person_max_weapons; slot++)
			{
				first_person_weapon_switch_weapons(user_index, slot);
			}
			break;

		case _unit_message_weapon_primary_fire:
			weapon_data->ticks_until_automatic_firing_may_stop = k_first_person_automatic_firing_ticks;
			weapon_data->firing_push_back_velocity += 0.05f;
			break;
		}

		bool reset_sounds = (weapon_data->current_sound_index != NONE && weapon_data->current_sound_state != new_state);

		switch (unit_message)
		{
		case _unit_message_weapon_reload_continuous_while_empty:
		case _unit_message_weapon_reload_continuous_while_full:
		case _unit_message_weapon_reload_continuous_exit:
			reset_sounds = false;
			break;
		}

		if (new_state != _string_id_invalid)
		{
			first_person_weapon_set_state(user_index, weapon_slot, new_state, reset_sounds);
		}
	}
	else if (weapon_index != NONE)
	{
		weapon_setup_first_person_emulation(weapon_index, new_state);
	}
}
