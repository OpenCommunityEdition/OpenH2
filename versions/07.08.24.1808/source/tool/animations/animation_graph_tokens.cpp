/* ---------- headers */

#include "cseries/cseries.h"
#include "tool/animations/animation_graph_tokens.h"

#include "animations/animation_constants.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE ".\\animations\\animation_graph_tokens.cpp"

enum e_token_match
{
	_token_match_prefix = 0,
	_token_match_suffix,
	_token_match_substring,
	_token_match_exact
};

/* ---------- prototypes */

static bool parse_transition_token(char const *token, long *variant);
bool animation_token_matches(char const *label, char const *token, long match_type);
long animation_token_list_find(char const *token, s_animation_token_list const *list, long match_type);
long animation_damage_direction_from_string_id(string_id direction);
long animation_damage_region_from_string_id(string_id region);
static long animation_transition_direction_from_string_id(string_id direction);
static long animation_transition_region_from_string_id(string_id region);

/* ---------- globals */

static char const *overlay_token_strings[] =
{
	"aim_",
	"weapon_up",
	"weapon_down",
	"look",
	"steering"
};

static s_animation_token_list overlay_tokens = { NUMBEROF(overlay_token_strings), overlay_token_strings };

static char const *replacement_token_strings[] =
{
	"lift_",
	"vault_",
	"throw_",
	"push_"
};

static s_animation_token_list replacement_tokens = { NUMBEROF(replacement_token_strings), replacement_token_strings };

static char const *action_token_strings[] =
{
	"move_",
	"jump_",
	"dive_",
	"evade_"
};

static s_animation_token_list action_tokens = { NUMBEROF(action_token_strings), action_token_strings };

static char const *speed_token_strings[] =
{
	"walk",
	"run",
	"sprint"
};

static s_animation_token_list speed_tokens = { NUMBEROF(speed_token_strings), speed_token_strings };

static char const *size_token_strings[] =
{
	"small",
	"medium",
	"large"
};

static s_animation_token_list size_tokens = { NUMBEROF(size_token_strings), size_token_strings };

/* ---------- code */

c_animation_graph_tokens::c_animation_graph_tokens()
{
	m_token_count = 0;
	m_transition_variant = NONE;
	clear();
}

c_animation_graph_tokens::c_animation_graph_tokens(char const *name)
{
	m_token_count = 0;
	m_transition_variant = NONE;
	set(name);
}

void c_animation_graph_tokens::clear()
{
	m_token_count = 0;
	m_transition_variant = NONE;
	m_name = _string_id_invalid;
}

void c_animation_graph_tokens::set_name(char const *name)
{
	char local_string[128];
	char *start;
	char *character;
	char *device;

	m_transition_variant = NONE;
	strncpy_s(local_string, sizeof(local_string), name, sizeof(local_string));

	start = local_string;
	while (*start == ' ')
	{
		start++;
	}

	character = &local_string[strlen(local_string) - 1];
	while (character >= local_string && *character == ' ')
	{
		character--;
	}
	character[1] = '\0';

	for (character = start; *character; character++)
	{
		if (*character == ' ')
		{
			*character = ':';
		}
	}

	device = strstr(local_string, "device_");
	if (device == local_string)
	{
		device[6] = ':';
	}

	m_name = string_id_new(start);
}

void c_animation_graph_tokens::build_tokens()
{
	m_token_count = 0;
	m_transition_variant = NONE;

	if (m_name != _string_id_invalid)
	{
		char local_string[128];
		char *string;
		bool done;

		string_id_get_string(m_name, local_string);
		string = local_string;
		done = false;

		for (long i = 0; i < k_max_tokens_in_set && !done; i++)
		{
			char *context = NULL;
			char *token = strtok_s(string, ":", &context);

			string = NULL;
			if (token == NULL || strncmp(token, "var", strlen("var")) == 0)
			{
				done = true;
			}
			else if (m_token_count < k_max_tokens_in_set)
			{
				m_token_count++;
				m_tokens[i] = string_id_new(token);
				parse_transition_token(token, &m_transition_variant);
			}
		}
	}
}

