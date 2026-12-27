/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "architect/h2alang/h2alang.h"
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

/* ---------- prototypes */

static s_dump_object *new_dump_objects(void);
static void delete_dump_objects(s_dump_object *objects);
static long find_difference(void const *data0, void const *data1, long size);
static bool compare_dump_objects(long update_index, long machine_count, s_dump_machine *machines);
static bool read_dump_update(long machine_index, long file_count, long *file_index, FILE **streams, s_dump_update_header *update_header, s_dump_object *dump_objects);
static void examine_dump_object(void *data);

/* ---------- public code */

/* compares the objects that the machines of a network game have written after each update; files: NAME_mMACHINE_FILE.dump */
void analyze_object_dumps(char const * const *arguments)
{
	s_dump_machine *machines = new s_dump_machine[k_maximum_machines];
	long machine_count = 0;
	long opened_file_count = 0;
	bool success = true;

	csmemset(machines, 0, sizeof(machines));

	{
		s_file_reference directory_file_reference;
		s_file_reference *files = new s_file_reference[k_maximum_dump_files];
		short index;
		short file_count;

		file_reference_create_from_path(&directory_file_reference, arguments[0], true);
		file_count = (short)find_files(0, &directory_file_reference, k_maximum_machines, files);

		for (index = 0; index < file_count; index++)
		{
			char filename[256];
			char parsed_name[256];
			char extension[256];

			file_reference_get_name(&files[index], FLAG(0) | FLAG(2) | FLAG(3), filename);
			file_reference_get_name(&files[index], FLAG(2), parsed_name);
			file_reference_get_name(&files[index], FLAG(3), extension);

			if (strcmp_debug(extension, "dump") == 0)
			{
				long machine_index = NONE;
				long file_index = NONE;
				char *separator = strrchr(parsed_name, '_');

				if (separator)
				{
					file_index = atoi(separator + 1);
					*separator = '\0';
				}

				separator = strrchr(parsed_name, '_');

				if (separator && separator[1] == 'm')
				{
					machine_index = atoi(separator + 2);
					*separator = '\0';
				}

				if (VALID_INDEX(machine_index, k_maximum_machines) && VALID_INDEX(file_index, k_maximum_files_per_machine))
				{
					if (machines[machine_index].streams[file_index])
					{
						error(_error_silent, c_string_resource(3181).c_str(), machine_index, file_index, c_string_converter(filename).get_wide());
					}
					else if (fopen_s(&machines[machine_index].streams[file_index], filename, "rb") != 0)
					{
						error(_error_silent, c_string_resource(3182).c_str(), c_string_converter(filename).get_wide());
					}
					else
					{
						opened_file_count++;
						machine_count = MAX(machine_count, machine_index + 1);
						machines[machine_index].file_count = MAX(machines[machine_index].file_count, file_index + 1);
					}
				}
			}
		}

		delete[] files;
	}

	if (!machine_count)
	{
		error(_error_silent, c_string_resource(3183).c_str());
		success = false;
	}
	else
	{
		long machine_index;

		error(_error_silent, c_string_resource(3184).c_str(), opened_file_count, machine_count);

		for (machine_index = 0; machine_index < machine_count; machine_index++)
		{
			long file_index;

			for (file_index = 0; file_index < machines[machine_index].file_count; file_index++)
			{
				if (!machines[machine_index].streams[file_index])
				{
					error(_error_silent, c_string_resource(3185).c_str(), machine_index, file_index, machines[machine_index].file_count);
					machines[machine_index].file_count = file_index;
				}
			}

			if (!machines[machine_index].file_count)
			{
				error(_error_silent, c_string_resource(3186).c_str(), machine_index);
				success = false;
				break;
			}
		}
	}

	if (success)
	{
		long machine_index;
		long update_count;

		error(_error_silent, c_string_resource(3187).c_str(), opened_file_count, machine_count);

		for (machine_index = 0; machine_index < machine_count; machine_index++)
		{
			machines[machine_index].file_index = 0;
			machines[machine_index].objects = new_dump_objects();
		}

		update_count = 0;
		progress_new(L"analyzing updates");

		while (true)
		{
			long finished_machine_index = NONE;
			long index;
			long updated_machine_count = 0;

			for (index = 0; index < machine_count; index++)
			{
				s_dump_machine *machine = &machines[index];

				if (read_dump_update(index, machine->file_count, &machine->file_index, machine->streams, &machine->update_header, machine->objects))
				{
					updated_machine_count++;
				}
				else if (finished_machine_index == NONE)
				{
					finished_machine_index = index;
				}
			}

			if (finished_machine_index != NONE)
			{
				if (updated_machine_count > 0)
				{
					error(_error_silent, c_string_resource(3188).c_str(), index, updated_machine_count);
				}
				break;
			}
			else if (compare_dump_objects(update_count, machine_count, machines))
			{
				update_count++;

				if (update_count % 1000 == 0)
				{
					wchar_t temp_buffer[1024];

					progress_update_with_description(0, 0, csnzprintf(temp_buffer, NUMBEROF(temp_buffer), L"analyzing update %d", update_count));
				}
			}
			else
			{
				error(_error_silent, c_string_resource(3189).c_str(), update_count);
				break;
			}
		}

		progress_done();
		error(_error_silent, c_string_resource(3190).c_str(), update_count);
	}

	for (long machine_index = 0; machine_index < machine_count; machine_index++)
	{
		if (machines[machine_index].objects)
		{
			delete_dump_objects(machines[machine_index].objects);
			machines[machine_index].objects = NULL;
		}

		for (long file_index = 0; file_index < machines[machine_index].file_count; file_index++)
		{
			if (machines[machine_index].streams[file_index])
			{
				fclose(machines[machine_index].streams[file_index]);
				machines[machine_index].streams[file_index] = NULL;
			}
		}
	}

	delete[] machines;
}

