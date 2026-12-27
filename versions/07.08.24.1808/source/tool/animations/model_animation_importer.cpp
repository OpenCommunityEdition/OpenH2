/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/model_animation_importer.h"

#include "animations/animation_compression_stats.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_data.h"
#include "animations/codecs/animation_codecs.h"
#include "cseries/cseries_errors.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/animations/animation_graph_tokens.h"
#include "tool/animations/intermediate_animation.h"
#include "tool/animations/model_node_search.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/tool.h"
#include "architect/h2alang/h2alang.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\animations\\model_animation_importer.cpp"

#define k_skip_file_name "import animation skip.txt"
#define k_invalid_name_characters "*^&"

enum
{
	k_maximum_frames_per_imported_animation = 2000,
	k_maximum_nodes_per_imported_animation = 255,
	k_model_animation_codec_version = 6,
	k_node_flags_longs = BIT_VECTOR_SIZE_IN_LONGS(k_max_nodes_per_animation)
};

/* ---------- prototypes */

static bool import_jma(s_file_reference *file, void *user_data);
static bool import_jmm(s_file_reference *file, void *user_data);
static bool import_jmt(s_file_reference *file, void *user_data);
static bool import_jmo(s_file_reference *file, void *user_data);
static bool import_jmr(s_file_reference *file, void *user_data);
static bool import_jmrx(s_file_reference *file, void *user_data);
static bool import_jmz(s_file_reference *file, void *user_data);
static bool import_jmw(s_file_reference *file, void *user_data);

static bool add_damage_animation(c_weapon_type *weapon_type, string_id name, long direction, long region, long subgraph, long animation_index);
static void restore_old_suspensions(tag_block const *old_block, tag_block *new_block);
static void restore_old_object_overlays(tag_block const *old_block, tag_block *new_block);
static void restore_old_weapon_classes(tag_block const *old_block, tag_block *new_block);
static void restore_old_modes(tag_block const *old_block, tag_block *new_block);
static void get_node_root_relative_orientation(c_model_animation_graph const *graph, intermediate_animation_actor const *actor, long node_index, long frame_index, real_orientation *orientation);
static bool add_transition(c_weapon_type *weapon_type, c_animation_graph_tokens *token_string, unsigned long source_index, unsigned long destination_index, long animation_index);

/* ---------- globals */

/* the node of the graph for each node of the actor, and the other way round */
static array_template<long> actor_node_to_graph_node;
static array_template<long> graph_node_to_actor_node;

static import_definition import_definitions[] =
{
	{ "jma", import_jma },
	{ "jmm", import_jmm },
	{ "jmt", import_jmt },
	{ "jmo", import_jmo },
	{ "jmr", import_jmr },
	{ "jmrx", import_jmrx },
	{ "jmz", import_jmz },
	{ "jmw", import_jmw }
};

static char const *message_prefixes[k_import_message_type_count] =
{
	">",
	"[WARNING]",
	"[ERROR]"
};

/* /* ---------- code */

void model_animation_reset_compression(wchar_t **arguments)
{
	unsigned long load_flags = FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit);
	long animation_graph_index = tag_load(MODEL_ANIMATION_GRAPH_TAG, (char const *)arguments[0], load_flags); // the name is wide: a bug of the original

	if (animation_graph_index != NONE)
	{
		long old_size = tag_size(animation_graph_index);
		c_model_animation_graph *graph = new c_model_animation_graph; // so in the original: leaked, and then the tag's own is deleted
		long new_size;

		graph = c_model_animation_graph::get_writable(animation_graph_index);
		graph->choose_desired_compression_settings();
		tag_save(animation_graph_index);
		new_size = tag_size(animation_graph_index);
		wprintf(c_string_resource(3295).c_str(), old_size, new_size, new_size * 100.0f / old_size); // "graph compression reset: old= %i, new= %i (%02f%%)"
		delete graph;
	}
	else
	{
		wprintf(c_string_resource(3296).c_str(), c_string_converter((char const *)arguments[0]).get_wide()); // "unable to find graph [%s]"
	}
}

void import_model_animations(wchar_t **arguments)
{
	c_model_animation_importer *importer = new c_model_animation_importer;

	importer->import(arguments[0], NULL, NULL, 0);
	delete importer;
}

void import_model_animations_uncompressed(wchar_t **arguments)
{
	c_model_animation_importer *importer = new c_model_animation_importer;

	importer->import(arguments[0], NULL, NULL, FLAG(_import_animations_uncompressed_bit));
	delete importer;
}

void import_model_animations_verbose(wchar_t **arguments)
{
	c_model_animation_importer *importer = new c_model_animation_importer;

	importer->import(arguments[0], NULL, NULL, FLAG(_import_animations_verbose_bit));
	delete importer;
}

void import_model_animations_reset(wchar_t **arguments)
{
	c_model_animation_importer *importer = new c_model_animation_importer;

	importer->import(arguments[0], NULL, NULL, FLAG(_import_animations_reset_compression_bit));
	delete importer;
}

void import_first_person_model_animations(wchar_t **arguments)
{
	c_model_animation_importer *importer = new c_model_animation_importer;

	importer->import(arguments[0], (char const *)arguments[1], (char const *)arguments[2], FLAG(_import_animations_first_person_bit));
	delete importer;
}

void import_first_person_model_animations_uncompressed(wchar_t **arguments)
{
	c_model_animation_importer *importer = new c_model_animation_importer;

	importer->import(arguments[0], (char const *)arguments[1], (char const *)arguments[2], FLAG(_import_animations_first_person_bit) | FLAG(_import_animations_uncompressed_bit));
	delete importer;
}

void import_first_person_model_animations_verbose(wchar_t **arguments)
{
	c_model_animation_importer *importer = new c_model_animation_importer;

	importer->import(arguments[0], (char const *)arguments[1], (char const *)arguments[2], FLAG(_import_animations_first_person_bit) | FLAG(_import_animations_verbose_bit));
	delete importer;
}

void import_first_person_model_animations_reset(wchar_t **arguments)
{
	c_model_animation_importer *importer = new c_model_animation_importer;

	importer->import(arguments[0], (char const *)arguments[1], (char const *)arguments[2], FLAG(_import_animations_first_person_bit) | FLAG(_import_animations_reset_compression_bit));
	delete importer;
}

static bool import_jmo(s_file_reference *file, void *user_data)
{
	match_assert(THIS_FILE, 166, user_data);

	c_model_animation_importer *importer = (c_model_animation_importer *)user_data;

	return importer->import_animation(file, _animation_overlay, _animation_frame_info_none, importer->get_flags());
}

static bool import_jmr(s_file_reference *file, void *user_data)
{
	match_assert(THIS_FILE, 175, user_data);

	c_model_animation_importer *importer = (c_model_animation_importer *)user_data;

	return importer->import_animation(file, _animation_replacement, _animation_frame_info_none, importer->get_flags());
}

static bool import_jmrx(s_file_reference *file, void *user_data)
{
	match_assert(THIS_FILE, 184, user_data);

	c_model_animation_importer *importer = (c_model_animation_importer *)user_data;

	return importer->import_animation(file, _animation_replacement, _animation_frame_info_none, importer->get_flags() | FLAG(_import_animations_object_space_bit));
}

static bool import_jma(s_file_reference *file, void *user_data)
{
	match_assert(THIS_FILE, 194, user_data);

	c_model_animation_importer *importer = (c_model_animation_importer *)user_data;

	return importer->import_animation(file, _animation_base, _animation_frame_info_xy_translation, importer->get_flags());
}

static bool import_jmt(s_file_reference *file, void *user_data)
{
	match_assert(THIS_FILE, 203, user_data);

	c_model_animation_importer *importer = (c_model_animation_importer *)user_data;

	return importer->import_animation(file, _animation_base, _animation_frame_info_xy_translation_yaw_rotation, importer->get_flags());
}

static bool import_jmm(s_file_reference *file, void *user_data)
{
	match_assert(THIS_FILE, 212, user_data);

	c_model_animation_importer *importer = (c_model_animation_importer *)user_data;

	return importer->import_animation(file, _animation_base, _animation_frame_info_none, importer->get_flags());
}

static bool import_jmz(s_file_reference *file, void *user_data)
{
	match_assert(THIS_FILE, 221, user_data);

	c_model_animation_importer *importer = (c_model_animation_importer *)user_data;

	return importer->import_animation(file, _animation_base, _animation_frame_info_xyz_translation_yaw_rotation, importer->get_flags());
}

static bool import_jmw(s_file_reference *file, void *user_data)
{
	match_assert(THIS_FILE, 230, user_data);

	c_model_animation_importer *importer = (c_model_animation_importer *)user_data;

	return importer->import_animation(file, _animation_base, _animation_frame_info_none, importer->get_flags() | FLAG(_import_animations_world_relative_bit));
}

c_model_animation_importer::c_model_animation_importer()
	: m_flags(0),
	m_weapon_root_node_index(0),
	unknown_2038C(0)
{
	csmemset(m_tag_directory, 0, sizeof(m_tag_directory));
	csmemset(m_tag_name, 0, sizeof(m_tag_name));
	csmemset(m_message_counts, 0, sizeof(m_message_counts));
	csmemset(m_report, 0, sizeof(m_report));
	m_last_report.clear();
}

c_model_animation_importer::~c_model_animation_importer()
{
	m_last_report.clear();
}

