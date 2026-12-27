/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_files_xbox.h"

#ifndef _XBOX
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "tag_files/files.h"
#include "tag_files/tag_file_index.h"
#include "tag_files/tag_files.h"
#include "tag_files/tool_files_windows.h"
#include <stdio.h>
#include <string.h>
#endif

#ifdef _XBOX

/* ---------- public code */

void tag_files_xbox_load_index_file(void)
{
}

void tag_files_xbox_unload_index_file(void)
{
}

char const *tag_files_xbox_long_name_to_short_name(unsigned long group_tag, char const *long_name)
{
	return NULL;
}

bool tag_files_xbox_synchronize_xbox_with_pc(unsigned long flags)
{
	return false;
}

void tag_files_xbox_reload_changed_tags(void)
{
}

#else

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\tag_files\\tag_files_xbox.cpp"

#define XSYNC_PREFERENCES_FILE_NAME "prefs\\xsync.txt"
#define XSYNC_TARGETS_FILE_NAME "xsync-to.txt"
#define XSYNC_DEFAULT_DIRECTORY "halo2"
#define LOCAL_INDEX_FILE_NAME "bin\\tag_file_index.dat"
#define TEMPORARY_INDEX_FILE_NAME "bin\\temp_tag_file_index.dat"
#define XBOX_INDEX_FILE_NAME "tag_file_index.dat"

enum
{
	MAXIMUM_XSYNC_TARGETS = 32,
	XSYNC_LINE_LENGTH = 256
};

enum
{
	_miscellaneous_file = 0,
	_miscellaneous_directory
};

/* ---------- types */

struct s_miscellaneous_file
{
	long type;
	char const *local_name;
	char const *xbox_name;
	bool optional;
};

/* ---------- globals */

static void *xbox_tag_file_index = NULL;
static tag_file_index_accelerator *xbox_tag_file_index_accelerator = NULL;
static file_last_modification_date xbox_tag_file_index_last_modification_date;
static char const temporary_scenario_directory[] = "temp_scenario";

/* ---------- prototypes */

static bool xsync_reject_path(unsigned long group_tag, char const *name);
static long check_for_multiple_targets(char *targets, long maximum_target_count, long target_name_size);
bool tag_files_xbox_synchronize_xbox_with_pc_internal(unsigned long flags, bool dont_ask, char *index_file_name, s_tag_file_index_builder *index_builder, char *xbox_name);

/* ---------- public code */

void tag_files_xbox_load_index_file(void)
{
	xbox_tag_file_index = tag_file_index_load(XBOX_INDEX_FILE_NAME);

	if (xbox_tag_file_index)
	{
		file_reference reference;

		file_reference_create_from_path(&reference, XBOX_INDEX_FILE_NAME, false);
		file_get_last_modification_date(&reference, &xbox_tag_file_index_last_modification_date);
		xbox_tag_file_index_accelerator = tag_file_index_accelerator_new(xbox_tag_file_index);
	}
	else
	{
		error(_error_silent, "### COULD NOT LOAD TAG INDEX FILE %s", XBOX_INDEX_FILE_NAME);
	}
}

void tag_files_xbox_unload_index_file(void)
{
	if (xbox_tag_file_index)
	{
		tag_file_index_free(xbox_tag_file_index);
		tag_file_index_accelerator_delete(xbox_tag_file_index_accelerator);
		xbox_tag_file_index = NULL;
	}
}

char const *tag_files_xbox_long_name_to_short_name(unsigned long group_tag, char const *long_name)
{
	char const *short_name = NULL;

	if (xbox_tag_file_index)
	{
		short_name = tag_file_index_accelerator_lookup_short_filename(xbox_tag_file_index_accelerator, group_tag, long_name);
	}

	return short_name;
}

bool tag_files_xbox_get_last_modification_date(unsigned long group_tag, char const *long_name, file_last_modification_date *date)
{
	bool success = true;

	if (xbox_tag_file_index)
	{
		success = tag_file_index_accelerator_lookup_last_modification_date(xbox_tag_file_index_accelerator, group_tag, long_name, date);
	}

	return success;
}

void tag_files_xbox_reload_changed_tags(void)
{
}

/* The directory on the xbox that everything is copied to. */
void xsync_get_directory(char *directory)
{
	FILE *file = fopen(XSYNC_PREFERENCES_FILE_NAME, "r");

	strcpy(directory, "");

	if (file)
	{
		char line[XSYNC_LINE_LENGTH];

		if (fgets(line, sizeof(line) - 1, file))
		{
			sscanf(line, "%s", directory);
		}

		fclose(file);
	}

	if (strlen(directory) == 0)
	{
		strcpy(directory, XSYNC_DEFAULT_DIRECTORY);
	}
}

