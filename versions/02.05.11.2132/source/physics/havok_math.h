#ifndef HK_MATH2_MATH_H
#define HK_MATH2_MATH_H
#pragma once

/* Takes the place of hkMath.h and the headers of basetypes: see havok_base.h. */
#define HK_MATH_SPHERE_H
#define HK_MATH2_AABB_H
#define HK_COLLIDE2_AABB_UTIL_H

/* ---------- headers */

#include "physics/havok_base.h"

#include <hkbase/config/hkConfigSimd.h>

#include <float.h>
#include <math.h>
#if HK_CONFIG_SIMD == HK_CONFIG_SIMD_ENABLED
#include <xmmintrin.h>
#endif

/* ---------- constants */

#define HK_FPU_VECTOR4_INL HK_INCLUDE_PATH "hkmath2/linear/impl/hkFpuVector4.inl"

/* The bits of compareLessThan4: those of movmskps, or in the order of the components. */
enum
{
#if HK_CONFIG_SIMD == HK_CONFIG_SIMD_ENABLED
	HK_VECTOR3_COMPARE_MASK_X = 1,
	HK_VECTOR3_COMPARE_MASK_Y = 2,
	HK_VECTOR3_COMPARE_MASK_Z = 4,
	HK_VECTOR3_COMPARE_MASK_W = 8,
#else
	HK_VECTOR3_COMPARE_MASK_X = 8,
	HK_VECTOR3_COMPARE_MASK_Y = 4,
	HK_VECTOR3_COMPARE_MASK_Z = 2,
	HK_VECTOR3_COMPARE_MASK_W = 1,
#endif
	HK_VECTOR3_COMPARE_MASK_XYZ = HK_VECTOR3_COMPARE_MASK_X | HK_VECTOR3_COMPARE_MASK_Y | HK_VECTOR3_COMPARE_MASK_Z
};

/* ---------- types */

#if HK_CONFIG_SIMD == HK_CONFIG_SIMD_ENABLED
typedef __m128 hkQuadReal;
#else
typedef hkReal hkSimdReal;
#endif

/* ---------- code */

namespace hkMath
{
	const hkReal HK_REAL_EPSILON = FLT_EPSILON;
	const hkReal HK_REAL_MAX = FLT_MAX;

	inline hkReal sqrt(hkReal r)
	{
		return ::sqrtf(r);
	}

	inline hkReal fabs(hkReal r)
	{
		return ::fabsf(r);
	}

	inline hkReal acos(hkReal r)
	{
		return ::acosf(r);
	}

	inline hkReal sqrtInverse(hkReal r)
	{
#if HK_CONFIG_SIMD == HK_CONFIG_SIMD_ENABLED
		return 1.0f / ::sqrtf(r);
#else
		return 1.0f / hkMath::sqrt(r);
#endif
	}

	inline hkReal max2(hkReal x, hkReal y)
	{
		return x > y ? x : y;
	}
}

/* ---------- classes */

#if HK_CONFIG_SIMD == HK_CONFIG_SIMD_ENABLED

class hkSimdReal
{
public:
	HK_FORCE_INLINE hkSimdReal(hkQuadReal const &x) :
		m_real(x)
	{
	}

	HK_FORCE_INLINE hkSimdReal(hkReal x)
	{
		m_real = _mm_set_ss(x);
	}

	HK_FORCE_INLINE operator hkReal() const
	{
		hkReal s;

		_mm_store_ss(&s, m_real);
		return s;
	}

	HK_FORCE_INLINE hkQuadReal broadcast() const
	{
		return _mm_shuffle_ps(m_real, m_real, 0);
	}

	HK_FORCE_INLINE hkQuadReal const &quad() const
	{
		return m_real;
	}

private:
	hkQuadReal m_real;
};

#endif

class hkMatrix3;
class hkRotation;
class hkTransform;

#if HK_CONFIG_SIMD == HK_CONFIG_SIMD_ENABLED

class hkVector4
{
public:
	HK_FORCE_INLINE hkVector4()
	{
	}

	HK_FORCE_INLINE hkVector4(hkReal x, hkReal y, hkReal z, hkReal w = 0)
	{
		m_quad = _mm_set_ps(w, z, y, x);
	}

	HK_FORCE_INLINE hkVector4(hkVector4 const &v)
	{
		m_quad = v.m_quad;
	}

	HK_FORCE_INLINE void operator=(hkVector4 const &v)
	{
		m_quad = v.m_quad;
	}

