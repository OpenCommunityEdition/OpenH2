/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_graph_definitions.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "cseries/track_memory.h"
#include "errors/error_report.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "objects/damage.h"
#include "tag_files/files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_import_definitions.h"
#include "tool/animations/animation_joints.h"
#include "tool/animations/import_animations.h"
#include "tool/animations/intermediate_animation.h"
#include "tool/animations/intermediate_animation_compression.h"
#include "tool/geometry/intermediate_geometry/intermediate_geometry.h"
#include "tool/skeletons/intermediate_skeleton.h"
#include "tool/tool.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* ---------- constants */

#define THIS_FILE "animations\\import_animations.cpp"

#define EXPORTED_UNITS_PER_WORLD_UNIT 100.0f
#define LARGE_TRANSLATION 100.0f

#define ANIMATION_NAME_TOKEN_SEPARATORS ":%"

enum
{
	MAXIMUM_FILES_PER_ANIMATION_DIRECTORY = 500,
	MAXIMUM_ANIMATION_NAME_LENGTH = 31,
	MAXIMUM_COMPARED_ANIMATION_NAME_LENGTH = 27,
	MINIMUM_COMPRESSED_FRAME_COUNT = 6,
	MAXIMUM_RENAME_LINE_LENGTH = 512,
	EXPORTED_FRAME_RATE = 30
};

/* import_animation_globals_s.flags */
enum
{
	_import_animations_verbose_bit = 0,
	_import_animations_uncompressed_bit,
	_import_animations_world_relative_bit,
	NUMBER_OF_IMPORT_ANIMATIONS_FLAGS
};

/* ---------- types */

struct import_animation_find_model_nodes_data
{
	long file_count;
	bool mismatch;
	char name[MAXIMUM_INTERMEDIATE_PATH_LENGTH];
	array_template<intermediate_node> *nodes;
	unsigned long *checksum;
};

/* ---------- prototypes */

static bool import_animation_begin(char *animation_graph_name, file_reference *directory, error_report_state *errors, long flags);
static bool import_animation_process(file_reference *directory);
static bool import_animation_end();

static bool import_animation(file_reference *file, void *user_data);
static bool import_moving_animation(file_reference *file, void *user_data);
static bool import_rotation_animation(file_reference *file, void *user_data);
static bool import_overlay_animation(file_reference *file, void *user_data);
static bool import_replacement_animation(file_reference *file, void *user_data);
static bool import_3d_animation(file_reference *file, void *user_data);
static bool import_world_animation(file_reference *file, void *user_data);
void import_animation_cleanup(void *user_data);

static bool import_animation_private(file_reference *file, short type, short frame_info_type, word flags);
static bool import_animation_should_skip(file_reference const *file);
static void import_animation_nodes(animation_graph *animation_graph, intermediate_animation_actor const *actor);
static void import_animation_frame_info(animation *animation, intermediate_animation_actor const *actor);
static bool import_animation_frame_data(animation *animation, intermediate_animation_actor const *actor, bool compressed);
static void import_animation__flag_nodes_with_animation(animation *animation, intermediate_animation_actor const *actor);
static void intermediate_actor_get_frame_yaw_rotation(intermediate_animation_actor const *actor, short frame_index, real *yaw);
static void copy_rotation(animation const *animation, real_quaternion const *base_rotation, real_quaternion const *rotation, compressed_quaternion_8byte *compressed_rotation);

static short integrate_new_animation(char const *name, bool only_find);
static void animation_add_to_graph(animation_graph *animation_graph, short animation_index, char const *name);
static void animation_add_to_list(animation_list *list, char *name, tag_block *block, animation_graph *animation_graph, short animation_index);
static short animation_get_list_index(animation_list *list, char *name, bool match_prefix);
static short animation_get_type_from_list(char const **list, short count, char const *name, bool match_prefix);
static animation_aiming_screen_bounds *find_aiming_screen_bounds(char const *name);
static void bleed_damage_animations(animation_graph *animation_graph);
static void remove_reduntant_seats(animation_graph *animation_graph);
static void copy_animation_indices_from_old_graph(animation_graph *new_animation_graph, animation_graph *old_animation_graph);

static void add_token_seperators_and_convert_to_string_id(char *string);
static bool compare_with_tokenized_string_and_adopt_tokens(c_old_string_id *name, char *tokenized_string);
static void update_animation_names_with_tokenized_string(char *tokenized_string);

static bool import_animation_find_model_nodes_import_jms(file_reference *file, void *user_data);

/* ---------- globals */

import_animation_globals_s *import_animation_globals;

static import_definition import_animation_import_definitions[] =
{
	{ "jma", import_animation, import_animation_cleanup, NULL },
	{ "jmm", import_moving_animation, import_animation_cleanup, NULL },
	{ "jmt", import_rotation_animation, import_animation_cleanup, NULL },
	{ "jmo", import_overlay_animation, import_animation_cleanup, NULL },
	{ "jmr", import_replacement_animation, import_animation_cleanup, NULL },
	{ "jmz", import_3d_animation, import_animation_cleanup, NULL },
	{ "jmw", import_world_animation, import_animation_cleanup, NULL }
};

import_definition import_animation_find_model_nodes_import_definitions[] =
{
	{ "jms", import_animation_find_model_nodes_import_jms, NULL, NULL }
};

/* ---------- inline code */

static inline bool animation_names_equal(char const *name0, char const *name1)
{
	char string0[128];
	char string1[128];

	strcpy(string0, name0);
	strcpy(string1, name1);
	string_id_convert_string(string0);
	string_id_convert_string(string1);

	return !strcmp(string0, string1);
}

static inline bool animation_names_equal_without_tokens(char const *name0, char const *name1)
{
	char string0[128];
	char string1[128];

	strcpy(string0, name0);
	strcpy(string1, name1);
	string_id_convert_string(string0);
	string_id_convert_string(string1);

	return !strncmp(string0, string1, MAXIMUM_COMPARED_ANIMATION_NAME_LENGTH);
}

static inline bool animation_name_has_prefix(char const *name, char const *prefix)
{
	char string0[128];
	char string1[128];

	strcpy(string0, name);
	strcpy(string1, prefix);
	string_id_convert_string(string0);
	string_id_convert_string(string1);

	return strstr(string0, string1) == string0;
}

template<typename t_type>
static inline void delete_tracked(char const *file, long line, t_type *pointer)
{
	pointer->~t_type();
	debug_free(pointer, file, line);
}

static inline short get_parent_damage_part(short damage_part)
{
	static short const parent_damage_parts[NUMBER_OF_DAMAGE_PARTS] =
	{
		NONE,
		_damage_part_gut,
		_damage_part_chest,
		_damage_part_chest,
		_damage_part_left_shoulder,
		_damage_part_gut,
		_damage_part_left_leg,
		_damage_part_chest,
		_damage_part_right_shoulder,
		_damage_part_gut,
		_damage_part_right_leg
	};

	match_assert(THIS_FILE, 2455, damage_part>=0 && damage_part<NUMBER_OF_DAMAGE_PARTS);

	return parent_damage_parts[damage_part];
}

static __forceinline void convert_name(c_old_string_id *name)
{
	char string[128];

	strcpy(string, name->get_string());
	string_id_convert_string(string);
	name->set_string(string);
}

static __forceinline bool set_original_animation_imported(char const *name)
{
	short original_animation_index;

	for (original_animation_index = 0; original_animation_index < import_animation_globals->original_animation_count; original_animation_index++)
	{
		if (animation_names_equal_without_tokens(import_animation_globals->original_animations[original_animation_index].name.get_string(), name))
		{
			import_animation_globals->original_animations[original_animation_index].imported = true;
			return true;
		}
	}

	return false;
}

static __forceinline bool find_render_directory(file_reference *directory, file_reference *render_directory)
{
	file_reference previous_directory;

	file_reference_copy(&previous_directory, directory);
	file_reference_remove_directory(directory);

	while (!file_references_equal(directory, &previous_directory))
	{
		file_reference_copy(render_directory, directory);
		file_reference_add_directory(render_directory, "render");
		if (file_exists(render_directory))
		{
			return true;
		}

		file_reference_copy(&previous_directory, directory);
		file_reference_remove_directory(directory);
	}

	return false;
}

static __forceinline short find_animation_by_name(bool const *root_animations, char const *name)
{
	short animation_index;

	for (animation_index = 0; animation_index < import_animation_globals->animation_graph->animations.count; animation_index++)
	{
		animation *animation = animation_graph_get_animation(import_animation_globals->animation_graph, animation_index);

		if (root_animations[animation_index] && !strncmp(name, animation->name.get_string(), strlen(name)))
		{
			return animation_index;
		}
	}

	return NONE;
}

/* ---------- code */

