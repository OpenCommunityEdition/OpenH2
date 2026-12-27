/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/cp_circular_queue.h"
#include "math/real_math.h"
#include <string.h>
#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\cp_circular_queue.cpp"

/* ---------- types */

/* A queue between one consumer and one producer: it needs no lock. */
struct cp_circular_queue
{
	char name[32];
	long element_size;
	long element_count;
	long read_index;
	long write_index;
	void *elements;
	bool volatile *readable;
	bool volatile *writable;
};

/* ---------- code */

cp_circular_queue *cp_circular_queue_new(char *name, long element_size, long element_count)
{
	long base_size = sizeof(cp_circular_queue);
	long elements_size = (element_size * element_count + 3) & ~3;
	long read_flags_size = (element_count + 3) & ~3;
	long write_flags_size = (element_count + 3) & ~3;
	long memory_size = base_size + elements_size + read_flags_size + write_flags_size;
	cp_circular_queue *queue = (cp_circular_queue *)debug_malloc(memory_size, 0, THIS_FILE, 47, "cp_circular_queue", name, NULL);

	if (queue)
	{
		csmemset(queue, 0, memory_size);
		strncpy(queue->name, name, sizeof(queue->name));
		queue->name[sizeof(queue->name) - 1] = 0;
		queue->element_size = element_size;
		queue->element_count = element_count;
		queue->read_index = 0;
		queue->write_index = 0;
		queue->elements = offset_pointer(queue, base_size);
		queue->readable = (bool volatile *)offset_pointer(queue, base_size + elements_size);
		queue->writable = (bool volatile *)offset_pointer(queue, base_size + elements_size + write_flags_size);

		for (long index = 0; index < queue->element_count; index++)
		{
			queue->readable[index] = false;
			queue->writable[index] = true;
		}
	}

	return queue;
}

void cp_circular_queue_delete(cp_circular_queue *queue)
{
	if (queue)
	{
		debug_free(queue, THIS_FILE, 85);
	}
}

bool cp_circular_queue_queue_data(cp_circular_queue *queue, void *data, bool block)
{
	bool success = false;

	do
	{
		long write_index = queue->write_index;

		if (queue->writable[write_index])
		{
			void *element = offset_pointer(queue->elements, queue->element_size * write_index);

			csmemcpy(element, data, queue->element_size);
			queue->write_index = (queue->write_index + 1) % queue->element_count;
			queue->writable[write_index] = false;
			queue->readable[write_index] = true;
			success = true;
		}

		if (block && !success)
		{
			SwitchToThread();
		}
	}
	while (!success && block);

	return success;
}

bool cp_circular_queue_dequeue_data(cp_circular_queue *queue, void *data, bool block)
{
	bool success = false;

	do
	{
		long read_index = queue->read_index;

		if (queue->readable[read_index])
		{
			void *element = offset_pointer(queue->elements, queue->element_size * read_index);

			if (data)
			{
				csmemcpy(data, element, queue->element_size);
			}

			queue->read_index = (queue->read_index + 1) % queue->element_count;
			queue->readable[read_index] = false;
			queue->writable[read_index] = true;
			success = true;
		}

		if (block && !success)
		{
			SwitchToThread();
		}
	}
	while (!success && block);

	return success;
}

void *cp_circular_queue_peek(cp_circular_queue *queue, bool block)
{
	void *element = NULL;

	do
	{
		long read_index = queue->read_index;

		if (queue->readable[read_index])
		{
			element = offset_pointer(queue->elements, queue->element_size * read_index);
		}

		if (block && !element)
		{
			SwitchToThread();
		}
	}
	while (!element && block);

	return element;
}
