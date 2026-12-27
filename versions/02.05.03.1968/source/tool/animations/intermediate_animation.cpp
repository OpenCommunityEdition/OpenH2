/* ---------- headers */

#include <ctype.h>
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "tag_files/files.h"
#include "tool/animations/intermediate_animation.h"
#include "tool/skeletons/intermediate_skeleton.h"

/* ---------- constants */

#define THIS_FILE "animations\\intermediate_animation.cpp"

#define EXPORTED_UNITS_TO_WORLD_UNITS 0.01f

enum
{
	MAXIMUM_NODE_NAME_LENGTH = 31,
	MAXIMUM_PARSED_STRING_LENGTH = 2048
};

/* ---------- prototypes */

static void intermediate_animation_actor_delete(intermediate_animation const *animation, intermediate_animation_actor *actor);
static void intermediate_animation_frame_delete(intermediate_animation_actor const *actor, intermediate_animation_frame *frame);
static void parse_animation(char const *data, intermediate_animation *animation);
static void parse_actor(char const *data, intermediate_animation *animation, intermediate_animation_actor *actor);
static void parse_frame(char const *data, intermediate_animation_actor const *actor, intermediate_animation_frame *frame);
static void parse_actor_node(char const *data, intermediate_animation_actor_node *node);
static void parse_frame_node(char const *data, intermediate_animation_frame_node *node);
static void parse_string(char *string);
static void fix__actor_nodes(intermediate_animation_actor *actor);
static bool fix__actor_orientations(intermediate_animation_actor *actor);

/* ---------- globals */

long global_version_number;
static bool global_parse_error;

/* ---------- code */

static __forceinline long parse_integer()
{
	char parsed_string[MAXIMUM_PARSED_STRING_LENGTH];

	parse_string(parsed_string);

	return atoi(parsed_string);
}

static __forceinline real parse_real()
{
	char parsed_string[MAXIMUM_PARSED_STRING_LENGTH];

	parse_string(parsed_string);

	return atof(parsed_string);
}

intermediate_animation::intermediate_animation()
{
	animation = NULL;
	parent_directory_name[0] = '\0';
	name[0] = '\0';
	export_time = NONE;
	frame_rate = -1.0f;
	frame_count = NONE;
}

intermediate_animation_actor::intermediate_animation_actor()
{
	name[0] = '\0';
	node_count = NONE;
	node_list_checksum = 0;
}

intermediate_animation_actor_node::intermediate_animation_actor_node()
{
	name[0] = '\0';
	parent_node_index = NONE;
	first_child_node_index = NONE;
	next_sibling_node_index = NONE;
	touches_world = false;
	child_touches_world = false;
	descendant_touches_world = false;
}

intermediate_animation_frame_node::intermediate_animation_frame_node()
{
	orientation = *global_identity_orientation;
	compressed_orientation = *global_identity_orientation;
	local_matrix = *global_identity4x3;
	world_matrix = *global_identity4x3;
	compressed_local_matrix = *global_identity4x3;
	compressed_world_matrix = *global_identity4x3;
	default_translation = *global_origin3d;
	unknown_11C = *global_origin3d;
	unknown_128 = *global_origin3d;
}

intermediate_animation *intermediate_animation_new_from_jma(file_reference *file)
{
	intermediate_animation *animation = new intermediate_animation;
	bool success = false;

	if (animation)
	{
		unsigned long data_size;
		char *data = static_cast<char *>(file_read_into_memory(file, &data_size));

		if (data)
		{
			data[data_size-1] = '\0';

			file_reference_get_name(file, FLAG(_name_parent_directory_bit), animation->parent_directory_name);
			file_reference_get_name(file, FLAG(_name_filename_bit), animation->name);

			parse_animation(data, animation);

			if (!global_parse_error)
			{
				success = true;
			}

			match_free(THIS_FILE, 151, data);
		}

		if (!success)
		{
			intermediate_animation_delete(animation);
			animation = NULL;
		}
	}

	return animation;
}

void intermediate_animation_delete(intermediate_animation *animation)
{
	match_assert(THIS_FILE, 202, animation);

	if (animation->actors.count)
	{
		short actor_index;

		for (actor_index = 0; actor_index<animation->actors.count; actor_index++)
		{
			intermediate_animation_actor_delete(animation, &animation->actors[actor_index]);
		}

		animation->actors.resize_fill(0, 0);
	}

	delete animation;
}

static void intermediate_animation_actor_delete(intermediate_animation const *animation, intermediate_animation_actor *actor)
{
	match_assert(THIS_FILE, 225, animation);
	match_assert(THIS_FILE, 226, actor);

	if (animation->frame_count)
	{
		short frame_index;

		for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
		{
			intermediate_animation_frame_delete(actor, &actor->frames[frame_index]);
		}

		actor->frames.resize_fill(0, 0);
	}
}