/* converts the animations of one model for another model */
void target_animations(char **arguments)
{
	file_reference import_directory;
	file_reference export_directory;
	char import_model_path[256];
	char import_model_name[256];
	char export_model_path[256];
	char export_name[256];
	unsigned long checksum;

	match_assert(THIS_FILE, 305, import_animation_globals == NULL);
	import_animation_globals = match_new(THIS_FILE, 306, import_animation_globals_s);

	if (tool_build_paths(arguments[0], "animations", &import_directory, import_model_path, import_model_name) &&
		tool_build_paths(arguments[1], "animations", &export_directory, export_model_path, export_name))
	{
		file_reference directory;
		char tag_directory_name[256];
		char tag_name[256];

		import_animation_find_model_nodes(&import_directory, &import_animation_globals->import_model_nodes, &checksum);
		import_animation_find_model_nodes(&export_directory, &import_animation_globals->export_model_nodes, &checksum);

		if (tool_build_paths(arguments[0], "animations", &directory, tag_directory_name, tag_name))
		{
			file_reference *files = (file_reference *)match_malloc(THIS_FILE, 334, MAXIMUM_FILES_PER_ANIMATION_DIRECTORY * sizeof(file_reference));

			if (files)
			{
				short file_count = find_files(0, &directory, MAXIMUM_FILES_PER_ANIMATION_DIRECTORY, files);
				long file_index;

				for (file_index = 0; file_index < file_count; file_index++)
				{
					file_reference *file = &files[file_index];

					if (get_import_definition_from_file_reference(import_animation_import_definitions, NUMBEROF(import_animation_import_definitions), file))
					{
						char name[256];
						intermediate_animation *import_animation;

						file_reference_get_name(file, FLAG(_name_filename_bit), name);
						printf("### %s\n", name);

						import_animation = intermediate_animation_new_from_jma(file);
						if (import_animation && global_version_number >= INTERMEDIATE_ANIMATION_VERSION)
						{
							intermediate_animation_actor *import_actor;
							intermediate_animation_actor *export_actor;
							file_reference export_file;
							long frame_index;

							intermediate_skeleton import_skeleton;
							import_skeleton.create(import_animation_globals->import_model_nodes.elements, import_animation_globals->import_model_nodes.size());

							intermediate_skeleton export_skeleton;
							export_skeleton.create(import_animation_globals->export_model_nodes.elements, import_animation_globals->export_model_nodes.size());

							intermediate_animation export_animation;
							export_animation.frame_count = import_animation->frame_count;
							export_animation.frame_rate = import_animation->frame_rate;
							export_animation.export_time = import_animation->export_time;
							export_animation.actors.resize_fill(1, 0);

							import_actor = &import_animation->actors[0];
							export_actor = &export_animation.actors[0];

							strcpy(export_actor->name, import_actor->name);
							export_actor->frames.resize_fill(import_actor->frames.size(), 0);
							export_actor->node_count = export_skeleton.nodes.count;
							export_actor->nodes.resize_fill(export_skeleton.nodes.count, 0);
							export_skeleton.apply_node_remap(export_actor->nodes.elements, export_actor->nodes.size());

							import_skeleton.process_match(import_actor->nodes.elements, import_actor->nodes.count);
							export_skeleton.process_match(import_actor->nodes.elements, import_actor->nodes.count);

							for (frame_index = 0; frame_index < export_animation.frame_count; frame_index++)
							{
								intermediate_animation_frame *import_frame;
								intermediate_animation_frame *export_frame;
								long node_index;

								import_frame = &import_actor->frames[frame_index];
								match_assert(THIS_FILE, 401, import_frame);

								export_frame = &export_actor->frames[frame_index];
								match_assert(THIS_FILE, 405, export_frame);

								export_frame->nodes.resize(export_actor->node_count);

								for (node_index = 0; node_index < export_actor->node_count; node_index++)
								{
									intermediate_node *export_model_node;
									intermediate_animation_frame_node *export_node;
									long import_node_index;

									export_model_node = &import_animation_globals->export_model_nodes.element(node_index);
									match_vassert(THIS_FILE, 417, export_model_node, "###ERROR found the export model node index but no object exists");

									export_node = &export_frame->nodes[node_index];
									match_vassert(THIS_FILE, 421, export_node, "###ERROR could not find the node in the export animation frame");

									import_node_index = export_skeleton.original_to_sorted_indices.element(node_index);
									if (import_node_index == NONE)
									{
										export_node->orientation = export_model_node->orientation;
									}
									else
									{
										intermediate_animation_frame_node *import_node;
										intermediate_node *import_model_node;
										long import_model_node_index;

										import_node = &import_frame->nodes[import_node_index];
										match_vassert(THIS_FILE, 436, import_node, "###ERROR could not find the node in the import animation frame");

										import_model_node_index = import_skeleton.sorted_to_original_indices.element(import_node_index);
										match_vassert(THIS_FILE, 440, import_model_node_index != NONE, "###ERROR could not find a matching model node for the import model!");

										import_model_node = &import_animation_globals->import_model_nodes.element(import_model_node_index);
										match_vassert(THIS_FILE, 442, import_model_node, "###ERROR found the import model node index but no object exists");

										export_node->orientation = import_node->orientation;
										export_node->orientation.translation.x -= import_model_node->orientation.translation.x;
										export_node->orientation.translation.y -= import_model_node->orientation.translation.y;
										export_node->orientation.translation.z -= import_model_node->orientation.translation.z;
										export_node->orientation.translation.x += export_model_node->orientation.translation.x;
										export_node->orientation.translation.y += export_model_node->orientation.translation.y;
										export_node->orientation.translation.z += export_model_node->orientation.translation.z;
									}
								}
							}

							file_reference_get_name(&export_directory, FLAG(_name_directory_bit), name);
							file_reference_create_from_path(&export_file, name, true);
							file_reference_get_name(file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name);
							file_reference_set_name(&export_file, name);
							import_animations_export(&export_animation, &export_file);
						}
					}
				}
			}
		}
	}
}