void c_model_animation_importer::append_report(char const *prefix, char const *format, va_list *arguments)
{
	if (prefix && format)
	{
		char buffer[1024];
		char text[1024];

		csmemset(buffer, 0, sizeof(buffer));
		cvsnzprintf(buffer, sizeof(buffer), format, *arguments);
		csnzprintf(text, sizeof(text), "%s %s\r\n", prefix, buffer);
		printf(text);

		if (m_new_graph.tag_is_open())
		{
			c_model_animation_graph *graph = m_new_graph.get_graph();
			long used_size = strlen(m_report) + 1;
			long text_length = strlen(text);
			long length = MIN(text_length, sizeof(m_report) - used_size);

			if (length > 0)
			{
				long size;

				strncat_s(m_report, sizeof(m_report), text, length);
				size = strlen(m_report);
				if (size < (long)sizeof(m_report))
				{
					tag_data_resize(&graph->last_import_results, size);
					csstrnzcpy((char *)tag_data_get_pointer(&graph->last_import_results, 0, 0), m_report, size - 1);
				}
			}
		}
	}
}

void c_model_animation_importer::print(long message_type, char const *format, ...)
{
	if (format)
	{
		va_list argument_list;

		va_start(argument_list, format);
		append_report(message_prefixes[message_type], format, &argument_list);
		m_message_counts[message_type]++;
		error_va(_error_category_generic, _error_log, format, argument_list);
		va_end(argument_list);
	}
}

void c_model_animation_importer::print_results()
{
	print(_import_message_comment, "RESULTS %i errors, %i warnings\n", m_message_counts[_import_message_error], m_message_counts[_import_message_warning]);
}

bool c_model_animation_importer::import(wchar_t const *import_path, char const *character_path, char const *weapon_path, unsigned long flags)
{
	match_assert(THIS_FILE, 398, import_path);

	bool result;

	m_flags = flags;
	result = false;
	if (tool_build_paths(import_path, "animations", &m_directory, m_tag_directory, m_tag_name))
	{
		if (open_graphs(character_path, weapon_path, flags)
			&& use_import_definitions(import_definitions, NUMBEROF(import_definitions), &m_directory, this, false))
		{
			if (finish_animations())
			{
				if (populate_graph())
				{
					print_results();
					if (TEST_FLAG(m_flags, _import_animations_verbose_bit))
					{
						animation_compression_write_statistics(true, m_new_graph.get_tag_index());
					}

					if (m_new_graph.save())
					{
						result = m_message_counts[_import_message_error] == 0;
					}
					else
					{
						print(_import_message_error, "failed to save animation tag for %s", m_tag_directory);
					}
				}
				else
				{
					print(_import_message_error, "failed to prepare animation tag for %s", m_tag_directory);
				}
			}
			else
			{
				print(_import_message_error, "failed to load all animations for %s", m_tag_directory);
			}
		}

		close_graphs();
	}
	else
	{
		print(_import_message_error, "failed to build path to animation folder for %s", m_tag_directory);
		print_results();
	}

	return result;
}

bool c_model_animation_importer::prepare_graph(c_model_animation_graph *graph)
{
	if (graph)
	{
		tag_block_delete_all_elements(&graph->resources.node_list);
		tag_block_delete_all_elements(&graph->resources.animations);
		tag_block_delete_all_elements(&graph->contents.modes);
		tag_block_delete_all_elements(&graph->contents.object_overlays);
		tag_block_delete_all_elements(&graph->contents.suspensions);
		tag_block_delete_all_elements(&graph->runtime_data.inheritence_block);
		tag_data_resize(&graph->last_import_results, 0);
	}

	return true;
}

bool c_model_animation_importer::open_graphs(char const *character_path, char const *weapon_path, unsigned long flags)
{
	bool result = false;
	s_file_reference first_person_animation_directory;
	s_file_reference model_directory;

	m_last_report.clear();

	if (m_old_graph.exists(m_tag_name))
	{
		if (!m_old_graph.open_for_reading(m_tag_name))
		{
			print(_import_message_error, "IMPORT FAILED: Unable to open the current '%s' tag. Roll back to the last known good version.", m_tag_name);

			return false;
		}
	}
	else
	{
		print(_import_message_warning, "This is a new tag being made from scratch. Are you sure you intended to do this? (%s)", m_tag_name);
	}

	m_weapon_root_node_index = NONE;

	if (m_new_graph.open_for_writing(m_tag_name))
	{
		model_directory = m_directory;
		if (TEST_FLAG(flags, _import_animations_first_person_bit) && character_path && weapon_path)
		{
			char temp_character_path[256];
			char temp_weapon_path[256];

			m_nodes.hands_enabled = true;
			m_nodes.model_enabled = true;
			csnzprintf(temp_character_path, sizeof(temp_character_path), "data\\%s", character_path);
			csnzprintf(temp_weapon_path, sizeof(temp_weapon_path), "data\\%s", weapon_path);
			file_reference_create_from_path(&first_person_animation_directory, temp_character_path, true);
			file_reference_create_from_path(&model_directory, temp_weapon_path, true);
		}
		else
		{
			m_nodes.hands_enabled = false;
			m_nodes.model_enabled = false;
		}

		m_nodes.model_nodes.resize(0);
		m_nodes.hands_nodes.resize(0);

		if (find_model_nodes(&model_directory, &m_nodes.model_nodes, &m_nodes.model_checksum))
		{
			if (!m_nodes.hands_enabled || find_model_nodes(&first_person_animation_directory, &m_nodes.hands_nodes, &m_nodes.hands_checksum))
			{
				c_model_animation_graph *graph = m_new_graph.get_graph();

				if (prepare_graph(graph))
				{
					long node_count = m_nodes.model_nodes.count + m_nodes.hands_nodes.count;

					if (tag_block_resize(&graph->resources.node_list, node_count) && tag_block_resize(&graph->additional_node_data, node_count))
					{
						short i;

						for (i = 0; i < node_count; i++)
						{
							animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&graph->resources.node_list, i, animation_graph_node);

							node->model_flags = 0;
						}

						long model_bit = k_animation_node_primary_model_bit;

						/* the hands come first, the weapon is the secondary model behind them */
						if (m_nodes.hands_nodes.count > 0)
						{
							for (i = 0; i < m_nodes.hands_nodes.count; i++)
							{
								animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&graph->resources.node_list, i, animation_graph_node);
								s_additional_node_data *additional_node_data = TAG_BLOCK_GET_ELEMENT(&graph->additional_node_data, i, s_additional_node_data);
								intermediate_node const *source_node = m_nodes.hands_nodes.get_element(i);

								char name_char[260];

								if (!WideCharToMultiByte(CP_UTF8, 0, source_node->name, -1, name_char, sizeof(name_char), NULL, NULL))
								{
									match_assert(THIS_FILE, 570, false);
								}

								node->name = string_id_new(name_char);
								node->first_child_node_index = (short)source_node->first_child_node_index;
								node->next_sibling_node_index = (short)source_node->next_sibling_node_index;
								node->parent_node_index = (short)source_node->parent_node_index;
								node->z_pos = source_node->orientation.translation.z;
								SET_FLAG(node->model_flags, model_bit, true);
								SET_FLAG(node->model_flags, k_animation_node_model_left_hand_bit, node->name == _string_id_l_hand);
								SET_FLAG(node->model_flags, k_animation_node_model_right_hand_bit, node->name == _string_id_r_hand);
								SET_FLAG(node->model_flags, k_animation_node_model_root_bit, source_node->parent_node_index == NONE);

								additional_node_data->name = node->name;
								additional_node_data->default_orientation = source_node->orientation;
								additional_node_data->max_corner = source_node->bounds_maximum;
								additional_node_data->min_corner = source_node->bounds_minimum;
							}
							model_bit = k_animation_node_secondary_model_bit;
						}

						long first_model_node_index = m_nodes.hands_nodes.count;

						for (i = 0; i < m_nodes.model_nodes.count; i++)
						{
							animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&graph->resources.node_list, i + first_model_node_index, animation_graph_node);
							s_additional_node_data *additional_node_data = TAG_BLOCK_GET_ELEMENT(&graph->additional_node_data, i + first_model_node_index, s_additional_node_data);
							intermediate_node const *source_node = m_nodes.model_nodes.get_element(i);

							char name_char[260];

							if (!WideCharToMultiByte(CP_UTF8, 0, source_node->name, -1, name_char, sizeof(name_char), NULL, NULL))
							{
								match_assert(THIS_FILE, 604, false);
							}

							node->name = string_id_new(name_char);
							node->first_child_node_index = (short)source_node->first_child_node_index;
							node->next_sibling_node_index = (short)source_node->next_sibling_node_index;
							node->parent_node_index = (short)source_node->parent_node_index;
							node->z_pos = source_node->orientation.translation.z;
							SET_FLAG(node->model_flags, model_bit, true);
							SET_FLAG(node->model_flags, k_animation_node_model_left_hand_bit, node->name == _string_id_l_hand);
							SET_FLAG(node->model_flags, k_animation_node_model_right_hand_bit, node->name == _string_id_r_hand);
							SET_FLAG(node->model_flags, k_animation_node_model_root_bit, source_node->parent_node_index == NONE);

							if (node->first_child_node_index != NONE)
							{
								node->first_child_node_index = (short)(node->first_child_node_index + first_model_node_index);
							}
							if (node->next_sibling_node_index != NONE)
							{
								node->next_sibling_node_index = (short)(node->next_sibling_node_index + first_model_node_index);
							}
							if (node->parent_node_index != NONE)
							{
								node->parent_node_index = (short)(node->parent_node_index + first_model_node_index);
							}
							else if (m_nodes.hands_nodes.count)
							{
								m_weapon_root_node_index = i + first_model_node_index;
							}

							additional_node_data->name = node->name;
							additional_node_data->default_orientation = source_node->orientation;
							additional_node_data->max_corner = source_node->bounds_maximum;
							additional_node_data->min_corner = source_node->bounds_minimum;
						}
					}

					graph->build_left_arm_node_flags();
					result = true;
				}
				else
				{
					print(_import_message_error, "Unable to prepare '%s' tag for import", m_tag_name);
				}
			}
			else
			{
				print(_import_message_error, "no corresponding JMS file found for first-person hands animation graph '%s', cannot import animations", "objects\\characters\\masterchief\\fp");
			}
		}
		else
		{
			print(_import_message_error, "no corresponding JMS file found for animation graph '%s', cannot import animations", m_tag_name);
		}
	}
	else
	{
		print(_import_message_error, "Failed to load or create animation graph '%s', cannot import animations", m_tag_name);
	}

	return result;
}

