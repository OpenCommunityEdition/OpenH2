/* ---------- headers */

#include "stdafx.h"
#include "sapien/editor_persist.h"

#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "sapien/editor.h"
#include "sapien/editor_names.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"
#include "toolbox/full_iterator.h"

#include <algorithm>

/* ---------- constants */

#define THIS_FILE "editor_persist.cpp"

#define SAPIEN_CONFIGURATION_FILE "prefs\\sapien.config"

/* ---------- types */

class persist_data_holder
{
public:
	struct data_holder
	{
		dynamic_array_wrapper<byte> data;
		dynamic_array_wrapper<char> id;
	};

	struct comp_str
	{
		comp_str(char const *string) :
			id(string)
		{
		}

		bool operator()(editor_scenario_data *object) const
		{
			return strcmp(object->get_id(), id) == 0;
		}

		char const *id;
	};

	void add_object(editor_scenario_data *object)
	{
		dynamic_array_wrapper<editor_scenario_data *>::iterator iter = std::find_if(persist_objects.begin(), persist_objects.end(), comp_str(object->get_id()));

		match_assert(THIS_FILE, 49, iter==persist_objects.end());

		persist_objects.push_back(object);

		full_iterator<dynamic_array_wrapper<data_holder *> > holder(data_holders.begin(), data_holders.end());

		while (holder)
		{
			if (strcmp(&(*holder)->id[0], object->get_id()) == 0)
			{
				ibit_stream stream(&(*holder)->data[0], (*holder)->data.size());

				object->extract(&stream);
				delete *holder;
				data_holders.erase(holder.current);
				break;
			}

			++holder;
		}
	}

	void remove_object(editor_scenario_data *object)
	{
		dynamic_array_wrapper<editor_scenario_data *>::iterator iter = std::find_if(persist_objects.begin(), persist_objects.end(), comp_str(object->get_id()));

		if (iter != persist_objects.end())
		{
			dynamic_array_delete_element(&persist_objects, iter - persist_objects.begin());
		}
	}

	void archive(obit_stream &stream)
	{
		for (long index = 0; index < persist_objects.size(); index++)
		{
			obit_stream object_stream;

			persist_objects[index]->archive(object_stream);
			stream.write_string(persist_objects[index]->get_id());
			stream.write(&object_stream.pos, sizeof(object_stream.pos));
			stream.write(object_stream.data.begin(), object_stream.pos);
		}

		stream.write_string("");
	}

	void extract(ibit_stream *stream)
	{
		full_iterator<dynamic_array_wrapper<data_holder *> > holder(data_holders.begin(), data_holders.end());

		while (holder)
		{
			delete *holder;
			++holder;
		}

		data_holders.resize(0);

		if (stream)
		{
			stream->read_string(temporary);

			while (strlen(temporary) > 0)
			{
				long size;
				dynamic_array_wrapper<editor_scenario_data *>::iterator iter;

				stream->read(&size, sizeof(size));
				iter = std::find_if(persist_objects.begin(), persist_objects.end(), comp_str(temporary));

				if (iter != persist_objects.end())
				{
					(*iter)->extract(stream);
				}
				else
				{
					data_holder *holder = new data_holder;

					holder->id.resize(strlen(temporary) + 1);
					strcpy(&holder->id[0], temporary);
					holder->data.resize(size);
					stream->read(&holder->data[0], size);
					data_holders.push_back(holder);
				}

				stream->read_string(temporary);
			}
		}
		else
		{
			for (long index = 0; index < persist_objects.size(); index++)
			{
				persist_objects[index]->extract(NULL);
			}
		}
	}

private:
	dynamic_array_wrapper<data_holder *> data_holders; // data without an object yet
	dynamic_array_wrapper<editor_scenario_data *> persist_objects;
};

class master_archiver
{
public:
	struct map_persist_datum : public obit_stream
	{
		char map_name[256];
	};

	void load()
	{
		file_reference file;

		file_reference_create_from_path(&file, SAPIEN_CONFIGURATION_FILE, false);

		if (file_exists(&file))
		{
			unsigned long file_size;
			void *file_data = file_read_into_memory(&file, &file_size);

			if (file_data)
			{
				ibit_stream stream(file_data, file_size);

				stream.read_string(temporary);

				while (strlen(temporary) > 0)
				{
					map_persist_datum *datum = new map_persist_datum;
					long size;

					stream.read(&size, sizeof(size));
					map_data.push_back(datum);
					strncpy(datum->map_name, temporary, sizeof(datum->map_name) - 1);
					datum->data.resize(size);
					datum->pos = size;
					stream.read(&datum->data[0], size);
					stream.read_string(temporary);
				}

				match_free(THIS_FILE, 180, file_data);
			}
		}
	}

