/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/model_animation_production_status.h"

#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "architect/h2alang/h2alang.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE ".\\animations\\model_animation_production_status.cpp"

/* ---------- types */

typedef bool (*model_animation_test_proc)(long animation_graph_index, c_model_animation *animation);

/* ---------- prototypes */

static bool test_production_flag(long animation_graph_index, c_model_animation *animation);
static bool clear_verify_sound_events(long animation_graph_index, c_model_animation *animation);
static bool set_do_not_monitor_changes(long animation_graph_index, c_model_animation *animation);
static bool clear_do_not_monitor_changes(long animation_graph_index, c_model_animation *animation);
static void for_each_animation_in_directory(char const *directory, model_animation_test_proc test_animation, bool save_tags);

/* ---------- code */

/* In 2007 only the first of the commands is in the table of tool: the names of the others are ours. The arguments are wide, and
	the paths that these functions take from them are not: they do not work in the original either. */
void model_animation_status(wchar_t **arguments)
{
	char const *directory = (char const *)arguments[0];

	for_each_animation_in_directory(directory, test_production_flag, false);
}

static bool test_production_flag(long animation_graph_index, c_model_animation *animation)
{
	if (TEST_FLAG(animation->production_flags, _animation_verify_sound_events_bit))
	{
		wprintf(c_string_resource(3300).c_str(), c_string_converter(tag_get_name(animation_graph_index)).get_wide(), string_id_get_string_const(animation->name)); // "%s => %s\n"

		return true;
	}

	return false;
}

static void for_each_animation_in_directory(char const *directory, model_animation_test_proc test_animation, bool save_tags)
{
	match_assert(THIS_FILE, 186, directory);

	void *tag_file_index = tag_file_index_build(NULL, NULL, directory, false);
	long total_animations_found = 0;
	long total_graphs_found = 0;

	if (tag_file_index)
	{
		tag_file_index_iterator iterator;
		tag_file_index_file file;

		tag_file_index_iterator_new(&iterator, tag_file_index, MODEL_ANIMATION_GRAPH_TAG, NULL, false);
		wprintf(c_string_resource(3302).c_str(), c_string_converter(directory).get_wide()); // "Searching \\tags\\%s and all subdirectories...\n"

		while (tag_file_index_iterator_next(&iterator, &file))
		{
			long animation_graph_index = tag_load(file.group_tag, file.name, FLAG(_tag_load_fail_silently_bit) | FLAG(_tag_load_without_children_bit) | FLAG(_tag_load_accept_corrupt_data_bit));

			if (animation_graph_index != NONE)
			{
				bool save_tag = false;
				bool graph_counted = false;
				c_model_animation_graph *graph = c_model_animation_graph::get_writable(animation_graph_index);
				long animation_count = graph->get_animation_count();

				for (long animation_index = 0; animation_index < animation_count; animation_index++)
				{
					c_model_animation *animation = graph->get_local_writable_animation(animation_index);

					if (test_animation(animation_graph_index, animation))
					{
						save_tag = save_tags;
						total_animations_found++;

						if (!graph_counted)
						{
							graph_counted = true;
							total_graphs_found++;
						}
					}
				}

				if (save_tag && tag_read_only(animation_graph_index))
				{
					wprintf(c_string_resource(3303).c_str(), c_string_converter(tag_get_name(animation_graph_index)).get_wide()); // "Unable to save tag %s. Maybe you should check it out Einstein.\n"
				}
				if (save_tag)
				{
					tag_save(animation_graph_index);
				}
				else
				{
					tag_unload(animation_graph_index);
				}
			}
		}

		wprintf(c_string_resource(3304).c_str(), total_animations_found, total_graphs_found); // "Finished. %i Animations found in %i graphs\n"
	}
}

void model_animation_clear_verify_sound_events(wchar_t **arguments)
{
	char const *directory = (char const *)arguments[0];

	for_each_animation_in_directory(directory, clear_verify_sound_events, true);
}

static bool clear_verify_sound_events(long animation_graph_index, c_model_animation *animation)
{
	if (TEST_FLAG(animation->production_flags, _animation_verify_sound_events_bit))
	{
		SET_FLAG(animation->production_flags, _animation_verify_sound_events_bit, false);

		return true;
	}

	return false;
}

void model_animation_set_do_not_monitor_changes(wchar_t **arguments)
{
	char const *directory = (char const *)arguments[0];

	for_each_animation_in_directory(directory, set_do_not_monitor_changes, true);
}

static bool set_do_not_monitor_changes(long animation_graph_index, c_model_animation *animation)
{
	bool changed = false;

	if (!TEST_FLAG(animation->production_flags, _animation_do_not_monitor_changes_bit))
	{
		SET_FLAG(animation->production_flags, _animation_do_not_monitor_changes_bit, true);
		changed = true;
	}
	if (TEST_FLAG(animation->production_flags, _animation_verify_sound_events_bit))
	{
		SET_FLAG(animation->production_flags, _animation_verify_sound_events_bit, false);
		changed = true;
	}

	return changed;
}

void model_animation_clear_do_not_monitor_changes(wchar_t **arguments)
{
	char const *directory = (char const *)arguments[0];

	for_each_animation_in_directory(directory, clear_do_not_monitor_changes, true);
}

static bool clear_do_not_monitor_changes(long animation_graph_index, c_model_animation *animation)
{
	if (TEST_FLAG(animation->production_flags, _animation_do_not_monitor_changes_bit))
	{
		SET_FLAG(animation->production_flags, _animation_do_not_monitor_changes_bit, false);

		return true;
	}

	return false;
}

void model_animation_count(wchar_t **arguments)
{
}
