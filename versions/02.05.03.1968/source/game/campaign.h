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
	k_campaign_difficulty_levels_count,
	NUMBER_OF_CAMPAIGN_DIFFICULTY_LEVELS = k_campaign_difficulty_levels_count
};

#endif // __CAMPAIGN_H__