	void save()
	{
		file_reference file;
		unsigned long error = 0;

		file_reference_create_from_path(&file, SAPIEN_CONFIGURATION_FILE, false);

		bool success = true;

		if (!file_exists(&file))
		{
			file_create_parent_directories_if_not_present(&file);
			success = file_create(&file);
		}

		if (success && file_open(&file, FLAG(_permission_write_bit), &error))
		{
			for (dynamic_array_wrapper<map_persist_datum *>::iterator iter = map_data.begin(); iter != map_data.end(); ++iter)
			{
				file_write(&file, strlen((*iter)->map_name) + 1, (*iter)->map_name);
				file_write(&file, sizeof((*iter)->pos), &(*iter)->pos);
				file_write(&file, (*iter)->pos, &(*iter)->data[0]);
			}

			file_write(&file, 1, "");
			file_close(&file);
		}
		else
		{
			MessageBox(NULL, "Could not save sapien configuration file... sorry :*(", "Whoops", MB_ICONINFORMATION);
		}
	}

	void load_for_new_map()
	{
		tag_data *data;

		load_persist_data(map_data, holders[_persist_data_type_configuration]);
		data = &global_scenario_get()->editor_scenario_data;

		if (data->size)
		{
			ibit_stream stream(data->address, data->size);

			holders[_persist_data_type_scenario].extract(&stream);
		}
		else
		{
			holders[_persist_data_type_scenario].extract(NULL);
		}

		strncpy(map_name, tag_get_name(global_scenario_index), sizeof(map_name) - 1);
	}

	void dispose_for_new_map()
	{
		save_persist_data(map_data, holders[_persist_data_type_configuration]);
	}

	void save_scenario_data()
	{
		strncpy(map_name, tag_get_name(global_scenario_index), sizeof(map_name) - 1);
		editor_names_preprocess_before_save();

		{
			obit_stream archive;
			tag_data *data = &global_scenario_get()->editor_scenario_data;

			holders[_persist_data_type_scenario].archive(archive);
			tag_data_resize(data, archive.pos);

			match_assert(THIS_FILE, 285, data->size>=archive.pos);

			csmemcpy(data->address, &archive.data[0], archive.pos);
		}
	}

	persist_data_holder holders[NUMBER_OF_EDITOR_PERSIST_TYPES];

private:
	void load_persist_data(dynamic_array_wrapper<map_persist_datum *> &data, persist_data_holder &holder)
	{
		dynamic_array_wrapper<map_persist_datum *>::iterator iter;

		for (iter = data.begin(); iter != data.end(); ++iter)
		{
			if (strcmp((*iter)->map_name, editor_globals.options.map_name) == 0)
			{
				break;
			}
		}

		if (iter != data.end())
		{
			ibit_stream stream(&(*iter)->data[0], (*iter)->pos);

			holder.extract(&stream);
		}
		else
		{
			holder.extract(NULL);
		}
	}

	void save_persist_data(dynamic_array_wrapper<map_persist_datum *> &data, persist_data_holder &holder)
	{
		dynamic_array_wrapper<map_persist_datum *>::iterator iter;

		for (iter = data.begin(); iter != data.end(); ++iter)
		{
			if (strcmp((*iter)->map_name, map_name) == 0)
			{
				break;
			}
		}

		if (iter == data.end())
		{
			data.push_back(new map_persist_datum);
			iter = data.end() - 1;
			strncpy((*iter)->map_name, old_map_name, sizeof((*iter)->map_name) - 1);
		}

		(*iter)->pos = 0;
		holder.archive(**iter);
	}

	char map_name[256];
	dynamic_array_wrapper<map_persist_datum *> map_data;
	dynamic_array_wrapper<map_persist_datum *> unknown_154;
};

/* ---------- globals */

static master_archiver persist_archiver;

/* ---------- code */

void ibit_stream::read(void *buffer, int buffer_size)
{
	match_assert(THIS_FILE, 404, pos+buffer_size<=size);

	csmemcpy(buffer, data + pos, buffer_size);
	pos += buffer_size;
}

void obit_stream::write(void const *buffer, int buffer_size)
{
	while (pos + buffer_size > data.size())
	{
		data.resize(data.size() * 2 + 1);
	}

	csmemcpy(&data[pos], buffer, buffer_size);
	pos += buffer_size;
}

void editor_register_scenario_data(editor_scenario_data *object, persist_data_type type)
{
	match_assert(THIS_FILE, 422, type>=0&&type<NUMBER_OF_EDITOR_PERSIST_TYPES);

	persist_archiver.holders[type].add_object(object);
}

void editor_deregister_scenario_data(editor_scenario_data *object, persist_data_type type)
{
	match_assert(THIS_FILE, 431, type>=0&&type<NUMBER_OF_EDITOR_PERSIST_TYPES);

	persist_archiver.holders[type].remove_object(object);
}

void editor_initialize_persist_data()
{
	persist_archiver.load();
}

void editor_dispose_persist_data()
{
	persist_archiver.save();
}

void editor_save_persist_data()
{
	persist_archiver.save_scenario_data();
}

void editor_initialize_persist_data_for_new_map()
{
	persist_archiver.load_for_new_map();
}

void editor_dispose_persist_data_for_new_map()
{
	persist_archiver.dispose_for_new_map();
}
