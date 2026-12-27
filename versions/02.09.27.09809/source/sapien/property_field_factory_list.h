#ifndef __PROPERTY_FIELD_FACTORY_LIST_H__
#define __PROPERTY_FIELD_FACTORY_LIST_H__
#pragma once

/* ---------- types */

class field_info_dialog_factory;
class field_information;

/* ---------- prototypes */

field_info_dialog_factory *get_field_class_factory(field_information const *field);

#endif // __PROPERTY_FIELD_FACTORY_LIST_H__
