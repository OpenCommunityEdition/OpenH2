/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/havok_math.h"
#include "physics/havok_sdk_shapes.h"
#include "physics/havok_utilities.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\physics\\havok_utilities.cpp"

/* ---------- macros */

/* The codes in a tag begin at multiples of 16 bytes. */
#define MOPP_CODE_ALIGN_SIZE(size) (((size) + 15) & ~15)

/* ---------- code */

void real_point3d_from_hkVector4(real_point3d *p, hkVector4 const *v)
{
	set_real_point3d(p, (*v)(0), (*v)(1), (*v)(2));
}

void real_vector3d_from_hkVector4(real_vector3d *v, hkVector4 const *w)
{
	set_real_vector3d(v, (*w)(0), (*w)(1), (*w)(2));
}

void real_rectangle3d_from_hkVector4_half_extents(real_rectangle3d *b, hkVector4 const *v)
{
	real x = (*v)(0);
	real y = (*v)(1);
	real z = (*v)(2);

	set_real_rectangle3d(b, -x, x, -y, y, -z, z);
}

void real_rectangle3d_from_hkAabb(real_rectangle3d *bounds, hkAabb const *aabb)
{
	bounds->x0 = aabb->m_min(0);
	bounds->x1 = aabb->m_max(0);
	bounds->y0 = aabb->m_min(1);
	bounds->y1 = aabb->m_max(1);
	bounds->z0 = aabb->m_min(2);
	bounds->z1 = aabb->m_max(2);
}

void matrix4x3_from_hkTransform(real_matrix4x3 *matrix, hkTransform const *transform)
{
	matrix->scale = 1.0f;
	real_vector3d_from_hkVector4(&matrix->forward, &transform->getRotation().getColumn(0));
	real_vector3d_from_hkVector4(&matrix->left, &transform->getRotation().getColumn(1));
	real_vector3d_from_hkVector4(&matrix->up, &transform->getRotation().getColumn(2));
	real_point3d_from_hkVector4(&matrix->position, &transform->getTranslation());
}

void hkVector4_from_real_point3d(hkVector4 *v, real_point3d const *p)
{
	v->set(p->x, p->y, p->z);
}

void hkVector4_from_real_vector3d(hkVector4 *v, real_vector3d const *w)
{
	v->set(w->i, w->j, w->k);
}

void hkVector4_from_real_rectangle3d_center(hkVector4 *v, real_rectangle3d const *b)
{
	v->set((b->x0 + b->x1) * 0.5f, (b->y0 + b->y1) * 0.5f, (b->z0 + b->z1) * 0.5f);
}

void hkVector4_from_real_rectangle3d_half_extents(hkVector4 *v, real_rectangle3d const *b)
{
	v->set((b->x1 - b->x0) * 0.5f, (b->y1 - b->y0) * 0.5f, (b->z1 - b->z0) * 0.5f);
}

void hkAabb_from_real_rectangle3d(hkAabb *aabb, real_rectangle3d const *bounds)
{
	aabb->m_min.set(bounds->x0, bounds->y0, bounds->z0);
	aabb->m_max.set(bounds->x1, bounds->y1, bounds->z1);
}

void hkTransform_from_matrix4x3(hkTransform *transform, real_matrix4x3 const *matrix)
{
	hkRotation &rotation = transform->getRotation();

	hkVector4_from_real_vector3d(&rotation.getColumn(0), &matrix->forward);
	hkVector4_from_real_vector3d(&rotation.getColumn(1), &matrix->left);
	hkVector4_from_real_vector3d(&rotation.getColumn(2), &matrix->up);
	transform->setTranslation(hkVector4(matrix->position.x, matrix->position.y, matrix->position.z));
}

#ifdef TAG_BUILD

long mopp_code_data_append_mopp_code(tag_data *data, hkMoppCode *mopp_code)
{
	long offset = data->size;
	long size = mopp_code->getSize();

	if (tag_data_resize(data, offset + MOPP_CODE_ALIGN_SIZE(size)))
	{
		csmemcpy(tag_data_get_pointer(data, offset, size), mopp_code, size);
	}
	else
	{
		offset = NONE;
	}

	return offset;
}

void mopp_code_data_byte_swap_data(void *block_element, void *address, long size)
{
	long offset = 0;

	while (offset < size)
	{
		hkMoppCode *mopp_code = (hkMoppCode *)((byte *)address + offset);

		byte_swap_memory(mopp_code, sizeof(hkMoppCode) / sizeof(long), _4byte);
		offset += MOPP_CODE_ALIGN_SIZE(mopp_code->getSize());
	}

	match_assert(THIS_FILE, 180, offset==size);
}

#endif // TAG_BUILD

hkMoppCode *mopp_code_data_get_mopp_code(tag_data *data, long offset)
{
	hkMoppCode *mopp_code = TAG_DATA_GET_POINTER(data, offset, sizeof(hkMoppCode), hkMoppCode);

	match_assert(THIS_FILE, 192, offset+mopp_code->getSize()<=data->size);

	return mopp_code;
}
