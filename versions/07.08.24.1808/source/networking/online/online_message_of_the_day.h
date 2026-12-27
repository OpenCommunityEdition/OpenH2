#ifndef __ONLINE_MESSAGE_OF_THE_DAY_H__
#define __ONLINE_MESSAGE_OF_THE_DAY_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "memory/static_arrays.h"

/* ---------- forward declarations */

enum e_network_storage_item_simulation_type;

/* ---------- types */

struct s_single_message_of_the_day : public c_static_wchar_string<256>
{
};

struct s_single_match_faq_message : public c_static_wchar_string<256>
{
};

/* ---------- prototypes */

bool load_faq_from_disk(s_single_match_faq_message *return_buffer);
bool message_of_the_day_ready(void);
bool load_motd_from_disk(s_single_message_of_the_day *return_buffer);
void message_of_the_day_clear_ready_flag(void);
bool message_of_the_day_begin_download(e_controller_index controller_index);
void message_of_the_day_set_simulation_type(e_network_storage_item_simulation_type simulation_type);

/* ---------- globals */

extern bool disable_message_of_the_day_download;

#endif // __ONLINE_MESSAGE_OF_THE_DAY_H__
