/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "physics/havok_halo_external.h"
#include "physics/havok_memory.h"
#include "physics/havok_memory_interface.h"
#include "physics/havok_memory_pool.h"
#include "physics/havok_referenced_object.h"
#include "physics/havok_runtime_pool.h"

#include <new>

#include <hkbase/hkBase.h>
#include <hkbase/config/hkConfigMemoryStats.h>
#include <hkbase/memory/hkDefaultMemory.h>
#include <hkbase/memoryclasses/hkMemoryClassesTable.h>

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok_runtime_pool.cpp"

/* HK_ASSERT and HK_ASSERT2 with the original file and line */
#ifdef HK_DEBUG
#define match_hk_assert(file, line, id, a) \
	HK_MULTILINE_MACRO_BEGIN \
		if (!(a)) \
		{ \
			hkError::getInstance().assertMessage("Assert failed", id, #a, file, line); \
		} \
	HK_MULTILINE_MACRO_END

#define match_hk_assert2(file, line, id, a, TEXT) \
	HK_MULTILINE_MACRO_BEGIN \
		if (!(a)) \
		{ \
			char assertBuf[512]; \
			hkOstream ostr(assertBuf, sizeof(assertBuf), true); \
			ostr << #a << "\n"; \
			ostr << TEXT; \
			hkError::getInstance().assertMessage("Assert failed", id, assertBuf, file, line); \
		} \
	HK_MULTILINE_MACRO_END
#else
#define match_hk_assert(file, line, id, a)
#define match_hk_assert2(file, line, id, a, TEXT)
#endif

#define HK_PAGE_ALIGN 64
#define HK_MEMORY_MAX_SMALL_ROW 13
#define HK_MEMORY_MAX_ALL_ROW (HK_MEMORY_MAX_SMALL_ROW+4)
#define HK_MEMORY_MAX_SIZE_SMALL_BLOCK 512
#define HK_MEMORY_MAX_SIZE_LARGE_BLOCK 8192
#define HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS 10
#define HK_MEMORY_SYSTEM_PAGE_SIZE 8192
#define HK_POOL_MEMORY_MAXIMUM_PAGES 118

#define MAGIC_MEMORY_WITH_SIZE 0x2345656

/* ---------- types */

struct hkMemoryElem
{
	hkMemoryElem *m_next;
};

struct hkMemoryPage
{
	hkMemoryPage *m_next;
	hkInt32 m_pad[(HK_PAGE_ALIGN - hkSizeOf(hkMemoryPage *)) / hkSizeOf(hkInt32)];
};

struct hkOSMemoryStats
{
	int m_numPages;
	int m_numSysAllocs;
	int m_sysAllocsSize;
	int m_sysAllocsHighMark;
	int m_sizeOfPages;
	int m_pageClassOverhead;
};

struct hkMemorySizeStatistics
{
	int m_blocks_in_use;

	hkMemorySizeStatistics()
	{
		m_blocks_in_use = 0;
	}
};

struct hkMemorySizeInfo
{
	hkInt32 m_magic;
	hkInt32 m_size;
	hkInt32 m_class;
	hkInt32 m_alignedOffset;
};

class c_runtime_pool :
	public hkMemory
{
public:
	enum e_chopped_allocation_state
	{
		_chopped_allocation_state_in_use = 0,
		_chopped_allocation_state_free,
		_chopped_allocation_state_does_not_exist,

		k_number_of_chopped_allocation_states
	};

	enum
	{
		k_maximum_row_allocations = 0x1800
	};

	struct s_row_debug_allocations
	{
		long allocation_count;
		void *allocations[k_maximum_row_allocations];
		c_static_flags<k_maximum_row_allocations> allocations_in_use;
	};

	c_runtime_pool();
	virtual ~c_runtime_pool();

	virtual void *allocate(int nbytes, HK_MEMORY_CLASS cl);
	virtual void deallocate(void *p);
	virtual void *alignedAllocate(int alignment, int nbytes, HK_MEMORY_CLASS cl);
	virtual void alignedDeallocate(void *p);
	virtual void *allocateChunk(int nbytes, HK_MEMORY_CLASS cl);
	virtual void deallocateChunk(void *p, int nbytes, HK_MEMORY_CLASS cl);
	virtual void printStatistics(hkOstream *c);
	virtual void getStatSynopsis(hkMemoryStatistics *in);

	void memory_is_on_pool_page(void *memory, long size);
	void *record_chopped_allocation(void *allocation, long row, bool in_use);
	void *record_chopped_allocation_state_change(void *allocation, long row, bool new_in_use_state);
	e_chopped_allocation_state get_current_chopped_allocation_state(long row, void *allocation);

protected:
	char *m_current_page_start;
	char *m_current_page_end;
	char *m_current_page_space;
	hkMemoryElem *m_free_list[HK_MEMORY_MAX_ALL_ROW];
	int m_row_to_size_lut[HK_MEMORY_MAX_ALL_ROW];
	char m_small_size_to_row_lut[HK_MEMORY_MAX_SIZE_SMALL_BLOCK + 1];
	int m_large_size_to_row_lut[(HK_MEMORY_MAX_SIZE_LARGE_BLOCK >> HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS)];
	hkOSMemoryStats m_osMemoryStats;
	hkMemorySizeStatistics m_size_statistics[HK_MEMORY_MAX_ALL_ROW];

	HK_FORCE_INLINE int size_to_row(int size);
	HK_FORCE_INLINE void *allocate_and_chop_page(int nbytes, int srcrow);
	HK_FORCE_INLINE void putOnFreeList(void *p, int row);
	void updateStatsAllocate(int nbytes, HK_MEMORY_CLASS cl);
	void updateStatsDeallocate(int nbytes, HK_MEMORY_CLASS cl);
	HK_FORCE_INLINE hkMemoryClassInfo *getInfo(int classID);
	void propogateStatsUp();
	void undoPropogate();
	void printMemoryClassTree(hkOstream *c, int id, int level);

	int getRow(int nbytes)
	{
		return (nbytes <= HK_MEMORY_MAX_SIZE_SMALL_BLOCK)
			? int(m_small_size_to_row_lut[nbytes])
			: m_large_size_to_row_lut[(nbytes - 1) >> HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS];
	}

	enum { STACK_BUFFER_SIZE = 0x4000 };
	char HK_ALIGNED_VARIABLE(m_stackBuffer[STACK_BUFFER_SIZE + 8], 16);

	char HK_ALIGNED_VARIABLE(m_pages[HK_POOL_MEMORY_MAXIMUM_PAGES][HK_MEMORY_SYSTEM_PAGE_SIZE], 16);
	long m_page_count;
	long m_total_row_allocations[HK_MEMORY_MAX_ALL_ROW];
	long m_total_free_row_allocations[HK_MEMORY_MAX_ALL_ROW];
#ifdef DEBUG
	s_row_debug_allocations m_row_debug_allocations[HK_MEMORY_MAX_ALL_ROW];
#endif

	friend bool is_runtime_pool_memory_address(void *address, hkMemory *pool);
	friend void havok_compute_runtime_pool_memory_in_use(s_runtime_pool_memory_usage *runtime_pool_memory_usage, hkMemory *pool);
	friend e_havok_memory_condition_type havok_get_runtime_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
	friend real havok_memory_pool_calculate_used_memory_fraction(hkMemory *pool);
};

/* ---------- prototypes */

static real havok_memory_pool_calculate_used_memory_fraction(hkMemory *pool);

/* ---------- globals */

static long const k_expected_row_block_counts[HK_MEMORY_MAX_ALL_ROW] =
{
	0,
	500,
	1100,
	410,
	45,
	500,
	500,
	250,
	310,
	250,
	1100,
	600,
	20,
	55,
	56,
	10,
	8
};

/* ---------- public code */

void c_runtime_pool::memory_is_on_pool_page(void *memory, long size)
{
#ifdef DEBUG
	match_assert(THIS_FILE, 142, IN_RANGE(m_page_count, 0, HK_POOL_MEMORY_MAXIMUM_PAGES));

	long start = reinterpret_cast<long>(memory);
	long address_end = start + size;
	bool found = false;

	for (long page_index = 0; page_index < m_page_count; page_index++)
	{
		long page_start = reinterpret_cast<long>(m_pages[page_index]);
		long page_end = page_start + HK_MEMORY_SYSTEM_PAGE_SIZE;
		bool const start_in_range = IN_RANGE(start, page_start, page_end - 1);
		bool const end_in_range = (size == 0 && start_in_range) || IN_RANGE(address_end, page_start + 1, page_end);

		match_hk_assert(THIS_FILE, 156, 0x277337bc, start_in_range==end_in_range);

		if (!found)
		{
			found = start_in_range && end_in_range;
		}
		else
		{
			match_hk_assert(THIS_FILE, 164, 0x277337bc, !(start_in_range||end_in_range));
		}
	}

	match_hk_assert(THIS_FILE, 168, 0x277337bc, found);
#endif
}

void *c_runtime_pool::record_chopped_allocation(void *allocation, long row, bool in_use)
{
	match_assert(THIS_FILE, 258, get_current_chopped_allocation_state(row, allocation)==_chopped_allocation_state_does_not_exist);
	match_assert(THIS_FILE, 259, IN_RANGE(row, 0, static_cast<long>(NUMBEROF(m_row_debug_allocations))-1));
	match_assert(THIS_FILE, 260, IN_RANGE(m_row_debug_allocations[row].allocation_count, 0, static_cast<long>(NUMBEROF(m_row_debug_allocations[row].allocations))-1));
	match_assert(THIS_FILE, 261, !m_row_debug_allocations[row].allocations_in_use.test(m_row_debug_allocations[row].allocation_count));

#ifdef DEBUG
	m_row_debug_allocations[row].allocations[m_row_debug_allocations[row].allocation_count] = allocation;
	m_row_debug_allocations[row].allocations_in_use.set(m_row_debug_allocations[row].allocation_count, in_use);
	m_row_debug_allocations[row].allocation_count++;
#endif

	match_assert(THIS_FILE, 268, IN_RANGE(row, 0, static_cast<long>(NUMBEROF(m_total_row_allocations))-1));
	m_total_row_allocations[row]++;

	if (!in_use)
	{
		match_assert(THIS_FILE, 273, IN_RANGE(row, 0, static_cast<long>(NUMBEROF(m_total_free_row_allocations))-1));
		m_total_free_row_allocations[row]++;
	}

	return allocation;
}

void *c_runtime_pool::record_chopped_allocation_state_change(void *allocation, long row, bool new_in_use_state)
{
#ifdef DEBUG
	bool found = false;

	for (long row_allocation_index = 0; row_allocation_index < m_row_debug_allocations[row].allocation_count; row_allocation_index++)
	{
		if (m_row_debug_allocations[row].allocations[row_allocation_index] == allocation)
		{
			match_assert(THIS_FILE, 292, !found);
			match_assert(THIS_FILE, 293, new_in_use_state!=m_row_debug_allocations[row].allocations_in_use.test(row_allocation_index));

			m_row_debug_allocations[row].allocations_in_use.set(row_allocation_index, new_in_use_state);
			found = true;
		}
	}

	match_assert(THIS_FILE, 300, found);
#endif

	match_assert(THIS_FILE, 303, IN_RANGE(row, 0, static_cast<long>(NUMBEROF(m_total_free_row_allocations))-1));
	m_total_free_row_allocations[row] += new_in_use_state ? -1 : 1;
	match_assert(THIS_FILE, 305, IN_RANGE(m_total_free_row_allocations[row], 0, m_total_row_allocations[row]));

	return allocation;
}

#ifdef DEBUG
c_runtime_pool::e_chopped_allocation_state c_runtime_pool::get_current_chopped_allocation_state(long row, void *allocation)
{
	match_assert(THIS_FILE, 315, IN_RANGE(row, 0, static_cast<long>(NUMBEROF(m_row_debug_allocations))-1));
	match_assert(THIS_FILE, 316, IN_RANGE(m_row_debug_allocations[row].allocation_count, 0, static_cast<long>(NUMBEROF(m_row_debug_allocations[row].allocations))));

	e_chopped_allocation_state chopped_allocation_state = _chopped_allocation_state_does_not_exist;

	for (long row_allocation_index = 0; row_allocation_index < m_row_debug_allocations[row].allocation_count; row_allocation_index++)
	{
		if (m_row_debug_allocations[row].allocations[row_allocation_index] == allocation)
		{
			match_assert(THIS_FILE, 324, chopped_allocation_state==_chopped_allocation_state_does_not_exist);

			chopped_allocation_state = m_row_debug_allocations[row].allocations_in_use.test(row_allocation_index) ? _chopped_allocation_state_in_use : _chopped_allocation_state_free;
		}
	}

	return chopped_allocation_state;
}
#endif

HK_FORCE_INLINE int c_runtime_pool::size_to_row(int size)
{
	match_hk_assert(THIS_FILE, 342, 0x2a4ab5b6, size <= HK_MEMORY_MAX_SIZE_LARGE_BLOCK);
	match_hk_assert(THIS_FILE, 343, 0x5dee00b2, HK_MEMORY_MAX_ALL_ROW == 17);

	if (size <= 8) return 1;
	else if (size <= 16) return 2;
	else if (size <= 32) return 3;
	else if (size <= 48) return 4;
	else if (size <= 64) return 5;
	else if (size <= 96) return 6;
	else if (size <= 128) return 7;
	else if (size <= 160) return 8;
	else if (size <= 192) return 9;
	else if (size <= 256) return 10;
	else if (size <= 320) return 11;
	else if (size <= 512) return 12;
	else if (size <= 1024) return 13;
	else if (size <= 2048) return 14;
	else if (size <= 4096) return 15;
	else if (size <= 8192) return 16;
	else
	{
		halo_external_breakpoint();
		return -1;
	}
}

HK_FORCE_INLINE void c_runtime_pool::putOnFreeList(void *p, int row)
{
	memory_is_on_pool_page(p, 8);

	match_hk_assert(THIS_FILE, 372, 0x277337bc, row < HK_MEMORY_MAX_ALL_ROW);
	m_size_statistics[row].m_blocks_in_use--;

	hkMemoryElem *me = static_cast<hkMemoryElem *>(p);
	match_vassert(THIS_FILE, 377, row >= 0 && row < _countof(m_free_list), "row >=0 && row < _countof( m_free_list )");
	me->m_next = m_free_list[row];
	m_free_list[row] = me;
}

HK_FORCE_INLINE void *c_runtime_pool::allocate_and_chop_page(int nbytes, int srcrow)
{
	match_hk_assert(THIS_FILE, 384, 0x5a8f8fbb, nbytes <= HK_MEMORY_MAX_SIZE_LARGE_BLOCK);
	match_assert(THIS_FILE, 385, _tmpl_IN_RANGE<long>(srcrow, 0, static_cast<long>(NUMBEROF(m_row_to_size_lut))-1));

	if (nbytes <= HK_MEMORY_MAX_SIZE_SMALL_BLOCK)
	{
		int row = srcrow;
		int size = m_row_to_size_lut[row];
		int allocated_size = size;

		if (m_current_page_space + size > m_current_page_end)
		{
			if (m_page_count < HK_POOL_MEMORY_MAXIMUM_PAGES)
			{
				char *page = m_pages[m_page_count];
				m_page_count++;

				m_current_page_start = page;
				m_current_page_space = m_current_page_start;
				m_current_page_end = m_current_page_space + HK_MEMORY_SYSTEM_PAGE_SIZE - hkSizeOf(hkMemoryPage);
				m_osMemoryStats.m_numPages++;
			}
			else
			{
				return NULL;
			}
		}

		void *result = static_cast<void *>(m_current_page_space);
		m_current_page_space += size;

		int stats_save = m_size_statistics[row].m_blocks_in_use;
		while (allocated_size < 256)
		{
			if (m_current_page_space + size < m_current_page_end)
			{
				putOnFreeList(record_chopped_allocation(m_current_page_space, row, false), row);
				m_current_page_space += size;
			}
			else
			{
				break;
			}
			allocated_size += size;
		}
		m_size_statistics[row].m_blocks_in_use = stats_save;

		memory_is_on_pool_page(result, nbytes);
		return record_chopped_allocation(result, row, true);
	}
	else
	{
		int row = srcrow;
		int size = m_row_to_size_lut[row];

		if (m_page_count < HK_POOL_MEMORY_MAXIMUM_PAGES)
		{
			char *page = m_pages[m_page_count];
			m_page_count++;
			m_osMemoryStats.m_numPages++;

			char *result = page;
			int stats_save = m_size_statistics[row].m_blocks_in_use;
			char *cur = result + size;

			for (int used = size; used < HK_MEMORY_SYSTEM_PAGE_SIZE; used += size)
			{
				putOnFreeList(record_chopped_allocation(cur, row, false), row);
				cur += size;
			}
			m_size_statistics[row].m_blocks_in_use = stats_save;

			memory_is_on_pool_page(result, nbytes);
			return record_chopped_allocation(result, row, true);
		}
		else
		{
			return NULL;
		}
	}
}

c_runtime_pool::c_runtime_pool()
{
	m_current_page_start = NULL;
	m_current_page_end = NULL;
	m_current_page_space = NULL;
	m_page_count = 0;
	csmemset(m_total_row_allocations, 0, sizeof(m_total_row_allocations));
	csmemset(m_total_free_row_allocations, 0, sizeof(m_total_free_row_allocations));
#ifdef DEBUG
	csmemset(m_row_debug_allocations, 0, sizeof(m_row_debug_allocations));
#endif

	int i;

	for (i = HK_MEMORY_MAX_ALL_ROW - 1; i >= 0; --i)
	{
		m_free_list[i] = NULL;
	}

	for (i = 0; i <= HK_MEMORY_MAX_SIZE_SMALL_BLOCK; ++i)
	{
		int row = size_to_row(i);
		m_small_size_to_row_lut[i] = static_cast<char>(row);
		m_row_to_size_lut[row] = i;
	}
	for (i = 0; i < (HK_MEMORY_MAX_SIZE_LARGE_BLOCK >> HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS); ++i)
	{
		int size = (i + 1) << HK_MEMORY_LARGE_BLOCK_RSHIFT_BITS;
		int row = size_to_row(size);
		m_large_size_to_row_lut[i] = row;
		m_row_to_size_lut[row] = size;
	}

	m_osMemoryStats.m_numPages = 0;
	m_osMemoryStats.m_numSysAllocs = 0;
	m_osMemoryStats.m_sysAllocsSize = 0;
	m_osMemoryStats.m_sysAllocsHighMark = 0;

	m_osMemoryStats.m_sizeOfPages = HK_MEMORY_SYSTEM_PAGE_SIZE;
	m_osMemoryStats.m_pageClassOverhead = hkSizeOf(hkMemoryPage);

	hkUlong alignbuf = HK_NEXT_MULTIPLE_OF(16, reinterpret_cast<hkUlong>(m_stackBuffer));
	setStackArea(reinterpret_cast<char *>(alignbuf), STACK_BUFFER_SIZE);
}

c_runtime_pool::~c_runtime_pool()
{
}

#if HK_CONFIG_MEMORY_STATS == HK_CONFIG_MEMORY_STATS_DISABLED

void c_runtime_pool::printStatistics(hkOstream *c)
{
	match_hk_assert(THIS_FILE, 560, 0x675bd4a3, c!=HK_NULL);
	c->printf("Statistics are disabled, please enable them in hkbase/config/hkConfigMemoryStats.h\n");
}

void c_runtime_pool::updateStatsAllocate(int nbytes, HK_MEMORY_CLASS cl)
{
}

void c_runtime_pool::updateStatsDeallocate(int nbytes, HK_MEMORY_CLASS cl)
{
}

HK_FORCE_INLINE hkMemoryClassInfo *c_runtime_pool::getInfo(int classID)
{
	return (hkMemoryClassInfo *)HK_NULL;
}

void c_runtime_pool::printMemoryClassTree(hkOstream *c, int id, int level)
{
}

#else

HK_FORCE_INLINE void HK_CALL printInfo(hkOstream *c, hkMemoryClassInfo *info, int level)
{
	if (info->m_classStats.m_size_in_use |
		info->m_classStats.m_blocks_in_use |
		info->m_classStats.m_n_allocates |
		info->m_classStats.m_new_size_in_use |
		info->m_classStats.m_n_news |
		info->m_classStats.m_max_size_in_use)
	{
		const int indent = level * 2;
		char buf[30];

		for (int i = 0; i < level; i++)
		{
			hkString::sprintf(&buf[(i << 1)], "--");
		}

		hkString::sprintf(&buf[indent], &info->m_name[16]);
		c->printf("%-20s, %10i, %10i, %10i, %10i, %10i, %10i\n",
			buf,
			info->m_classStats.m_size_in_use,
			info->m_classStats.m_blocks_in_use,
			info->m_classStats.m_n_allocates,
			info->m_classStats.m_new_size_in_use,
			info->m_classStats.m_n_news,
			info->m_classStats.m_max_size_in_use);
	}
}

HK_FORCE_INLINE hkMemoryClassInfo *c_runtime_pool::getInfo(int classID)
{
	hkMemoryClassInfo *info;

	info = &(hkMemoryClassesTable[classID]);

	return info;
}

void c_runtime_pool::printMemoryClassTree(hkOstream *c, int id, int level)
{
	hkMemoryClassInfo *info = getInfo(id);
	printInfo(c, info, level);

	int i = id + 1;
	hkMemoryClassInfo *subInfo = &info[1];

	while (subInfo->m_name != NULL)
	{
		if (subInfo->m_parent == id)
		{
			printMemoryClassTree(c, i, level + 1);
		}
		i++;
		subInfo = &subInfo[1];
	}
}

void c_runtime_pool::printStatistics(hkOstream *c)
{
	match_hk_assert(THIS_FILE, 633, 0x4c53d323, c!=HK_NULL);

	c->printf("\nMemory allocated by the Operating System for the Pool\n");
	c->printf("*****************************************************\n");

	c->printf("page size = %d\n", HK_MEMORY_SYSTEM_PAGE_SIZE + hkSizeOf(hkMemoryPage));
	c->printf("number of pages = %d\n", m_osMemoryStats.m_numPages);

	c->printf("\nMemory allocated by the Operating System outside the Pool\n");
	c->printf("*********************************************************\n");

	c->printf("num allocs, total size, high mark\n");
	c->printf("%10i,%11i,%10i\n",
		m_osMemoryStats.m_numSysAllocs,
		m_osMemoryStats.m_sysAllocsSize,
		m_osMemoryStats.m_sysAllocsHighMark);

	c->printf("\nDetails by type\n");
	c->printf("***************\n");
	c->printf("\n%-20s, %10s, %10s, %10s, %10s, %10s, %10s\n", "type", "block bytes", "blocks", "allocs", "OS bytes", "news", "high mark (block bytes)");

	propogateStatsUp();

	printMemoryClassTree(c, 0, 0);

	undoPropogate();

	c->printf("\nCurrent Memory details by size\n");
	c->printf("******************************\n");

	int size_in_use = 0;

	int blocks[HK_MEMORY_MAX_ALL_ROW];
	c->printf("block size, blocks in use, free blocks, size in use, size not in use\n");
	for (unsigned i = 1; i < HK_MEMORY_MAX_ALL_ROW; i++)
	{
		int free_blocks = 0;
		for (hkMemoryElem *el = m_free_list[i]; el != NULL; el = el->m_next)
		{
			free_blocks++;
		}
		c->printf("%10i,%14i,%12i,%12i,%12i\n",
			m_row_to_size_lut[i],
			m_size_statistics[i].m_blocks_in_use,
			free_blocks,
			m_size_statistics[i].m_blocks_in_use * m_row_to_size_lut[i],
			free_blocks * m_row_to_size_lut[i]);
		size_in_use += m_row_to_size_lut[i] * m_size_statistics[i].m_blocks_in_use;
		blocks[i] = m_size_statistics[i].m_blocks_in_use + free_blocks;
	}

	c->printf("\nPre-allocate source code\n");
	c->printf("************************\n\n");
	c->printf("\t{\n");
	c->printf("\t\tint sizes[] = { 8, 16, 32, 48, 64, 96, 128, 160, 192, 256, 320, 512, 1024, 2048, 4096, 8192, -1 };\n");
	c->printf("\t\tint blocks[] = { ");
	for (unsigned i = 1; i < HK_MEMORY_MAX_ALL_ROW; i++)
	{
		c->printf("%d, ", blocks[i]);
	}
	c->printf("-1 };\n");
	c->printf("\t\thkArray<void*> ptrs;\n");
	c->printf("\t\tint j = 0;\n");
	c->printf("\t\twhile (sizes[j] != -1 )\n");
	c->printf("\t\t{\n");
	c->printf("\t\t\tint i;\n");
	c->printf("\t\t\tfor (i = 0; i < blocks[j]; ++i )\n");
	c->printf("\t\t\t\tptrs.pushBack( hkMemory::getInstance().allocateChunk(sizes[j], HK_MEMORY_CLASS_UNKNOWN ) );\n");
	c->printf("\t\t\tfor (i = 0; i < blocks[j]; ++i )\n");
	c->printf("\t\t\t\thkMemory::getInstance().deallocateChunk(ptrs[i], sizes[j], HK_MEMORY_CLASS_UNKNOWN );\n");
	c->printf("\t\t\tptrs.clear();\n");
	c->printf("\t\t\tj++;\n");
	c->printf("\t\t}\n");
	c->printf("\t}\n");

	c->printf("\nCurrent Memory Usage Summary\n\n");
	c->printf("****************************\n");

	int size_free = (m_osMemoryStats.m_sizeOfPages * m_osMemoryStats.m_numPages) - size_in_use;

	hk_size_t totalOSMemory = ((m_osMemoryStats.m_sizeOfPages + m_osMemoryStats.m_pageClassOverhead) * m_osMemoryStats.m_numPages) +
		m_osMemoryStats.m_sysAllocsSize;

	c->printf("Total memory in pool = %i\n", size_in_use + size_free + m_osMemoryStats.m_pageClassOverhead * m_osMemoryStats.m_numPages);
	c->printf("Unused memory in pool = %i (= %2.3f percent of total)\n", size_free, (((float)size_free) / (size_in_use + size_free)) * 100);
	c->printf("Memory System Overhead = %i\n", m_osMemoryStats.m_pageClassOverhead * m_osMemoryStats.m_numPages);
	c->printf("Total outside Pool   = %i\n\n", m_osMemoryStats.m_sysAllocsSize);
	c->printf("**********************\n");
	c->printf("Total memory (pool and system) = %i\n", totalOSMemory);
}

void c_runtime_pool::updateStatsAllocate(int nbytes, HK_MEMORY_CLASS cl)
{
	hkMemoryClassInfo *info = NULL;

	info = getInfo(cl);

	match_hk_assert2(THIS_FILE, 734, 0x39efcaad, info!=HK_NULL, "Memory class identifier represents unknown class");

	if (nbytes <= HK_MEMORY_MAX_SIZE_LARGE_BLOCK)
	{
		int row = getRow(nbytes);
		int size = m_row_to_size_lut[row];

		info->m_classStats.m_n_allocates++;
		info->m_classStats.m_size_in_use += size;
		info->m_classStats.m_blocks_in_use++;
		if (info->m_classStats.m_size_in_use > info->m_classStats.m_max_size_in_use)
		{
			info->m_classStats.m_max_size_in_use = info->m_classStats.m_size_in_use;
		}
	}
	else
	{
		info->m_classStats.m_n_news += 1;
		info->m_classStats.m_new_size_in_use += nbytes;
		m_osMemoryStats.m_numSysAllocs++;
		m_osMemoryStats.m_sysAllocsSize += nbytes;

		if (m_osMemoryStats.m_sysAllocsSize > m_osMemoryStats.m_sysAllocsHighMark)
		{
			m_osMemoryStats.m_sysAllocsHighMark = m_osMemoryStats.m_sysAllocsSize;
		}
	}
}

void c_runtime_pool::updateStatsDeallocate(int nbytes, HK_MEMORY_CLASS cl)
{
	hkMemoryClassInfo *info = getInfo(cl);

	match_hk_assert2(THIS_FILE, 767, 0x207584f7, info!=HK_NULL, "Memory class identifier represents unknown class");
	if (nbytes <= HK_MEMORY_MAX_SIZE_LARGE_BLOCK)
	{
		int row = getRow(nbytes);
		int size = m_row_to_size_lut[row];

		info->m_classStats.m_size_in_use -= size;
		info->m_classStats.m_blocks_in_use--;
	}
	else
	{
		info->m_classStats.m_new_size_in_use -= nbytes;
		m_osMemoryStats.m_sysAllocsSize -= nbytes;
	}
}

void c_runtime_pool::propogateStatsUp()
{
	for (int i = (HK_MEMORY_CLASS_MAX - 1); i > 0; i--)
	{
		hkMemoryClassInfo *info = getInfo(i);
		hkMemoryClassInfo *superInfo = getInfo(info->m_parent);

		superInfo->m_classStats += info->m_classStats;
	}
}

void c_runtime_pool::undoPropogate()
{
	for (int i = 1; i <= (HK_MEMORY_CLASS_MAX - 1); i++)
	{
		hkMemoryClassInfo *info = getInfo(i);
		hkMemoryClassInfo *superInfo = getInfo(info->m_parent);

		superInfo->m_classStats -= info->m_classStats;
	}
}

#endif

void *c_runtime_pool::allocate(int nbytes, HK_MEMORY_CLASS cl)
{
	match_assert(THIS_FILE, 828, nbytes + hkSizeOf(hkMemorySizeInfo) >= nbytes);

	hkMemorySizeInfo *x = static_cast<hkMemorySizeInfo *>(allocateChunk(nbytes + hkSizeOf(hkMemorySizeInfo), cl));

	if (x)
	{
		x->m_magic = MAGIC_MEMORY_WITH_SIZE;
		x->m_size = (int)nbytes;
		x->m_class = cl;
		return static_cast<void *>(x + 1);
	}
	else
	{
		return NULL;
	}
}

void c_runtime_pool::deallocate(void *p)
{
	match_assert(THIS_FILE, 848, p!=NULL);

	hkMemorySizeInfo *x = static_cast<hkMemorySizeInfo *>(p) - 1;
	match_hk_assert(THIS_FILE, 852, 0x3ecd6554, x->m_magic == MAGIC_MEMORY_WITH_SIZE);
	x->m_magic = 0xdeadbeef;
	deallocateChunk(static_cast<void *>(x),
		x->m_size + hkSizeOf(hkMemorySizeInfo),
		static_cast<HK_MEMORY_CLASS>(x->m_class));
}

void *c_runtime_pool::alignedAllocate(int alignment, int nbytes, HK_MEMORY_CLASS cl)
{
	match_assert(THIS_FILE, 865, alignment + nbytes >= nbytes && alignment+nbytes+hkSizeOf(hkMemorySizeInfo) >= hkSizeOf(hkMemorySizeInfo) && alignment+nbytes+hkSizeOf(hkMemorySizeInfo) < INT_MAX);

	char *unaligned = reinterpret_cast<char *>(allocateChunk(alignment + nbytes + hkSizeOf(hkMemorySizeInfo), cl));

	if (unaligned)
	{
		char *aligned = reinterpret_cast<char *>(HK_NEXT_MULTIPLE_OF(alignment, reinterpret_cast<hkUlong>(unaligned + hkSizeOf(hkMemorySizeInfo))));
		hkMemorySizeInfo *x = reinterpret_cast<hkMemorySizeInfo *>(aligned) - 1;
		x->m_magic = MAGIC_MEMORY_WITH_SIZE;
		x->m_size = nbytes + alignment;
		x->m_class = cl;
		x->m_alignedOffset = (int)(aligned - unaligned);

		return static_cast<void *>(aligned);
	}
	else
	{
		return NULL;
	}
}

void c_runtime_pool::alignedDeallocate(void *p)
{
	match_assert(THIS_FILE, 893, p!=NULL);

	hkMemorySizeInfo *x = static_cast<hkMemorySizeInfo *>(p) - 1;
	match_hk_assert(THIS_FILE, 897, 0x5158bde7, x->m_magic == MAGIC_MEMORY_WITH_SIZE);
	x->m_magic = 0xdeadbeef;

	char *unaligned = reinterpret_cast<char *>(p) - x->m_alignedOffset;

	deallocateChunk(static_cast<void *>(unaligned),
		x->m_size + hkSizeOf(hkMemorySizeInfo),
		static_cast<HK_MEMORY_CLASS>(x->m_class));
}

void *c_runtime_pool::allocateChunk(int nbytes, HK_MEMORY_CLASS cl)
{
	updateStatsAllocate(nbytes, cl);

	if (nbytes >= 0 && nbytes <= HK_MEMORY_MAX_SIZE_LARGE_BLOCK)
	{
		int row = getRow(nbytes);
		m_size_statistics[row].m_blocks_in_use++;

		hkMemoryElem *n = m_free_list[row];
		if (n)
		{
			m_free_list[row] = n->m_next;
			memory_is_on_pool_page(n, nbytes);
			return record_chopped_allocation_state_change(n, row, true);
		}
		return allocate_and_chop_page(nbytes, row);
	}
	else
	{
		return NULL;
	}
}

void c_runtime_pool::deallocateChunk(void *p, int nbytes, HK_MEMORY_CLASS cl)
{
	match_assert(THIS_FILE, 951, p!=NULL);

	updateStatsDeallocate(nbytes, cl);

	if (nbytes >= 0 && nbytes <= HK_MEMORY_MAX_SIZE_LARGE_BLOCK)
	{
		int row = getRow(nbytes);
		putOnFreeList(record_chopped_allocation_state_change(p, row, false), row);
	}
	else
	{
		hkSystemFree(p);
	}
}

void c_runtime_pool::getStatSynopsis(hkMemoryStatistics *in)
{
	in->m_osMemoryTotal = m_osMemoryStats.m_sysAllocsSize;
	in->m_osHighMark = m_osMemoryStats.m_sysAllocsHighMark;

	int size_in_use = 0;

	for (int i = 1; i < HK_MEMORY_MAX_ALL_ROW; i++)
	{
		size_in_use += m_row_to_size_lut[i] * m_size_statistics[i].m_blocks_in_use;
	}

	in->m_poolMemoryTotal = ((m_osMemoryStats.m_sizeOfPages + m_osMemoryStats.m_pageClassOverhead) * m_osMemoryStats.m_numPages);
	in->m_poolMemoryUsed = size_in_use;
}

long calculate_16byte_aligned_runtime_pool_size()
{
	long const size = sizeof(c_runtime_pool);

	return (size + 15) & ~15;
}

hkMemory *initialize_runtime_pool(void *memory)
{
	match_assert(THIS_FILE, 995, static_cast<long>(reinterpret_cast<long>(memory)&0xFFFFFFF0)==reinterpret_cast<long>(memory));

	return new (memory) c_runtime_pool();
}

void dispose_runtime_pool(hkMemory *runtime_pool)
{
	match_assert(THIS_FILE, 1003, runtime_pool!=NULL);

	static_cast<c_runtime_pool *>(runtime_pool)->~c_runtime_pool();
}

bool is_runtime_pool_memory_address(void *address, hkMemory *pool)
{
	c_runtime_pool *runtime_pool = static_cast<c_runtime_pool *>(pool);

	return IN_RANGE((long)address, (long)runtime_pool->m_pages, (long)runtime_pool->m_pages + HK_POOL_MEMORY_MAXIMUM_PAGES * HK_MEMORY_SYSTEM_PAGE_SIZE);
}

void havok_compute_runtime_pool_memory_in_use(s_runtime_pool_memory_usage *runtime_pool_memory_usage, hkMemory *pool)
{
	match_assert(THIS_FILE, 1023, runtime_pool_memory_usage!=NULL);
	match_assert(THIS_FILE, 1024, pool!=NULL);

	c_runtime_pool *runtime_pool = static_cast<c_runtime_pool *>(pool);

	runtime_pool_memory_usage->runtime_memory = calculate_16byte_aligned_runtime_pool_size();
	runtime_pool_memory_usage->total_pages = HK_POOL_MEMORY_MAXIMUM_PAGES;
	runtime_pool_memory_usage->pages_in_use = runtime_pool->m_page_count;
	runtime_pool_memory_usage->page_size = HK_MEMORY_SYSTEM_PAGE_SIZE;
	runtime_pool_memory_usage->current_page_free_bytes = runtime_pool->m_current_page_end - runtime_pool->m_current_page_space + 1;
	runtime_pool_memory_usage->memory_usage_fraction = havok_memory_pool_calculate_used_memory_fraction(pool);
	match_assert(THIS_FILE, 1035, IN_RANGE(runtime_pool_memory_usage->current_page_free_bytes, 0, HK_MEMORY_SYSTEM_PAGE_SIZE));

	runtime_pool_memory_usage->bucket_count = NUMBEROF(runtime_pool_memory_usage->buckets);
#ifdef DEBUG
	for (long row = 1; row < HK_MEMORY_MAX_ALL_ROW; row++)
	{
		long bucket_index = row - 1;

		runtime_pool_memory_usage->buckets[bucket_index].bucket_size = runtime_pool->m_row_to_size_lut[row];
		runtime_pool_memory_usage->buckets[bucket_index].total_elements = runtime_pool->m_row_debug_allocations[row].allocation_count;
		runtime_pool_memory_usage->buckets[bucket_index].elements_in_use = 0;
		runtime_pool_memory_usage->buckets[bucket_index].expected_elements = k_expected_row_block_counts[row];
		for (long allocation_index = 0; allocation_index < runtime_pool->m_row_debug_allocations[row].allocation_count; allocation_index++)
		{
			if (runtime_pool->m_row_debug_allocations[row].allocations_in_use.test(allocation_index))
			{
				runtime_pool_memory_usage->buckets[bucket_index].elements_in_use++;
			}
		}
	}
	runtime_pool_memory_usage->debug_memory_size = sizeof(runtime_pool->m_row_debug_allocations);
#else
	runtime_pool_memory_usage->debug_memory_size = 0;
	csmemset(runtime_pool_memory_usage->buckets, 0, sizeof(runtime_pool_memory_usage->buckets));
#endif
}

e_havok_memory_condition_type havok_get_runtime_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step)
{
	if (pool)
	{
		c_runtime_pool *runtime_pool = static_cast<c_runtime_pool *>(pool);
		real const k_page_memory_threshold = 0.8f;
		real page_fraction = (real)runtime_pool->m_page_count / HK_POOL_MEMORY_MAXIMUM_PAGES;
		e_havok_memory_condition_type havok_memory_condition_type = _havok_memory_condition_type_red;

		if (page_fraction < k_page_memory_threshold)
		{
			real const k_green_memory_threshold = 0.65f;
			real const k_yellow_memory_threshold = 0.75f;
			real const k_orange_memory_threshold = 0.85f;
			real memory_used_fraction = havok_memory_pool_calculate_used_memory_fraction(pool);

			if (memory_used_fraction < k_orange_memory_threshold)
			{
				havok_memory_condition_type = _havok_memory_condition_type_orange;
				if (memory_used_fraction < k_yellow_memory_threshold)
				{
					havok_memory_condition_type = _havok_memory_condition_type_yellow;
					if (memory_used_fraction < k_green_memory_threshold)
					{
						havok_memory_condition_type = _havok_memory_condition_type_green;
					}
				}
			}
		}

		return havok_memory_condition_type;
	}
	else
	{
		return _havok_memory_condition_type_green;
	}
}

/* ---------- private code */

static real havok_memory_pool_calculate_used_memory_fraction(hkMemory *pool)
{
	match_assert(THIS_FILE, 1113, pool!=NULL);

	c_runtime_pool *runtime_pool = static_cast<c_runtime_pool *>(pool);
	long used_large_bytes = 0;

	for (long row_index = HK_MEMORY_MAX_ALL_ROW - 1; row_index >= 1; row_index--)
	{
		long row_bytes = (runtime_pool->m_total_row_allocations[row_index] - runtime_pool->m_total_free_row_allocations[row_index]) * runtime_pool->m_row_to_size_lut[row_index];

		match_assert(THIS_FILE, 1123, row_bytes>=0);
		used_large_bytes += row_bytes;
	}

	return (real)used_large_bytes / (HK_POOL_MEMORY_MAXIMUM_PAGES * HK_MEMORY_SYSTEM_PAGE_SIZE);
}

#ifndef TAG_BUILD
/* Nobody calls these in the game; the names are ours. */
void __stdcall havok_runtime_pool_unused0(long, long, long)
{
}
#endif