/* brings the exported files of a directory up to the current version */
void export_animations(char **arguments)
{
	intermediate_skeleton unused_skeleton0;
	intermediate_skeleton unused_skeleton1;
	file_reference directory;
	char tag_directory_name[256];
	char tag_name[256];

	if (tool_build_paths(arguments[0], "animations", &directory, tag_directory_name, tag_name))
	{
		file_reference *files = (file_reference *)match_malloc(THIS_FILE, 499, MAXIMUM_FILES_PER_ANIMATION_DIRECTORY * sizeof(file_reference));

		if (files)
		{
			short file_count = find_files(0, &directory, MAXIMUM_FILES_PER_ANIMATION_DIRECTORY, files);
			short file_index;

			for (file_index = 0; file_index < file_count; file_index++)
			{
				file_reference *file = &files[file_index];

				if (get_import_definition_from_file_reference(import_animation_import_definitions, NUMBEROF(import_animation_import_definitions), file))
				{
					char name[256];
					intermediate_animation *animation;

					file_reference_get_name(file, FLAG(_name_filename_bit), name);
					printf("### %s\n", name);

					animation = intermediate_animation_new_from_jma(file);
					if (animation)
					{
						if (global_version_number < INTERMEDIATE_ANIMATION_VERSION)
						{
							intermediate_skeleton skeleton;
							intermediate_animation_actor *actor = &animation->actors[0];
							short frame_index;

							if (global_version_number >= INTERMEDIATE_ANIMATION_NODE_HIERARCHY_VERSION)
							{
								skeleton.create(actor->nodes.elements, actor->nodes.count);
							}
							else
							{
								long animation_graph_index = tag_load(MODEL_ANIMATION_GRAPH_TAG, tag_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

								if (animation_graph_index != NONE)
								{
									animation_graph *animation_graph = animation_graph_definition_get(animation_graph_index);

									if (animation_graph->nodes.count == actor->node_count)
									{
										skeleton.create((animation_graph_node *)animation_graph->nodes.address, animation_graph->nodes.count);
									}
									tag_unload(animation_graph_index);
								}

								if (!skeleton.created)
								{
									array_template<intermediate_node> model_nodes;
									unsigned long checksum;

									if (import_animation_find_model_nodes(&directory, &model_nodes, &checksum))
									{
										skeleton.create(model_nodes.elements, model_nodes.count);
									}
								}
							}

							if (!skeleton.created)
							{
								error(_error_silent, "### WARNING SKIPPING FILE!!! WAY TO OLD OF VERSION!!!  WE NEED AN ANIMATION GRAPH");
								continue;
							}

							skeleton.process_sorted_order();
							skeleton.apply_node_remap(actor->nodes.elements, actor->nodes.count);
							for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
							{
								skeleton.apply_array_reorder(actor->frames[frame_index].nodes.elements, actor->frames[frame_index].nodes.count);
							}

							import_animations_export(animation, file);
						}
						else
						{
							printf("%s IS NEW!\n", name);
						}

						intermediate_animation_delete(animation);
					}
					else
					{
						error(_error_silent, "### WARNING %s CANNOT BE READ!", name);
					}
				}
			}

			match_free(THIS_FILE, 592, files);
		}
		else
		{
			error(_error_silent, "couldn't allocate memory for directory scan.");
		}
	}
}

void import_animations_export(intermediate_animation *animation, file_reference *file)
{
	unsigned long error_code;
	char buffer[1024];

	if (file_create(file))
	{
		intermediate_animation_actor *actor;
		long node_index;
		long frame_index;

		file_open(file, FLAG(_permission_write_bit), &error_code);
		actor = &animation->actors[0];

		sprintf(buffer, "%d\n", INTERMEDIATE_ANIMATION_VERSION);
		file_write(file, strlen(buffer), buffer);
		sprintf(buffer, "%d\n", time(NULL));
		file_write(file, strlen(buffer), buffer);
		sprintf(buffer, "%d\n", actor->frames.count);
		file_write(file, strlen(buffer), buffer);
		sprintf(buffer, "%d\n", EXPORTED_FRAME_RATE);
		file_write(file, strlen(buffer), buffer);
		sprintf(buffer, "%d\n", 1);
		file_write(file, strlen(buffer), buffer);
		sprintf(buffer, "%s\n", actor->name);
		file_write(file, strlen(buffer), buffer);
		sprintf(buffer, "%d\n", actor->node_count);
		file_write(file, strlen(buffer), buffer);

		for (node_index = 0; node_index < actor->nodes.count; node_index++)
		{
			intermediate_animation_actor_node *node = &actor->nodes[node_index];

			sprintf(buffer, "%s\n", node->name);
			file_write(file, strlen(buffer), buffer);
			sprintf(buffer, "%d\n", node->parent_node_index);
			file_write(file, strlen(buffer), buffer);
		}

		for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
		{
			intermediate_animation_frame *frame = &actor->frames[frame_index];

			for (node_index = 0; node_index < actor->node_count; node_index++)
			{
				intermediate_animation_actor_node *actor_node = &actor->nodes[node_index];
				intermediate_animation_frame_node *node = &frame->nodes[node_index];

				if (actor_node->parent_node_index != NONE)
				{
					orientations_multiply(&frame->nodes[actor_node->parent_node_index].orientation, &node->orientation, &node->orientation);
				}

				sprintf(buffer, "%f\t%f\t%f\n", node->orientation.translation.x * EXPORTED_UNITS_PER_WORLD_UNIT, node->orientation.translation.y * EXPORTED_UNITS_PER_WORLD_UNIT, node->orientation.translation.z * EXPORTED_UNITS_PER_WORLD_UNIT);
				file_write(file, strlen(buffer), buffer);
				sprintf(buffer, "%f\t%f\t%f\t%f\n", node->orientation.rotation.v.i, node->orientation.rotation.v.j, node->orientation.rotation.v.k, node->orientation.rotation.w);
				file_write(file, strlen(buffer), buffer);
				sprintf(buffer, "%f\n", node->orientation.scale);
				file_write(file, strlen(buffer), buffer);
			}
		}

		file_close(file);
	}
	else
	{
		char name[256];

		file_reference_get_name(file, FLAG(_name_filename_bit), name);
		error(_error_silent, "### ERROR failed to write over file %s", name);
	}
}

void import_animations(char **arguments)
{
	import_animations_internal(arguments[0], 0);
}

void import_animations_uncompressed(char **arguments)
{
	import_animations_internal(arguments[0], FLAG(_import_animations_uncompressed_bit));
}

void import_animations_internal(char *source_name, long flags)
{
	file_reference directory;
	char tag_directory_name[256];
	char tag_name[256];

	if (tool_build_paths(source_name, "animations", &directory, tag_directory_name, tag_name))
	{
		error_report_state errors(TEST_FLAG(flags, _import_animations_verbose_bit));

		if (import_animation_begin(tag_name, &directory, &errors, flags))
		{
			use_import_definitions(import_animation_import_definitions, NUMBEROF(import_animation_import_definitions), &directory, NULL);
			if (import_animation_process(&directory))
			{
				tag_save(import_animation_globals->animation_graph_index);
			}
		}
		import_animation_end();
	}
}

static bool import_animation_begin(char *animation_graph_name, file_reference *directory, error_report_state *errors, long flags)
{
	bool success = false;

	match_assert(THIS_FILE, 775, import_animation_globals == NULL);
	import_animation_globals = match_new(THIS_FILE, 776, import_animation_globals_s);

	if (import_animation_globals)
	{
		import_animation_globals->animation_graph_index = NONE;
		import_animation_globals->old_animation_graph_index = NONE;
		import_animation_globals->old_animation_graph = NULL;
		import_animation_globals->original_animations = (original_animation *)match_malloc(THIS_FILE, 784, MAXIMUM_ANIMATIONS_PER_GRAPH * sizeof(original_animation));

		if (import_animation_globals->original_animations)
		{
			long animation_graph_index = tag_load(MODEL_ANIMATION_GRAPH_TAG, animation_graph_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit));

			if (animation_graph_index == NONE)
			{
				animation_graph_index = tag_new(MODEL_ANIMATION_GRAPH_TAG, animation_graph_name);
			}
			else
			{
				// the old graph stays loaded, to take its indices over into the new one
				tag_orphan(animation_graph_index);
				import_animation_globals->old_animation_graph = animation_graph_definition_get(animation_graph_index);
				import_animation_globals->old_animation_graph_index = animation_graph_index;
				animation_graph_index = tag_load(MODEL_ANIMATION_GRAPH_TAG, animation_graph_name, FLAG(_tag_load_for_editing_bit) | FLAG(_tag_load_without_children_bit));
			}

			if (tool_can_save_tag(animation_graph_index, false))
			{
				file_reference first_person_hands_directory;

				import_animation_globals->animation_graph_index = animation_graph_index;
				import_animation_globals->animation_graph = animation_graph_definition_get(animation_graph_index);
				import_animation_globals->animation_graph_name = animation_graph_name;
				import_animation_globals->errors = errors;
				import_animation_globals->error = NULL;
				import_animation_globals->flags = flags;

				if (strstr(import_animation_globals->animation_graph_name, "fp"))
				{
					import_animation_globals->first_person = true;
					import_animation_globals->ignore_node_checksums = true;
					file_reference_create_from_path(&first_person_hands_directory, "data\\objects\\characters\\masterchief\\fp\\animations", true);
				}
				else
				{
					import_animation_globals->first_person = false;
					import_animation_globals->ignore_node_checksums = false;
				}

				if (import_animation_find_model_nodes(directory, &import_animation_globals->model_nodes, &import_animation_globals->model_nodes_list_checksum))
				{
					if (import_animation_globals->first_person && !import_animation_find_model_nodes(&first_person_hands_directory, &import_animation_globals->first_person_hands_nodes, &import_animation_globals->first_person_hands_nodes_list_checksum))
					{
						error(_error_silent, "no corresponding JMS file found for first-person hands animation graph '%s', cannot import animations", "objects\\characters\\masterchief\\fp");
					}
					else
					{
						short animation_index;

						import_animation_globals->original_animation_count = import_animation_globals->animation_graph->animations.count;
						for (animation_index = 0; animation_index < import_animation_globals->animation_graph->animations.count; animation_index++)
						{
							animation *animation = animation_graph_get_animation(import_animation_globals->animation_graph, animation_index);

							import_animation_globals->original_animations[animation_index].name.set_string(animation->name.get_string());
							import_animation_globals->original_animations[animation_index].imported = false;
							animation->next_animation_index = NONE;
						}

						tag_block_indexes_adjust(import_animation_globals->animation_graph_index, &import_animation_globals->animation_graph->animations, NULL, 0);
						success = true;
					}
				}
				else
				{
					error(_error_silent, "no corresponding JMS file found for animation graph '%s', cannot import animations", animation_graph_name);
				}
			}
			else
			{
				error(_error_silent, "the animation graph '%s' is read-only (maybe you need to check it out)", tag_get_name(animation_graph_index));
			}
		}
	}

	return success;
}