bool c_model_animation_importer::close_graphs()
{
	if (m_new_graph.tag_is_open() && m_new_graph.get_graph_for_reading()->last_import_results.size > 0)
	{
		m_last_report.append(tag_data_get_address(&m_new_graph.get_graph_for_reading()->last_import_results), m_new_graph.get_graph_for_reading()->last_import_results.size);
	}

	m_old_graph.close();
	m_new_graph.close();

	return true;
}

bool c_model_animation_importer::should_skip_file(s_file_reference const *file)
{
	bool skip = false;
	char const *skip_file_name = k_skip_file_name;
	FILE *skip_files = NULL;

	if (fopen_s(&skip_files, skip_file_name, "r") == 0)
	{
		char temp1[256];
		char temp2[256];

		file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), temp1);

		while (!skip && fgets(temp2, sizeof(temp2), skip_files))
		{
			if (strchr(temp2, '\n'))
			{
				*strchr(temp2, '\n') = '\0';
			}

			if (csstrnicmp(temp2, temp1, sizeof(temp1)) == 0)
			{
				print(_import_message_warning, "Skipping '%s' - it appears in the %s file", temp1, skip_file_name);
				skip = true;
			}
		}

		fclose(skip_files);
	}

	return skip;
}

bool c_model_animation_importer::can_import_file(s_file_reference const *file)
{
	bool result = false;

	if (!should_skip_file(file))
	{
		char filename[256];

		file_reference_get_name(file, FLAG(_name_filename_bit), filename);

		char const *invalid_characters = k_invalid_name_characters;
		long invalid_index = strcspn(filename, invalid_characters);
		long length = strlen(filename);

		if (invalid_index < 0 || invalid_index >= length)
		{
			result = true;
		}
		else
		{
			print(_import_message_error, "Skipping '%s' - it contains invalid characters (%s)", filename, invalid_characters);
		}
	}

	return result;
}

bool c_model_animation_importer::load_intermediate_animation(s_file_reference *reference, intermediate_animation **pp_intermediate, long flags)
{
	match_assert(THIS_FILE, 750, reference);
	match_assert(THIS_FILE, 751, pp_intermediate);

	bool result = false;

	*pp_intermediate = intermediate_animation_new_from_jma(reference);

	intermediate_animation *intermediate = *pp_intermediate;

	if (intermediate)
	{
		if (global_version_number >= INTERMEDIATE_ANIMATION_VERSION)
		{
			if (intermediate->actors.count == 1)
			{
				intermediate_animation_actor *actor = intermediate->actors.elements;

				if (intermediate->frame_count > 0 && intermediate->frame_count < k_maximum_frames_per_imported_animation)
				{
					if (actor->node_count > 0 && actor->node_count < k_maximum_nodes_per_imported_animation)
					{
						result = true;
					}
					else
					{
						print(_import_message_error, "too many nodes for animation");
					}
				}
				else
				{
					print(_import_message_error, "too many frames for animation");
				}
			}
			else
			{
				print(_import_message_error, "animations must have exactly one actor");
			}
		}
		else
		{
			print(_import_message_error, "\nYOUR ANIMATION FILES ARE OUTDATED!\nPLEASE RUN \"animations-export\" TO UPDATE YOUR FILES!!!\n)");
		}
	}

	return result;
}

c_model_animation const *c_model_animation_importer::find_old_animation(c_model_animation const *animation)
{
	c_model_animation const *old_animation = NULL;

	if (m_old_graph.tag_is_open())
	{
		c_model_animation_graph const *graph = m_old_graph.get_graph_for_reading();
		c_animation_id anim_id = graph->find_animation(animation->name);

		if (anim_id.valid() && anim_id.subgraph() == NONE)
		{
			old_animation = graph->get_animation(anim_id);
		}
	}

	return old_animation;
}

void c_model_animation_importer::restore_old_animation_settings(c_model_animation *animation)
{
	if (m_old_graph.tag_is_open())
	{
		c_model_animation_graph const *graph = m_old_graph.get_graph_for_reading();
		c_model_animation const *old_animation = find_old_animation(animation);

		if (old_animation && old_animation->name == animation->name)
		{
			animation->playback_flags = old_animation->playback_flags;
			animation->weight = old_animation->weight;
			animation->private_loop_frame_index = old_animation->private_loop_frame_index;
			animation->blend_screen_index = old_animation->blend_screen_index;
			animation->production_flags = old_animation->production_flags;
			animation->desired_compression_setting = old_animation->desired_compression_setting;
			duplicate_recursive_tag_block_elements(&old_animation->frame_events, &animation->frame_events);
			duplicate_recursive_tag_block_elements(&old_animation->sound_events, &animation->sound_events);
			duplicate_recursive_tag_block_elements(&old_animation->effect_events, &animation->effect_events);

			if (graph->resources.compression_codec_version == 0)
			{
				animation->choose_desired_compression_setting();
			}

			if (TEST_FLAG(animation->production_flags, _animation_do_not_monitor_changes_bit) || animation->sound_events.count == 0 || old_animation->production_checksum == 0)
			{
				SET_FLAG(animation->production_flags, _animation_verify_sound_events_bit, false);
			}
			else
			{
				if (TEST_FLAG(animation->production_flags, _animation_verify_sound_events_bit))
				{
					print(_import_message_warning, "Animation '%s' still waiting for sound events to be checked.", string_id_get_string_const(animation->name));
				}
				else if (animation->sound_events.count > 0
					&& TEST_FLAG(graph->resources.flags, k_imported_with_codec_compressors_bit)
					&& TEST_FLAG(old_animation->internal_flags, _animation_valid_production_checksum_bit)
					&& old_animation->production_checksum != 0
					&& old_animation->production_checksum != animation->production_checksum)
				{
					print(_import_message_warning, "Animation '%s' has changed. Its sound events must be checked.", string_id_get_string_const(animation->name));
					SET_FLAG(animation->production_flags, _animation_verify_sound_events_bit, true);
				}
			}
		}
	}
}

