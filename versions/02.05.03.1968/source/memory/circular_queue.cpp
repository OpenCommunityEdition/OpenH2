/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/circular_queue.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\memory\\circular_queue.cpp"

enum
{
	k_circular_queue_signature = 'circ'
};

/* ---------- types */

struct circular_queue
{
	char *name;
	unsigned long signature;
	long read_offset;
	long write_offset;
	long buffer_size;
	byte *buffer;
};

/* ---------- prototypes */

static void circular_queue_verify(circular_queue *queue);

/* ---------- code */

circular_queue *circular_queue_new(char *name, long buffer_size)
{
	circular_queue *queue = (circular_queue *)debug_malloc(sizeof(circular_queue) + buffer_size + 1, 0, THIS_FILE, 47, "circular_queue", name, NULL);

	if (queue)
	{
		csmemset(queue, 0, sizeof(circular_queue));
		queue->name = name;
		queue->signature = k_circular_queue_signature;
		queue->buffer_size = buffer_size + 1;
		queue->buffer = (byte *)(queue + 1);
		circular_queue_verify(queue);
	}

	return queue;
}

void circular_queue_delete(circular_queue *queue)
{
	circular_queue_verify(queue);
	debug_free(queue, THIS_FILE, 67);
}

long circular_queue_size(circular_queue *queue)
{
	long size;

	circular_queue_verify(queue);
	size = queue->write_offset - queue->read_offset;
	if (size < 0)
	{
		size += queue->buffer_size;
	}

	return size;
}

long circular_queue_free_space(circular_queue *queue)
{
	long free_space = queue->buffer_size - circular_queue_size(queue) - 1;

	return free_space;
}

void circular_queue_reset(circular_queue *queue)
{
	queue->write_offset = 0;
	queue->read_offset = 0;
}

bool circular_queue_queue_data(circular_queue *queue, void *data, long data_size)
{
	bool success = false;

	circular_queue_verify(queue);
	match_assert(THIS_FILE, 111, data && data_size>0 && data_size<queue->buffer_size);

	if (circular_queue_size(queue) + data_size < queue->buffer_size)
	{
		long bytes_until_end = queue->buffer_size - queue->write_offset;

		if (data_size >= bytes_until_end)
		{
			csmemcpy(queue->buffer + queue->write_offset, data, bytes_until_end);
			queue->write_offset = 0;
			data = offset_pointer(data, bytes_until_end);
			data_size -= bytes_until_end;
		}

		if (data_size > 0)
		{
			csmemcpy(queue->buffer + queue->write_offset, data, data_size);
			queue->write_offset += data_size;
		}

		match_assert(THIS_FILE, 131, queue->write_offset>=0 && queue->write_offset<queue->buffer_size);
		success = true;
	}

	return success;
}

bool circular_queue_dequeue_data(circular_queue *queue, void *data, long data_size, bool advance)
{
	bool success = false;

	circular_queue_verify(queue);
	match_assert(THIS_FILE, 148, data && data_size>0 && data_size<queue->buffer_size);

	if (data_size <= circular_queue_size(queue))
	{
		long bytes_until_end = queue->buffer_size - queue->read_offset;
		long read_offset = queue->read_offset;

		if (data_size >= bytes_until_end)
		{
			csmemcpy(data, queue->buffer + read_offset, bytes_until_end);
			read_offset = 0;
			data = offset_pointer(data, bytes_until_end);
			data_size -= bytes_until_end;
		}

		if (data_size > 0)
		{
			csmemcpy(data, queue->buffer + read_offset, data_size);
			read_offset += data_size;
		}

		match_assert(THIS_FILE, 169, read_offset>=0 && read_offset<queue->buffer_size);

		if (advance)
		{
			queue->read_offset = read_offset;
		}
		success = true;
	}

	return success;
}

static void circular_queue_verify(circular_queue *queue)
{
	bool valid = false;

	if (queue &&
		queue->signature == k_circular_queue_signature &&
		queue->buffer &&
		queue->buffer_size > 0 &&
		queue->read_offset >= 0 && queue->read_offset < queue->buffer_size &&
		queue->write_offset >= 0 && queue->write_offset < queue->buffer_size)
	{
		valid = true;
	}
	match_vassert(THIS_FILE, 199, valid, csprintf(temporary, "the circular queue @%p appears to be corrupt.", queue));
}