	HK_FORCE_INLINE void set(hkReal x, hkReal y, hkReal z, hkReal w = 0)
	{
		m_quad = _mm_set_ps(w, z, y, x);
	}

	HK_FORCE_INLINE void setAll(hkReal x)
	{
		m_quad = _mm_set_ps1(x);
	}

	HK_FORCE_INLINE void setAll3(hkReal x)
	{
		m_quad = _mm_set_ps1(x);
	}

	HK_FORCE_INLINE void setZero4()
	{
		m_quad = _mm_setzero_ps();
	}

	HK_FORCE_INLINE void add4(hkVector4 const &a)
	{
		m_quad = _mm_add_ps(m_quad, a.m_quad);
	}

	HK_FORCE_INLINE void setAdd4(hkVector4 const &a, hkVector4 const &b)
	{
		m_quad = _mm_add_ps(a.m_quad, b.m_quad);
	}

	HK_FORCE_INLINE void sub4(hkVector4 const &a)
	{
		m_quad = _mm_sub_ps(m_quad, a.m_quad);
	}

	HK_FORCE_INLINE void setSub4(hkVector4 const &a, hkVector4 const &b)
	{
		m_quad = _mm_sub_ps(a.m_quad, b.m_quad);
	}

	HK_FORCE_INLINE void mul4(hkSimdReal const &r)
	{
		m_quad = _mm_mul_ps(r.broadcast(), m_quad);
	}

	HK_FORCE_INLINE void setMul4(hkSimdReal const &r, hkVector4 const &a)
	{
		m_quad = _mm_mul_ps(r.broadcast(), a.m_quad);
	}

	HK_FORCE_INLINE void addMul4(hkSimdReal const &r, hkVector4 const &a)
	{
		m_quad = _mm_add_ps(m_quad, _mm_mul_ps(r.broadcast(), a.m_quad));
	}

	void setMul3(hkMatrix3 const &a, hkVector4 const &b);

	HK_FORCE_INLINE bool equals3(hkVector4 const &a, hkReal epsilon = 1e-3f) const
	{
		hkVector4 t;
		t.setSub4(*this, a);
		t.setAbs4(t);

		hkVector4 epsilon_v;
		epsilon_v.setAll3(epsilon);

		int compare_mask = epsilon_v.compareLessThan4(t) & HK_VECTOR3_COMPARE_MASK_XYZ;
		return compare_mask == 0;
	}

	HK_FORCE_INLINE int compareLessThan4(hkVector4 const &a) const
	{
		return _mm_movemask_ps(_mm_cmplt_ps(m_quad, a.quad()));
	}

	HK_FORCE_INLINE void setNeg4(hkVector4 const &v)
	{
		static hkUint32 const HK_ALIGNED_VARIABLE(negateMask[4], 16) = { 0x80000000, 0x80000000, 0x80000000, 0x80000000 };

		m_quad = _mm_xor_ps(v.m_quad, *(hkQuadReal const *)&negateMask);
	}

	HK_FORCE_INLINE void setAbs4(hkVector4 const &v)
	{
		static hkUint32 const HK_ALIGNED_VARIABLE(absMask[4], 16) = { 0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff };

		m_quad = _mm_and_ps(v.m_quad, *(hkQuadReal const *)&absMask);
	}

	HK_FORCE_INLINE void _setTransformedPos(hkTransform const &a, hkVector4 const &b);

	HK_FORCE_INLINE hkSimdReal dot3(hkVector4 const &a) const
	{
		hkQuadReal x2 = _mm_mul_ps(m_quad, a.m_quad);
		hkQuadReal xySum = _mm_add_ss(_mm_shuffle_ps(x2, x2, _MM_SHUFFLE(1, 1, 1, 1)), x2);

		return _mm_add_ss(_mm_shuffle_ps(x2, x2, _MM_SHUFFLE(2, 2, 2, 2)), xySum);
	}

	HK_FORCE_INLINE hkSimdReal length3() const
	{
		return _mm_sqrt_ss(dot3(*this).quad());
	}

	HK_FORCE_INLINE hkReal &operator()(int i)
	{
		return reinterpret_cast<hkReal *>(&m_quad)[i];
	}

	HK_FORCE_INLINE hkReal const &operator()(int i) const
	{
		return reinterpret_cast<hkReal const *>(&m_quad)[i];
	}

	HK_FORCE_INLINE hkQuadReal const &quad() const
	{
		return m_quad;
	}

	static HK_FORCE_INLINE hkVector4 const &getZero();

private:
	hkQuadReal m_quad;
};

#else

