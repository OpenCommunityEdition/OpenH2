#ifndef __RESOURCE_DATABASE_H__
#define __RESOURCE_DATABASE_H__
#pragma once

/* ---------- constants */

#define RESOURCE_DATABASE_H "e:\\h2v\\main\\source\\memory\\resource_database.h"

/* ---------- forward declarations */

class c_allocation_base;
struct s_resource_database;

/* ---------- prototypes */

s_resource_database *resource_database_new(char const *name, long user_data_size, long maximum_count, char const *file, long line, c_allocation_base *allocation);
bool resource_database_save(s_resource_database *database, char const *path);
bool resource_database_load(s_resource_database *database, char const *path);
bool resource_database_find(s_resource_database *database, void const *data, long data_size, void *out_user_data);
bool resource_database_add(s_resource_database *database, void const *data, long data_size, void const *in_user_data, void *out_user_data);
void resource_database_reset(s_resource_database *database);
void resource_database_dispose(s_resource_database *database, char const *file, long line);

/* ---------- templates */

/* a resource database whose user data has a type; the originals show only its assertions and its destructor */
template<typename t_user_data>
class c_resource_database
{
public:
	c_resource_database() :
		m_resource_database(NULL)
	{
	}

	~c_resource_database()
	{
		if (m_resource_database)
		{
			resource_database_dispose(m_resource_database, RESOURCE_DATABASE_H, 101);
		}
	}

	bool create(char const *name, long maximum_count, char const *file, long line, c_allocation_base *allocation)
	{
		match_assert(RESOURCE_DATABASE_H, 115, m_resource_database == NULL);

		m_resource_database = resource_database_new(name, sizeof(t_user_data), maximum_count, file, line, allocation);

		return m_resource_database != NULL;
	}

	void dispose(char const *file, long line)
	{
		match_assert(RESOURCE_DATABASE_H, 126, m_resource_database != NULL);

		resource_database_dispose(m_resource_database, file, line);
		m_resource_database = NULL;
	}

	void reset()
	{
		resource_database_reset(m_resource_database);
	}

	bool find(void const *data, long data_size, t_user_data *out_user_data)
	{
		bool found = resource_database_find(m_resource_database, data, data_size, out_user_data);

		return found;
	}

	bool add(void const *data, long data_size, t_user_data const *in_user_data, t_user_data *out_user_data)
	{
		bool added = resource_database_add(m_resource_database, data, data_size, in_user_data, out_user_data);

		return added;
	}

	bool save(char const *path)
	{
		return resource_database_save(m_resource_database, path);
	}

	bool load(char const *path)
	{
		return resource_database_load(m_resource_database, path);
	}

private:
	s_resource_database *m_resource_database;
};

#endif // __RESOURCE_DATABASE_H__