/* ---------- private code */

static s_dump_object *new_dump_objects(void)
{
	s_dump_object *objects = (s_dump_object *)debug_malloc(k_maximum_objects_per_map * sizeof(s_dump_object), 0, THIS_FILE, 285, NULL, NULL, NULL);

	match_vassert(THIS_FILE, 287, objects, NULL ? NULL : "objects");

	csmemset(objects, 0, k_maximum_objects_per_map * sizeof(s_dump_object));

	return objects;
}

/* empty in the original too: the memory is not freed */
static void delete_dump_objects(s_dump_object *objects)
{
}

static long find_difference(void const *data0, void const *data1, long size)
{
	char const *bytes0 = (char const *)data0;
	char const *bytes1 = (char const *)data1;
	unsigned long byte_offset;

	for (byte_offset = 0; byte_offset < (unsigned long)size; byte_offset++)
	{
		if (bytes0[byte_offset] != bytes1[byte_offset])
		{
			return byte_offset;
		}
	}

	return NONE;
}

static bool compare_dump_objects(long update_index, long machine_count, s_dump_machine *machines)
{
	bool success = true;

	for (long object_index = 0; object_index < k_maximum_objects_per_map; object_index++)
	{
		for (long machine_index = 0; machine_index < machine_count; machine_index++)
		{
			for (long other_machine_index = machine_index + 1; other_machine_index < machine_count; other_machine_index++)
			{
				s_dump_object *object0 = &machines[machine_index].objects[object_index];
				s_dump_object *object1 = &machines[other_machine_index].objects[object_index];

				if (object_index == 0 && machines[machine_index].update_header.random_seed != machines[other_machine_index].update_header.random_seed)
				{
					match_vwarn(THIS_FILE, 381, false, "random seeds different");
					success = false;
				}

				if (object0->size != object1->size || (object0->data && object1->data && csmemcmp(object0->data, object1->data, object0->size) != 0))
				{
					/* only to look at both objects in the debugger */
					long difference_offset = find_difference(object0->data, object1->data, object0->size);
					e_object_type object_types[2];
					object_datum *object_datums[2];
					void *unit_datums[2] = { NULL, NULL };
					void *biped_datums[2] = { NULL, NULL };
					void *vehicle_datums[2] = { NULL, NULL };
					void *item_datums[2] = { NULL, NULL };
					void *weapon_datums[2] = { NULL, NULL };
					void *equipment_datums[2] = { NULL, NULL };
					void *garbage_datums[2] = { NULL, NULL };
					void *projectile_datums[2] = { NULL, NULL };
					void *scenery_datums[2] = { NULL, NULL };
					void *sound_scenery_datums[2] = { NULL, NULL };
					void *device_datums[2] = { NULL, NULL };
					void *machine_datums[2] = { NULL, NULL };
					void *control_datums[2] = { NULL, NULL };
					void *light_fixture_datums[2] = { NULL, NULL };
					long index;

					object_datums[0] = (object_datum *)object0->data;
					object_datums[1] = (object_datum *)object1->data;
					object_types[0] = object_datums[0]->object.object_identifier.get_type();
					object_types[1] = object_datums[1]->object.object_identifier.get_type();

					for (index = 0; index < 2; index++)
					{
						if (FLAG(object_types[index]) & _object_mask_unit)
						{
							unit_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_biped))
						{
							biped_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_vehicle))
						{
							vehicle_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & _object_mask_item)
						{
							item_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_weapon))
						{
							weapon_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_equipment))
						{
							equipment_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_garbage))
						{
							garbage_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_projectile))
						{
							projectile_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_scenery))
						{
							scenery_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_sound_scenery))
						{
							sound_scenery_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & _object_mask_device)
						{
							device_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_machine))
						{
							machine_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_control))
						{
							control_datums[index] = object_datums[index];
						}

						if (FLAG(object_types[index]) & FLAG(_object_type_light_fixture))
						{
							light_fixture_datums[index] = object_datums[index];
						}
					}

					match_vwarn(THIS_FILE, 409, false, "objects differ");
					success = false;
				}
			}
		}
	}

	return success;
}

