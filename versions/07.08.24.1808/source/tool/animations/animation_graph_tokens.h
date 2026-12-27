#ifndef __ANIMATION_GRAPH_TOKENS_H__
#define __ANIMATION_GRAPH_TOKENS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* what a part of the name of an animation stands for, as in "combat:rifle:s_ping:front:gut" */
enum e_animation_token_type
{
	_animation_token_none = NONE,
	_animation_token_any = 0,
	_animation_token_damage,
	_animation_token_vehicle,
	_animation_token_vehicle_part,
	_animation_token_action,
	_animation_token_object,
	_animation_token_transition,
	_animation_token_replacement = 11,
	_animation_token_overlay,
	_animation_token_size,
	_animation_token_speed,
	_animation_token_first_person,
	_animation_token_weapon,
	_animation_token_device
};

enum
{
	k_max_tokens_in_set = 16
};

/* ---------- types */

struct s_animation_token_list
{
	long count;
	char const **tokens;
};

class c_animation_graph_tokens
{
public:
	c_animation_graph_tokens();
	c_animation_graph_tokens(char const *name);

	void clear();
	void set_name(char const *name);
	void set(char const *name);
	void set(string_id name);
	void append(string_id name);
	void append(char const *name);
	void convert_old_names();
	void add_default_tokens();

	~c_animation_graph_tokens()
	{
	}

	unsigned long get_token_count() const
	{
		return m_token_count;
	}

	string_id get_name() const
	{
		return m_name;
	}

	char const *get_name_string() const
	{
		return string_id_get_string_const(m_name);
	}

	string_id get_token(unsigned long index) const
	{
		match_assert("e:\\h2v\\main\\source\\h2tool\\animations\\animation_graph_tokens.h", 149, index < m_token_count && index < k_max_tokens_in_set);

		return m_tokens[index];
	}

	char const *get_token_string(unsigned long index) const
	{
		match_assert("e:\\h2v\\main\\source\\h2tool\\animations\\animation_graph_tokens.h", 155, index < m_token_count && index < k_max_tokens_in_set);

		return string_id_get_string_const(m_tokens[index]);
	}

	long get_transition_variant() const
	{
		return m_transition_variant;
	}

	long get_token_type(unsigned long index) const;
	long find_token_type(long type) const;
	long get_damage_direction(unsigned long index) const;
	long get_damage_region(unsigned long index) const;

	/* the same two for the states of a transition; their names are not known */
	long get_transition_direction(unsigned long index) const;
	long get_transition_region(unsigned long index) const;
	string_id combine_tokens(long start_index, long index_count) const;

private:
	void build_tokens();
	void insert_token(unsigned long insert_at, string_id token);
	void add_default_tokens_at(unsigned long index);

	unsigned long m_token_count;
	string_id m_name;
	string_id m_tokens[k_max_tokens_in_set];

	/* of "2", "2a", "2b" ... in the name of a transition */
	long m_transition_variant;
};

/* ---------- globals */

extern s_animation_token_list animation_damage_type_tokens;

#endif // __ANIMATION_GRAPH_TOKENS_H__
