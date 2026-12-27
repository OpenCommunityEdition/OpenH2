/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "tag_files/files.h"
#include "tool/object_dump_analyzer.h"
#include "units/bipeds.h"
#include "units/units.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "object_dump_analyzer.cpp"

enum
{
	MAXIMUM_DUMPS = 16,
	MAXIMUM_DUMP_OBJECT_SIZE = 8192
};

/* ---------- types */

/* What the game writes in every tick: this, and a header and the data of each object that changed. */
struct objects_dump_update_header
{
	long game_time;
	unsigned long random_seed;
	short flags;
	short object_count;
};

struct objects_dump_object_header
{
	short index;
	short size;
};

struct dump_object
{
	short size;
	void *data;
};

/* ---------- prototypes */

static dump_object *dump_objects_new(void);
static bool dump_objects_compare(objects_dump_update_header *headers, dump_object **dumps, short dump_count);
static void object_fix(void *data);
static bool dump_objects_update(objects_dump_update_header *header, dump_object *objects, FILE *stream);

/* ---------- code */

void object_dump_analyze(char **arguments)
{
	file_reference directory;
	file_reference files[MAXIMUM_DUMPS];
	FILE *streams[MAXIMUM_DUMPS];
	dump_object *dumps[MAXIMUM_DUMPS];
	objects_dump_update_header headers[MAXIMUM_DUMPS];
	short dump_count;
	short dump_index;
	long tick_count;

	file_reference_create_from_path(&directory, arguments[0], true);
	dump_count = (short)find_files(0, &directory, MAXIMUM_DUMPS, files);

	for (dump_index = 0; dump_index < dump_count; dump_index++)
	{
		char name[k_maximum_filename_length];

		file_reference_get_name(&files[dump_index], FLAG(_name_directory_bit) | FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name);
		streams[dump_index] = fopen(name, "rb");
		match_assert(THIS_FILE, 66, streams[dump_index]);
		dumps[dump_index] = dump_objects_new();
	}

	for (tick_count = 0; ; tick_count++)
	{
		bool done = false;

		for (dump_index = 0; dump_index < dump_count; dump_index++)
		{
			if (!dump_objects_update(&headers[dump_index], dumps[dump_index], streams[dump_index]))
			{
				done = true;
				break;
			}
		}

		if (done)
		{
			break;
		}

		if (!dump_objects_compare(headers, dumps, dump_count))
		{
			printf("objects differred starting at game tick %ld\n", tick_count);
			break;
		}
	}

	printf("%ld game ticks compared\n", tick_count);

	for (dump_index = 0; dump_index < dump_count; dump_index++)
	{
		fclose(streams[dump_index]);
	}
}

static dump_object *dump_objects_new(void)
{
	dump_object *objects = (dump_object *)match_malloc(THIS_FILE, 120, MAXIMUM_OBJECTS_PER_MAP * sizeof(dump_object));

	match_assert(THIS_FILE, 122, objects);
	csmemset(objects, 0, MAXIMUM_OBJECTS_PER_MAP * sizeof(dump_object));

	return objects;
}

inline bool dump_object_equal(dump_object const *object0, dump_object const *object1)
{
	return object0->size == object1->size && (!object0->data || !object1->data || csmemcmp(object0->data, object1->data, object0->size) == 0);
}

static bool dump_objects_compare(objects_dump_update_header *headers, dump_object **dumps, short dump_count)
{
	bool equal = true;

	for (short object_index = 0; object_index < MAXIMUM_OBJECTS_PER_MAP; object_index++)
	{
		for (short dump_index0 = 0; dump_index0 < dump_count; dump_index0++)
		{
			for (short dump_index1 = dump_index0; dump_index1 < dump_count; dump_index1++)
			{
				dump_object *object0 = &dumps[dump_index0][object_index];
				dump_object *object1 = &dumps[dump_index1][object_index];

				if (headers[dump_index0].random_seed != headers[dump_index1].random_seed)
				{
					match_vassert(THIS_FILE, 179, false, "random seeds different");
					equal = false;
				}

				if (!dump_object_equal(object0, object1))
				{
					byte buffer[MAXIMUM_DUMP_OBJECT_SIZE];
					byte *data0 = (byte *)object0->data;
					byte *data1 = (byte *)object1->data;
					unsigned long offset;

					for (offset = 0; offset < object0->size; offset++)
					{
						if (data0[offset] != data1[offset])
						{
							break;
						}
					}

					match_vassert(THIS_FILE, 196, false, "mismatch");
					csmemcpy(buffer, object0->data, object0->size);
					csmemcpy(buffer, object1->data, object1->size);
					equal = false;
				}
			}
		}
	}

	return equal;
}

/* Clears what may differ although the objects are the same. */
static void object_fix(void *data)
{
	object_datum *object = (object_datum *)data;

	object->object.first_cluster_reference_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object->object.first_cluster_reference_index);
	object->object.magic_number = 0;
	object->object.flags = 0;
	object->definition_index = 0;
	object->object.location.bonus = 0;
	csmemset(object->object.attachment_indices, 0, sizeof(object->object.attachment_indices));

	if (TEST_MASK(FLAG(object->object.type), _object_mask_unit))
	{
		unit_datum *unit = (unit_datum *)data;

		if (TEST_MASK(FLAG(object->object.type), _object_mask_biped))
		{
			unit->unit.speech.pad = 0;
			unit->unit.speech.current.pad = 0;
			unit->unit.speech.queued.pad = 0;
		}
	}
}

static bool dump_objects_update(objects_dump_update_header *header, dump_object *objects, FILE *stream)
{
	bool success = true;

	if (fread(header, sizeof(*header), 1, stream))
	{
		for (short index = 0; index < header->object_count; index++)
		{
			objects_dump_object_header object_header;

			if (fread(&object_header, sizeof(object_header), 1, stream))
			{
				dump_object *dump_object = &objects[object_header.index];

				match_assert(THIS_FILE, 282, object_header.index>=0 && object_header.index<MAXIMUM_OBJECTS_PER_MAP);
				dump_object->size = object_header.size;
				dump_object->data = debug_realloc(dump_object->data, object_header.size, 0, THIS_FILE, 285, NULL, NULL, NULL);
				match_assert(THIS_FILE, 286, dump_object->data);

				if (fread(dump_object->data, dump_object->size, 1, stream))
				{
					object_fix(dump_object->data);
				}
				else
				{
					success = false;
				}
			}
			else
			{
				success = false;
			}
		}
	}
	else
	{
		success = false;
	}

	return success;
}