static bool import_animation_process(file_reference *directory)
{
	bool success = false;

	match_assert(THIS_FILE, 883, import_animation_globals);

	if (!import_animation_globals->error)
	{
		bool animations_deleted = false;
		long new_animation_indices[MAXIMUM_ANIMATIONS_PER_GRAPH];
		bool root_animations[MAXIMUM_ANIMATIONS_PER_GRAPH];
		char rename_file_name[128];
		FILE *stream;
		short animation_index;
		long original_animation_index;

		for (original_animation_index = import_animation_globals->original_animation_count - 1; original_animation_index >= 0; original_animation_index--)
		{
			char string0[128];
			char string1[128];

			for (animation_index = 0; animation_index < import_animation_globals->animation_graph->animations.count; animation_index++)
			{
				animation *animation = animation_graph_get_animation(import_animation_globals->animation_graph, animation_index);
				char const *name = animation->name.get_string();
				char const *original_name = import_animation_globals->original_animations[original_animation_index].name.get_string();

				strcpy(string0, name);
				strcpy(string1, original_name);
				string_id_convert_string(string0);
				string_id_convert_string(string1);

				if (!strcmp(string0, string1))
				{
					break;
				}
			}
			match_assert(THIS_FILE, 908, animation_index!=import_animation_globals->animation_graph->animations.count);

			if (import_animation_globals->original_animations[original_animation_index].imported)
			{
				new_animation_indices[original_animation_index] = animation_index;
			}
			else
			{
				short index;

				animations_deleted = true;
				tag_block_delete_element(&import_animation_globals->animation_graph->animations, animation_index);
				error(_error_silent, "### WARNING: the animation '%s' is no longer used", import_animation_globals->original_animations[original_animation_index].name.get_string());

				new_animation_indices[original_animation_index] = NONE;
				for (index = 0; index < import_animation_globals->original_animation_count; index++)
				{
					if (new_animation_indices[index] > animation_index)
					{
						new_animation_indices[index]--;
					}
				}
			}
		}

		remove_reduntant_seats(import_animation_globals->animation_graph);

		// "walk%1" and "walk%2" are permutations of one animation
		csmemset(root_animations, true, sizeof(root_animations));
		for (animation_index = 1; animation_index < import_animation_globals->animation_graph->animations.count; animation_index++)
		{
			animation *previous_animation = animation_graph_get_animation(import_animation_globals->animation_graph, animation_index - 1);
			animation *animation = animation_graph_get_animation(import_animation_globals->animation_graph, animation_index);
			char const *previous_name = previous_animation->name.get_string();
			char const *name = animation->name.get_string();
			short character_index;

			for (character_index = 0; name[character_index] == previous_name[character_index] && name[character_index]; character_index++)
			{
				if (name[character_index] == '%')
				{
					animation->next_animation_index = previous_animation->next_animation_index;
					previous_animation->next_animation_index = animation_index;
					root_animations[animation_index] = false;
					break;
				}
			}
		}

		for (animation_index = 0; animation_index < import_animation_globals->animation_graph->animations.count; animation_index++)
		{
			if (root_animations[animation_index])
			{
				animation *animation = animation_graph_get_animation(import_animation_globals->animation_graph, animation_index);

				animation_add_to_graph(import_animation_globals->animation_graph, animation_index, animation->name.get_string());
			}
		}

		{
			file_reference rename_file;
			char line[MAXIMUM_RENAME_LINE_LENGTH];

			file_reference_copy(&rename_file, directory);
			file_reference_set_name(&rename_file, "rename.txt");
			file_reference_get_name(&rename_file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), rename_file_name);

			stream = fopen(rename_file_name, "r");
			if (stream)
			{
				while (fgets(line, sizeof(line) - 1, stream))
				{
					bool parsed = true;
					char buffer[MAXIMUM_RENAME_LINE_LENGTH];
					char *separator;
					char *end;

					csstrnzcpy(buffer, line, sizeof(buffer));

					end = strchr(buffer, ';');
					if (end)
					{
						*end = '\0';
					}

					separator = strchr(buffer, '=');
					if (separator)
					{
						char *new_name = buffer;
						char *old_name = separator + 1;

						*separator = '\0';

						while (isspace(*new_name) && *new_name)
						{
							new_name++;
						}
						while (isspace(*old_name) && *old_name)
						{
							old_name++;
						}
						for (end = new_name + strlen(new_name) - 1; end >= new_name && isspace(*end); end--)
						{
							*end = '\0';
						}
						for (end = old_name + strlen(old_name) - 1; end >= old_name && isspace(*end); end--)
						{
							*end = '\0';
						}

						if (new_name && strlen(new_name) > 0 && old_name && strlen(old_name) > 0)
						{
							add_token_seperators_and_convert_to_string_id(new_name);
							add_token_seperators_and_convert_to_string_id(old_name);

							animation_index = find_animation_by_name(root_animations, old_name);
							if (animation_index != NONE)
							{
								animation_add_to_graph(import_animation_globals->animation_graph, animation_index, new_name);
								printf("renamed \"%s\" ==> \"%s\"\n", old_name, new_name);

								if ((strstr(old_name, ":steering") || strstr(old_name, ":look") || strstr(old_name, ":aim_")) &&
									(strstr(new_name, ":steering") || strstr(new_name, ":look") || strstr(new_name, ":aim_")))
								{
									animation_aiming_screen_bounds *old_bounds = find_aiming_screen_bounds(old_name);
									animation_aiming_screen_bounds *new_bounds = find_aiming_screen_bounds(new_name);

									if (old_bounds && new_bounds)
									{
										*new_bounds = *old_bounds;
										printf("copied aiming screen from \"%s\" ==> \"%s\"\n", old_name, new_name);
									}
									else
									{
										printf("### WARNING failed to copy aiming screen from \"%s\" ==> \"%s\"\n", old_name, new_name);
									}
								}
							}
							else
							{
								error(_error_silent, "### WARNING rename failed: \"%s\" ==> \"%s\"", old_name, new_name);
							}
						}
						else if (strlen(new_name) > 0 || strlen(old_name) > 0)
						{
							parsed = false;
						}
					}
					else
					{
						char *new_name;

						for (new_name = buffer; *new_name; new_name++)
						{
							if (!isspace(*new_name))
							{
								parsed = false;
								break;
							}
						}
					}

					if (!parsed)
					{
						for (end = line; *end; end++)
						{
							if (*end == '\r' || *end == '\n')
							{
								*end = '\0';
								break;
							}
						}
						error(_error_silent, "### WARNING couldn't parse rename.txt line: \"%s\"", line);
					}
				}

				fclose(stream);
			}
		}

		bleed_damage_animations(import_animation_globals->animation_graph);
		if (import_animation_globals->old_animation_graph)
		{
			copy_animation_indices_from_old_graph(import_animation_globals->animation_graph, import_animation_globals->old_animation_graph);
		}

		if (animations_deleted)
		{
			char answer[MAXIMUM_RENAME_LINE_LENGTH];

			printf("\nsome animations were deleted from the graph; do you want to save it anyway? (y/n) ");
			fgets(answer, 200, stdin);
			if (tolower(answer[0]) != 'y')
			{
				import_animation_globals->error = "user cancel";
			}
		}

		if (!import_animation_globals->animation_graph->animations.count)
		{
			import_animation_globals->error = "no animations imported successfully";
		}

		if (!import_animation_globals->first_person && !get_animation_joints(import_animation_globals->animation_graph_index, directory))
		{
			import_animation_globals->error = "error in joint extents for limp body";
		}

		if (!import_animation_globals->error)
		{
			success = true;
		}
	}

	return success;
}

static bool import_animation_end()
{
	bool success = false;

	if (import_animation_globals)
	{
		if (import_animation_globals->original_animations)
		{
			match_free(THIS_FILE, 1234, import_animation_globals->original_animations);
		}
		if (import_animation_globals->old_animation_graph_index != NONE)
		{
			tag_unload(import_animation_globals->old_animation_graph_index);
		}
		if (import_animation_globals->animation_graph_index != NONE)
		{
			tag_unload(import_animation_globals->animation_graph_index);
		}
		delete_tracked(THIS_FILE, 1241, import_animation_globals);
		import_animation_globals = NULL;

		success = true;
	}

	return success;
}

static bool import_animation(file_reference *file, void *user_data)
{
	return import_animation_private(file, _animation_base, _animation_frame_info_xy_translation, import_animation_globals->flags);
}

static bool import_moving_animation(file_reference *file, void *user_data)
{
	return import_animation_private(file, _animation_base, _animation_frame_info_none, import_animation_globals->flags);
}

static bool import_rotation_animation(file_reference *file, void *user_data)
{
	return import_animation_private(file, _animation_base, _animation_frame_info_xy_translation_yaw_rotation, import_animation_globals->flags);
}

static bool import_overlay_animation(file_reference *file, void *user_data)
{
	return import_animation_private(file, _animation_overlay, _animation_frame_info_none, import_animation_globals->flags);
}

static bool import_replacement_animation(file_reference *file, void *user_data)
{
	return import_animation_private(file, _animation_replacement, _animation_frame_info_none, import_animation_globals->flags);
}

static bool import_3d_animation(file_reference *file, void *user_data)
{
	return import_animation_private(file, _animation_base, _animation_frame_info_xyz_translation_yaw_rotation, import_animation_globals->flags);
}

static bool import_world_animation(file_reference *file, void *user_data)
{
	return import_animation_private(file, _animation_base, _animation_frame_info_none, import_animation_globals->flags | FLAG(_import_animations_world_relative_bit));
}

void import_animation_cleanup(void *user_data)
{
}

static bool import_animation_private(file_reference *file, short type, short frame_info_type, word flags)
{
	if (import_animation_globals && !import_animation_globals->error)
	{
		char name[256];

		file_reference_get_name(file, FLAG(_name_filename_bit), name);
		add_token_seperators_and_convert_to_string_id(name);
		update_animation_names_with_tokenized_string(name);

		if ((strstr(name, "idle") || strstr(name, "Idle")) && frame_info_type != _animation_frame_info_none)
		{
			printf("WARNING: Idle animations should be .jmm files.\n The frame_info_type is being forced to 'none' to compensate\n");
			frame_info_type = _animation_frame_info_none;
		}

		if (import_animation_should_skip(file))
		{
			short animation_index = integrate_new_animation(name, true);

			if (animation_index != NONE)
			{
				animation *animation = animation_graph_get_animation(import_animation_globals->animation_graph, animation_index);

				if (TEST_FLAG(animation->flags, _animation_compressed_bit))
				{
					hs_model_animation_data_compression_savings_in_bytes_at_import += animation->compressed_data_offset * 2 - animation->data.size + animation->default_data.size;
				}
			}
		}
		else
		{
			intermediate_animation *intermediate_animation = intermediate_animation_new_from_jma(file);

			if (intermediate_animation)
			{
				if (global_version_number >= INTERMEDIATE_ANIMATION_VERSION)
				{
					intermediate_animation_actor *actor = &intermediate_animation->actors[0];

					if (intermediate_animation->actors.count == 1)
					{
						if (!import_animation_globals->ignore_node_checksums && import_animation_globals->model_nodes_list_checksum != actor->node_list_checksum)
						{
							import_animation_globals->error = "there exists a matching model and their checksums do not match";
						}
						else if (intermediate_animation->frame_count > 0 && intermediate_animation->frame_count < MAXIMUM_FRAMES_PER_ANIMATION)
						{
							if (actor->node_count > 0 && actor->node_count < MAXIMUM_NODES_PER_ANIMATION)
							{
								short animation_index;

								if (!TEST_FLAG(flags, _import_animations_world_relative_bit))
								{
									real_orientation const *orientation = &actor->frames[0].nodes[0].orientation;

									if (fabs(orientation->translation.x) > LARGE_TRANSLATION || fabs(orientation->translation.y) > LARGE_TRANSLATION || fabs(orientation->translation.z) > LARGE_TRANSLATION)
									{
										printf("WARNING: LARGE TRANSLATION NOT IN JMW!!!!!!!!!!!!!!!!!!!!!!\n");
									}
								}

								add_token_seperators_and_convert_to_string_id(intermediate_animation->name);
								update_animation_names_with_tokenized_string(intermediate_animation->name);

								animation_index = integrate_new_animation(intermediate_animation->name, false);
								if (animation_index != NONE)
								{
									animation *animation = animation_graph_get_animation(import_animation_globals->animation_graph, animation_index);
									bool compressed;
									bool failed;
									char const *aiming;

									intermediate_animation->animation = animation;
									animation->flags = 0;
									animation->type = type;
									animation->frame_info_type = frame_info_type;
									animation->node_count = actor->node_count;
									animation->frame_count = intermediate_animation->frame_count - 1;
									animation->node_list_checksum = actor->node_list_checksum;
									compressed = false;
									failed = false;
									SET_FLAG(animation->flags, _animation_world_relative_bit, TEST_FLAG(flags, _import_animations_world_relative_bit));

									if (actor->node_list_checksum != import_animation_globals->animation_graph->node_list_checksum)
									{
										import_animation_globals->animation_graph->node_list_checksum = actor->node_list_checksum;
										import_animation_nodes(import_animation_globals->animation_graph, actor);
									}
									match_assert(THIS_FILE, 1469, import_animation_globals->ignore_node_checksums || import_animation_globals->animation_graph->node_list_checksum == import_animation_globals->model_nodes_list_checksum);

									import_animation_frame_info(animation, actor);

									aiming = strstr(intermediate_animation->name, "aim");
									animation->compression_setting = PIN(animation->compression_setting, 0, NUMBER_OF_ANIMATION_COMPRESSION_SETTINGS - 1);

									if (animation->compression_setting != _animation_compression_setting_off &&
										!TEST_FLAG(flags, _import_animations_uncompressed_bit) &&
										intermediate_animation->frame_count >= MINIMUM_COMPRESSED_FRAME_COUNT &&
										!aiming)
									{
										if (intermediate_animation_actor__compress(
											import_animation_globals->animation_graph_name,
											import_animation_globals->animation_graph_index,
											&import_animation_globals->model_nodes,
											import_animation_globals->first_person,
											import_animation_globals->first_person ? &import_animation_globals->first_person_hands_nodes : NULL,
											intermediate_animation,
											actor,
											true,
											NULL))
										{
											compressed = true;
										}
										else
										{
											failed = true;
										}
									}
									else
									{
										import_animation__flag_nodes_with_animation(animation, actor);
									}

									animation_set_frame_size(animation);

									if (!failed)
									{
										if (!import_animation_frame_data(animation, actor, compressed))
										{
											import_animation_globals->error = "failed to build keyframes";
										}
									}
									else
									{
										import_animation_globals->error = "failed to build intermediate compressed keyframes";
									}
								}
								else
								{
									import_animation_globals->error = "couldn't add/create new animation tag";
								}
							}
							else
							{
								import_animation_globals->error = "too many nodes for animation";
							}
						}
						else
						{
							import_animation_globals->error = "too many frames for animation";
						}
					}
					else
					{
						import_animation_globals->error = "animations must have exactly one actor";
					}
				}
				else
				{
					import_animation_globals->error = "\nYOUR ANIMATION FILES ARE OUTDATED!\nPLEASE RUN \"animations-export\" TO UPDATE YOUR FILES!!!\n";
				}

				intermediate_animation_delete(intermediate_animation);
			}
			else
			{
				import_animation_globals->error = "failed to parse jma";
			}
		}

		if (import_animation_globals->error)
		{
			printf("%s\n", import_animation_globals->error);
		}
	}

	return import_animation_globals->error == NULL;
}