bool tag_files_xbox_synchronize_xbox_with_pc(unsigned long flags)
{
	return tag_files_xbox_synchronize_xbox_with_pc_custom(flags, NULL);
}

bool tag_files_xbox_synchronize_xbox_with_pc_custom(unsigned long flags, s_tag_file_index_builder *index_builder)
{
	bool success = true;
	char targets[MAXIMUM_XSYNC_TARGETS][XSYNC_LINE_LENGTH];
	bool target_successes[MAXIMUM_XSYNC_TARGETS];
	char *machine_list = NULL;
	long target_count = check_for_multiple_targets(targets[0], MAXIMUM_XSYNC_TARGETS, XSYNC_LINE_LENGTH);
	long target_index;

	get_machine_list_from_source_safe(&machine_list);
	target_index = 0;

	do
	{
		char *xbox_name = target_count > 0 ? targets[target_index] : NULL;
		char index_file_name[64];
		bool target_success;

		xbox_terminate_connection();
		xbox_initialize_connection(xbox_name);

		if (machine_list)
		{
			update_xbox_security_with_machine_list(xbox_name, machine_list);
		}

		if (target_count == 0)
		{
			strcpy(index_file_name, LOCAL_INDEX_FILE_NAME);
		}
		else
		{
			sprintf(index_file_name, "bin\\%s_tag_file_index.dat", xbox_name);
		}

		target_success = tag_files_xbox_synchronize_xbox_with_pc_internal(flags, target_count > 0, index_file_name, index_builder, xbox_name);
		if (target_count > 0)
		{
			target_successes[target_index] = target_success;
		}

		target_index++;

		if (!target_success)
		{
			success = false;
		}
	} while (target_index < target_count);

	if (target_count > 0)
	{
		for (target_index = 0; target_index < target_count; target_index++)
		{
			printf("xsync to %s: %s\n", targets[target_index], target_successes[target_index] ? "SUCCESS" : "FAILED");
		}
	}

	return success;
}

/* ---------- private code */

/* Tags in the directory of the temporary scenario are never copied. */
static bool xsync_reject_path(unsigned long group_tag, char const *name)
{
	return csstrnicmp(name, temporary_scenario_directory, sizeof(temporary_scenario_directory) - 1) == 0 &&
		(name[sizeof(temporary_scenario_directory) - 1] == '\\' || name[sizeof(temporary_scenario_directory) - 1] == '/');
}

static long check_for_multiple_targets(char *targets, long maximum_target_count, long target_name_size)
{
	FILE *file = fopen(XSYNC_TARGETS_FILE_NAME, "r");
	long target_count = 0;

	if (file)
	{
		char line[XSYNC_LINE_LENGTH];
		char target_name[XSYNC_LINE_LENGTH];

		while (fgets(line, sizeof(line) - 1, file))
		{
			if (target_count < maximum_target_count && sscanf(line, "%s", target_name) > 0)
			{
				strncpy(&targets[target_count * target_name_size], target_name, target_name_size);
				target_count++;
			}
		}
	}

	return target_count;
}