class hkVector4
{
public:
	HK_FORCE_INLINE hkVector4()
	{
	}

	HK_FORCE_INLINE hkVector4(hkReal a, hkReal b, hkReal c, hkReal d = 0) :
		x(a),
		y(b),
		z(c),
		w(d)
	{
	}

	HK_FORCE_INLINE hkVector4(hkVector4 const &v)
	{
		*this = v;
	}

	HK_FORCE_INLINE void operator=(hkVector4 const &v)
	{
		x = v.x;
		y = v.y;
		z = v.z;
		w = v.w;
	}

	HK_FORCE_INLINE void set(hkReal a, hkReal b, hkReal c, hkReal d = 0)
	{
		x = a;
		y = b;
		z = c;
		w = d;
	}

	HK_FORCE_INLINE void setAll(hkReal a)
	{
		x = a;
		y = a;
		z = a;
		w = a;
	}

	HK_FORCE_INLINE void setAll3(hkReal a)
	{
		x = a;
		y = a;
		z = a;
		w = a;
	}

	HK_FORCE_INLINE void setZero4()
	{
		x = y = z = w = 0;
	}

	HK_FORCE_INLINE void add4(hkVector4 const &v)
	{
		x += v.x;
		y += v.y;
		z += v.z;
		w += v.w;
	}

	HK_FORCE_INLINE void setAdd4(hkVector4 const &v0, hkVector4 const &v1)
	{
		x = v0.x + v1.x;
		y = v0.y + v1.y;
		z = v0.z + v1.z;
		w = v0.w + v1.w;
	}

	HK_FORCE_INLINE void sub4(hkVector4 const &v)
	{
		x -= v.x;
		y -= v.y;
		z -= v.z;
		w -= v.w;
	}

	HK_FORCE_INLINE void setSub4(hkVector4 const &v0, hkVector4 const &v1)
	{
		x = v0.x - v1.x;
		y = v0.y - v1.y;
		z = v0.z - v1.z;
		w = v0.w - v1.w;
	}

	HK_FORCE_INLINE void mul4(hkSimdReal r)
	{
		x *= r;
		y *= r;
		z *= r;
		w *= r;
	}

	HK_FORCE_INLINE void setMul4(hkSimdReal r, hkVector4 const &a)
	{
		x = r * a.x;
		y = r * a.y;
		z = r * a.z;
		w = r * a.w;
	}

	HK_FORCE_INLINE void addMul4(hkSimdReal r, hkVector4 const &a)
	{
		x += r * a.x;
		y += r * a.y;
		z += r * a.z;
		w += r * a.w;
	}

	void setMul3(hkMatrix3 const &a, hkVector4 const &b);

	HK_FORCE_INLINE bool equals3(hkVector4 const &a, hkReal epsilon = 1e-3f) const
	{
		hkVector4 t;
		t.setSub4(*this, a);
		t.setAbs4(t);

		hkVector4 epsilon_v;
		epsilon_v.setAll3(epsilon);

		int compare_mask = epsilon_v.compareLessThan4(t) & HK_VECTOR3_COMPARE_MASK_XYZ;
		return compare_mask == 0;
	}

	HK_FORCE_INLINE int compareLessThan4(hkVector4 const &a) const
	{
		return
			((x < a.x) * HK_VECTOR3_COMPARE_MASK_X) |
			((y < a.y) * HK_VECTOR3_COMPARE_MASK_Y) |
			((z < a.z) * HK_VECTOR3_COMPARE_MASK_Z) |
			((w < a.w) * HK_VECTOR3_COMPARE_MASK_W);
	}

	HK_FORCE_INLINE void setNeg4(hkVector4 const &v)
	{
		x = -v.x;
		y = -v.y;
		z = -v.z;
		w = -v.w;
	}

	HK_FORCE_INLINE void setAbs4(hkVector4 const &v)
	{
		x = hkMath::fabs(v.x);
		y = hkMath::fabs(v.y);
		z = hkMath::fabs(v.z);
		w = hkMath::fabs(v.w);
	}

	HK_FORCE_INLINE void _setTransformedPos(hkTransform const &a, hkVector4 const &b);

	HK_FORCE_INLINE hkSimdReal dot3(hkVector4 const &a) const
	{
		return (x * a.x) + (y * a.y) + (z * a.z);
	}

	HK_FORCE_INLINE hkSimdReal length3() const
	{
		return hkMath::sqrt((x * x) + (y * y) + (z * z));
	}

	HK_FORCE_INLINE hkReal &operator()(int i)
	{
		HK_ASSERT(HK_FPU_VECTOR4_INL, 434, i>=0 && i<4);
		return (&x)[i];
	}

