/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "objects/objects.h"
#include "tag_files/files.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\object_dump_analyzer.cpp"

enum
{
	k_maximum_machines = 16,
	k_maximum_files_per_machine = 32,
	k_maximum_dump_files = k_maximum_machines * k_maximum_files_per_machine
};

/* ---------- structures */

struct s_dump_object
{
	short size;
	void *data;
};

struct s_dump_update_header
{
	long update_index;
	long random_seed;
	short unused;
	short object_count;
};

struct s_dump_object_header
{
	short index;
	short size;
};

struct s_dump_machine
{
	long file_count;
	long file_index;
	FILE *streams[k_maximum_files_per_machine];
	s_dump_object *objects;
	s_dump_update_header update_header;
};

/* to look at both objects in the debugger */
union u_dump_object_data
{
	void *object;
	void *unit;
	void *biped;
	void *vehicle;
	void *item;
	void *weapon;
	void *equipment;
	void *garbage;
	void *projectile;
	void *scenery;
	void *sound_scenery;
	void *device;
	void *machine;
	void *control;
	void *light_fixture;
};

/* ---------- prototypes */

static s_dump_object *new_dump_objects(void);
static bool compare_dump_objects(long machine_count, s_dump_machine *machines);
static bool read_dump_update(long machine_index, long *file_index, FILE **streams, long file_count, s_dump_update_header *update_header, s_dump_object *dump_objects);

/* ---------- public code */

/* compares the objects that the machines of a network game have written after each update; files: NAME_mMACHINE_FILE.dump */
void analyze_object_dumps(char const * const *arguments)
{
	s_file_reference files[k_maximum_dump_files];
	s_dump_machine machines[k_maximum_machines];
	s_file_reference directory_file_reference;
	long machine_count = 0;
	long opened_file_count = 0;
	long machine_index;
	long file_index;

	csmemset(machines, 0, sizeof(machines));
	file_reference_create_from_path(&directory_file_reference, arguments[0], true);

	short file_count = (short)find_files(0, &directory_file_reference, k_maximum_machines, files);

	for (short index = 0; index < file_count; index++)
	{
		char filename[256];
		char parsed_name[256];
		char extension[256];

		file_reference_get_name(&files[index], FLAG(0) | FLAG(2) | FLAG(3), filename);
		file_reference_get_name(&files[index], FLAG(2), parsed_name);
		file_reference_get_name(&files[index], FLAG(3), extension);

		if (strcmp_debug(extension, "dump") == 0)
		{
			long dump_file_index = NONE;
			char *separator = strrchr(parsed_name, '_');

			if (separator)
			{
				dump_file_index = atoi(separator + 1);
				*separator = '\0';
			}

			separator = strrchr(parsed_name, '_');

			if (separator && separator[1] == 'm')
			{
				long dump_machine_index = atoi(separator + 2);

				*separator = '\0';

				if (VALID_INDEX(dump_machine_index, k_maximum_machines) && VALID_INDEX(dump_file_index, k_maximum_files_per_machine))
				{
					FILE **stream = &machines[dump_machine_index].streams[dump_file_index];

					if (*stream)
					{
						error(_error_silent, "### ERROR found multiple files for machine %d and file-index %d (trying to load '%s')", dump_machine_index, dump_file_index, filename);
					}
					else
					{
						*stream = fopen(filename, "rb");

						if (!*stream)
						{
							error(_error_silent, "### ERROR couldn't open dump file '%s'", filename);
						}
						else
						{
							opened_file_count++;
							machine_count = MAX(machine_count, dump_machine_index + 1);

							s_dump_machine *machine = &machines[dump_machine_index];

							machine->file_count = MAX(machine->file_count, dump_file_index + 1);
						}
					}
				}
			}
		}
	}

	if (!machine_count)
	{
		error(_error_silent, "couldn't find any dump files to analyze");
	}
	else
	{
		bool files_are_valid = true;

		error(_error_silent, "opened %d files from %d machines", opened_file_count, machine_count);

		for (machine_index = 0; machine_index < machine_count; machine_index++)
		{
			s_dump_machine *machine = &machines[machine_index];

			for (file_index = 0; file_index < machine->file_count; file_index++)
			{
				if (!machine->streams[file_index])
				{
					error(_error_silent, "### ERROR machine %d appears to be missing file %d (out of its set of %d)", machine_index, file_index, machine->file_count);
					machine->file_count = file_index;
				}
			}

			if (!machine->file_count)
			{
				error(_error_silent, "### ERROR found no starting file for machine %d, cannot analyze dumps", machine_index);
				files_are_valid = false;
				break;
			}
		}

		if (files_are_valid)
		{
			error(_error_silent, "beginning analysis of %d files from %d machines...", opened_file_count, machine_count);

			for (machine_index = 0; machine_index < machine_count; machine_index++)
			{
				machines[machine_index].file_index = 0;
				machines[machine_index].objects = new_dump_objects();
			}

			long update_count = 0;

			progress_new("analyzing updates");

			while (true)
			{
				long finished_machine_index = NONE;
				long updated_machine_count = 0;

				for (machine_index = 0; machine_index < machine_count; machine_index++)
				{
					if (read_dump_update(machine_index, &machines[machine_index].file_index, machines[machine_index].streams, machines[machine_index].file_count, &machines[machine_index].update_header, machines[machine_index].objects))
					{
						updated_machine_count++;
					}
					else if (finished_machine_index == NONE)
					{
						finished_machine_index = machine_index;
					}
				}

				if (finished_machine_index != NONE)
				{
					if (updated_machine_count > 0)
					{
						error(_error_silent, "ran out of updates for machine %d (%d other machines still had updates)", machine_index, updated_machine_count);
					}
					break;
				}

				if (!compare_dump_objects(machine_count, machines))
				{
					error(_error_silent, "objects differed starting at game update %ld!", update_count);
					break;
				}

				update_count++;

				if (update_count % 1000 == 0)
				{
					char temp_buffer[1024];

					progress_update_with_description(0, 0, csnzprintf(temp_buffer, sizeof(temp_buffer), "analyzing update %d", update_count));
				}
			}

			progress_done();
			error(_error_silent, "done, %ld game updates compared", update_count);
		}
	}

	for (machine_index = 0; machine_index < machine_count; machine_index++)
	{
		if (machines[machine_index].objects)
		{
			machines[machine_index].objects = NULL;
		}

		for (file_index = 0; file_index < machines[machine_index].file_count; file_index++)
		{
			if (machines[machine_index].streams[file_index])
			{
				fclose(machines[machine_index].streams[file_index]);
				machines[machine_index].streams[file_index] = NULL;
			}
		}
	}
}

