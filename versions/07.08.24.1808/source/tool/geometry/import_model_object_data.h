#ifndef __IMPORT_MODEL_OBJECT_DATA_H__
#define __IMPORT_MODEL_OBJECT_DATA_H__
#pragma once

/* ---------- prototypes */

struct s_model_object_data;

/* reads the bounding sphere that the render geometry of a model asks for */
bool import_model_object_data(unsigned long flags, wchar_t const *model_path, s_model_object_data *object_data);

/* the name is not known: saves what is imported from the directory for the collision geometry of a model */
void verify_collision_directory(wchar_t **arguments);

#endif // __IMPORT_MODEL_OBJECT_DATA_H__