static void intermediate_animation_frame_delete(intermediate_animation_actor const *actor, intermediate_animation_frame *frame)
{
	match_assert(THIS_FILE, 247, actor);
	match_assert(THIS_FILE, 248, frame);

	if (actor->node_count)
	{
		frame->nodes.resize_fill(0, 0);
	}
}

static void parse_animation(char const *data, intermediate_animation *animation)
{
	char *token;
	long version_number;

	match_assert(THIS_FILE, 264, data);
	match_assert(THIS_FILE, 265, animation);

	token = strtok(const_cast<char *>(data), "\n\r\t");

	if (token && (version_number = atoi(token))>=FIRST_INTERMEDIATE_ANIMATION_VERSION && version_number<=INTERMEDIATE_ANIMATION_VERSION)
	{
		short actor_count;

		global_version_number = version_number;
		global_parse_error = false;

		if (version_number>=INTERMEDIATE_ANIMATION_VERSION)
		{
			animation->export_time = parse_integer();
		}

		animation->frame_count = parse_integer();
		animation->frame_rate = parse_real();
		actor_count = parse_integer();

		if (animation->frame_count>0 && animation->frame_count<MAXIMUM_FRAMES_PER_INTERMEDIATE_ANIMATION)
		{
			if (actor_count>0 && actor_count<MAXIMUM_ACTORS_PER_INTERMEDIATE_ANIMATION)
			{
				short actor_index;

				animation->actors.resize_fill(actor_count, 0);

				for (actor_index = 0; !global_parse_error && actor_index<actor_count; actor_index++)
				{
					parse_actor(data, animation, &animation->actors[actor_index]);
				}
			}
			else
			{
				error(_error_silent, "### ERROR too many actors in animation.\n");
				animation->actors.count = 0;
				global_parse_error = true;
			}
		}
		else
		{
			error(_error_silent, "### ERROR too many frames in animation.\n");
			animation->actors.count = 0;
			global_parse_error = true;
		}
	}
	else
	{
		error(_error_silent, "### ERROR wrong version number.\n");
		global_parse_error = true;
	}
}

static void parse_actor(char const *data, intermediate_animation *animation, intermediate_animation_actor *actor)
{
	match_assert(THIS_FILE, 321, data);
	match_assert(THIS_FILE, 322, animation);
	match_assert(THIS_FILE, 323, actor);

	parse_string(actor->name);
	actor->node_count = parse_integer();

	if (global_version_number<INTERMEDIATE_ANIMATION_VERSION)
	{
		actor->node_list_checksum = parse_integer();
	}
	else
	{
		actor->node_list_checksum = 0;
	}

	if (actor->node_count>0 && actor->node_count<MAXIMUM_NODES_PER_INTERMEDIATE_ANIMATION)
	{
		short node_index;
		short frame_index;

		if (global_version_number>INTERMEDIATE_ANIMATION_NODE_NAMES_VERSION)
		{
			actor->nodes.resize_fill(actor->node_count, 0);

			for (node_index = 0; !global_parse_error && node_index<actor->node_count; node_index++)
			{
				parse_actor_node(data, &actor->nodes[node_index]);
			}
		}
		else if (global_version_number>FIRST_INTERMEDIATE_ANIMATION_VERSION)
		{
			for (node_index = 0; node_index<actor->node_count; node_index++)
			{
				char string[MAXIMUM_PARSED_STRING_LENGTH];

				parse_string(string);
			}
		}

		actor->frames.resize_fill(animation->frame_count, 0);

		for (frame_index = 0; !global_parse_error && frame_index<animation->frame_count; frame_index++)
		{
			parse_frame(data, actor, &actor->frames[frame_index]);
		}

		if (!global_parse_error)
		{
			fix__actor_nodes(actor);
		}
	}
	else
	{
		error(_error_silent, "### ERROR too many nodes in actor.\n");
		actor->node_count = 0;
		global_parse_error = true;
		animation->frame_count = 0;
	}
}

static void parse_frame(char const *data, intermediate_animation_actor const *actor, intermediate_animation_frame *frame)
{
	short node_index;

	match_assert(THIS_FILE, 400, data);
	match_assert(THIS_FILE, 401, actor);
	match_assert(THIS_FILE, 402, frame);

	frame->nodes.resize_fill(actor->node_count, 0);

	for (node_index = 0; !global_parse_error && node_index<actor->node_count; node_index++)
	{
		parse_frame_node(data, &frame->nodes[node_index]);
	}
}