	HK_FORCE_INLINE hkReal const &operator()(int i) const
	{
		HK_ASSERT(HK_FPU_VECTOR4_INL, 440, i>=0 && i<4);
		return (&x)[i];
	}

	static HK_FORCE_INLINE hkVector4 const &getZero();

private:
	hkReal HK_ALIGNED_VARIABLE(x, 16);
	hkReal y;
	hkReal z;
	hkReal w;
};

#endif

extern hkVector4 const hkVector4Zero;

inline hkVector4 const &hkVector4::getZero()
{
	return hkVector4Zero;
}

class hkMatrix3
{
public:
	HK_FORCE_INLINE hkMatrix3()
	{
	}

	HK_FORCE_INLINE hkVector4 &getColumn(int i)
	{
		return m_col[i];
	}

	HK_FORCE_INLINE hkVector4 const &getColumn(int i) const
	{
		return m_col[i];
	}

	HK_FORCE_INLINE hkReal &operator()(int row, int column)
	{
		return getColumn(column)(row);
	}

	HK_FORCE_INLINE hkReal const &operator()(int row, int column) const
	{
		return getColumn(column)(row);
	}

	HK_FORCE_INLINE void setCols(hkVector4 const &column0, hkVector4 const &column1, hkVector4 const &column2)
	{
		getColumn(0) = column0;
		getColumn(1) = column1;
		getColumn(2) = column2;
	}

	HK_FORCE_INLINE void operator=(hkMatrix3 const &a)
	{
		setCols(a.getColumn(0), a.getColumn(1), a.getColumn(2));
	}

	HK_FORCE_INLINE void setZero()
	{
		getColumn(0).setZero4();
		getColumn(1).setZero4();
		getColumn(2).setZero4();
	}

	HK_FORCE_INLINE void setDiagonal(hkReal m00, hkReal m11, hkReal m22)
	{
		setZero();
		(*this)(0, 0) = m00;
		(*this)(1, 1) = m11;
		(*this)(2, 2) = m22;
	}

	void setMulInverse(hkMatrix3 const &a, hkRotation const &b);
	void add(hkMatrix3 const &a);

protected:
	hkVector4 m_col[3];
};

class hkRotation :
	public hkMatrix3
{
public:
	HK_FORCE_INLINE hkRotation()
	{
	}
};

class hkQuaternion
{
public:
	HK_FORCE_INLINE hkQuaternion()
	{
	}

	HK_FORCE_INLINE explicit hkQuaternion(hkRotation const &rotation)
	{
		set(rotation);
	}

	HK_FORCE_INLINE void operator=(hkQuaternion const &q)
	{
		m_vec = q.m_vec;
	}

	void set(hkRotation const &rotation);

	HK_FORCE_INLINE void setIdentity()
	{
		m_vec.set(0.0f, 0.0f, 0.0f, 1.0f);
	}

	HK_FORCE_INLINE hkReal getReal() const
	{
		return m_vec(3);
	}

	/* Not defined for a rotation by zero. */
	HK_FORCE_INLINE void getAxis(hkVector4 &axis) const
	{
		hkReal cosi = 1.0f - m_vec(3) * m_vec(3);
		HK_ASSERT2(HK_INCLUDE_PATH "hkmath2/linear/impl/hkFpuQuaternion.inl", 159, cosi > 0.0f, "Cannot extract axis from a Quaternion representing the Identity rotation (or Quaternion may not be normalized)");

		hkReal n = hkMath::sqrtInverse(cosi);
		if (m_vec(3) < 0.0f)
		{
			n = -n;
		}

		axis.setMul4(n, m_vec);
	}

	hkVector4 m_vec;
};

class hkTransform
{
public:
	HK_FORCE_INLINE hkTransform()
	{
	}

	HK_FORCE_INLINE hkTransform(hkRotation const &rotation, hkVector4 const &translation) :
		m_rotation(rotation),
		m_translation(translation)
	{
	}

	HK_FORCE_INLINE hkVector4 &getTranslation()
	{
		return m_translation;
	}

	HK_FORCE_INLINE hkVector4 const &getTranslation() const
	{
		return m_translation;
	}

	/* The fourth column is the translation. */
	HK_FORCE_INLINE hkReal const &operator()(int row, int column) const
	{
		return m_rotation(row, column);
	}

	HK_FORCE_INLINE void setTranslation(hkVector4 const &translation)
	{
		m_translation = translation;
	}

