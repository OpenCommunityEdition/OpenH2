#ifndef __CP_CIRCULAR_QUEUE_H__
#define __CP_CIRCULAR_QUEUE_H__
#pragma once

/* ---------- types */

struct cp_circular_queue;

/* ---------- prototypes */

cp_circular_queue *cp_circular_queue_new(char *name, long element_size, long element_count);
void cp_circular_queue_delete(cp_circular_queue *queue);
bool cp_circular_queue_queue_data(cp_circular_queue *queue, void *data, bool block);
bool cp_circular_queue_dequeue_data(cp_circular_queue *queue, void *data, bool block);
void *cp_circular_queue_peek(cp_circular_queue *queue, bool block);

#endif // __CP_CIRCULAR_QUEUE_H__