static bool parse_transition_token(char const *token, long *variant)
{
	bool result;

	result = (strlen(token) == 1 || strlen(token) == 2) && token[0] == '2';
	if (result)
	{
		*variant = 0;
		if (result && strlen(token) == 2)
		{
			switch (token[1])
			{
				case 'a':
					*variant = 1;
					break;
				case 'b':
					*variant = 2;
					break;
				case 'c':
					*variant = 3;
					break;
				case 'd':
					*variant = 4;
					break;
				default:
					*variant = 0;
					break;
			}
		}
	}

	return result;
}

void c_animation_graph_tokens::set(char const *name)
{
	set_name(name);
	build_tokens();
}

void c_animation_graph_tokens::set(string_id name)
{
	set_name(string_id_get_string_const(name));
	build_tokens();
}

void c_animation_graph_tokens::append(string_id name)
{
	append(string_id_get_string_const(name));
}

void c_animation_graph_tokens::append(char const *name)
{
	if (m_token_count > 0)
	{
		char new_string[127];

		csnzprintf(new_string, sizeof(new_string), "%s%s%s", get_name_string(), ":", name);
		set_name(new_string);
		build_tokens();
	}
	else
	{
		set_name(name);
		build_tokens();
	}
}

bool animation_token_matches(char const *label, char const *token, long match_type)
{
	switch (match_type)
	{
		case _token_match_prefix:
			if (strncmp(label, token, strlen(token)) == 0)
			{
				return true;
			}
			break;

		case _token_match_suffix:
		{
			char rev_label[128];
			char rev_token[128];

			csstrnzcpy(rev_label, label, sizeof(rev_label));
			_strrev(rev_label);
			csstrnzcpy(rev_token, token, sizeof(rev_token));
			_strrev(rev_token);
			if (strncmp(rev_label, rev_token, strlen(rev_token)) == 0)
			{
				return true;
			}
			break;
		}

		case _token_match_substring:
			if (strstr(label, token))
			{
				return true;
			}
			break;

		case _token_match_exact:
			if (strcmp(label, token) == 0)
			{
				return true;
			}
			break;
	}

	return false;
}

long animation_token_list_find(char const *token, s_animation_token_list const *list, long match_type)
{
	for (long i = 0; i < list->count; i++)
	{
		if (animation_token_matches(token, list->tokens[i], match_type))
		{
			return i;
		}
	}

	return NONE;
}

long c_animation_graph_tokens::get_token_type(unsigned long index) const
{
	string_id token = get_token(index);
	char const *token_string = get_token_string(index);
	long transition_type;
	bool is_transition = parse_transition_token(token_string, &transition_type);

	if (is_transition)
	{
		return _animation_token_transition;
	}
	else if (token == _string_id_any)
	{
		return _animation_token_any;
	}
	else if (token == _string_id_first_person)
	{
		return _animation_token_first_person;
	}
	else if (token == _string_id_weapon)
	{
		return _animation_token_weapon;
	}
	else if (token == _string_id_vehicle)
	{
		return _animation_token_vehicle;
	}
	else if (token == _string_id_suspension || token == _string_id_tread)
	{
		return _animation_token_vehicle_part;
	}
	else if (token == _string_id_device)
	{
		return _animation_token_device;
	}
	else if (token == _string_id_object)
	{
		return _animation_token_object;
	}
	else if (animation_token_list_find(token_string, &action_tokens, _token_match_prefix) != NONE)
	{
		return _animation_token_action;
	}
	else if (animation_token_list_find(token_string, &animation_damage_type_tokens, _token_match_exact) != NONE)
	{
		return _animation_token_damage;
	}
	else if (animation_token_list_find(token_string, &replacement_tokens, _token_match_prefix) != NONE && token != _string_id_throw_grenade && token != _string_id_throw_overheated)
	{
		return _animation_token_replacement;
	}
	else if (animation_token_list_find(token_string, &overlay_tokens, _token_match_prefix) != NONE)
	{
		return _animation_token_overlay;
	}
	else if (animation_token_list_find(token_string, &size_tokens, _token_match_exact) != NONE)
	{
		return _animation_token_size;
	}
	else if (animation_token_list_find(token_string, &speed_tokens, _token_match_exact) != NONE)
	{
		return _animation_token_speed;
	}

	return _animation_token_none;
}

long c_animation_graph_tokens::find_token_type(long type) const
{
	long result = NONE;

	for (unsigned long i = 0; i < m_token_count; i++)
	{
		if (get_token_type(i) == type)
		{
			result = i;
		}
	}

	return result;
}