static bool import_animation_should_skip(file_reference const *file)
{
	bool skip = false;
	FILE *stream = fopen("import animation skip.txt", "r");

	if (stream)
	{
		char name[256];
		char line[256];

		file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit), name);

		while (!skip && fgets(line, sizeof(line) - 1, stream))
		{
			if (strchr(line, '\n'))
			{
				*strchr(line, '\n') = '\0';
			}

			if (!csstrnicmp(line, name, sizeof(line) - 1))
			{
				printf("SKIPPING '%s'...\r\n", name);
				skip = true;
			}
		}

		fclose(stream);
	}

	return skip;
}

static void import_animation_nodes(animation_graph *animation_graph, intermediate_animation_actor const *actor)
{
	if (tag_block_resize(&animation_graph->nodes, actor->nodes.count))
	{
		short node_index;

		for (node_index = 0; node_index < actor->nodes.count; node_index++)
		{
			animation_graph_node *graph_node = TAG_BLOCK_GET_ELEMENT(&animation_graph->nodes, node_index, animation_graph_node);
			intermediate_animation_actor_node const *node = &actor->nodes[node_index];

			graph_node->name.set_string(node->name);
			graph_node->first_child_node_index = node->first_child_node_index;
			graph_node->next_sibling_node_index = node->next_sibling_node_index;
			graph_node->parent_node_index = node->parent_node_index;
		}
	}
}

/* moves the movement of the root node into the frame info */
static void import_animation_frame_info(animation *animation, intermediate_animation_actor const *actor)
{
	intermediate_animation_actor const *animation_actor = actor;
	short frame_index;

	switch (animation->frame_info_type)
	{
	case _animation_frame_info_none:
		tag_data_resize(&animation->frame_info, 0);
		break;

	case _animation_frame_info_xy_translation:
		match_assert(THIS_FILE, 1686, animation->type==_animation_base);

		if (tag_data_resize(&animation->frame_info, animation->frame_count * sizeof(animation_frame_info_xy_translation)))
		{
			animation_frame_info_xy_translation *frame_info = (animation_frame_info_xy_translation *)animation->frame_info.address;

			for (frame_index = animation->frame_count - 1; frame_index >= 0; frame_index--)
			{
				real_orientation *base = &animation_actor->frames.elements[0].nodes.elements[0].orientation;
				real_orientation *current = &animation_actor->frames.elements[frame_index].nodes.elements[0].orientation;
				real_orientation *next = &animation_actor->frames.elements[frame_index + 1].nodes.elements[0].orientation;
				real_vector3d offset;

				offset.i = next->translation.x - current->translation.x;
				offset.j = next->translation.y - current->translation.y;
				next->translation.x = base->translation.x;
				next->translation.y = base->translation.y;
				frame_info[frame_index].offset.i = offset.i;
				frame_info[frame_index].offset.j = offset.j;
			}
		}
		else
		{
			import_animation_globals->error = "failed to allocate xy-translation frame data";
		}
		break;

	case _animation_frame_info_xy_translation_yaw_rotation:
		match_assert(THIS_FILE, 1710, animation->type==_animation_base);

		if (tag_data_resize(&animation->frame_info, animation->frame_count * sizeof(animation_frame_info_xy_translation_yaw_rotation)))
		{
			animation_frame_info_xy_translation_yaw_rotation *frame_info = (animation_frame_info_xy_translation_yaw_rotation *)animation->frame_info.address;

			for (frame_index = animation->frame_count - 1; frame_index >= 0; frame_index--)
			{
				real_orientation *base = &animation_actor->frames.elements[0].nodes.elements[0].orientation;
				real_orientation *current = &animation_actor->frames.elements[frame_index].nodes.elements[0].orientation;
				real_orientation *next = &animation_actor->frames.elements[frame_index + 1].nodes.elements[0].orientation;
				real_vector3d offset;

				offset.i = next->translation.x - current->translation.x;
				offset.j = next->translation.y - current->translation.y;
				next->translation.x = base->translation.x;
				next->translation.y = base->translation.y;
				intermediate_actor_get_frame_yaw_rotation(animation_actor, frame_index, &frame_info[frame_index].yaw);
				frame_info[frame_index].offset.i = offset.i;
				frame_info[frame_index].offset.j = offset.j;
			}
		}
		else
		{
			import_animation_globals->error = "failed to allocate xy-translation yaw-rotation frame data";
		}
		break;

	case _animation_frame_info_xyz_translation_yaw_rotation:
		match_assert(THIS_FILE, 1735, animation->type==_animation_base);

		if (tag_data_resize(&animation->frame_info, animation->frame_count * sizeof(animation_frame_info_xyz_translation_yaw_rotation)))
		{
			animation_frame_info_xyz_translation_yaw_rotation *frame_info = (animation_frame_info_xyz_translation_yaw_rotation *)animation->frame_info.address;

			for (frame_index = animation->frame_count - 1; frame_index >= 0; frame_index--)
			{
				real_orientation *base = &animation_actor->frames.elements[0].nodes.elements[0].orientation;
				real_orientation *current = &animation_actor->frames.elements[frame_index].nodes.elements[0].orientation;
				real_orientation *next = &animation_actor->frames.elements[frame_index + 1].nodes.elements[0].orientation;

				frame_info[frame_index].offset.i = next->translation.x - current->translation.x;
				frame_info[frame_index].offset.j = next->translation.y - current->translation.y;
				next->translation.x = base->translation.x;
				next->translation.y = base->translation.y;
				frame_info[frame_index].offset.k = next->translation.z - current->translation.z;
				next->translation.z = base->translation.z;
				intermediate_actor_get_frame_yaw_rotation(animation_actor, frame_index, &frame_info[frame_index].yaw);
			}
		}
		else
		{
			import_animation_globals->error = "failed to allocate xyz-translation yaw-rotation frame data";
		}
		break;
	}
}

static inline void copy_translation(animation const *animation, real_point3d const *base_translation, real_point3d const *translation, real_point3d *result)
{
	if (animation->type == _animation_overlay)
	{
		result->x = translation->x - base_translation->x;
		result->y = translation->y - base_translation->y;
		result->z = translation->z - base_translation->z;
	}
	else
	{
		*result = *translation;
	}
}

static inline void copy_scale(animation const *animation, real base_scale, real scale, real *result)
{
	if (animation->type == _animation_overlay)
	{
		*result = scale / base_scale;
	}
	else
	{
		*result = scale;
	}
}