	HK_FORCE_INLINE hkRotation &getRotation()
	{
		return m_rotation;
	}

	HK_FORCE_INLINE hkRotation const &getRotation() const
	{
		return m_rotation;
	}

private:
	hkRotation m_rotation;
	hkVector4 m_translation;
};

#if HK_CONFIG_SIMD == HK_CONFIG_SIMD_ENABLED

inline void hkVector4::_setTransformedPos(hkTransform const &a, hkVector4 const &b)
{
	hkRotation const r = a.getRotation();
	hkQuadReal b0 = _mm_shuffle_ps(b.m_quad, b.m_quad, _MM_SHUFFLE(0, 0, 0, 0));
	hkQuadReal r0 = _mm_mul_ps(r.getColumn(0).m_quad, b0);
	hkQuadReal b1 = _mm_shuffle_ps(b.m_quad, b.m_quad, _MM_SHUFFLE(1, 1, 1, 1));
	hkQuadReal r1 = _mm_mul_ps(r.getColumn(1).m_quad, b1);
	hkQuadReal b2 = _mm_shuffle_ps(b.m_quad, b.m_quad, _MM_SHUFFLE(2, 2, 2, 2));
	hkQuadReal r2 = _mm_mul_ps(r.getColumn(2).m_quad, b2);

	m_quad = _mm_add_ps(_mm_add_ps(r0, r1), _mm_add_ps(r2, a.getTranslation().m_quad));
}

#else

inline void hkVector4::_setTransformedPos(hkTransform const &a, hkVector4 const &b)
{
	hkReal b0 = b(0);
	hkReal b1 = b(1);
	hkReal b2 = b(2);
	hkVector4 &d = *this;

	d(0) = a(0, 0) * b0 + a(0, 1) * b1 + a(0, 2) * b2 + a(0, 3);
	d(1) = a(1, 0) * b0 + a(1, 1) * b1 + a(1, 2) * b2 + a(1, 3);
	d(2) = a(2, 0) * b0 + a(2, 1) * b1 + a(2, 2) * b2 + a(2, 3);
	d(3) = 0;
}

#endif

/* The w of the position is the radius. */
class hkSphere
{
public:
	HK_FORCE_INLINE hkSphere()
	{
	}

	HK_FORCE_INLINE hkSphere(hkVector4 const &position, hkReal radius)
	{
		m_pos = position;
		m_pos(3) = radius;
	}

	HK_FORCE_INLINE hkReal getRadius() const
	{
		return m_pos(3);
	}

	HK_FORCE_INLINE void setRadius(hkReal radius)
	{
		m_pos(3) = radius;
	}

	HK_FORCE_INLINE hkVector4 const &getPosition() const
	{
		return m_pos;
	}

	HK_FORCE_INLINE void setPosition(hkVector4 const &position)
	{
		m_pos(0) = position(0);
		m_pos(1) = position(1);
		m_pos(2) = position(2);
	}

protected:
	hkVector4 m_pos;
};

class hkAabb
{
public:
	HK_FORCE_INLINE hkAabb()
	{
	}

	hkVector4 m_min;
	hkVector4 m_max;
};

class hkAabbUtil
{
public:
	static void __cdecl calcAabb(hkTransform const &localToWorld, hkReal const *vertexArray, int numVertices, int striding, hkAabb &aabbOut);

	static inline void calcAabb(hkTransform const &localToWorld, hkVector4 const &halfExtents, hkVector4 const &center, hkReal extraRadius, hkAabb &aabbOut)
	{
		hkVector4 transformedX;
		transformedX.setMul4(halfExtents(0), localToWorld.getRotation().getColumn(0));
		hkVector4 transformedY;
		transformedY.setMul4(halfExtents(1), localToWorld.getRotation().getColumn(1));
		hkVector4 transformedZ;
		transformedZ.setMul4(halfExtents(2), localToWorld.getRotation().getColumn(2));

		transformedX.setAbs4(transformedX);
		transformedY.setAbs4(transformedY);
		transformedZ.setAbs4(transformedZ);

		hkVector4 &max = aabbOut.m_max;
		hkVector4 &min = aabbOut.m_min;
		hkVector4 extra;
		extra.setAll3(extraRadius);
		transformedZ.add4(extra);
		max.setAdd4(transformedX, transformedY);
		max.add4(transformedZ);
		min.setNeg4(max);

		hkVector4 temp;
		temp._setTransformedPos(localToWorld, center);
		max.add4(temp);
		min.add4(temp);
	}
};

#endif // HK_MATH2_MATH_H
