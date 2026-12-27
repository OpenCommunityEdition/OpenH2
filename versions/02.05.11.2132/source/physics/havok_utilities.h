#ifndef __HAVOK_UTILITIES_H__
#define __HAVOK_UTILITIES_H__
#pragma once

/* ---------- forward declarations */

class hkAabb;
class hkMoppCode;
class hkTransform;
class hkVector4;
struct real_matrix4x3;
struct tag_data;
union real_point3d;
union real_rectangle3d;
union real_vector3d;

/* ---------- prototypes */

void real_point3d_from_hkVector4(real_point3d *p, hkVector4 const *v);
void real_vector3d_from_hkVector4(real_vector3d *v, hkVector4 const *w);
void real_rectangle3d_from_hkVector4_half_extents(real_rectangle3d *b, hkVector4 const *v);
void real_rectangle3d_from_hkAabb(real_rectangle3d *bounds, hkAabb const *aabb);
void matrix4x3_from_hkTransform(real_matrix4x3 *matrix, hkTransform const *transform);
void hkVector4_from_real_point3d(hkVector4 *v, real_point3d const *p);
void hkVector4_from_real_vector3d(hkVector4 *v, real_vector3d const *w);
void hkVector4_from_real_rectangle3d_center(hkVector4 *v, real_rectangle3d const *b);
void hkVector4_from_real_rectangle3d_half_extents(hkVector4 *v, real_rectangle3d const *b);
void hkAabb_from_real_rectangle3d(hkAabb *aabb, real_rectangle3d const *bounds);
void hkTransform_from_matrix4x3(hkTransform *transform, real_matrix4x3 const *matrix);

#ifdef TAG_BUILD
long mopp_code_data_append_mopp_code(tag_data *data, hkMoppCode *mopp_code);
void mopp_code_data_byte_swap_data(void *block_element, void *address, long size);
#endif
hkMoppCode *mopp_code_data_get_mopp_code(tag_data *data, long offset);

#endif // __HAVOK_UTILITIES_H__