static bool import_animation_frame_data(animation *animation, intermediate_animation_actor const *actor, bool compressed)
{
	byte *default_data = (byte *)match_malloc(THIS_FILE, 1764, animation->node_count * (sizeof(compressed_quaternion_8byte) + sizeof(real_point3d) + sizeof(real)));
	byte *default_data_pointer = default_data;
	intermediate_animation_frame const *base_frame = &actor->frames[0];
	bool success = true;
	short node_index;

	compressed &= animation->frame_size > 0;
	SET_FLAG(animation->flags, _animation_compressed_bit, compressed);

	for (node_index = 0; node_index < animation->node_count; node_index++)
	{
		real_orientation const *orientation = &base_frame->nodes[node_index].orientation;
		bool default_rotation = !BIT_VECTOR_TEST_FLAG(animation->nodes_with_rotation_flags, node_index);
		bool default_translation = !BIT_VECTOR_TEST_FLAG(animation->nodes_with_translation_flags, node_index);
		bool default_scale = !BIT_VECTOR_TEST_FLAG(animation->nodes_with_scale_flags, node_index);

		if (default_rotation)
		{
			quaternion_compress_6byte(&orientation->rotation, (compressed_quaternion_6byte *)default_data_pointer);
			default_data_pointer += sizeof(compressed_quaternion_8byte);
		}
		if (default_translation)
		{
			*(real_point3d *)default_data_pointer = orientation->translation;
			default_data_pointer += sizeof(real_point3d);
		}
		if (default_scale)
		{
			*(real *)default_data_pointer = orientation->scale;
			default_data_pointer += sizeof(real);
		}
	}

	animation_set_frame_size(animation);

	if (tag_data_resize(&animation->default_data, default_data_pointer - default_data) &&
		tag_data_resize(&animation->data, animation->frame_size * animation->frame_count))
	{
		short frame_index;

		csmemcpy(animation->default_data.address, default_data, default_data_pointer - default_data);

		for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
		{
			// the first frame of an overlay is the pose it is relative to
			intermediate_animation_frame const *frame = &actor->frames[animation->type == _animation_overlay ? frame_index + 1 : frame_index];
			byte *data = (byte *)animation->data.address + frame_index * animation->frame_size;

			for (node_index = 0; node_index < animation->node_count; node_index++)
			{
				real_orientation const *base_orientation = &base_frame->nodes[node_index].orientation;
				real_orientation const *orientation = &frame->nodes[node_index].orientation;

				if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_rotation_flags, node_index))
				{
					copy_rotation(animation, &base_orientation->rotation, &orientation->rotation, (compressed_quaternion_8byte *)data);
					data += sizeof(compressed_quaternion_8byte);
				}
				if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_translation_flags, node_index))
				{
					copy_translation(animation, &base_orientation->translation, &orientation->translation, (real_point3d *)data);
					data += sizeof(real_point3d);
				}
				if (BIT_VECTOR_TEST_FLAG(animation->nodes_with_scale_flags, node_index))
				{
					copy_scale(animation, base_orientation->scale, orientation->scale, (real *)data);
					data += sizeof(real);
				}
			}
		}
	}
	else
	{
		import_animation_globals->error = "failed to allocate tag data";
	}

	match_free(THIS_FILE, 1850, default_data);

	if (compressed)
	{
		intermediate_animation__frame_compressed_data(animation, (intermediate_animation_actor *)actor);
		hs_model_animation_data_compression_savings_in_bytes_at_import += animation->default_data.size;
		if (!animation->compressed_data_offset)
		{
			success = false;
		}
	}
	else
	{
		animation->compressed_data_offset = 0;
	}

	return success;
}

static void import_animation__flag_nodes_with_animation(animation *animation, intermediate_animation_actor const *actor)
{
	intermediate_animation_frame const *base_frame = &actor->frames[0];
	short node_index;

	for (node_index = 0; node_index < animation->node_count; node_index++)
	{
		real_orientation const *base_orientation = &base_frame->nodes[node_index].orientation;
		bool constant_translation = true;
		bool constant_rotation = true;
		bool constant_scale = base_orientation->scale == 1.0f;
		short frame_index;

		for (frame_index = 0; frame_index < animation->frame_count; frame_index++)
		{
			real_orientation const *orientation = &actor->frames[animation->type == _animation_overlay ? frame_index + 1 : frame_index].nodes[node_index].orientation;

			constant_rotation &= realcmp(base_orientation->rotation.w, orientation->rotation.w) &&
				realcmp(base_orientation->rotation.v.i, orientation->rotation.v.i) &&
				realcmp(base_orientation->rotation.v.j, orientation->rotation.v.j) &&
				realcmp(base_orientation->rotation.v.k, orientation->rotation.v.k);
			constant_translation &= realcmp(base_orientation->translation.x, orientation->translation.x) &&
				realcmp(base_orientation->translation.y, orientation->translation.y) &&
				realcmp(base_orientation->translation.z, orientation->translation.z);
			constant_scale &= orientation->scale == 1.0f;
		}

		BIT_VECTOR_SET_FLAG(animation->nodes_with_rotation_flags, node_index, !constant_rotation);
		BIT_VECTOR_SET_FLAG(animation->nodes_with_translation_flags, node_index, !constant_translation);
		BIT_VECTOR_SET_FLAG(animation->nodes_with_scale_flags, node_index, !constant_scale);
	}
}

/* takes the rotation of the root node from one frame to the next out of the next frame */
static void intermediate_actor_get_frame_yaw_rotation(intermediate_animation_actor const *actor, short frame_index, real *yaw)
{
	real_orientation const *base = &actor->frames.elements[0].nodes.elements[0].orientation;
	real_orientation const *current = &actor->frames.elements[frame_index].nodes.elements[0].orientation;
	real_orientation *next = &actor->frames.elements[frame_index + 1].nodes.elements[0].orientation;
	real_quaternion current_rotation = current->rotation;
	real_quaternion next_rotation = next->rotation;
	real_quaternion delta;
	real_matrix4x3 matrix;

	quaternion_inverse(&current_rotation);
	quaternions_multiply(&next_rotation, &current_rotation, &delta);
	matrix4x3_rotation_from_quaternion(&matrix, &delta);

	*yaw = atan2(matrix.forward.j, matrix.forward.i);
	next->rotation = base->rotation;
}

static void copy_rotation(animation const *animation, real_quaternion const *base_rotation, real_quaternion const *rotation, compressed_quaternion_8byte *compressed_rotation)
{
	real_quaternion result;

	if (animation->type == _animation_overlay)
	{
		real_quaternion inverse_base_rotation = *base_rotation;

		quaternion_inverse(&inverse_base_rotation);
		quaternions_multiply(&inverse_base_rotation, rotation, &result);
	}
	else
	{
		result = *rotation;
	}

	quaternion_compress_6byte(&result, (compressed_quaternion_6byte *)compressed_rotation);
}

/* finds the animation with a name or adds it to the graph */
static short integrate_new_animation(char const *name, bool only_find)
{
	short result = NONE;
	short animation_index;

	for (animation_index = 0; animation_index < import_animation_globals->animation_graph->animations.count; animation_index++)
	{
		animation *animation = animation_graph_get_animation(import_animation_globals->animation_graph, animation_index);
		convert_name(&animation->name);

		if (animation_names_equal_without_tokens(animation->name.get_string(), name))
		{
			if (!set_original_animation_imported(name))
			{
				error(_error_silent, "..animation %s is new to the list", name);
			}

			result = animation_index;
			break;
		}
	}

	if (!only_find && result == NONE)
	{
		if (strlen(name) <= MAXIMUM_ANIMATION_NAME_LENGTH)
		{
			result = tag_block_insert_element(&import_animation_globals->animation_graph->animations, animation_index);
			if (result != NONE)
			{
				animation *animation = animation_graph_get_animation(import_animation_globals->animation_graph, result);

				animation->name.set_string(name);
				animation->next_animation_index = NONE;
			}
		}
		else
		{
			error(_error_silent, "### ERROR ANIMATION NAMES MUST BE LESS THAN 32 CHARACTERS!!!!!");
		}
	}

	match_vassert(THIS_FILE, 2024, result != NONE, "failed to find or create animation index");

	return result;
}