/* ---------- private code */

static s_dump_object *new_dump_objects(void)
{
	s_dump_object *objects = (s_dump_object *)debug_malloc(k_maximum_objects_per_map * sizeof(s_dump_object), 0, THIS_FILE, 283, NULL, NULL, NULL);

	match_assert(THIS_FILE, 285, objects);

	csmemset(objects, 0, k_maximum_objects_per_map * sizeof(s_dump_object));

	return objects;
}

static bool compare_dump_objects(long machine_count, s_dump_machine *machines)
{
	bool success = true;

	for (long object_index = 0; object_index < k_maximum_objects_per_map; object_index++)
	{
		for (long machine_index = 0; machine_index < machine_count; machine_index++)
		{
			for (long other_machine_index = machine_index + 1; other_machine_index < machine_count; other_machine_index++)
			{
				s_dump_object const *object0 = &machines[machine_index].objects[object_index];
				s_dump_object const *object1 = &machines[other_machine_index].objects[object_index];

				if (object_index == 0 && machines[machine_index].update_header.random_seed != machines[other_machine_index].update_header.random_seed)
				{
					match_vwarn(THIS_FILE, 379, false, "random seeds different");
					success = false;
				}

				if (object0->size != object1->size || (object0->data && object1->data && csmemcmp(object0->data, object1->data, object0->size) != 0))
				{
					byte const *data0 = (byte const *)object0->data;
					byte const *data1 = (byte const *)object1->data;
					unsigned long byte_offset = 0;
					object_datum const *object_datums[2];
					long object_types[2];
					u_dump_object_data object_data[2];

					while (byte_offset < (unsigned long)object0->size && data0[byte_offset] == data1[byte_offset])
					{
						byte_offset++;
					}

					object_datums[0] = (object_datum const *)data0;
					object_datums[1] = (object_datum const *)data1;
					object_types[0] = object_datums[0]->object.object_identifier.get_type();
					object_types[1] = object_datums[1]->object.object_identifier.get_type();

					for (long index = 0; index < 2; index++)
					{
						unsigned long type_mask = FLAG(object_types[index]);

						if (type_mask & _object_mask_unit) object_data[index].unit = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_biped)) object_data[index].biped = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_vehicle)) object_data[index].vehicle = (void *)object_datums[index];
						if (type_mask & _object_mask_item) object_data[index].item = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_weapon)) object_data[index].weapon = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_equipment)) object_data[index].equipment = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_garbage)) object_data[index].garbage = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_projectile)) object_data[index].projectile = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_scenery)) object_data[index].scenery = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_sound_scenery)) object_data[index].sound_scenery = (void *)object_datums[index];
						if (type_mask & _object_mask_device) object_data[index].device = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_machine)) object_data[index].machine = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_control)) object_data[index].control = (void *)object_datums[index];
						if (type_mask & FLAG(_object_type_light_fixture)) object_data[index].light_fixture = (void *)object_datums[index];
					}

					match_vwarn(THIS_FILE, 407, false, "objects differ");
					success = false;
				}
			}
		}
	}

	return success;
}

/* reads the objects of the next update; goes on with the machine's next file at the end of one */
static bool read_dump_update(long machine_index, long *file_index, FILE **streams, long file_count, s_dump_update_header *update_header, s_dump_object *dump_objects)
{
	match_assert(THIS_FILE, 428, file_count>0);
	match_assert(THIS_FILE, 429, file_index);
	match_assert(THIS_FILE, 430, streams);
	match_assert(THIS_FILE, 431, update_header);
	match_assert(THIS_FILE, 432, dump_objects);

	while (*file_index < file_count)
	{
		match_assert(THIS_FILE, 436, streams[*file_index]!=NULL);

		if (fread(update_header, sizeof(s_dump_update_header), 1, streams[*file_index]))
		{
			bool success = true;

			for (short object_index = 0; object_index < update_header->object_count; object_index++)
			{
				s_dump_object_header object_header;

				if (!fread(&object_header, sizeof(object_header), 1, streams[*file_index]))
				{
					success = false;
					break;
				}

				s_dump_object *dump_object = &dump_objects[object_header.index];

				match_assert(THIS_FILE, 451, object_header.index>=0 && object_header.index<k_maximum_objects_per_map);

				dump_object->size = object_header.size;
				dump_object->data = debug_realloc(dump_object->data, object_header.size, 0, THIS_FILE, 454, NULL, NULL, NULL);
				match_assert(THIS_FILE, 455, dump_object->data);

				if (!fread(dump_object->data, dump_object->size, 1, streams[*file_index]))
				{
					success = false;
					break;
				}
			}

			if (success)
			{
				return true;
			}

			error(_error_silent, "### ERROR unexpected end-of-file reading machine %d file %d", machine_index);
			*file_index = file_count;
		}
		else
		{
			(*file_index)++;
		}
	}

	return false;
}