void c_animation_graph_tokens::insert_token(unsigned long insert_at, string_id token)
{
	match_assert(THIS_FILE, 386, insert_at<m_token_count);

	if (m_token_count < k_max_tokens_in_set)
	{
		for (long i = k_max_tokens_in_set - 2; i >= (long)insert_at; i--)
		{
			m_tokens[i + 1] = m_tokens[i];
		}

		m_tokens[insert_at] = token;
		m_token_count++;
	}
}

void c_animation_graph_tokens::add_default_tokens()
{
	add_default_tokens_at(0);
}

void c_animation_graph_tokens::add_default_tokens_at(unsigned long index)
{
	long count = m_token_count - index;
	long transition_index = find_token_type(_animation_token_transition);
	long type;

	if (transition_index != NONE)
	{
		count = transition_index - index;
	}
	if (animation_transition_region_from_string_id(m_tokens[index + count - 1]) != NONE)
	{
		count--;
	}
	if (animation_transition_direction_from_string_id(m_tokens[index + count - 1]) != NONE)
	{
		count--;
	}

	type = get_token_type(index);
	if (type == _animation_token_damage)
	{
		insert_token(index, _string_id_any);
		insert_token(index, _string_id_any);
		insert_token(index, _string_id_any);
	}
	else if (type == _animation_token_first_person)
	{
		if (get_token_count() > index + 1 && get_token(index + 1) == _string_id_dual)
		{
			m_tokens[index] = _string_id_any;
			insert_token(index + 2, _string_id_any);
		}
		else
		{
			m_tokens[index] = _string_id_any;
			insert_token(index, _string_id_any);
			insert_token(index, _string_id_any);
		}
	}
	else if (type == _animation_token_vehicle || type == _animation_token_weapon || type == _animation_token_device)
	{
		m_tokens[index] = _string_id_any;
		insert_token(index, _string_id_any);
		insert_token(index, _string_id_any);
	}
	else if (count > 1 && (type == _animation_token_none || type == _animation_token_any))
	{
		type = get_token_type(index + 1);

		if (count == 2)
		{
			insert_token(index + 1, _string_id_any);
			insert_token(index + 1, _string_id_any);
		}
		else if (count == 3)
		{
			insert_token(index + 2, _string_id_any);
		}
	}
}

long c_animation_graph_tokens::get_damage_direction(unsigned long index) const
{
	if (index < m_token_count)
	{
		match_assert(THIS_FILE, 491, index < k_max_tokens_in_set);

		return animation_damage_direction_from_string_id(m_tokens[index]);
	}

	return NONE;
}

long c_animation_graph_tokens::get_damage_region(unsigned long index) const
{
	if (index < m_token_count)
	{
		match_assert(THIS_FILE, 501, index < k_max_tokens_in_set);

		return animation_damage_region_from_string_id(m_tokens[index]);
	}

	return NONE;
}

long c_animation_graph_tokens::get_transition_direction(unsigned long index) const
{
	if (index < m_token_count)
	{
		match_assert(THIS_FILE, 511, index < k_max_tokens_in_set);

		return animation_transition_direction_from_string_id(m_tokens[index]);
	}

	return NONE;
}

long c_animation_graph_tokens::get_transition_region(unsigned long index) const
{
	if (index < m_token_count)
	{
		match_assert(THIS_FILE, 521, index < k_max_tokens_in_set);

		return animation_transition_region_from_string_id(m_tokens[index]);
	}

	return NONE;
}

long animation_damage_direction_from_string_id(string_id direction)
{
	if (direction == _string_id_front)
	{
		return _animation_damage_direction_front;
	}
	if (direction == _string_id_left)
	{
		return _animation_damage_direction_left;
	}
	if (direction == _string_id_right)
	{
		return _animation_damage_direction_right;
	}
	if (direction == _string_id_back)
	{
		return _animation_damage_direction_back;
	}

	return NONE;
}