/* puts an animation into the place that its name describes: "stand:rifle:ar:fire-1" */
static void animation_add_to_graph(animation_graph *animation_graph, short animation_index, char const *name)
{
	bool truncated = false;
	char string[256];
	char animation_name[32];
	char *token0;
	char *token1;
	char *token2;
	char *token3;

	csstrnzcpy(string, name, sizeof(string) - 1);
	string_id_convert_string(string);
	if (strlen(name) > strlen(string) || strlen(name) == MAXIMUM_COMPARED_ANIMATION_NAME_LENGTH)
	{
		truncated = true;
	}

	token0 = strtok(string, ANIMATION_NAME_TOKEN_SEPARATORS);
	token1 = strtok(NULL, ANIMATION_NAME_TOKEN_SEPARATORS);
	token2 = strtok(NULL, ANIMATION_NAME_TOKEN_SEPARATORS);
	token3 = strtok(NULL, ANIMATION_NAME_TOKEN_SEPARATORS);

	if (!strcmp(token0, "first-person") || !strcmp(token0, "first_person"))
	{
		if (token1)
		{
			animation_graph_first_person_weapon_animations *animations;

			if (!animation_graph->first_person_weapon_animations.count)
			{
				tag_block_add_element(&animation_graph->first_person_weapon_animations);
			}
			animations = !animation_graph->first_person_weapon_animations.count ? NULL : TAG_BLOCK_GET_ELEMENT(&animation_graph->first_person_weapon_animations, 0, animation_graph_first_person_weapon_animations);
			match_assert(THIS_FILE, 2091, animations);

			long list_index = animation_get_list_index(&first_person_weapon_animation_list, token1, truncated);
			strcpy(animation_name, first_person_weapon_animation_list.names[list_index]);
			animation_add_to_list(&first_person_weapon_animation_list, animation_name, &animations->animations, animation_graph, animation_index);
		}
	}
	else if (!strcmp(token0, "weapon"))
	{
		if (token1)
		{
			animation_graph_weapon_animations *animations;

			if (!animation_graph->weapon_animations.count)
			{
				tag_block_add_element(&animation_graph->weapon_animations);
			}
			animations = !animation_graph->weapon_animations.count ? NULL : TAG_BLOCK_GET_ELEMENT(&animation_graph->weapon_animations, 0, animation_graph_weapon_animations);
			match_assert(THIS_FILE, 2108, animations);

			long list_index = animation_get_list_index(&weapon_animation_list, token1, truncated);
			strcpy(animation_name, weapon_animation_list.names[list_index]);
			animation_add_to_list(&weapon_animation_list, animation_name, &animations->animations, animation_graph, animation_index);
		}
	}
	else if (!strcmp(token0, "device"))
	{
		if (token1)
		{
			animation_graph_device_animations *animations;

			if (!animation_graph->device_animations.count)
			{
				tag_block_add_element(&animation_graph->device_animations);
			}
			animations = !animation_graph->device_animations.count ? NULL : TAG_BLOCK_GET_ELEMENT(&animation_graph->device_animations, 0, animation_graph_device_animations);
			match_assert(THIS_FILE, 2125, animations);

			long list_index = animation_get_list_index(&device_animation_list, token1, truncated);
			strcpy(animation_name, device_animation_list.names[list_index]);
			animation_add_to_list(&device_animation_list, animation_name, &animations->animations, animation_graph, animation_index);
		}
	}
	else if (!strcmp(token0, "vehicle"))
	{
		if (token1)
		{
			animation_graph_vehicle_animations *animations;

			if (!animation_graph->vehicle_animations.count)
			{
				tag_block_add_element(&animation_graph->vehicle_animations);
			}
			animations = !animation_graph->vehicle_animations.count ? NULL : TAG_BLOCK_GET_ELEMENT(&animation_graph->vehicle_animations, 0, animation_graph_vehicle_animations);
			match_assert(THIS_FILE, 2142, animations);

			long list_index = animation_get_list_index(&vehicle_animation_list, token1, truncated);
			strcpy(animation_name, vehicle_animation_list.names[list_index]);
			animation_add_to_list(&vehicle_animation_list, animation_name, &animations->animations, animation_graph, animation_index);
		}
	}
	else if (animation_get_type_from_list(damage_type_strings.strings, NUMBER_OF_ANIMATION_DAMAGE_TYPES, token0, false) != NONE)
	{
		short damage_type = animation_get_type_from_list(damage_type_strings.strings, NUMBER_OF_ANIMATION_DAMAGE_TYPES, token0, false);

		if (token1)
		{
			short damage_direction = animation_get_type_from_list(damage_direction_strings.strings, NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS, token1, false);

			if (damage_direction != NONE && token2)
			{
				short damage_part = animation_get_type_from_list(damage_part_strings.strings, NUMBER_OF_DAMAGE_PARTS, token2, truncated);

				if (damage_part != NONE)
				{
					tag_block *damage_animations = &animation_graph->unit_damage_animations;
					short damage_animation_index = build_damage_animation_index(damage_type, damage_direction, damage_part);

					tag_block_resize(damage_animations, NUMBER_OF_ANIMATION_DAMAGE_TYPES * NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS * NUMBER_OF_DAMAGE_PARTS);
					((animation_graph_animation_index *)tag_block_get_element(damage_animations, damage_animation_index))->animation_index = animation_index;
				}
			}
		}
	}
	else if (token1 && animation_get_list_index(&unit_seat_animation_list, token1, truncated && !token2) != NONE)
	{
		animation_graph_unit_seat *seat = find_or_add_seat(animation_graph, token0, NULL);

		long list_index = animation_get_list_index(&unit_seat_animation_list, token1, truncated);
		strcpy(animation_name, unit_seat_animation_list.names[list_index]);
		animation_add_to_list(&unit_seat_animation_list, animation_name, &seat->animations, animation_graph, animation_index);
	}
	else if (token2 && animation_get_list_index(&weapon_class_animation_list, token2, truncated && !token3) != NONE)
	{
		animation_graph_unit_seat *seat = find_or_add_seat(animation_graph, token0, NULL);
		animation_graph_weapon_class *weapon_class = find_or_add_weapon_class(seat, token1, NULL);

		if (!weapon_class->weapon_types.count)
		{
			tag_block_add_element(&weapon_class->weapon_types);
		}

		long list_index = animation_get_list_index(&weapon_class_animation_list, token2, truncated);
		strcpy(animation_name, weapon_class_animation_list.names[list_index]);
		animation_add_to_list(&weapon_class_animation_list, animation_name, &weapon_class->animations, animation_graph, animation_index);
	}
	else if (token3 && animation_get_list_index(&weapon_type_animation_list, token3, truncated) != NONE)
	{
		animation_graph_unit_seat *seat = find_or_add_seat(animation_graph, token0, NULL);
		animation_graph_weapon_class *weapon_class = find_or_add_weapon_class(seat, token1, NULL);
		animation_graph_weapon_type *weapon_type = find_or_add_weapon_type(weapon_class, token2, NULL);

		long list_index = animation_get_list_index(&weapon_type_animation_list, token3, truncated);
		strcpy(animation_name, weapon_type_animation_list.names[list_index]);
		animation_add_to_list(&weapon_type_animation_list, animation_name, &weapon_type->animations, animation_graph, animation_index);
	}
}

static void animation_add_to_list(animation_list *list, char *name, tag_block *block, animation_graph *animation_graph, short animation_index)
{
	short list_index = animation_get_list_index(list, name, false);

	if (list_index != NONE)
	{
		animation *parent_animation;
		short next_animation_index;

		if (block->count <= list_index)
		{
			tag_block_resize(block, list_index + 1);
		}
		((animation_graph_animation_index *)tag_block_get_element(block, list_index))->animation_index = animation_index;

		next_animation_index = animation_index;
		parent_animation = animation_graph_get_animation(animation_graph, animation_index);
		while (next_animation_index != NONE)
		{
			animation *animation = animation_graph_get_animation(animation_graph, next_animation_index);

			if (animation->type != parent_animation->type)
			{
				printf("###ERROR: the animation permute '%s' has a different type than it's parent!\n", animation->name);
			}

			parent_animation = animation;
			next_animation_index = animation->next_animation_index;
		}
	}
}

static short animation_get_list_index(animation_list *list, char *name, bool match_prefix)
{
	short result = NONE;
	short list_index;

	if (match_prefix)
	{
		for (list_index = 0; list_index < list->count; list_index++)
		{
			if (animation_name_has_prefix(list->names[list_index], name))
			{
				result = list_index;
				break;
			}
		}
	}
	else
	{
		for (list_index = 0; list_index < list->count; list_index++)
		{
			if (animation_names_equal(list->names[list_index], name))
			{
				result = list_index;
				break;
			}
		}
	}

	return result;
}

static short animation_get_type_from_list(char const **list, short count, char const *name, bool match_prefix)
{
	short list_index;

	for (list_index = 0; list_index < count; list_index++)
	{
		if (match_prefix)
		{
			if (animation_name_has_prefix(list[list_index], name))
			{
				return list_index;
			}
		}
		else if (animation_names_equal(list[list_index], name))
		{
			return list_index;
		}
	}

	return NONE;
}

static animation_aiming_screen_bounds *find_aiming_screen_bounds(char const *name)
{
	animation_aiming_screen_bounds *bounds;
	bool truncated = false;
	char string[256];
	char *token0;
	char *token1;
	char *token2;
	char *token3;

	csstrnzcpy(string, name, sizeof(string) - 1);
	string_id_convert_string(string);
	if (strlen(name) > strlen(string))
	{
		truncated = true;
	}

	token0 = strtok(string, ANIMATION_NAME_TOKEN_SEPARATORS);
	token1 = strtok(NULL, ANIMATION_NAME_TOKEN_SEPARATORS);
	token2 = strtok(NULL, ANIMATION_NAME_TOKEN_SEPARATORS);
	token3 = strtok(NULL, ANIMATION_NAME_TOKEN_SEPARATORS);

	if (token0)
	{
		if (!strcmp(token0, "vehicle"))
		{
			if (!strcmp(token1, "steering"))
			{
				animation_graph_vehicle_animations *vehicle_animations = !import_animation_globals->animation_graph->vehicle_animations.count ? NULL : TAG_BLOCK_GET_ELEMENT(&import_animation_globals->animation_graph->vehicle_animations, 0, animation_graph_vehicle_animations);

				if (vehicle_animations)
				{
					bounds = &vehicle_animations->steering_screen_bounds;
				}
			}
		}
		else if (token1 && animation_get_list_index(&unit_seat_animation_list, token1, truncated) != NONE)
		{
			animation_graph_unit_seat *seat = find_or_add_seat(import_animation_globals->animation_graph, token0, NULL);

			if (seat)
			{
				bounds = &seat->looking_screen_bounds;
			}
		}
		else if (token2 && animation_get_list_index(&weapon_class_animation_list, token2, truncated) != NONE)
		{
			animation_graph_unit_seat *seat = find_or_add_seat(import_animation_globals->animation_graph, token0, NULL);

			if (seat)
			{
				animation_graph_weapon_class *weapon_class = find_weapon_class(seat, token1);

				if (weapon_class)
				{
					bounds = &weapon_class->aiming_screen_bounds;
				}
			}
		}
	}

	return bounds;
}

/* damage animations that don't exist get the animation of a part of the body that is closer to the root, or the one from the front */
static void bleed_damage_animations(animation_graph *animation_graph)
{
	tag_block *damage_animations = &animation_graph->unit_damage_animations;

	if (damage_animations->count == NUMBER_OF_ANIMATION_DAMAGE_TYPES * NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS * NUMBER_OF_DAMAGE_PARTS)
	{
		short damage_direction;
		short damage_part;
		short damage_type;

		for (damage_direction = 0; damage_direction < NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS; damage_direction++)
		{
			for (damage_part = 0; damage_part < NUMBER_OF_DAMAGE_PARTS; damage_part++)
			{
				for (damage_type = 0; damage_type < NUMBER_OF_ANIMATION_DAMAGE_TYPES; damage_type++)
				{
					short *animation_index = (short *)tag_block_get_element(damage_animations, build_damage_animation_index(damage_type, damage_direction, damage_part));

					if (*animation_index == NONE)
					{
						short parent_damage_part = damage_part;

						while ((parent_damage_part = get_parent_damage_part(parent_damage_part)) != NONE)
						{
							short *parent_animation_index = (short *)tag_block_get_element(damage_animations, build_damage_animation_index(damage_type, damage_direction, parent_damage_part));

							if (*parent_animation_index != NONE)
							{
								*animation_index = *parent_animation_index;
								break;
							}
						}

						if (*animation_index == NONE && damage_direction != _animation_damage_direction_front)
						{
							short *front_animation_index = (short *)tag_block_get_element(damage_animations, build_damage_animation_index(damage_type, _animation_damage_direction_front, damage_part));

							if (*front_animation_index != NONE)
							{
								*animation_index = *front_animation_index;
							}
						}
					}
				}
			}
		}
	}
}

