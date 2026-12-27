#ifndef __CAMPAIGN_H__
#define __CAMPAIGN_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum e_campaign_difficulty_level
{
	_campaign_difficulty_level_easy = 0,
	_campaign_difficulty_level_normal,
	_campaign_difficulty_level_hard,
	_campaign_difficulty_level_impossible,
	k_campaign_difficulty_levels_count
};

/* ---------- public code */

inline e_campaign_difficulty_level &operator++(e_campaign_difficulty_level &difficulty)
{
	difficulty = (e_campaign_difficulty_level)(difficulty + 1);

	return difficulty;
}

#endif // __CAMPAIGN_H__
