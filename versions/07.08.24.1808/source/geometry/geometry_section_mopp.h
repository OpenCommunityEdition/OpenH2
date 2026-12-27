#ifndef __GEOMETRY_SECTION_MOPP_H__
#define __GEOMETRY_SECTION_MOPP_H__
#pragma once

/* ---------- headers */

#include "physics/havok_shape_collection.h"

#include <hkbase/hkBase.h>
#include <hkcollide2/hkCollide2.h>

/* ---------- constants */

enum e_geometry_section_shape_type
{
	_geometry_section_shape_type_subpart = 0,
	_geometry_section_shape_type_part,
	k_number_of_geometry_section_shape_types
};

/* ---------- structures */

struct geometry_section;
struct geometry_section_info;

/* ---------- classes */

/* The mopp code that finds the visible parts or subparts of a section is built from these shapes. */
class c_geometry_section_shape :
	public hkShapeCollection
{
public:
	c_geometry_section_shape(geometry_section *section, geometry_section_info const *section_info, e_geometry_section_shape_type type);

	virtual ~c_geometry_section_shape()
	{
	}

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;

	virtual hkShapeKey getFirstKey() const
	{
		return getNumChildShapes() > 0 ? 0 : HK_INVALID_SHAPE_KEY;
	}

	virtual hkShapeKey getNextKey(hkShapeKey old_key) const
	{
		return old_key != HK_INVALID_SHAPE_KEY && old_key < (hkShapeKey)(getNumChildShapes() - 1) ? old_key + 1 : HK_INVALID_SHAPE_KEY;
	}

	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	virtual bool is_valid_key(hkShapeKey key) const
	{
		return _tmpl_IN_RANGE<long>(key, 0, getNumChildShapes() - 1);
	}

	geometry_section *m_section;
	geometry_section_info const *m_section_info;
	e_geometry_section_shape_type m_type;
};

/* the triangles of a subpart */
class c_geometry_section_subpart_shape :
	public c_geometry_section_shape
{
public:
	c_geometry_section_subpart_shape(geometry_section *section, geometry_section_info const *section_info, long index);

	virtual ~c_geometry_section_subpart_shape()
	{
	}

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;

	virtual hkShapeKey getFirstKey() const
	{
		return getNumChildShapes() > 0 ? 0 : HK_INVALID_SHAPE_KEY;
	}

	virtual hkShapeKey getNextKey(hkShapeKey old_key) const
	{
		return old_key != HK_INVALID_SHAPE_KEY && old_key < (hkShapeKey)(getNumChildShapes() - 1) ? old_key + 1 : HK_INVALID_SHAPE_KEY;
	}

	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	virtual bool is_valid_key(hkShapeKey key) const
	{
		return _tmpl_IN_RANGE<long>(key, 0, getNumChildShapes() - 1);
	}

protected:
	long m_index;
};

/* the triangles of a part */
class c_geometry_section_part_shape :
	public c_geometry_section_shape
{
public:
	c_geometry_section_part_shape(geometry_section *section, geometry_section_info const *section_info, long index);

	virtual ~c_geometry_section_part_shape()
	{
	}

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;

	virtual hkShapeKey getFirstKey() const
	{
		return getNumChildShapes() > 0 ? 0 : HK_INVALID_SHAPE_KEY;
	}

	virtual hkShapeKey getNextKey(hkShapeKey old_key) const
	{
		return old_key != HK_INVALID_SHAPE_KEY && old_key < (hkShapeKey)(getNumChildShapes() - 1) ? old_key + 1 : HK_INVALID_SHAPE_KEY;
	}

	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	virtual bool is_valid_key(hkShapeKey key) const
	{
		return _tmpl_IN_RANGE<long>(key, 0, getNumChildShapes() - 1);
	}

protected:
	long m_index;
};

/* the subparts of a part */
class c_geometry_section_part_subpart_shape :
	public c_geometry_section_shape
{
public:
	c_geometry_section_part_subpart_shape(geometry_section *section, geometry_section_info const *section_info, long index);

	virtual ~c_geometry_section_part_subpart_shape()
	{
	}

	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual int getNumChildShapes() const;

	virtual hkShapeKey getFirstKey() const
	{
		return getNumChildShapes() > 0 ? 0 : HK_INVALID_SHAPE_KEY;
	}

	virtual hkShapeKey getNextKey(hkShapeKey old_key) const
	{
		return old_key != HK_INVALID_SHAPE_KEY && old_key < (hkShapeKey)(getNumChildShapes() - 1) ? old_key + 1 : HK_INVALID_SHAPE_KEY;
	}

	virtual hkShape const *getChildShape(hkShapeKey key, AllocBuffer &buffer) const;

	virtual bool is_valid_key(hkShapeKey key) const
	{
		return _tmpl_IN_RANGE<long>(key, 0, getNumChildShapes() - 1);
	}

protected:
	long m_index;
};

#endif // __GEOMETRY_SECTION_MOPP_H__