static void remove_reduntant_seats(animation_graph *animation_graph)
{
	short seat_index;

	for (seat_index = 0; seat_index < animation_graph->unit_seats.count; seat_index++)
	{
		animation_graph_unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, seat_index, animation_graph_unit_seat);
		short other_seat_index;

		for (other_seat_index = animation_graph->unit_seats.count - 1; other_seat_index > seat_index; other_seat_index--)
		{
			animation_graph_unit_seat *other_seat = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, other_seat_index, animation_graph_unit_seat);

			if (animation_names_equal(seat->label.get_string(), other_seat->label.get_string()))
			{
				tag_block_delete_element(&animation_graph->unit_seats, other_seat_index);
				error(_error_silent, "### WARNING redundant entry found and removed from unit list: %s", seat->label.get_string());
			}
		}
	}
}

/* the indices that designers have set in the tag */
static void copy_animation_indices_from_old_graph(animation_graph *new_animation_graph, animation_graph *old_animation_graph)
{
	short new_animation_indices[MAXIMUM_ANIMATIONS_PER_GRAPH];
	short old_animation_index;
	short overlay_index;

	csmemset(new_animation_indices, NONE, sizeof(new_animation_indices));

	for (old_animation_index = 0; old_animation_index < old_animation_graph->animations.count; old_animation_index++)
	{
		animation *old_animation = animation_graph_get_animation(old_animation_graph, old_animation_index);
		short new_animation_index;

		for (new_animation_index = 0; new_animation_index < new_animation_graph->animations.count; new_animation_index++)
		{
			animation *new_animation = animation_graph_get_animation(new_animation_graph, new_animation_index);

			if (animation_names_equal(old_animation->name.get_string(), new_animation->name.get_string()))
			{
				new_animation_indices[old_animation_index] = new_animation_index;
				break;
			}
		}
	}

	for (overlay_index = 0; overlay_index < old_animation_graph->object_overlays.count; overlay_index++)
	{
		animation_graph_object_overlay *old_overlay = TAG_BLOCK_GET_ELEMENT(&old_animation_graph->object_overlays, overlay_index, animation_graph_object_overlay);
		animation_graph_object_overlay *new_overlay = TAG_BLOCK_GET_ELEMENT(&new_animation_graph->object_overlays, overlay_index, animation_graph_object_overlay);

		if (old_overlay->animation_index != NONE)
		{
			match_assert(THIS_FILE, 2745, old_overlay->animation_index>=0 && old_overlay->animation_index<old_animation_graph->animations.count);
			new_overlay->animation_index = new_animation_indices[old_overlay->animation_index];
		}
	}

	if (old_animation_graph->vehicle_animations.count > 0)
	{
		animation_graph_vehicle_animations *old_vehicle_animations = TAG_BLOCK_GET_ELEMENT(&old_animation_graph->vehicle_animations, 0, animation_graph_vehicle_animations);
		animation_graph_vehicle_animations *new_vehicle_animations = !new_animation_graph->vehicle_animations.count ? NULL : TAG_BLOCK_GET_ELEMENT(&new_animation_graph->vehicle_animations, 0, animation_graph_vehicle_animations);
		short suspension_animation_index;

		match_assert(THIS_FILE, 2759, old_vehicle_animations && new_vehicle_animations);

		for (suspension_animation_index = 0; suspension_animation_index < old_vehicle_animations->suspension_animations.count; suspension_animation_index++)
		{
			animation_graph_vehicle_suspension_animation *old_suspension_animation = TAG_BLOCK_GET_ELEMENT(&old_vehicle_animations->suspension_animations, suspension_animation_index, animation_graph_vehicle_suspension_animation);
			animation_graph_vehicle_suspension_animation *new_suspension_animation = TAG_BLOCK_GET_ELEMENT(&new_vehicle_animations->suspension_animations, suspension_animation_index, animation_graph_vehicle_suspension_animation);

			if (old_suspension_animation->animation_index != NONE)
			{
				match_assert(THIS_FILE, 2768, old_suspension_animation->animation_index>=0 && old_suspension_animation->animation_index<old_animation_graph->animations.count);
				new_suspension_animation->animation_index = new_animation_indices[old_suspension_animation->animation_index];
			}
		}
	}
}

/* the names of old files have spaces, the ones in the tag ':' */
static void add_token_seperators_and_convert_to_string_id(char *string)
{
	long length = strlen(string);
	long character_index;

	for (character_index = 0; character_index < length; character_index++)
	{
		if (string[character_index] == ' ')
		{
			string[character_index] = ':';
		}
	}

	string_id_convert_string(string);
}

/* old tags have '_' in place of the token separators */
static bool compare_with_tokenized_string_and_adopt_tokens(c_old_string_id *name, char *tokenized_string)
{
	char string[128];
	bool equal;
	long length;
	long character_index;

	convert_name(name);
	string_id_convert_string(tokenized_string);

	strcpy(string, name->get_string());
	equal = true;
	length = MIN(MAXIMUM_COMPARED_ANIMATION_NAME_LENGTH, strlen(tokenized_string));

	if (strlen(string) == length)
	{
		length = strlen(string);
		for (character_index = 0; character_index < length; character_index++)
		{
			if (string[character_index] != tokenized_string[character_index] && string[character_index] != '_' && tokenized_string[character_index] != ':')
			{
				equal = false;
			}
		}

		if (equal)
		{
			name->set_string(tokenized_string);
		}

		return equal;
	}

	return false;
}

static void update_animation_names_with_tokenized_string(char *tokenized_string)
{
	short animation_index;

	for (animation_index = 0; animation_index < import_animation_globals->original_animation_count; animation_index++)
	{
		compare_with_tokenized_string_and_adopt_tokens(&import_animation_globals->original_animations[animation_index].name, tokenized_string);
	}

	for (animation_index = 0; animation_index < import_animation_globals->animation_graph->animations.count; animation_index++)
	{
		compare_with_tokenized_string_and_adopt_tokens(&animation_graph_get_animation(import_animation_globals->animation_graph, animation_index)->name, tokenized_string);
	}
}

bool import_animation_find_model_nodes(file_reference *directory, array_template<intermediate_node> *nodes, unsigned long *checksum)
{
	bool success = false;
	file_reference parent_directory;
	file_reference models_directory;
	char name[256];

	file_reference_copy(&parent_directory, directory);
	if (!find_render_directory(&parent_directory, &models_directory))
	{
		error(_error_silent, "### ERROR couldn't find a 'models' directory above '%s' to load JMS files from", file_reference_get_name(directory, FLAG(_name_directory_bit), name));
	}
	else
	{
		import_animation_find_model_nodes_data find_nodes_data;

		csmemset(&find_nodes_data, 0, sizeof(find_nodes_data));
		find_nodes_data.nodes = nodes;
		find_nodes_data.checksum = checksum;
		use_import_definitions(import_animation_find_model_nodes_import_definitions, NUMBEROF(import_animation_find_model_nodes_import_definitions), &models_directory, &find_nodes_data);

		if (find_nodes_data.mismatch)
		{
			error(_error_immediate, "### ERROR found %d model JMS files but their node graphs don't all match", find_nodes_data.file_count);
		}
		else if (!find_nodes_data.file_count)
		{
			error(_error_silent, "### ERROR couldn't find any model JMS files in directory '%s'", file_reference_get_name(&models_directory, FLAG(_name_directory_bit), name));
		}
		else if (!nodes->count)
		{
			error(_error_immediate, "### ERROR unable to load any of the model JMS files, can't find node structure");
		}
		else
		{
			success = true;
		}
	}

	return success;
}

static bool import_animation_find_model_nodes_import_jms(file_reference *file, void *user_data)
{
	import_animation_find_model_nodes_data *find_nodes_data = (import_animation_find_model_nodes_data *)user_data;

	match_assert(THIS_FILE, 3120, find_nodes_data);

	find_nodes_data->file_count++;
	if (!find_nodes_data->mismatch)
	{
		intermediate_geometry geometry(import_animation_globals->errors, FLAG(_intermediate_geometry_nodes_only_bit));

		if (geometry.parse_jms(file))
		{
			if (!find_nodes_data->nodes->count)
			{
				find_nodes_data->nodes->copy_from(&geometry.nodes);
				*find_nodes_data->checksum = geometry.node_checksum;
				csstrnzcpy(find_nodes_data->name, geometry.name, sizeof(find_nodes_data->name));
			}
			else if (geometry.nodes.count != find_nodes_data->nodes->count)
			{
				error(_error_silent, "### WARNING node count mismatch: %d != %d", geometry.nodes.count, find_nodes_data->nodes->count);
				error(_error_silent, "### ERROR model JMS node graphs do not match: '%s' != '%s'", geometry.name, find_nodes_data->name);
				find_nodes_data->mismatch = true;
			}
		}
		else
		{
			char name[256];

			error(_error_silent, "### WARNING unable to load model JMS file '%s'", file_reference_get_name(file, FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name));
		}
	}

	return true;
}