/* reads the objects of the next update; goes on with the machine's next file at the end of one */
static bool read_dump_update(long machine_index, long file_count, long *file_index, FILE **streams, s_dump_update_header *update_header, s_dump_object *dump_objects)
{
	bool success = false;

	match_assert(THIS_FILE, 430, file_count>0);
	match_assert(THIS_FILE, 431, file_index);
	match_assert(THIS_FILE, 432, streams);
	match_assert(THIS_FILE, 433, update_header);
	match_assert(THIS_FILE, 434, dump_objects);

	while (*file_index < file_count)
	{
		match_assert(THIS_FILE, 438, streams[*file_index]!=NULL);

		if (fread(update_header, sizeof(s_dump_update_header), 1, streams[*file_index]))
		{
			bool failed = false;
			short object_index;

			for (object_index = 0; object_index < update_header->object_count; object_index++)
			{
				s_dump_object_header object_header;
				bool object_read = false;

				if (fread(&object_header, sizeof(object_header), 1, streams[*file_index]))
				{
					s_dump_object *dump_object = &dump_objects[object_header.index];

					match_assert(THIS_FILE, 453, object_header.index>=0 && object_header.index<k_maximum_objects_per_map);

					dump_object->size = object_header.size;
					dump_object->data = debug_realloc(dump_object->data, dump_object->size, 0, THIS_FILE, 456, NULL, NULL, NULL);
					match_assert(THIS_FILE, 457, dump_object->data);

					if (fread(dump_object->data, dump_object->size, 1, streams[*file_index]))
					{
						examine_dump_object(dump_object->data);
						object_read = true;
					}
				}

				if (!object_read)
				{
					error(_error_silent, c_string_resource(3191).c_str(), machine_index);
					failed = true;
					*file_index = file_count;
					break;
				}
			}

			if (!failed)
			{
				success = true;
				break;
			}
		}
		else
		{
			(*file_index)++;
		}
	}

	return success;
}

/* the original's name is not known; it computes nothing, its variables are there for the debugger */
static void examine_dump_object(void *data)
{
	object_datum *object = (object_datum *)data;
	object_datum *object_datums[2] = { object, NULL };
	e_object_type object_types[2] = { object->object.object_identifier.get_type(), (e_object_type)NONE };
	long index = 0;
	void *unit_datums[2] = { NULL, NULL };
	void *biped_datums[2] = { NULL, NULL };
	void *vehicle_datums[2] = { NULL, NULL };
	void *item_datums[2] = { NULL, NULL };
	void *weapon_datums[2] = { NULL, NULL };
	void *equipment_datums[2] = { NULL, NULL };
	void *garbage_datums[2] = { NULL, NULL };
	void *projectile_datums[2] = { NULL, NULL };
	void *scenery_datums[2] = { NULL, NULL };
	void *sound_scenery_datums[2] = { NULL, NULL };
	void *device_datums[2] = { NULL, NULL };
	void *machine_datums[2] = { NULL, NULL };
	void *control_datums[2] = { NULL, NULL };
	void *light_fixture_datums[2] = { NULL, NULL };

	if (FLAG(object_types[index]) & _object_mask_unit)
	{
		unit_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_biped))
	{
		biped_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_vehicle))
	{
		vehicle_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & _object_mask_item)
	{
		item_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_weapon))
	{
		weapon_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_equipment))
	{
		equipment_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_garbage))
	{
		garbage_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_projectile))
	{
		projectile_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_scenery))
	{
		scenery_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_sound_scenery))
	{
		sound_scenery_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & _object_mask_device)
	{
		device_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_machine))
	{
		machine_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_control))
	{
		control_datums[index] = object_datums[index];
	}

	if (FLAG(object_types[index]) & FLAG(_object_type_light_fixture))
	{
		light_fixture_datums[index] = object_datums[index];
	}
}