static void parse_actor_node(char const *data, intermediate_animation_actor_node *node)
{
	match_assert(THIS_FILE, 421, data);
	match_assert(THIS_FILE, 422, node);

	parse_string(node->name);

	if (global_version_number<INTERMEDIATE_ANIMATION_VERSION)
	{
		node->first_child_node_index = parse_integer();
		node->next_sibling_node_index = parse_integer();
		node->parent_node_index = NONE;
	}
	else
	{
		node->parent_node_index = parse_integer();
		node->first_child_node_index = NONE;
		node->next_sibling_node_index = NONE;
	}
}

static void parse_frame_node(char const *data, intermediate_animation_frame_node *node)
{
	bool new_version = global_version_number>=INTERMEDIATE_ANIMATION_VERSION;

	match_assert(THIS_FILE, 448, data);
	match_assert(THIS_FILE, 449, node);

	node->orientation.translation.x = parse_real();
	node->orientation.translation.y = parse_real();
	node->orientation.translation.z = parse_real();

	node->orientation.translation.x *= EXPORTED_UNITS_TO_WORLD_UNITS;
	node->orientation.translation.y *= EXPORTED_UNITS_TO_WORLD_UNITS;
	node->orientation.translation.z *= EXPORTED_UNITS_TO_WORLD_UNITS;

	node->orientation.rotation.v.i = parse_real();
	node->orientation.rotation.v.j = parse_real();
	node->orientation.rotation.v.k = parse_real();
	node->orientation.rotation.w = parse_real();

	if (new_version!=true)
	{
		node->orientation.rotation.w *= -1.0f;
	}

	quaternion_normalize(&node->orientation.rotation);

	node->orientation.scale = parse_real();
}

static void parse_string(char *string)
{
	char *token = strtok(NULL, "\n\r\t");

	if (token)
	{
		bool found_character;
		short index;

		strncpy(string, token, MAXIMUM_NODE_NAME_LENGTH);
		string[MAXIMUM_NODE_NAME_LENGTH] = '\0';
		csstrlwr(string);
		found_character = false;

		for (index = strlen(string)-1; index>=0; index--)
		{
			if (!isprint(string[index]))
			{
				string[index] = '_';
			}

			if (isspace(string[index]))
			{
				if (!found_character)
				{
					string[index] = '\0';
				}
			}
			else
			{
				found_character = true;
			}
		}

		if (!strlen(string))
		{
			strcpy(string, "<empty string>");
		}
	}
	else
	{
		if (!global_parse_error)
		{
			error(_error_silent, "### ERROR reached end of file during parse.\n");
		}

		global_parse_error = true;
		strcpy(string, "<eof>");
	}
}

static void fix__actor_nodes(intermediate_animation_actor *actor)
{
	{
		intermediate_skeleton skeleton;
		long frame_index;

		skeleton.create(&actor->nodes[0], actor->nodes.count);
		skeleton.process_sorted_order();
		skeleton.apply_node_remap(&actor->nodes[0], actor->nodes.count);
		actor->node_list_checksum = skeleton.get_checksum();

		for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
		{
			intermediate_animation_frame *frame = &actor->frames[frame_index];

			skeleton.apply_array_reorder(&frame->nodes[0], frame->nodes.count);
		}
	}

	if (global_version_number>=INTERMEDIATE_ANIMATION_VERSION)
	{
		fix__actor_orientations(actor);
	}
}

/* the exported orientations are relative to the root of the actor, those of the animation relative to the parent */
static bool fix__actor_orientations(intermediate_animation_actor *actor)
{
	if (global_version_number>=INTERMEDIATE_ANIMATION_VERSION)
	{
		short frame_index;

		for (frame_index = 0; frame_index<actor->frames.count; frame_index++)
		{
			intermediate_animation_frame *frame = &actor->frames[frame_index];
			short node_index;

			for (node_index = actor->node_count-1; node_index>=0; node_index--)
			{
				intermediate_animation_frame_node *child_frame_node = &frame->nodes[node_index];
				intermediate_animation_actor_node *child_actor_node = &actor->nodes[node_index];

				if (node_index!=child_actor_node->parent_node_index && child_actor_node->parent_node_index!=NONE)
				{
					intermediate_animation_frame_node *parent_frame_node;
					real_orientation orient_parent_to_world;

					match_assert(THIS_FILE, 624, node_index > child_actor_node->parent_node_index);

					parent_frame_node = &frame->nodes[child_actor_node->parent_node_index];
					orientation_inverse(&parent_frame_node->orientation, &orient_parent_to_world);
					orientations_multiply(&orient_parent_to_world, &child_frame_node->orientation, &child_frame_node->orientation);
				}
			}
		}

		return true;
	}

	return false;
}
