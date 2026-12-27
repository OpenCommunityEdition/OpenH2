#ifndef HKBASE_HKBASE_H
#define HKBASE_HKBASE_H
#pragma once

/* The game was linked with an older version of Havok than the one in external_libraries. This header takes the place of
   hkBase.h and what it includes, with the include guards of the SDK, and comes before any other Havok header. */
#define HKBASE_HKBOOL_H
#define HK_MEMORY_CLASS_DEFINITIONS_H
#define HKBASE_HKMEMORY_H
#define HKBASE_HKBASEOBJECT_H
#define HKBASE_HKREFERENCEDOBJECT_H
#define HKBASE_HKSINGLETON_H
#define HKBASE_HKERROR_H
#define HKBASE_HKARRAY_H

/* ---------- headers */

#include "cseries/cseries.h"

#include <hkbase/types/hkBaseTypes.h>

/* ---------- constants */

enum HK_MEMORY_CLASS
{
	HK_MEMORY_CLASS_ROOT = 0,
	HK_MEMORY_CLASS_BASE,
	HK_MEMORY_CLASS_COLLIDE,
	HK_MEMORY_CLASS_CONSTRAINT_SOLVER,
	HK_MEMORY_CLASS_DYNAMICS,
	HK_MEMORY_CLASS_EXPORT,
	HK_MEMORY_CLASS_GEOMETRY,
	HK_MEMORY_CLASS_DISPLAY,
	HK_MEMORY_CLASS_MATH,
	HK_MEMORY_CLASS_VEHICLE,
	HK_MEMORY_CLASS_UTILITIES,
	HK_MEMORY_CLASS_TOOLS,
	HK_MEMORY_CLASS_DEMO_FRAMEWORK,
	HK_MEMORY_CLASS_DEMO,
	HK_MEMORY_CLASS_BASE_CLASS,
	HK_MEMORY_CLASS_STRING,
	HK_MEMORY_CLASS_ARRAY,
	HK_MEMORY_CLASS_SINGLETON,
	HK_MEMORY_CLASS_SCRATCHPAD,
	HK_MEMORY_CLASS_STREAM,
	HK_MEMORY_CLASS_MONITOR,
	HK_MEMORY_CLASS_AGENT,
	HK_MEMORY_CLASS_ALGORITHM,
	HK_MEMORY_CLASS_BROAD_PHASE,
	HK_MEMORY_CLASS_CONTACT,
	HK_MEMORY_CLASS_DISPATCH,
	HK_MEMORY_CLASS_MANIFOLD,
	HK_MEMORY_CLASS_SHAPE,
	HK_MEMORY_CLASS_COLLIDABLE,
	HK_MEMORY_CLASS_CDINFO,
	HK_MEMORY_CLASS_MOPP,
	HK_MEMORY_CLASS_ACTION,
	HK_MEMORY_CLASS_DYNCOLLIDE,
	HK_MEMORY_CLASS_DEACTIVATOR,
	HK_MEMORY_CLASS_CONSTRAINT,
	HK_MEMORY_CLASS_ENTITY,
	HK_MEMORY_CLASS_MOTION,
	HK_MEMORY_CLASS_WORLD,
	HK_MEMORY_CLASS_RIGID_BODY,
	HK_MEMORY_CLASS_SIMISLAND,
	HK_MEMORY_CLASS_CAMERA,
	HK_MEMORY_CLASS_UNKNOWN,
	HK_MEMORY_CLASS_DUMMY,
	HK_MEMORY_CLASS_NEVER_USED,
	HK_MEMORY_CLASS_GENERIC,
	HK_MEMORY_CLASS_STL,
	HK_MEMORY_CLASS_EVENT,
	HK_MEMORY_CLASS_BV_INFO,
	HK_MEMORY_CLASS_SHAPE_COMPILER,
	HK_MEMORY_CLASS_USER,
	HK_MEMORY_CLASS_MAX
};

#define HK_INCLUDE_PATH "..\\external_libraries\\havok2\\sdk\\include\\"
#define HK_ARRAY_INL HK_INCLUDE_PATH "hkbase/htl/hkArray.inl"