bool c_model_animation_importer::import_animation(s_file_reference *file, char animation_type, short frame_info_type, word flags)
{
	bool result = false;

	if (can_import_file(file))
	{
		char filename[256];

		file_reference_get_name(file, FLAG(_name_filename_bit), filename);

		c_animation_graph_tokens token_string(filename);

		if (strstr(token_string.get_name_string(), "idle")
			|| strstr(token_string.get_name_string(), "enter")
			|| strstr(token_string.get_name_string(), "exit"))
		{
			if (token_string.get_transition_variant() == NONE && frame_info_type != _animation_frame_info_none)
			{
				print(_import_message_warning, "'%s' should be a JMM file.", filename);
				frame_info_type = _animation_frame_info_none;
			}
		}

		intermediate_animation *intermediate;

		if (load_intermediate_animation(file, &intermediate, flags))
		{
			unsigned long import_checksum = intermediate->file_checksum;
			intermediate_animation_actor *first_actor = intermediate->actors.elements;
			c_model_animation_graph *graph = m_new_graph.get_graph();
			string_id animation_name = token_string.get_name();

			long existing_animation_index = find_named_block_entry_index(&graph->resources.animations, animation_name);

			if (existing_animation_index == NONE)
			{
				unsigned long matching_node_flags[k_node_flags_longs];

				if (match_nodes(graph, animation_name, first_actor, matching_node_flags, k_max_nodes_per_animation))
				{
					long animation_index = tag_block_add_element(&graph->resources.animations);

					if (animation_index != NONE)
					{
						c_animation_id animation_id;

						animation_id.set_index((short)animation_index);

						c_model_animation *animation = (c_model_animation *)graph->get_animation(animation_id);

						animation->clear();
						animation->name = animation_name;
						animation->animation_type = animation_type;
						animation->playback_flags = 0;
						animation->internal_flags = 0;
						animation->production_flags = 0;
						animation->frame_info_type = (char)frame_info_type;
						animation->node_count = (byte)graph->resources.node_list.count;
						animation->frame_count = intermediate->frame_count - 1;
						animation->node_list_checksum = first_actor->node_list_checksum;
						animation->production_checksum = import_checksum;
						SET_FLAG(animation->internal_flags, _animation_valid_production_checksum_bit, true);
						if (token_string.find_token_type(_animation_token_overlay) != NONE || token_string.find_token_type(_animation_token_vehicle_part) != NONE)
						{
							animation->desired_compression_setting = _animation_compression_best_fullframe;
						}
						SET_FLAG(animation->internal_flags, _animation_world_relative_bit, TEST_FLAG(flags, _import_animations_world_relative_bit));

						dynamic_array frame_data;

						dynamic_array_new(&frame_data, sizeof(byte));

						string_id root_node_name = graph->get_node(0)->name;
						if (intermediate_actor_build_frame_info(animation->frame_info_type, animation->animation_type, animation->frame_count, &frame_data, first_actor, root_node_name))
						{
							unsigned long actor_dynamic_rotation_flags[k_node_flags_longs];
							unsigned long actor_dynamic_translation_flags[k_node_flags_longs];
							unsigned long actor_dynamic_scale_flags[k_node_flags_longs];
							unsigned long actor_static_rotation_flags[k_node_flags_longs];
							unsigned long actor_static_translation_flags[k_node_flags_longs];
							unsigned long actor_static_scale_flags[k_node_flags_longs];

							animation->set_movement_data(&frame_data);
							intermediate_actor_get_animated_node_flags(animation->animation_type, actor_dynamic_translation_flags, actor_dynamic_rotation_flags, actor_dynamic_scale_flags, k_max_nodes_per_animation, first_actor);

							array_template<byte> static_node_data;
							array_template<byte> animated_node_data;

							if (intermediate_actor_build_uncompressed_data(actor_dynamic_translation_flags, actor_dynamic_rotation_flags, actor_dynamic_scale_flags, &animated_node_data, first_actor->nodes.count, animation->frame_count, animation->animation_type, first_actor))
							{
								if (build_static_data(actor_dynamic_translation_flags, actor_dynamic_rotation_flags, actor_dynamic_scale_flags, actor_static_translation_flags, actor_static_rotation_flags, actor_static_scale_flags, &static_node_data, first_actor->nodes.count, first_actor))
								{
									unsigned long dynamic_rotation_flags[k_node_flags_longs];
									unsigned long dynamic_translation_flags[k_node_flags_longs];
									unsigned long dynamic_scale_flags[k_node_flags_longs];
									unsigned long static_rotation_flags[k_node_flags_longs];
									unsigned long static_translation_flags[k_node_flags_longs];
									unsigned long static_scale_flags[k_node_flags_longs];
									long total_nodes = graph->resources.node_list.count;

									csmemset(dynamic_rotation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(total_nodes) * sizeof(unsigned long));
									csmemset(dynamic_translation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(total_nodes) * sizeof(unsigned long));
									csmemset(dynamic_scale_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(total_nodes) * sizeof(unsigned long));
									csmemset(static_rotation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(total_nodes) * sizeof(unsigned long));
									csmemset(static_translation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(total_nodes) * sizeof(unsigned long));
									csmemset(static_scale_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(total_nodes) * sizeof(unsigned long));

									long actor_node_index = 0;
									long animated_node_count = 0;
									long matching_node_count = 0;

									for (long node_index = 0; node_index < total_nodes; node_index++)
									{
										if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1101, matching_node_flags), node_index))
										{
											bool rotation_animated = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1103, actor_dynamic_rotation_flags), actor_node_index);
											bool translation_animated = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1104, actor_dynamic_translation_flags), actor_node_index);
											bool scale_animated = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1105, actor_dynamic_scale_flags), actor_node_index);
											bool rotation_static = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1106, actor_static_rotation_flags), actor_node_index);
											bool translation_static = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1107, actor_static_translation_flags), actor_node_index);
											bool scale_static = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1108, actor_static_scale_flags), actor_node_index);

											actor_node_index++;
											BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1111, dynamic_rotation_flags), node_index, rotation_animated);
											BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1112, dynamic_translation_flags), node_index, translation_animated);
											BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1113, dynamic_scale_flags), node_index, scale_animated);
											BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1114, static_rotation_flags), node_index, rotation_static);
											BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1115, static_translation_flags), node_index, translation_static);
											BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 1116, static_scale_flags), node_index, scale_static);

											if (rotation_animated || translation_animated || scale_animated)
											{
												animated_node_count++;
											}
											matching_node_count++;
										}
									}

									if (matching_node_count == 0)
									{
										print(_import_message_warning, "Failed to find any matching nodes '%s'.", filename);
									}
									if (animated_node_count == 0)
									{
										print(_import_message_warning, "Failed to find any animated nodes '%s'.", filename);
									}
									match_assert(THIS_FILE, 1134, actor_node_index == first_actor->nodes.count);

									animation->set_animated_node_flags(dynamic_rotation_flags, dynamic_translation_flags, dynamic_scale_flags, BIT_VECTOR_SIZE_IN_LONGS(total_nodes));
									animation->set_static_node_flags(static_rotation_flags, static_translation_flags, static_scale_flags, BIT_VECTOR_SIZE_IN_LONGS(total_nodes));
									animation->set_default_data((dynamic_array const *)&static_node_data);
									animation->set_uncompressed_data((dynamic_array const *)&animated_node_data);

									if (animated_node_count != 0 && TEST_FLAG(flags, _import_animations_object_space_bit))
									{
										for (long node_index = 0; node_index < total_nodes; node_index++)
										{
											animation_graph_node const *node = graph->get_node(node_index);

											if (node->parent_node_index != NONE)
											{
												word component_flags = 0;

												if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1158, dynamic_rotation_flags), node_index))
												{
													SET_FLAG(component_flags, _orientation_component_rotation, true);
												}
												if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1162, dynamic_translation_flags), node_index))
												{
													SET_FLAG(component_flags, _orientation_component_translation, true);
												}
												if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1166, dynamic_scale_flags), node_index))
												{
													SET_FLAG(component_flags, _orientation_component_scale, true);
												}

												/* only the topmost animated nodes */
												long parent_node_index = node->parent_node_index;

												while (component_flags && parent_node_index != NONE)
												{
													if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1175, dynamic_rotation_flags), parent_node_index))
													{
														SET_FLAG(component_flags, _orientation_component_rotation, false);
													}
													if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1180, dynamic_translation_flags), parent_node_index))
													{
														SET_FLAG(component_flags, _orientation_component_translation, false);
													}
													if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1185, dynamic_scale_flags), parent_node_index))
													{
														SET_FLAG(component_flags, _orientation_component_scale, false);
													}

													animation_graph_node const *parent_node = graph->get_node(parent_node_index);

													parent_node_index = parent_node->parent_node_index;
												}

												if (component_flags)
												{
													real_orientation object_space_orientation;
													s_object_space_node_data node_data;

													get_node_root_relative_orientation(graph, first_actor, node->parent_node_index, 0, &object_space_orientation);
													node_data.node_index = node->parent_node_index;
													node_data.component_flags = component_flags;
													node_data.orientation.compress(&object_space_orientation);

													long object_space_node_index = tag_block_add_element(&animation->object_space_nodes);
													if (object_space_node_index != NONE)
													{
														s_object_space_node_data *new_object_space_node = TAG_BLOCK_GET_ELEMENT(&animation->object_space_nodes, object_space_node_index, s_object_space_node_data);

														csmemcpy(new_object_space_node, &node_data, sizeof(*new_object_space_node));
													}
												}
											}
										}
									}

									restore_old_animation_settings(animation);
									if (TEST_FLAG(flags, _import_animations_reset_compression_bit))
									{
										animation->choose_desired_compression_setting();
									}

									long compression_setting = animation->desired_compression_setting;

									if (compression_setting >= k_total_animation_compression_settings)
									{
										compression_setting = _animation_compression_best_score;
									}
									compression_setting = PIN(compression_setting, 0, k_total_animation_compression_settings - 1);
									SET_FLAG(animation->internal_flags, _animation_compression_disabled_bit, TEST_FLAG(flags, _import_animations_uncompressed_bit));
									if (TEST_FLAG(animation->internal_flags, _animation_compression_disabled_bit))
									{
										compression_setting = _animation_compression_best_accuracy;
									}

									build_pill_offsets(graph, first_actor, animation);

									bool compressed = false;

									animation->import_checksum = animation->production_checksum
										+ compression_setting
										+ k_model_animation_codec_version
										+ animation->data_sizes.get_static_node_flags_data_size()
										+ animation->data_sizes.get_animated_node_flags_data_size()
										+ animation->data_sizes.get_movement_data_size()
										+ animation->data_sizes.get_pill_offset_data_size()
										+ animation->data_sizes.get_default_data_size()
										+ animation->data_sizes.get_uncompressed_data_size();

									c_model_animation const *old_animation = find_old_animation(animation); // unused

									compressed = compress_animation(m_new_graph.get_tag_index(), animation, compression_setting);
									if (compressed)
									{
										result = true;
									}
									else
									{
										print(_import_message_warning, "Failed to compress '%s'.", filename);
									}
								}
								else
								{
									print(_import_message_error, "failed to import static frame data for '%s'.", filename);
								}
							}
							else
							{
								print(_import_message_error, "failed to import animation frame data for '%s'.", filename);
							}
						}
						else
						{
							print(_import_message_error, "failed to import animation frame info for '%s'.", filename);
						}

						if (!result)
						{
							tag_block_delete_element(&m_new_graph.get_graph()->resources.animations, animation_index);
						}
						dynamic_array_delete(&frame_data);
					}
					else
					{
						print(_import_message_error, "failed to import node list for '%s'.", filename);
					}
				}
				else
				{
					print(_import_message_error, "failed to add new animation to the animation block for '%s'.", filename);
				}

				intermediate_animation_delete(intermediate);
			}
			else
			{
				print(_import_message_error, "there is more than one animation named '%s'. There can be only one!", filename);
			}
		}
	}

	return result;
}

