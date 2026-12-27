/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/online/title_specific_matchmaking.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\networking\\online\\title_specific_matchmaking.cpp"

enum
{
	k_maximum_small_squad_size = 7,
	k_large_squad_size = 8
};

enum
{
	_attribute_hopper = 1,
	_attribute_average_skill_level = 2,
	_attribute_players_needed = 3,
	_attribute_minimum_skill_level = 5,
	_attribute_maximum_skill_level = 6,
	_attribute_elapsed_time = 7,
	_attribute_can_join_mask = 8,
	/* 9 to 15 tell for each small squad size whether such a squad can join */
	_attribute_can_join_large_squad = 16
};

/* ---------- globals */

_XONLINE_ATTRIBUTE_SPEC const g_query_result_attributes[k_number_of_query_result_attributes] =
{
	{ X_ATTRIBUTE_DATATYPE_INTEGER, sizeof(__int64) },
	{ X_ATTRIBUTE_DATATYPE_INTEGER, sizeof(__int64) },
	{ X_ATTRIBUTE_DATATYPE_INTEGER, sizeof(__int64) },
	{ X_ATTRIBUTE_DATATYPE_INTEGER, sizeof(__int64) },
	{ X_ATTRIBUTE_DATATYPE_INTEGER, sizeof(__int64) },
	{ X_ATTRIBUTE_DATATYPE_INTEGER, sizeof(__int64) },
	{ X_ATTRIBUTE_DATATYPE_INTEGER, sizeof(__int64) },
};

/* ---------- public code */

void matchmaking_query_build_title_attributes(
	s_query_results const *query_results,
	s_title_advertisement_attributes *title_attributes)
{
	csmemset(title_attributes, 0, sizeof(*title_attributes));
	title_attributes->hopper = (long)query_results->hopper;
	title_attributes->average_skill_level = (long)query_results->average_skill_level;
	title_attributes->players_needed = (long)query_results->players_needed;
	title_attributes->minimum_skill_level = (long)query_results->minimum_skill_level;
	title_attributes->maximum_skill_level = (long)query_results->maximum_skill_level;
	title_attributes->elapsed_time = (long)query_results->elapsed_time;
	title_attributes->can_join_mask = (dword)query_results->can_join_mask;
}

long matchmaking_query_build_xonline_parameters(
	s_query_parameters const *query_parameters,
	long maximum_parameter_count,
	_XONLINE_ATTRIBUTE *params)
{
	long parameter_index = 0;

	match_assert(THIS_FILE, 73, params!=NULL);

	params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_INTEGER;
	params[parameter_index].fChanged = false;
	params[parameter_index].info.integer.qwValue = query_parameters->hopper;
	parameter_index++;

	params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_INTEGER;
	params[parameter_index].fChanged = false;
	params[parameter_index].info.integer.qwValue = query_parameters->average_skill_level;
	parameter_index++;

	if (query_parameters->minimum_skill_valid)
	{
		params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_INTEGER;
		params[parameter_index].info.integer.qwValue = query_parameters->minimum_skill_level;
	}
	else
	{
		params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_NULL;
		params[parameter_index].info.integer.qwValue = 0;
	}
	params[parameter_index].fChanged = false;
	parameter_index++;

	if (query_parameters->maximum_skill_valid)
	{
		params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_INTEGER;
		params[parameter_index].info.integer.qwValue = query_parameters->maximum_skill_level;
	}
	else
	{
		params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_NULL;
		params[parameter_index].info.integer.qwValue = 0;
	}
	params[parameter_index].fChanged = false;
	parameter_index++;

	for (long squad_size = 1; squad_size < k_large_squad_size; squad_size++)
	{
		if (query_parameters->squad_size_valid && query_parameters->squad_size == squad_size)
		{
			params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_INTEGER;
			params[parameter_index].info.integer.qwValue = 1;
		}
		else
		{
			params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_NULL;
			params[parameter_index].info.integer.qwValue = 0;
		}
		params[parameter_index].fChanged = false;
		parameter_index++;
	}

	if (query_parameters->squad_size_valid && query_parameters->squad_size >= k_large_squad_size)
	{
		params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_INTEGER;
		params[parameter_index].info.integer.qwValue = 1;
	}
	else
	{
		params[parameter_index].dwAttributeID = X_ATTRIBUTE_DATATYPE_NULL;
		params[parameter_index].info.integer.qwValue = 0;
	}
	params[parameter_index].fChanged = false;
	parameter_index++;

	match_assert(THIS_FILE, 153, parameter_index<=maximum_parameter_count);

	return parameter_index;
}

long matchmaking_session_build_title_xonline_attributes(
	s_title_advertisement_attributes const *title_attributes,
	long maximum_attribute_count,
	_XONLINE_ATTRIBUTE *attributes)
{
	long attribute_index = 0;

	match_assert(THIS_FILE, 165, title_attributes!=NULL);
	match_assert(THIS_FILE, 166, attributes!=NULL);

	csmemset(attributes, 0, maximum_attribute_count * sizeof(*attributes));

	attributes[attribute_index].dwAttributeID = _attribute_hopper;
	attributes[attribute_index].fChanged = true;
	attributes[attribute_index].info.integer.qwValue = title_attributes->hopper;
	attribute_index++;

	attributes[attribute_index].dwAttributeID = _attribute_average_skill_level;
	attributes[attribute_index].fChanged = true;
	attributes[attribute_index].info.integer.qwValue = title_attributes->average_skill_level;
	attribute_index++;

	attributes[attribute_index].dwAttributeID = _attribute_players_needed;
	attributes[attribute_index].fChanged = true;
	attributes[attribute_index].info.integer.qwValue = title_attributes->players_needed;
	attribute_index++;

	attributes[attribute_index].dwAttributeID = _attribute_minimum_skill_level;
	attributes[attribute_index].fChanged = true;
	attributes[attribute_index].info.integer.qwValue = title_attributes->minimum_skill_level;
	attribute_index++;

	attributes[attribute_index].dwAttributeID = _attribute_maximum_skill_level;
	attributes[attribute_index].fChanged = true;
	attributes[attribute_index].info.integer.qwValue = title_attributes->maximum_skill_level;
	attribute_index++;

	attributes[attribute_index].dwAttributeID = _attribute_elapsed_time;
	attributes[attribute_index].fChanged = true;
	attributes[attribute_index].info.integer.qwValue = title_attributes->elapsed_time;
	attribute_index++;

	attributes[attribute_index].dwAttributeID = _attribute_can_join_mask;
	attributes[attribute_index].fChanged = true;
	attributes[attribute_index].info.integer.qwValue = title_attributes->can_join_mask;
	attribute_index++;

	for (long squad_size = 1; squad_size < k_large_squad_size; squad_size++)
	{
		attributes[attribute_index].dwAttributeID = _attribute_can_join_mask + squad_size;
		attributes[attribute_index].fChanged = true;
		attributes[attribute_index].info.integer.qwValue = TEST_BIT(title_attributes->can_join_mask, squad_size - 1) ? 1 : 0;
		attribute_index++;
	}

	attributes[attribute_index].dwAttributeID = _attribute_can_join_large_squad;
	attributes[attribute_index].fChanged = true;
	attributes[attribute_index].info.integer.qwValue = ((title_attributes->can_join_mask & ~MASK(k_maximum_small_squad_size)) != 0) ? 1 : 0;
	attribute_index++;

	match_assert(THIS_FILE, 228, attribute_index<=maximum_attribute_count);

	return attribute_index;
}
