#ifndef __ITEM_TRANSACTIONS_H__
#define __ITEM_TRANSACTIONS_H__
#pragma once

/* ---------- headers */

#include "sapien/bit_vector.h"

/* ---------- types */

struct new_item_transaction
{
	long new_index;
};

struct delete_item_transaction
{
	bit_vector deleted_items;
};

struct select_item_transaction
{
	bool unknown_00;
	long focus_index;
	bit_vector current_selected_items;
};

struct invalidate_item_transaction
{
	bit_vector items;
};

#endif // __ITEM_TRANSACTIONS_H__