static void get_node_root_relative_orientation(c_model_animation_graph const *graph, intermediate_animation_actor const *actor, long node_index, long frame_index, real_orientation *orientation)
{
	long actor_node_index = *graph_node_to_actor_node.get_element(node_index);
	intermediate_animation_frame const *frame = &actor->frames.elements[frame_index];
	real_orientation const *local_orientation = &frame->nodes.elements[actor_node_index].orientation;
	animation_graph_node const *node = graph->get_node(node_index);

	*orientation = *local_orientation;

	long parent_node_index = node->parent_node_index;

	while (parent_node_index != NONE)
	{
		long parent_actor_node_index = *graph_node_to_actor_node.get_element(parent_node_index);

		local_orientation = &frame->nodes.elements[parent_actor_node_index].orientation;
		orientations_multiply(local_orientation, orientation, orientation);
		quaternion_normalize(&orientation->rotation);

		animation_graph_node const *parent_node = graph->get_node(parent_node_index);

		parent_node_index = parent_node->parent_node_index;
	}
}

bool c_model_animation_importer::add_animation_entry(tag_block *block, string_id name, long animation_index)
{
	bool result = false;

	long index = find_named_block_entry_index(block, name);

	if (index == NONE)
	{
		index = tag_block_add_element(block);

		result = set_animation_entry_in_block(block, index, name, NONE, animation_index);
	}

	return result;
}

bool c_model_animation_importer::add_suspension(tag_block *block, string_id name, long animation_index)
{
	bool result = false;

	long index = find_named_block_entry_index(block, name);

	if (index == NONE)
	{
		index = tag_block_add_element(block);

		c_vehicle_suspension *suspension = (c_vehicle_suspension *)tag_block_get_element(block, index);

		suspension->name = name;
		suspension->animation.set_subgraph(NONE);
		suspension->animation.set_index((short)animation_index);
		suspension->marker_name = _string_id_empty_string;
		suspension->offset = 0.0f;
		suspension->extension_distance = 0.0f;
		suspension->compression_distance = 0.0f;
		suspension->region_name = _string_id_empty_string;
		suspension->destroyed_offset = 0.0f;
		suspension->destroyed_extension_distance = 0.0f;
		suspension->destroyed_compression_distance = 0.0f;
		result = true;
	}

	return result;
}

bool c_model_animation_importer::add_object_overlay(tag_block *block, string_id name, long animation_index)
{
	bool result = false;

	long index = find_named_block_entry_index(block, name);

	if (index == NONE)
	{
		index = tag_block_add_element(block);
		s_object_overlay *object_overlay = (s_object_overlay *)tag_block_get_element(block, index);

		object_overlay->name = name;
		object_overlay->animation.set_subgraph(NONE);
		object_overlay->animation.set_index((short)animation_index);
		object_overlay->object_function_reference = _string_id_empty_string;
		object_overlay->mode = _object_overlay_mode_frame;
		result = true;
	}

	return result;
}

bool c_model_animation_importer::add_to_weapon_type(c_model_animation_graph *graph, c_weapon_type *weapon_type, c_animation_graph_tokens *token_string, long animation_index, unsigned long token_index)
{
	bool result = false;
	string_id token = token_string->get_token(token_index);
	char const *token_name = token_string->get_token_string(token_index);
	long token_type = token_string->get_token_type(token_index);
	long transition_index = token_string->find_token_type(_animation_token_transition);

	if (transition_index != NONE)
	{
		result = add_transition(weapon_type, token_string, token_index, transition_index + 1, animation_index);
	}
	else if (token_type == _animation_token_damage)
	{
		if (token_string->get_token_count() >= token_index + 2)
		{
			long direction = token_string->get_damage_direction(token_index + 1);
			long region = token_string->get_damage_region(token_index + 2);

			if (direction != NONE)
			{
				if (region != NONE)
				{
					result = add_damage_animation(weapon_type, token, direction, region, NONE, animation_index);
				}
				else
				{
					print(_import_message_error, "'%s' is not a valid damage region in animation '%s'.", token_string->get_token_string(token_index + 2), token_string->get_name_string());
				}
			}
			else
			{
				print(_import_message_error, "'%s' is not a valid damage direction in animation '%s'.", token_string->get_token_string(token_index + 1), token_string->get_name_string());
			}
		}
		else
		{
			print(_import_message_error, "Not enough tokens found in death/damage animation '%s'", token_string->get_name_string());
		}
	}
	else
	{
		c_animation_id animation_id;

		animation_id.set_index((short)animation_index);

		c_model_animation const *animation = graph->get_animation(animation_id);

		match_assert(THIS_FILE, 1590, animation);

		if (animation->animation_type == _animation_base)
		{
			result = add_animation_entry(&weapon_type->actions, token, animation_index);
		}
		else
		{
			result = add_animation_entry(&weapon_type->overlays, token, animation_index);
		}
	}

	return result;
}

static bool add_damage_animation(c_weapon_type *weapon_type, string_id name, long direction, long region, long subgraph, long animation_index)
{
	bool result = false;
	s_animation_damage_actions *damage_actions = (s_animation_damage_actions *)find_or_add_named_block_entry(&weapon_type->damage_animations, name);

	if (damage_actions)
	{
		if (damage_actions->direction.count == 0)
		{
			for (long i = 0; i < k_total_damage_directions; i++)
			{
				s_animation_damage_direction *damage_direction;

				tag_block_add_element(&damage_actions->direction);
				damage_direction = (s_animation_damage_direction *)tag_block_get_element(&damage_actions->direction, i);
				for (long j = 0; j < k_total_damage_regions; j++)
				{
					tag_block_add_element(&damage_direction->region);
				}
			}
		}

		if (direction != NONE && region != NONE)
		{
			s_animation_damage_direction *damage_direction = (s_animation_damage_direction *)tag_block_get_element(&damage_actions->direction, direction);

			result = set_animation_id_in_block(&damage_direction->region, region, subgraph, animation_index);
		}
	}

	return result;
}

static bool add_transition(c_weapon_type *weapon_type, c_animation_graph_tokens *token_string, unsigned long source_index, unsigned long destination_index, long animation_index)
{
	match_assert(THIS_FILE, 1469, weapon_type);
	match_assert(THIS_FILE, 1470, token_string);


	bool result = false;
	long source_token_count = destination_index - source_index - 1;
	long destination_token_count = token_string->get_token_count() - destination_index;
	source_token_count = MIN(source_token_count, 3);
	destination_token_count = MIN(destination_token_count, 3);

	if (source_token_count != 0 && destination_token_count >= 2)
	{
		string_id source_name = token_string->combine_tokens(source_index, source_token_count);
		s_animation_transition_source *source = (s_animation_transition_source *)find_or_add_named_block_entry(&weapon_type->transitions, source_name);

		if (source)
		{
			source->state.name = token_string->get_token(source_index);
			source->state.index_a = NONE;
			source->state.index_b = NONE;
			source->state.transition_type = 0;
			if (source_token_count > 1)
			{
				source->state.index_a = (char)token_string->get_transition_direction(source_index + 1);
				if (source->state.index_a != NONE && source_token_count > 2)
				{
					source->state.index_b = (char)token_string->get_transition_region(source_index + 2);
				}
			}

			string_id destination_name = token_string->combine_tokens(destination_index, destination_token_count);
			s_animation_transition_destination transition_dest;

			csmemset(&transition_dest, 0, sizeof(transition_dest));
			transition_dest.full_name = token_string->get_name();
			transition_dest.mode_name = token_string->get_token(destination_index);
			transition_dest.state.name = token_string->get_token(destination_index + 1);
			transition_dest.state.index_a = NONE;
			transition_dest.state.index_b = NONE;
			transition_dest.state.transition_type = (char)token_string->get_transition_variant();
			transition_dest.animation.set_subgraph(NONE);
			transition_dest.animation.set_index((short)animation_index);
			if (destination_token_count > 2)
			{
				/* an original bug: this belongs to the destination */
				source->state.index_a = (char)token_string->get_transition_direction(destination_index + 2);
				if (source->state.index_a != NONE && destination_token_count > 3)
				{
					transition_dest.state.index_b = (char)token_string->get_transition_region(destination_index + 3);
				}
			}

			result = add_transition_destination(&source->destinations, destination_name, &transition_dest);
		}
	}

	return result;
}