long animation_damage_region_from_string_id(string_id region)
{
	if (region == _string_id_gut)
	{
		return 0;
	}
	if (region == _string_id_chest)
	{
		return 1;
	}
	if (region == _string_id_head)
	{
		return 2;
	}
	if (region == _string_id_l_arm)
	{
		return 3;
	}
	if (region == _string_id_l_hand)
	{
		return 4;
	}
	if (region == _string_id_l_leg)
	{
		return 5;
	}
	if (region == _string_id_l_foot)
	{
		return 6;
	}
	if (region == _string_id_r_arm)
	{
		return 7;
	}
	if (region == _string_id_r_hand)
	{
		return 8;
	}
	if (region == _string_id_r_leg)
	{
		return 9;
	}

	if (region == _string_id_r_foot)
	{
		return 10;
	}

	return NONE;
}

static long animation_transition_direction_from_string_id(string_id direction)
{
	long result = animation_damage_direction_from_string_id(direction);

	return result;
}

static long animation_transition_region_from_string_id(string_id region)
{
	return animation_damage_region_from_string_id(region);
}

string_id c_animation_graph_tokens::combine_tokens(long start_index, long index_count) const
{
	char source_name[128];

	match_assert(THIS_FILE, 569, start_index+index_count <= m_token_count);

	csmemset(source_name, 0, sizeof(source_name));

	for (long i = 0; i < index_count; i++)
	{
		char const *token;

		if (i > 0)
		{
			strncat_s(source_name, sizeof(source_name), ":", sizeof(source_name) - strlen(source_name));
		}
		token = get_token_string(start_index + i);
		strncat_s(source_name, sizeof(source_name), token, sizeof(source_name) - strlen(source_name));
	}

	return string_id_new(source_name);
}

void c_animation_graph_tokens::convert_old_names()
{
	static string_id stand = string_id_new("stand");
	static string_id alert = string_id_new("alert");
	static string_id aim_still = string_id_new("aim_still");
	static string_id aim_moving = string_id_new("aim_moving");

	for (unsigned long token_index = 0; token_index < m_token_count; token_index++)
	{
		if (m_tokens[token_index] == stand)
		{
			m_tokens[token_index] = _string_id_combat;
		}
		else if (m_tokens[token_index] == alert)
		{
			m_tokens[token_index] = _string_id_patrol;
		}
		else if (m_tokens[token_index] == aim_still)
		{
			m_tokens[token_index] = _string_id_aim_still_up;
		}
		else if (m_tokens[token_index] == aim_moving)
		{
			m_tokens[token_index] = _string_id_aim_move_up;
		}
	}

	{
		char local_string[128];
		char new_string[128];
		char new_token[128];

		string_id_get_string(m_name, local_string);
		csmemset(new_string, 0, sizeof(new_string));
		csmemset(new_token, 0, sizeof(new_token));

		char *string = local_string;
		bool done = false;
		bool first = true;
		char default_delimiter[] = "_";
		char const *separators = default_delimiter;

		if (strstr(string, ":"))
		{
			separators = ":";
		}

		for (long i = 0; i < k_max_tokens_in_set && !done; i++)
		{
			char *context = NULL;
			char *next_token = strtok_s(string, separators, &context);

			string = NULL;
			if (next_token == NULL)
			{
				done = true;
			}
			else
			{
				csnzprintf(new_token, sizeof(new_token), "%s", next_token);

				if (strncmp(new_token, "stand", strlen("stand")) == 0)
				{
					csnzprintf(new_token, sizeof(new_token), "combat");
				}
				else if (strncmp(new_token, "alert", strlen("alert")) == 0)
				{
					csnzprintf(new_token, sizeof(new_token), "patrol");
				}
				else if (strncmp(new_token, "aim_still", strlen("aim_still")) == 0 && strncmp(new_token, "aim_still_up", strlen("aim_still_up")) && strncmp(new_token, "aim_still_down", strlen("aim_still_down")))
				{
					csnzprintf(new_token, sizeof(new_token), "aim_still_up");
				}
				else if (strncmp(new_token, "aim_move", strlen("aim_move")) == 0 && strncmp(new_token, "aim_move_up", strlen("aim_move_up")) && strncmp(new_token, "aim_move_down", strlen("aim_move_down")))
				{
					csnzprintf(new_token, sizeof(new_token), "aim_move_up");
				}

				if (first)
				{
					csnzappendf(new_string, sizeof(new_string), "%s", new_token);
				}
				else
				{
					csnzappendf(new_string, sizeof(new_string), "%s%s", separators, new_token);
				}
				first = false;
			}
		}

		m_name = string_id_new(new_string);
	}
}
