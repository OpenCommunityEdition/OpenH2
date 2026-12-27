#ifndef __ONLINE_MESSAGE_OF_THE_DAY_FILE_H__
#define __ONLINE_MESSAGE_OF_THE_DAY_FILE_H__
#pragma once

/* ---------- headers */

#include "networking/online/online_message_of_the_day.h"

/* ---------- constants */

enum
{
	k_maximum_match_faq_messages = 32,
	k_motd_download_buffer_max_size = 0x8000
};

/* ---------- types */

struct s_match_faq_messages
{
	long count;
	s_single_match_faq_message messages[k_maximum_match_faq_messages];
};

struct s_message_of_the_day
{
	s_single_message_of_the_day motd[k_language_count];
	s_match_faq_messages faq[k_language_count];
};

/* ---------- prototypes */

#ifdef DEBUG
void build_default_message_of_the_day(s_message_of_the_day *message_of_the_day);
#endif // DEBUG

#endif // __ONLINE_MESSAGE_OF_THE_DAY_FILE_H__