bool c_model_animation_importer::add_to_modes(c_model_animation_graph *animation_graph, char const *animation_name, c_animation_graph_tokens *token_string, long animation_index, long animation_type)
{
	bool result;

	match_assert(THIS_FILE, 1614, animation_graph);
	match_assert(THIS_FILE, 1615, animation_name);
	match_assert(THIS_FILE, 1616, token_string);

	result = false;
	if (token_string->get_token_count() >= 4)
	{
		c_animation_mode *mode = (c_animation_mode *)find_or_add_named_block_entry(&animation_graph->contents.modes, token_string->get_token(0));

		if (mode)
		{
			c_weapon_class *weapon_class = (c_weapon_class *)find_or_add_named_block_entry(&mode->weapon_class, token_string->get_token(1));

			if (weapon_class)
			{
				c_weapon_type *weapon_type = (c_weapon_type *)find_or_add_named_block_entry(&weapon_class->types, token_string->get_token(2));

				if (weapon_type)
				{
					result = add_to_weapon_type(animation_graph, weapon_type, token_string, animation_index, 3);
				}
				else
				{
					print(_import_message_error, "unable to add '%s' to list '%s:%s' for animation '%s'", token_string->get_token_string(2), token_string->get_token_string(0), token_string->get_token_string(1), animation_name);
				}
			}
			else
			{
				print(_import_message_error, "unable to add '%s' to third-person mode list '%s' for animation '%s'", token_string->get_token_string(1), token_string->get_token_string(0), animation_name);
			}
		}
		else
		{
			print(_import_message_error, "unable to add '%s' to third-person mode list for animation '%s'", token_string->get_token_string(0), animation_name);
		}
	}

	return result;
}

bool c_model_animation_importer::add_animation_to_graph(c_model_animation_graph *graph, char const *animation_name, long animation_index, long animation_type)
{
	c_animation_graph_tokens token_string(animation_name);

	token_string.add_default_tokens();

	bool result = false;

	if (token_string.get_token_count() >= 2)
	{
		long token_type = token_string.get_token_type(0);

		if (token_type == _animation_token_object)
		{
			string_id object_name = token_string.get_token(1);

			result = add_object_overlay(&graph->contents.object_overlays, object_name, animation_index);
		}
		else if (token_type == _animation_token_vehicle_part)
		{
			string_id token = token_string.get_token(1); // unused, as below

			result = add_suspension(&graph->contents.suspensions, token_string.get_name(), animation_index);
		}
		else
		{
			result = add_to_modes(graph, animation_name, &token_string, animation_index, animation_type);
		}

		string_id token = token_string.get_token(1);
		char const *token_string0 = token_string.get_token_string(0);
		char const *token_string1 = token_string.get_token_string(1);

		if (!result)
		{
			string_id name = token_string.combine_tokens(0, token_string.get_token_count());

			print(_import_message_warning, "unable to add '%s' to animation graph. Entry '%s' may already be in use", animation_name, string_id_get_string_const(name));
		}
	}

	return result;
}

bool c_model_animation_importer::finish_animations()
{
	bool result = false;
	c_model_animation_graph *graph = m_new_graph.get_graph();

	if (graph)
	{
		graph->sort_animations(NULL, 0);
		graph->build_variation_links();
		SET_FLAG(graph->resources.flags, k_imported_with_codec_compressors_bit, true);
		graph->resources.compression_codec_version = k_model_animation_codec_version;
		result = true;
	}

	return result;
}

void c_model_animation_importer::restore_old_graph_data()
{
	if (m_old_graph.tag_is_open())
	{
		c_model_animation_graph const *old_graph;
		c_model_animation_graph *new_graph;

		print(_import_message_comment, "restoring old animation graph data...");
		old_graph = m_old_graph.get_graph_for_reading();
		new_graph = m_new_graph.get_graph();
		restore_old_object_overlays(&old_graph->contents.object_overlays, &new_graph->contents.object_overlays);
		restore_old_suspensions(&old_graph->contents.suspensions, &new_graph->contents.suspensions);
		restore_old_modes(&old_graph->contents.modes, &new_graph->contents.modes);
	}
}

static void restore_old_suspensions(tag_block const *old_block, tag_block *new_block)
{
	for (long i = 0; i < new_block->count; i++)
	{
		c_vehicle_suspension *new_suspension = (c_vehicle_suspension *)tag_block_get_element(new_block, i);
		long old_index = find_named_block_entry_index(old_block, new_suspension->name);

		if (old_index != NONE)
		{
			c_vehicle_suspension const *old_suspension = (c_vehicle_suspension const *)tag_block_get_element(old_block, old_index);

			new_suspension->marker_name = old_suspension->marker_name;
			new_suspension->offset = old_suspension->offset;
			new_suspension->extension_distance = old_suspension->extension_distance;
			new_suspension->compression_distance = old_suspension->compression_distance;
			new_suspension->region_name = old_suspension->region_name;
			new_suspension->destroyed_offset = old_suspension->destroyed_offset;
			new_suspension->destroyed_extension_distance = old_suspension->destroyed_extension_distance;
			new_suspension->destroyed_compression_distance = old_suspension->destroyed_compression_distance;
		}
	}
}

static void restore_old_object_overlays(tag_block const *old_block, tag_block *new_block)
{
	for (long i = 0; i < new_block->count; i++)
	{
		s_object_overlay *new_overlay = (s_object_overlay *)tag_block_get_element(new_block, i);
		long old_index = find_named_block_entry_index(old_block, new_overlay->name);

		if (old_index != NONE)
		{
			s_object_overlay const *old_overlay = (s_object_overlay const *)tag_block_get_element(old_block, old_index);

			new_overlay->object_function_reference = old_overlay->object_function_reference;
			new_overlay->mode = old_overlay->mode;
		}
	}
}

static void restore_old_modes(tag_block const *old_block, tag_block *new_block)
{
	for (long i = 0; i < new_block->count; i++)
	{
		c_animation_mode *new_mode = (c_animation_mode *)tag_block_get_element(new_block, i);
		long old_index = find_named_block_entry_index(old_block, new_mode->name);

		if (old_index != NONE)
		{
			c_animation_mode const *old_mode = (c_animation_mode const *)tag_block_get_element(old_block, old_index);

			tag_block_delete_all_elements(&new_mode->ik_points);
			duplicate_recursive_tag_block_elements(&old_mode->ik_points, &new_mode->ik_points);
			restore_old_weapon_classes(&old_mode->weapon_class, &new_mode->weapon_class);
		}
	}
}

static void restore_old_weapon_classes(tag_block const *old_block, tag_block *new_block)
{
	for (long i = 0; i < new_block->count; i++)
	{
		c_weapon_class *new_class = (c_weapon_class *)tag_block_get_element(new_block, i);
		long old_index = find_named_block_entry_index(old_block, new_class->name);

		if (old_index != NONE)
		{
			c_weapon_class const *old_class = (c_weapon_class const *)tag_block_get_element(old_block, old_index);

			tag_block_delete_all_elements(&new_class->ik_points);
			duplicate_recursive_tag_block_elements(&old_class->ik_points, &new_class->ik_points);
		}
	}
}

bool c_model_animation_importer::process_rename_file()
{
	bool result = false;
	c_model_animation_graph *graph = m_new_graph.get_graph();
	c_model_animation_graph const *old_graph = m_old_graph.get_graph_for_reading();

	if (graph)
	{
		s_file_reference rename_reference;
		char rename_filename[256] = "";
		FILE *rename = NULL;

		fopen_s(&rename, rename_filename, "r"); // so in the original: the name is still empty

		file_reference_copy(&rename_reference, &m_directory);
		file_reference_set_name(&rename_reference, "rename.txt");
		file_reference_get_name(&rename_reference, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), rename_filename);
		rename = NULL;
		if (fopen_s(&rename, rename_filename, "r") == 0)
		{
			char linebuffer[512];

			print(_import_message_comment, "processing rename.txt...");
			while (fgets(linebuffer, sizeof(linebuffer) - 1, rename))
			{
				char tempstring[512];
				short entry_index = NONE;
				char *separator;
				char *new_name;
				char *old_name;
				char *character;
				bool parse_error = false;

				linebuffer[NUMBEROF(linebuffer) - 1] = '\0';
				csstrnzcpy(tempstring, linebuffer, sizeof(tempstring));
				tempstring[NUMBEROF(tempstring) - 1] = '\0';

				/* the rest is a comment */
				separator = strchr(tempstring, ';');
				if (separator)
				{
					*separator = '\0';
				}

				separator = strchr(tempstring, '=');
				if (separator)
				{
					new_name = tempstring;
					old_name = separator + 1;
					*separator = '\0';
					while (isspace(*new_name) && *new_name)
					{
						new_name++;
					}
					while (isspace(*old_name) && *old_name)
					{
						old_name++;
					}
					for (character = &new_name[strlen(new_name) - 1]; character >= new_name; character--)
					{
						if (isspace(*character))
						{
							*character = '\0';
						}
						else
						{
							break;
						}
					}
					for (character = &old_name[strlen(old_name) - 1]; character >= old_name; character--)
					{
						if (isspace(*character))
						{
							*character = '\0';
						}
						else
						{
							break;
						}
					}

					if (new_name && strlen(new_name) > 0 && old_name && strlen(old_name) > 0)
					{
						c_animation_graph_tokens new_token_string(new_name);
						c_animation_graph_tokens old_token_string(old_name);

						entry_index = (short)find_named_block_entry_index(&graph->resources.animations, old_token_string.get_name());

						if (entry_index != NONE)
						{
							c_model_animation const *animation = (c_model_animation const *)tag_block_get_element(&graph->resources.animations, entry_index);

							if (add_animation_to_graph(graph, new_token_string.get_name_string(), entry_index, animation->animation_type))
							{
								print(_import_message_comment, "### renamed \"%s\" ==> \"%s\"", old_token_string.get_name_string(), new_token_string.get_name_string());
							}
							else
							{
								print(_import_message_warning, "failed to add %s into the animation graph as a rename of %s.", new_token_string.get_name_string(), old_token_string.get_name_string());
							}
						}
						else
						{
							print(_import_message_warning, "failed to find animation %s referenced in rename.txt.", old_token_string.get_name_string());
						}
					}
					else if (strlen(new_name) > 0 || strlen(old_name) > 0)
					{
						parse_error = true;
					}
				}
				else
				{
					for (character = tempstring; *character; character++)
					{
						if (!isspace(*character))
						{
							parse_error = true;
							break;
						}
					}
				}

				if (parse_error)
				{
					for (character = linebuffer; *character; character++)
					{
						if (*character == '\r' || *character == '\n')
						{
							*character = '\0';
							break;
						}
					}
					print(_import_message_error, "couldn't parse rename.txt line: \"%s\"", linebuffer);
				}
			}

			fclose(rename);
		}

		result = true;
	}

	return result;
}