bool tag_files_xbox_synchronize_xbox_with_pc_internal(unsigned long flags, bool dont_ask, char *index_file_name, s_tag_file_index_builder *index_builder, char *xbox_name)
{
	unsigned long start_time = system_milliseconds();
	bool robust = TEST_FLAG(flags, _tag_files_xbox_synchronize_robust_bit);
	bool only_miscellaneous_files = TEST_FLAG(flags, _tag_files_xbox_synchronize_misc_bit);
	bool success = true;
	char target_system_name[512];
	long elapsed_time;

	printf("initializing connection to the xbox\n");

	if (xbox_initialize_connection(xbox_name))
	{
		void *old_index = NULL;
		void *new_index = NULL;
		bool canceled = false;

		if (!TEST_FLAG(flags, _tag_files_xbox_synchronize_clean_bit))
		{
			old_index = tag_file_index_load(index_file_name);
		}

		if (xbox_get_target_system_name(target_system_name, sizeof(target_system_name)))
		{
			printf("connected to xbox %s\n", target_system_name);
		}
		else
		{
			printf("connected to unknown xbox!");
			strcpy(target_system_name, "");
		}

		if (old_index && !dont_ask && !tag_file_indices_target_systems_equal(old_index, target_system_name))
		{
			printf("WARNING: your current tag index is for a different xbox!\n");
			printf("this xsync may require a complete copy of all tags\n");

			while (true)
			{
				char answer[XSYNC_LINE_LENGTH];

				printf("are you sure you want to xsync to xbox '%s'? (Y/N): ", target_system_name);

				if (fgets(answer, sizeof(answer), stdin))
				{
					csstrnlwr(answer, sizeof(answer));

					if (answer[0] == 'y')
					{
						break;
					}
					else if (answer[0] == 'n')
					{
						printf("aborting xsync\n");
						canceled = true;
						break;
					}
				}
			}
		}

		if (!canceled)
		{
			bool copied_tags = false;
			bool copied_files = true;
			char directory[XSYNC_LINE_LENGTH];
			char profile_name[XSYNC_LINE_LENGTH];
			char near_ship_name[XSYNC_LINE_LENGTH];

			if (!only_miscellaneous_files)
			{
				if (index_builder)
				{
					new_index = tag_file_index_build_custom(old_index, target_system_name, index_builder, false);
				}
				else
				{
					new_index = tag_file_index_build(old_index, target_system_name, NULL, false);
				}

				printf("\n");
			}

			{
				char debug_name[XSYNC_LINE_LENGTH];
				char tag_debug_name[XSYNC_LINE_LENGTH];
				long file_index;

				xsync_get_directory(directory);
				xbox_set_root_directory(directory);
				progress_new("copying miscellaneous files");
				sprintf(debug_name, "%sdebug.xbe", directory);
				sprintf(tag_debug_name, "%stagdebug.xbe", directory);
				sprintf(profile_name, "%sprofile.xbe", directory);
				sprintf(near_ship_name, "%snearship.xbe", directory);
				printf("copying all the misc. files\n");

				{
					s_miscellaneous_file files[] =
					{
						{ _miscellaneous_file, "bin\\halo2debug.xbe", debug_name },
						{ _miscellaneous_file, "bin\\halo2debug.map", "halo2debug.map" },
						{ _miscellaneous_file, "bin\\halo2tagdebug.xbe", tag_debug_name },
						{ _miscellaneous_file, "bin\\halo2tagdebug.map", "halo2tagdebug.map" },
						{ _miscellaneous_file, "bin\\halo2profile.xbe", profile_name },
						{ _miscellaneous_file, "bin\\halo2profile.map", "halo2profile.map" },
						{ _miscellaneous_file, "bin\\halo2nearship.xbe", near_ship_name },
						{ _miscellaneous_file, "init.txt", "init.txt" },
						{ _miscellaneous_file, "cheats.txt", "cheats.txt" },
						{ _miscellaneous_file, "bink\\intro.bik", "bink\\intro.bik" },
						{ _miscellaneous_file, "bin\\loading.tga", "maps\\loading.tga" },
						{ _miscellaneous_directory, "maps\\fonts", "maps\\fonts" },
						{ _miscellaneous_file, "maps\\default_us.campaign.xml", "maps\\default_us.campaign.xml" },
						{ _miscellaneous_file, "maps\\ascension_us.skirmish.xml", "maps\\ascension_us.skirmish.xml" },
						{ _miscellaneous_file, "maps\\burialmounds_us.skirmish.xml", "maps\\burialmounds_us.skirmish.xml" },
						{ _miscellaneous_file, "maps\\cloudcity_us.skirmish.xml", "maps\\cloudcity_us.skirmish.xml" },
						{ _miscellaneous_file, "maps\\cyclotron_us.skirmish.xml", "maps\\cyclotron_us.skirmish.xml" },
						{ _miscellaneous_file, "maps\\lockout_us.skirmish.xml", "maps\\lockout_us.skirmish.xml" },
						{ _miscellaneous_file, "maps\\midship_us.skirmish.xml", "maps\\midship_us.skirmish.xml" },
						{ _miscellaneous_file, "maps\\overboard_us.skirmish.xml", "maps\\overboard_us.skirmish.xml" },
						{ _miscellaneous_file, "maps\\waterworks_us.skirmish.xml", "maps\\waterworks_us.skirmish.xml" },
						{ _miscellaneous_directory, "XDemos", "XDemos", true }
					};

					for (file_index = 0; file_index < (long)NUMBEROF(files); file_index++)
					{
						s_miscellaneous_file const *file = &files[file_index];

						progress_update_with_description(file_index, NUMBEROF(files), file->local_name);

						switch (file->type)
						{
						case _miscellaneous_file:
							copied_files &= xbox_copy_file_to(file->local_name, file->xbox_name, true) || file->optional;
							break;
						case _miscellaneous_directory:
							copied_files &= xbox_copy_directory_to(file->local_name, file->xbox_name, true, true) || file->optional;
							break;
						default:
							match_vwarn(THIS_FILE, 476, false, NULL);
							break;
						}
					}
				}

				progress_done();
			}

			if (new_index)
			{
				if (copied_files || robust)
				{
					if (old_index)
					{
						bool copy_all_tags = true;

						progress_new("checking xbox index file");

						if (xbox_copy_file_from(XBOX_INDEX_FILE_NAME, TEMPORARY_INDEX_FILE_NAME))
						{
							void *xbox_index = tag_file_index_load(TEMPORARY_INDEX_FILE_NAME);
							file_reference reference;

							if (xbox_index)
							{
								if (tag_file_indices_creator_tags_equal(xbox_index, old_index))
								{
									copy_all_tags = false;
								}
								else
								{
									printf("index files do not match: copying all tags from scratch!\n(somebody else has probably been synchronizing with this xbox)\n");
								}

								tag_file_index_free(xbox_index);
							}
							else
							{
								printf("xbox's index file was corrupt: copying all tags from scratch!\n");
							}

							file_reference_create_from_path(&reference, TEMPORARY_INDEX_FILE_NAME, false);
							file_delete(&reference);
							xbox_delete_file(XBOX_INDEX_FILE_NAME);
						}
						else
						{
							printf("couldn't find index file on xbox: copying all tags from scratch!\n");
						}

						if (copy_all_tags)
						{
							tag_file_index_free(old_index);
							old_index = NULL;
						}

						progress_done();
					}
					else
					{
						printf("there was no local index file: copying all tags from scratch!\n");
					}
				}
				else
				{
					error(_error_silent, "### FAILED TO COPY FILES TO XBOX (could not connect?)");
					success = false;
				}

				{
					tag_file_indices_difference difference;
					tag_file_index_file file;
					long total_file_count;
					long file_count;

					progress_new("xsync progress");
					total_file_count = 0;
					file_count = 0;

					tag_file_indices_difference_new(&difference, old_index, new_index);
					while (tag_file_indices_difference_next(&difference, &file))
					{
						if (!xsync_reject_path(file.group_tag, file.name))
						{
							total_file_count++;
						}
					}

					tag_file_indices_difference_new(&difference, old_index, new_index);
					while (tag_file_indices_difference_next(&difference, &file))
					{
						if (!xsync_reject_path(file.group_tag, file.name))
						{
							char local_name[XSYNC_LINE_LENGTH];
							char short_name[XSYNC_LINE_LENGTH];

							tag_file_get_path(file.group_tag, file.name, local_name);
							sprintf(short_name, "%s\\%s", tag_files_get_root_directory_path(), file.short_name);

							if (xbox_copy_file_to(local_name, short_name, false))
							{
								copied_tags = true;
							}
							else
							{
								error(_error_silent, "### FAILED TO COPY '%s' TO '%s'", local_name, short_name);

								if (!robust)
								{
									success = false;
									break;
								}
							}

							progress_update_with_description(++file_count, total_file_count, local_name);
						}
					}

					progress_done();
				}

				if (success)
				{
					tag_file_index_save(new_index, index_file_name);

					if (xbox_copy_file_to(index_file_name, XBOX_INDEX_FILE_NAME, false))
					{
						if (!copied_tags)
						{
							printf("found nothing newer to copy to xbox");
							if (xbox_get_target_system_name(target_system_name, sizeof(target_system_name)))
							{
								printf(" %s", target_system_name);
							}
							printf(" (use xsync-clean if you know better)\n");
						}
						else
						{
							printf("successfully synchronized with xbox");
							if (xbox_get_target_system_name(target_system_name, sizeof(target_system_name)))
							{
								printf(" %s", target_system_name);
							}
							printf("!!!\n");
						}
					}
					else
					{
						error(_error_silent, "### FAILED TO COPY INDEX FILE");
						success = false;
					}
				}
			}
			else if (!only_miscellaneous_files)
			{
				error(_error_silent, "### COULDN'T CREATE NEW INDEX FILE (this is really bad)");
				success = false;
			}
		}
		else
		{
			success = false;
		}

		if (old_index)
		{
			tag_file_index_free(old_index);
		}

		if (new_index)
		{
			tag_file_index_free(new_index);
		}

		xbox_terminate_connection();
	}
	else
	{
		error(_error_silent, "### COULDN'T ESTABLISH CONNECTION TO XBOX:");
		if (xbox_get_target_system_name(target_system_name, sizeof(target_system_name)))
		{
			error(_error_silent, " %s", target_system_name);
		}
		success = false;
	}

	elapsed_time = system_milliseconds() - start_time;
	printf("finished after %d.%d%d%d seconds", elapsed_time / 1000, elapsed_time / 100 % 10, elapsed_time / 10 % 10, elapsed_time % 10);

	return success;
}

#endif