/* ---------- macros */

#undef HK_ASSERT
#define HK_ASSERT(file, line, expression) \
	do \
	{ \
		if (!(expression)) \
		{ \
			hkError::getInstance().assertMessage("Assert failed", #expression, file, line); \
		} \
	} while (0)

/* With a message. */
#undef HK_ASSERT2
#define HK_ASSERT2(file, line, expression, text) \
	do \
	{ \
		if (!(expression)) \
		{ \
			hkStringStreambuf buffer; \
			hkOstream stream(&buffer); \
			stream << #expression << "\n"; \
			stream << text; \
			hkError::getInstance().assertMessage("Assert failed", buffer.getString(), file, line); \
		} \
	} while (0)

/* Havok's warnings are compiled out. */
#undef HK_WARN
#define HK_WARN(text)

/* Objects with a virtual table have their size in hkBaseObject, the others know it. */
#define HK_DECLARE_CLASS_ALLOCATOR(memory_class) \
	static HK_FORCE_INLINE void *operator new(size_t size) \
	{ \
		hkBaseObject *object = static_cast<hkBaseObject *>(hkMemory::getInstance().allocateChunk(static_cast<int>(size), memory_class)); \
		object->m_memSize = static_cast<hkUint16>(size); \
		return object; \
	} \
	static HK_FORCE_INLINE void operator delete(void *p) \
	{ \
		hkBaseObject *object = static_cast<hkBaseObject *>(p); \
		hkMemory::getInstance().deallocateChunk(p, object->m_memSize, memory_class); \
	} \
	static HK_FORCE_INLINE void *operator new(size_t size, void *p) \
	{ \
		return p; \
	} \
	static HK_FORCE_INLINE void operator delete(void *p, void *place) \
	{ \
	}

#define HK_DECLARE_NONVIRTUAL_CLASS_ALLOCATOR(memory_class, type, file, line) \
	static HK_FORCE_INLINE void *operator new(size_t n) \
	{ \
		HK_ASSERT(file, line, n == sizeof(type)); \
		return hkMemory::getInstance().allocateChunk(static_cast<int>(n), memory_class); \
	} \
	static HK_FORCE_INLINE void operator delete(void *p) \
	{ \
		hkMemory::getInstance().deallocateChunk(p, sizeof(type), memory_class); \
	} \
	static HK_FORCE_INLINE void *operator new(size_t n, void *p) \
	{ \
		HK_ASSERT(file, line, n == sizeof(type)); \
		return p; \
	} \
	static HK_FORCE_INLINE void operator delete(void *p, void *place) \
	{ \
	}

/* ---------- types */

typedef bool hkBool;

class hkOstream;

/* ---------- memory */

struct hkMemoryStatistics
{
	int m_poolMemoryTotal;
	int m_poolMemoryUsed;
	int m_osMemoryTotal;
	int m_osHighMark;
};

class hkMemory
{
public:
	virtual void *allocate(int size, HK_MEMORY_CLASS memory_class) = 0;
	virtual void deallocate(void *p) = 0;
	virtual void *alignedAllocate(int alignment, int size, HK_MEMORY_CLASS memory_class) = 0;
	virtual void alignedDeallocate(void *p) = 0;
	virtual void *allocateChunk(int size, HK_MEMORY_CLASS memory_class) = 0;
	virtual void deallocateChunk(void *p, int size, HK_MEMORY_CLASS memory_class) = 0;
	virtual void printStatistics(hkOstream *stream) = 0;
	virtual void getStatSynopsis(hkMemoryStatistics *statistics) = 0;

	static hkMemory &getInstance()
	{
		return *s_instance;
	}

protected:
	virtual ~hkMemory();

private:
	static hkMemory *s_instance;
};

template <typename T>
HK_FORCE_INLINE void hkDeallocateChunk(T *data, int count, HK_MEMORY_CLASS memory_class)
{
	hkMemory::getInstance().deallocateChunk(data, count * sizeof(T), memory_class);
}

/* ---------- objects */

class hkBaseObject
{
public:
	HK_DECLARE_CLASS_ALLOCATOR(HK_MEMORY_CLASS_BASE_CLASS);

	HK_FORCE_INLINE hkBaseObject()
	{
	}

	virtual ~hkBaseObject()
	{
	}

	hkUint16 m_memSize;

protected:
	mutable hkUint16 m_referenceCount;
};

class hkReferencedObject :
	public hkBaseObject
{
public:
	HK_FORCE_INLINE hkReferencedObject()
	{
		m_referenceCount = 1;
	}

	HK_FORCE_INLINE void addReference() const
	{
		++m_referenceCount;
	}

	HK_FORCE_INLINE void removeReference() const
	{
		if (m_referenceCount == 0)
		{
			HK_WARN("removeReference: the object has no reference");
		}

		--m_referenceCount;
		if (m_referenceCount == 0)
		{
			delete this;
		}
	}
};

template <typename T>
class hkSingleton :
	public hkReferencedObject
{
public:
	static HK_FORCE_INLINE T &getInstance()
	{
		return *s_instance;
	}

	static T *s_instance;
};

class hkError :
	public hkSingleton<hkError>
{
public:
	virtual void assertMessage(char const *what, char const *description, char const *file, int line) = 0;
	virtual void errorMessage(char const *what, char const *description, char const *file, int line) = 0;
	virtual void warningMessage(char const *what, char const *description, char const *file, int line) = 0;
	virtual void disableAssert(char const *file, int line) = 0;
};

class hkBaseSystem
{
public:
	static hkResult (*init)();
	static hkResult (*quit)();
};

/* ---------- arrays */

struct hkArrayUtil
{
	static void _reserve(void *array, int count, int element_size);
};

namespace hkAlgorithm
{
	template <typename X>
	HK_FORCE_INLINE void swap(X &a, X &b)
	{
		X temporary = a;
		a = b;
		b = temporary;
	}
}

/* The constructors with a bool are Bungie's, for objects that were loaded with a tag: they leave the members alone, or only
   set the pointer. */
template <typename T>
class hkArray
{
public:
	HK_FORCE_INLINE hkArray() :
		m_data(NULL),
		m_size(0),
		m_capacityAndDeallocateFlag(DONT_DEALLOCATE_DATA_MASK)
	{
	}

	HK_FORCE_INLINE hkArray(bool finish)
	{
	}

	HK_FORCE_INLINE hkArray(bool finish, T *data) :
		m_data(data)
	{
	}

	/* The array does not own its elements. */
	HK_FORCE_INLINE hkArray(T *data, int size) :
		m_data(data),
		m_size(size),
		m_capacityAndDeallocateFlag(size | DONT_DEALLOCATE_DATA_MASK)
	{
	}

	HK_FORCE_INLINE ~hkArray()
	{
		releaseMemory();
	}

	HK_FORCE_INLINE T &operator[](int i)
	{
		HK_ASSERT(HK_ARRAY_INL, 126, i<m_size);
		return m_data[i];
	}

	HK_FORCE_INLINE T const &operator[](int i) const
	{
		HK_ASSERT(HK_ARRAY_INL, 133, i<m_size);
		return m_data[i];
	}

	HK_FORCE_INLINE T &back()
	{
		HK_ASSERT(HK_ARRAY_INL, 140, m_size);
		return m_data[m_size - 1];
	}

	HK_FORCE_INLINE int getSize() const
	{
		return m_size;
	}

	HK_FORCE_INLINE int getCapacity() const
	{
		return m_capacityAndDeallocateFlag & CAPACITY_MASK;
	}

	void clearAndDeallocate()
	{
		releaseMemory();
		m_data = NULL;
		m_size = 0;
		m_capacityAndDeallocateFlag = DONT_DEALLOCATE_DATA_MASK;
	}

	void removeAt(int i)
	{
		HK_ASSERT(HK_ARRAY_INL, 190, i >=0 && i < m_size);
		--m_size;
		m_data[i] = m_data[m_size];
	}

	HK_FORCE_INLINE void pushBack(T const &element)
	{
		if (m_size == getCapacity())
		{
			hkArrayUtil::_reserve(this, m_size ? 2 * m_size : 1, sizeof(T));
		}
		m_data[m_size++] = element;
	}

	HK_FORCE_INLINE void reserve(int n)
	{
		if (getCapacity() < n)
		{
			int doubled_capacity = 2 * getCapacity();
			int new_capacity = n < doubled_capacity ? doubled_capacity : n;

			hkArrayUtil::_reserve(this, new_capacity, sizeof(T));
		}
	}

	HK_FORCE_INLINE T *begin()
	{
		return m_data;
	}

	static HK_FORCE_INLINE void copy(T *destination, T const *source, int count)
	{
		for (int i = 0; i < count; i++)
		{
			destination[i] = source[i];
		}
	}

	HK_FORCE_INLINE void swap(hkArray &array)
	{
		hkAlgorithm::swap(m_data, array.m_data);
		hkAlgorithm::swap(m_size, array.m_size);
		hkAlgorithm::swap(m_capacityAndDeallocateFlag, array.m_capacityAndDeallocateFlag);
	}

	HK_FORCE_INLINE void setSize(int n)
	{
		reserve(n);
		m_size = n;
	}

protected:
	enum
	{
		CAPACITY_MASK = unsigned(-1) >> 1,
		DONT_DEALLOCATE_DATA_MASK = ~CAPACITY_MASK
	};

	void releaseMemory()
	{
		if ((m_capacityAndDeallocateFlag & DONT_DEALLOCATE_DATA_MASK) == 0)
		{
			hkDeallocateChunk<T>(m_data, getCapacity(), HK_MEMORY_CLASS_ARRAY);
		}
	}

	T *m_data;
	int m_size;
	int m_capacityAndDeallocateFlag;
};

template <typename T, unsigned N>
class hkInplaceArray :
	public hkArray<T>
{
public:
	HK_FORCE_INLINE hkInplaceArray(bool finish) :
		hkArray<T>(finish)
	{
	}

	HK_FORCE_INLINE hkInplaceArray(bool finish, T *data) :
		hkArray<T>(finish, data)
	{
	}

	HK_FORCE_INLINE hkInplaceArray(T *data, int size) :
		hkArray<T>(data, size)
	{
	}

	HK_FORCE_INLINE ~hkInplaceArray()
	{
	}

	static bool useInternalStorage(int size)
	{
		return N >= size;
	}

	bool usesInternalStorage()
	{
		return useInternalStorage(getCapacity());
	}

	T *getInternalStorage()
	{
		return m_storage;
	}

protected:
	T m_storage[N];
};

/* ---------- streams */

class hkStreambuf :
	public hkReferencedObject
{
public:
	enum SeekWhence
	{
		STREAM_SET = 0,
		STREAM_CUR,
		STREAM_END
	};

	hkStreambuf();

protected:
	class BufArea
	{
	public:
		BufArea();

	private:
		char *m_base;
		int m_used;
		int m_size;
		int m_capacity;
	};

	virtual int sysWrite(char const *buffer, int count) = 0;
	virtual int sysRead(char *buffer, int count) = 0;
	virtual void sysFlush() = 0;
	virtual hkResult sysSeek(long offset, SeekWhence whence);
	virtual int sysTell();
	virtual int sysGetFileSize();

	int m_error;
	BufArea m_readArea;
	BufArea m_writeArea;
};

class hkStringStreambuf :
	public hkStreambuf
{
public:
	hkStringStreambuf();

	char const *getString();

protected:
	virtual int sysWrite(char const *buffer, int count);
	virtual int sysRead(char *buffer, int count);
	virtual void sysFlush();

	hkArray<char> m_writeBuffer;
	hkArray<char> m_readBuffer;
#ifdef _XBOX
	int unknown_44;
#endif
};

class hkOstream :
	public hkBaseObject
{
public:
	hkOstream(hkStreambuf *streambuf);
	virtual ~hkOstream();

	hkOstream &operator<<(char const *string);

protected:
	hkStreambuf *m_streambuf;
};

#endif // HKBASE_HKBASE_H