bool c_model_animation_importer::populate_graph()
{
	bool result = false;
	c_model_animation_graph *graph = m_new_graph.get_graph();

	if (graph)
	{
		long animation_count;

		print(_import_message_comment, "populating animation graph...");
		animation_count = graph->resources.animations.count;
		for (long animation_index = 0; animation_index < animation_count; animation_index++)
		{
			c_animation_id animation_id;

			animation_id.set_index((short)animation_index);

			c_model_animation const *animation = graph->get_animation(animation_id);

			/* only the first of the variations of an animation is in the graph */
			if (animation->runtime_parent_animation_index == NONE)
			{
				char animation_name[128];

				string_id_get_string(animation->name, animation_name);
				add_animation_to_graph(graph, animation_name, animation_index, animation->animation_type);
			}
		}

		process_rename_file();
		restore_old_graph_data();
		print(_import_message_comment, "sorting graph entries...");
		graph->sort_contents();
		result = true;
	}

	return result;
}

bool c_model_animation_importer::match_nodes(c_model_animation_graph *new_graph, string_id animation_name, intermediate_animation_actor *intermediate_actor, unsigned long *node_flags, long bit_count)
{
	match_assert(THIS_FILE, 2034, new_graph);
	match_assert(THIS_FILE, 2035, intermediate_actor);
	match_assert(THIS_FILE, 2036, node_flags);

	long dest_node_index = 0;
	long total_model_nodes = new_graph->get_node_count();
	long total_actor_nodes = intermediate_actor->nodes.count;

	match_assert(THIS_FILE, 2041, bit_count>=total_model_nodes);

	csmemset(node_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(bit_count) * sizeof(unsigned long));

	long matching_node_count = 0;

	actor_node_to_graph_node.resize(total_actor_nodes);
	graph_node_to_actor_node.resize(total_model_nodes);
	actor_node_to_graph_node.fill(NONE);
	graph_node_to_actor_node.fill(NONE);

	if (total_model_nodes > 0)
	{
		long node_index;
		long actor_node_index;

		for (node_index = 0; node_index < total_model_nodes; node_index++)
		{
			animation_graph_node *node = new_graph->get_node(node_index);
			long *table_entry = graph_node_to_actor_node.get_element(node_index);

			match_assert(THIS_FILE, 2061, *table_entry == NONE);

			for (actor_node_index = 0; actor_node_index < total_actor_nodes; actor_node_index++)
			{
				intermediate_animation_actor_node const *actor_node = intermediate_actor->nodes.get_element(actor_node_index);
				char path_char[260];

				if (!WideCharToMultiByte(CP_UTF8, 0, actor_node->name, -1, path_char, sizeof(path_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 2069, false);
				}

				string_id actor_node_name = string_id_new(path_char);

				if (actor_node_name == node->name)
				{
					animation_graph_node *parent_node = node->parent_node_index != NONE ? new_graph->get_node(node->parent_node_index) : NULL;
					intermediate_animation_actor_node const *actor_parent_node = actor_node->parent_node_index != NONE ? intermediate_actor->nodes.get_element(actor_node->parent_node_index) : NULL;

					/* the first animation tells where the weapon is attached to the hands */
					if (node_index == m_weapon_root_node_index)
					{
						long parent_node_index = NONE;

						if (actor_node->parent_node_index != NONE)
						{
							parent_node_index = *actor_node_to_graph_node.get_element(actor_node->parent_node_index);
						}

						if (node->parent_node_index == NONE)
						{
							node->parent_node_index = (short)parent_node_index;
							parent_node = node->parent_node_index != NONE ? new_graph->get_node(node->parent_node_index) : NULL;
							if (parent_node)
							{
								node->next_sibling_node_index = parent_node->first_child_node_index;
								parent_node->first_child_node_index = (short)node_index;
							}
						}
						else if (node->parent_node_index != parent_node_index)
						{
							print(_import_message_error, "%s has a node [%s] that has a different parent than other animations", string_id_get_string_const(animation_name), actor_node->name);
						}
					}

					/* so in the original: without a parent this reads the name of NULL and the assertion fails */
					char path_char[260];

					if (!WideCharToMultiByte(CP_UTF8, 0, actor_parent_node->name, -1, path_char, sizeof(path_char), NULL, NULL))
					{
						match_assert(THIS_FILE, 2111, false);
					}

					if ((!parent_node && !actor_parent_node)
						|| (parent_node && actor_parent_node && parent_node->name == string_id_new(path_char)))
					{
						*table_entry = actor_node_index;
						matching_node_count++;

						long *actor_table_entry = actor_node_to_graph_node.get_element(actor_node_index);

						*actor_table_entry = node_index;
						break;
					}
					else if (actor_node_name != _string_id_camera_control && actor_node_name != _string_id_physics_control)
					{
						print(_import_message_error, "%s has a node [%s] that exists in the model, but they have different parent nodes", string_id_get_string_const(animation_name), actor_node->name);
					}
				}
			}

			BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2133, node_flags), node_index, *table_entry != NONE);
		}

		for (long local_actor_node_index = 0; local_actor_node_index < total_actor_nodes; local_actor_node_index++)
		{
			long *table_entry = actor_node_to_graph_node.get_element(local_actor_node_index);

			if (*table_entry == NONE)
			{
				intermediate_animation_actor_node const *actor_node = intermediate_actor->nodes.get_element(local_actor_node_index);
				char path_char[260];

				if (!WideCharToMultiByte(CP_UTF8, 0, actor_node->name, -1, path_char, sizeof(path_char), NULL, NULL))
				{
					match_assert(THIS_FILE, 2147, false);
				}

				string_id actor_node_name = string_id_new(path_char);

				if (actor_node_name == _string_id_camera_control || actor_node_name == _string_id_physics_control)
				{
					long local_node_index = tag_block_add_element(&new_graph->resources.node_list);

					match_assert(THIS_FILE, 2158, local_node_index!=NONE);

					matching_node_count++;
					total_model_nodes++;
					BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2164, node_flags), local_node_index, true);
					graph_node_to_actor_node.add_element(&local_actor_node_index);
					*table_entry = local_node_index;

					animation_graph_node *node = TAG_BLOCK_GET_ELEMENT(&new_graph->resources.node_list, local_node_index, animation_graph_node);
					char path_char[260];

					if (!WideCharToMultiByte(CP_UTF8, 0, actor_node->name, -1, path_char, sizeof(path_char), NULL, NULL))
					{
						match_assert(THIS_FILE, 2178, false);
					}

					node->name = string_id_new(path_char);
					node->parent_node_index = NONE;
					node->first_child_node_index = NONE;
					node->next_sibling_node_index = NONE;

					if (actor_node->parent_node_index != NONE)
					{
						long parent_node_index = actor_node_to_graph_node.element(actor_node->parent_node_index);

						if (parent_node_index != NONE)
						{
							animation_graph_node *parent_node = new_graph->get_node(parent_node_index);

							node->parent_node_index = (short)parent_node_index;
							node->next_sibling_node_index = parent_node->first_child_node_index;
							parent_node->first_child_node_index = (short)local_node_index;
						}
					}

					if (actor_node->first_child_node_index != NONE)
					{
						long first_child_node_index = actor_node_to_graph_node.element(actor_node->first_child_node_index);

						if (first_child_node_index != NONE)
						{
							node->first_child_node_index = (short)first_child_node_index;
						}
					}
				}
				else
				{
					print(_import_message_warning, "%s has a node [%s] that does not exist in the model", string_id_get_string_const(animation_name), actor_node->name);
				}
			}
		}

		{
			array_template<intermediate_animation_frame> new_frames;
			array_template<intermediate_animation_actor_node> new_nodes;

			new_nodes.resize(matching_node_count);
			new_frames.resize(intermediate_actor->frames.count);

			for (node_index = 0; node_index < total_model_nodes; node_index++)
			{
				long table_entry = graph_node_to_actor_node.element(node_index);

				if (table_entry != NONE)
				{
					match_assert(THIS_FILE, 2227, table_entry<intermediate_actor->nodes.count);

					intermediate_animation_actor_node const *src_node = intermediate_actor->nodes.get_element(table_entry);
					intermediate_animation_actor_node *dest_node = new_nodes.get_element(dest_node_index);

					*dest_node = *src_node;
					dest_node_index++;
				}
			}
			match_assert(THIS_FILE, 2234, dest_node_index==matching_node_count);

			long frame_index;

			for (frame_index = 0; frame_index < intermediate_actor->frames.count; frame_index++)
			{
				intermediate_animation_frame *src_frame = intermediate_actor->frames.get_element(frame_index);
				intermediate_animation_frame *dest_frame = new_frames.get_element(frame_index);

				dest_frame->nodes.resize(matching_node_count);
				dest_node_index = 0;
				for (node_index = 0; node_index < total_model_nodes; node_index++)
				{
					long table_entry = graph_node_to_actor_node.element(node_index);

					if (table_entry != NONE)
					{
						match_assert(THIS_FILE, 2250, table_entry<src_frame->nodes.count);

						intermediate_animation_frame_node const *src_node = src_frame->nodes.get_element(table_entry);
						intermediate_animation_frame_node *dest_node = dest_frame->nodes.get_element(dest_node_index);

						*dest_node = *src_node;
						dest_node_index++;
					}
				}
				match_assert(THIS_FILE, 2257, dest_node_index==matching_node_count);
			}

			intermediate_actor->frames.resize(new_frames.count);
			intermediate_actor->nodes.resize(new_nodes.count);

			for (node_index = 0; node_index < new_nodes.count; node_index++)
			{
				intermediate_animation_actor_node const *src_node = new_nodes.get_element(node_index);
				intermediate_animation_actor_node *dest_node = intermediate_actor->nodes.get_element(node_index);

				*dest_node = *src_node;
			}

			for (frame_index = 0; frame_index < new_frames.count; frame_index++)
			{
				intermediate_animation_frame *src_frame = new_frames.get_element(frame_index);
				intermediate_animation_frame *dest_frame = intermediate_actor->frames.get_element(frame_index);

				dest_frame->nodes.resize(src_frame->nodes.count);
				for (node_index = 0; node_index < src_frame->nodes.count; node_index++)
				{
					intermediate_animation_frame_node const *src_node = src_frame->nodes.get_element(node_index);
					intermediate_animation_frame_node *dest_node = dest_frame->nodes.get_element(node_index);

					*dest_node = *src_node;
				}
			}

			intermediate_actor->node_count = (short)new_nodes.count;
		}
	}

	return matching_node_count > 0;
}

