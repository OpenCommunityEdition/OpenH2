#ifndef __CIRCULAR_QUEUE_H__
#define __CIRCULAR_QUEUE_H__
#pragma once

/* ---------- forward declarations */

struct circular_queue;

/* ---------- prototypes */

circular_queue *circular_queue_new(char *name, long buffer_size);
void circular_queue_delete(circular_queue *queue);
long circular_queue_size(circular_queue *queue);
long circular_queue_free_space(circular_queue *queue);
void circular_queue_reset(circular_queue *queue);
bool circular_queue_queue_data(circular_queue *queue, void *data, long data_size);
bool circular_queue_dequeue_data(circular_queue *queue, void *data, long data_size, bool advance);

#endif // __CIRCULAR_QUEUE_H__