intermediate_node const *c_model_animation_importer::get_model_node(long node_index)
{
	intermediate_node const *node = NULL;

	if (node_index >= m_nodes.hands_nodes.count || m_nodes.hands_nodes.count == 0)
	{
		node_index -= m_nodes.hands_nodes.count;
		if (node_index < m_nodes.model_nodes.count)
		{
			node = m_nodes.model_nodes.get_element(node_index);
		}
	}
	else
	{
		node = m_nodes.hands_nodes.get_element(node_index);
	}

	return node;
}

bool c_model_animation_importer::build_static_data(unsigned long const *animated_translation_flags, unsigned long const *animated_rotation_flags, unsigned long const *animated_scale_flags, unsigned long *static_translation_flags, unsigned long *static_rotation_flags, unsigned long *static_scale_flags, array_template<byte> *static_data, long node_count, intermediate_animation_actor const *actor)
{
	bool result = true;
	intermediate_animation_frame const *intermediate_first_frame = actor->frames.elements;

	csmemset(static_translation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(node_count) * sizeof(unsigned long));
	csmemset(static_rotation_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(node_count) * sizeof(unsigned long));
	csmemset(static_scale_flags, 0, BIT_VECTOR_SIZE_IN_LONGS(node_count) * sizeof(unsigned long));

	/* the codecs align their data to 32 bytes */
	static_data->resize(32);

	short node_index;
	bool store_all_nodes = false; // never set, the name is a guess

	for (node_index = 0; node_index < node_count; node_index++)
	{
		intermediate_node const *model_node = get_model_node(node_index);
		intermediate_animation_frame_node const *intermediate_first_frame_node = &intermediate_first_frame->nodes.elements[node_index];

		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2343, animated_rotation_flags), node_index))
		{
			match_vassert(THIS_FILE, 2345, valid_real_quaternion(&intermediate_first_frame_node->orientation.rotation), csnzprintf(temporary, sizeof(temporary), sizeof(temporary),
				"%s: assert_valid_real_quaternion(%f, %f, %f / %f)", "&intermediate_first_frame_node->orientation.rotation", intermediate_first_frame_node->orientation.rotation.v.i, intermediate_first_frame_node->orientation.rotation.v.j, intermediate_first_frame_node->orientation.rotation.v.k, intermediate_first_frame_node->orientation.rotation.w));

			if (!model_node
				|| store_all_nodes
				|| !realcmp(model_node->orientation.rotation.w, intermediate_first_frame_node->orientation.rotation.w)
				|| !realcmp(model_node->orientation.rotation.v.i, intermediate_first_frame_node->orientation.rotation.v.i)
				|| !realcmp(model_node->orientation.rotation.v.j, intermediate_first_frame_node->orientation.rotation.v.j)
				|| !realcmp(model_node->orientation.rotation.v.k, intermediate_first_frame_node->orientation.rotation.v.k))
			{
				c_quantized_quaternion_8byte rotation;

				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2349, static_rotation_flags), node_index, true);
				rotation.compress(&intermediate_first_frame_node->orientation.rotation);
				static_data->append(&rotation, sizeof(rotation));
			}
		}
	}

	for (node_index = 0; node_index < node_count; node_index++)
	{
		intermediate_node const *model_node = get_model_node(node_index);
		intermediate_animation_frame_node const *intermediate_first_frame_node = &intermediate_first_frame->nodes.elements[node_index];

		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2363, animated_translation_flags), node_index))
		{
			match_assert_valid_real_point3d(THIS_FILE, 2365, &intermediate_first_frame_node->orientation.translation);

			if (!model_node
				|| store_all_nodes
				|| !realcmp(model_node->orientation.translation.x, intermediate_first_frame_node->orientation.translation.x)
				|| !realcmp(model_node->orientation.translation.y, intermediate_first_frame_node->orientation.translation.y)
				|| !realcmp(model_node->orientation.translation.z, intermediate_first_frame_node->orientation.translation.z))
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2369, static_translation_flags), node_index, true);
				static_data->append(&intermediate_first_frame_node->orientation.translation, sizeof(intermediate_first_frame_node->orientation.translation));
			}
		}
	}

	for (node_index = 0; node_index < node_count; node_index++)
	{
		intermediate_node const *model_node = get_model_node(node_index);
		intermediate_animation_frame_node const *intermediate_first_frame_node = &intermediate_first_frame->nodes.elements[node_index];

		if (!BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 2381, animated_scale_flags), node_index))
		{
			match_vassert(THIS_FILE, 2383, valid_real(intermediate_first_frame_node->orientation.scale), csnzprintf(temporary, sizeof(temporary), sizeof(temporary),
				"%s: assert_valid_real(0x%08X %f)", "intermediate_first_frame_node->orientation.scale", *(long const *)&intermediate_first_frame_node->orientation.scale, intermediate_first_frame_node->orientation.scale));

			if (!model_node || store_all_nodes || !realcmp(intermediate_first_frame_node->orientation.scale, 1.0f))
			{
				BIT_VECTOR_SET_FLAG(match_assert_return(THIS_FILE, 2387, static_scale_flags), node_index, true);
				static_data->append(&intermediate_first_frame_node->orientation.scale, sizeof(real));
			}
		}
	}

	s_animation_codec_header *static_header = (s_animation_codec_header *)static_data->elements;

	csmemset(static_header, 0, 32);
	static_header->compression_type = 1;
	static_header->total_rotated_nodes = (byte)bit_vector_count_bits(static_rotation_flags, node_count);
	static_header->total_translated_nodes = (byte)bit_vector_count_bits(static_translation_flags, node_count);
	static_header->total_scaled_nodes = (byte)bit_vector_count_bits(static_scale_flags, node_count);
	static_header->translation_offset = 32 + static_header->total_rotated_nodes * sizeof(c_quantized_quaternion_8byte);
	static_header->scale_offset = static_header->translation_offset + static_header->total_translated_nodes * sizeof(real_point3d);
	match_assert(THIS_FILE, 2402, static_header->scale_offset + (static_header->total_scaled_nodes*sizeof(real)) == static_data->count);

	return result;
}

void c_model_animation_importer::build_pill_offsets(c_model_animation_graph const *graph, intermediate_animation_actor const *actor, c_model_animation *animation)
{
	if (animation->contains_pill_offset_data())
	{
		animation->remove_pill_offset_data();
	}

	c_animation_data animation_data;

	animation->get_local_animation_data(&animation_data);

	long physics_control_node_index = graph->find_node(_string_id_physics_control);

	if (physics_control_node_index != NONE && animation_data.node_contains_animated_translation_data((short)physics_control_node_index))
	{
		void const *uncompressed_data = animation_data.get_uncompressed_data(); // unused
		array_template<real_point3d> pill_offsets;

		for (long frame_index = 0; frame_index < animation->frame_count; frame_index++)
		{
			real_orientation orientation = *global_identity_orientation;

			get_node_root_relative_orientation(graph, actor, physics_control_node_index, frame_index, &orientation);
			pill_offsets.add_element(&orientation.translation);
		}

		animation->set_pill_offset_data((dynamic_array const *)&pill_offsets);
	}
}

/* Empty in the program (tool 0x5acc90), called by nothing, and behind the last function of this file. Its name is ours. */
void model_animation_importer_empty_function(void)
{
}
