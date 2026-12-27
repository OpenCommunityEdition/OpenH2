/* ---------- headers */

#ifdef _XBOX

#include <xtl.h>
#include <xbdm.h>
#include <stdio.h>
#include <time.h>

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/physical_memory_map.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows_debug.h"
#include "cseries/runtime_state.h"
#include "cseries/upload_debug.h"
#include "cseries/xbox_minidump.h"
#include "hs/hs.h"
#include "memory/data.h"
#include "networking/network_memory.h"
#include "saved_games/game_state.h"
#include "tag_files/files.h"

/* ---------- constants */

#define MINIDUMP_SIGNATURE 'PMDM'
#define MINIDUMP_VERSION 42899
#define MINIDUMP_MISC1_PROCESS_ID 0x00000001

#define XBE_IMAGE_SIGNATURE 'HEBX'
#define XBE_IMAGE_BASE 0x10000

#define MAXIMUM_VIRTUAL_ADDRESS ((byte *)(UNSIGNED_LONG_MAX - k_physical_memory_page_size))

enum
{
	k_minidump_implementation_version = 0x600E,
	k_minidump_stream_count = 8,
	k_minidump_module_name_buffer_size = 256,
	k_minidump_system_id_buffer_size = 16,

	/* Not counting the stack, which is written with the thread. */
	k_minidump_memory_region_count = 7,
	k_minidump_module_section_count = 3,

	/* Not a real one. */
	k_minidump_process_id = 0xA5C0B46F,

	k_hs_syntax_data_size = 0x9000 * 20
};

/* The values and structures of the minidump format are those of dbghelp.h, which the Xbox SDK does not have. */

enum MINIDUMP_STREAM_TYPE
{
	UnusedStream = 0,
	ReservedStream0,
	ReservedStream1,
	ThreadListStream,
	ModuleListStream,
	MemoryListStream,
	ExceptionStream,
	SystemInfoStream,
	ThreadExListStream,
	Memory64ListStream,
	CommentStreamA,
	CommentStreamW,
	HandleDataStream,
	FunctionTableStream,
	UnloadedModuleListStream,
	MiscInfoStream
};

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\cseries\\xbox_minidump.cpp"

/* ---------- types */

#pragma pack(push, 4)

typedef ULONG32 RVA;

struct MINIDUMP_LOCATION_DESCRIPTOR
{
	ULONG32 DataSize;
	RVA Rva;
};

struct _MINIDUMP_MEMORY_DESCRIPTOR
{
	ULONG64 StartOfMemoryRange;
	MINIDUMP_LOCATION_DESCRIPTOR Memory;
};
typedef _MINIDUMP_MEMORY_DESCRIPTOR MINIDUMP_MEMORY_DESCRIPTOR;

struct MINIDUMP_HEADER
{
	ULONG32 Signature;
	ULONG32 Version;
	ULONG32 NumberOfStreams;
	RVA StreamDirectoryRva;
	ULONG32 CheckSum;
	ULONG32 TimeDateStamp;
	ULONG64 Flags;
};

struct MINIDUMP_DIRECTORY
{
	ULONG32 StreamType;
	MINIDUMP_LOCATION_DESCRIPTOR Location;
};

struct MINIDUMP_THREAD
{
	ULONG32 ThreadId;
	ULONG32 SuspendCount;
	ULONG32 PriorityClass;
	ULONG32 Priority;
	ULONG64 Teb;
	MINIDUMP_MEMORY_DESCRIPTOR Stack;
	MINIDUMP_LOCATION_DESCRIPTOR ThreadContext;
};

struct VS_FIXEDFILEINFO
{
	DWORD dwSignature;
	DWORD dwStrucVersion;
	DWORD dwFileVersionMS;
	DWORD dwFileVersionLS;
	DWORD dwProductVersionMS;
	DWORD dwProductVersionLS;
	DWORD dwFileFlagsMask;
	DWORD dwFileFlags;
	DWORD dwFileOS;
	DWORD dwFileType;
	DWORD dwFileSubtype;
	DWORD dwFileDateMS;
	DWORD dwFileDateLS;
};

struct MINIDUMP_MODULE
{
	ULONG64 BaseOfImage;
	ULONG32 SizeOfImage;
	ULONG32 CheckSum;
	ULONG32 TimeDateStamp;
	RVA ModuleNameRva;
	VS_FIXEDFILEINFO VersionInfo;
	MINIDUMP_LOCATION_DESCRIPTOR CvRecord;
	MINIDUMP_LOCATION_DESCRIPTOR MiscRecord;
	ULONG64 Reserved0;
	ULONG64 Reserved1;
};

struct MINIDUMP_EXCEPTION
{
	ULONG32 ExceptionCode;
	ULONG32 ExceptionFlags;
	ULONG64 ExceptionRecord;
	ULONG64 ExceptionAddress;
	ULONG32 NumberParameters;
	ULONG32 __unusedAlignment;
	ULONG64 ExceptionInformation[EXCEPTION_MAXIMUM_PARAMETERS];
};

struct MINIDUMP_EXCEPTION_STREAM
{
	ULONG32 ThreadId;
	ULONG32 __alignment;
	MINIDUMP_EXCEPTION ExceptionRecord;
	MINIDUMP_LOCATION_DESCRIPTOR ThreadContext;
};

union CPU_INFORMATION
{
	struct
	{
		ULONG32 VendorId[3];
		ULONG32 VersionInformation;
		ULONG32 FeatureInformation;
		ULONG32 AMDExtendedCpuFeatures;
	} X86CpuInfo;
	struct
	{
		ULONG64 ProcessorFeatures[2];
	} OtherCpuInfo;
};

struct MINIDUMP_SYSTEM_INFO
{
	USHORT ProcessorArchitecture;
	USHORT ProcessorLevel;
	USHORT ProcessorRevision;
	union
	{
		USHORT Reserved0;
		struct
		{
			UCHAR NumberOfProcessors;
			UCHAR ProductType;
		};
	};
	ULONG32 MajorVersion;
	ULONG32 MinorVersion;
	ULONG32 BuildNumber;
	ULONG32 PlatformId;
	RVA CSDVersionRva;
	union
	{
		ULONG32 Reserved1;
		struct
		{
			USHORT SuiteMask;
			USHORT Reserved2;
		};
	};
	CPU_INFORMATION Cpu;
};

struct MINIDUMP_MISC_INFO
{
	ULONG32 SizeOfInfo;
	ULONG32 Flags1;
	ULONG32 ProcessId;
	ULONG32 ProcessCreateTime;
	ULONG32 ProcessUserTime;
	ULONG32 ProcessKernelTime;
};

/* The CONTEXT and FLOATING_SAVE_AREA of Windows: those of the Xbox are different. */

struct s_windows_floating_save_area
{
	DWORD ControlWord;
	DWORD StatusWord;
	DWORD TagWord;
	DWORD ErrorOffset;
	DWORD ErrorSelector;
	DWORD DataOffset;
	DWORD DataSelector;
	BYTE RegisterArea[80];
	DWORD Cr0NpxState;
};

struct s_windows_context
{
	DWORD ContextFlags;
	DWORD Dr0;
	DWORD Dr1;
	DWORD Dr2;
	DWORD Dr3;
	DWORD Dr6;
	DWORD Dr7;
	s_windows_floating_save_area FloatSave;
	DWORD SegGs;
	DWORD SegFs;
	DWORD SegEs;
	DWORD SegDs;
	DWORD Edi;
	DWORD Esi;
	DWORD Ebx;
	DWORD Edx;
	DWORD Ecx;
	DWORD Eax;
	DWORD Ebp;
	DWORD Eip;
	DWORD SegCs;
	DWORD EFlags;
	DWORD Esp;
	DWORD SegSs;
	BYTE ExtendedRegisters[512];
};

#pragma pack(pop)

/* The headers of an executable, which the SDK does not document. */

struct _XBEIMAGE_SECTION
{
	ULONG SectionFlags;
	PVOID VirtualAddress;
	ULONG VirtualSize;
	ULONG PointerToRawData;
	ULONG SizeOfRawData;
	char const *SectionName;
	ULONG SectionReferenceCount;
	USHORT *HeadSharedPageReferenceCount;
	USHORT *TailSharedPageReferenceCount;
	BYTE SectionDigest[20];
};

struct _XBEIMAGE_HEADER
{
	ULONG Signature;
	BYTE EncryptedDigest[256];
	PVOID BaseAddress;
	ULONG SizeOfHeaders;
	ULONG SizeOfImage;
	ULONG SizeOfImageHeader;
	ULONG TimeDateStamp;
	PVOID Certificate;
	ULONG NumberOfSections;
	_XBEIMAGE_SECTION *SectionHeaders;
};

struct s_minidump_information
{
	MINIDUMP_DIRECTORY stream_directory[k_minidump_stream_count];
	long current_stream_index;
	unsigned long exception_code;
	MINIDUMP_MEMORY_DESCRIPTOR stack_memory;
	MINIDUMP_LOCATION_DESCRIPTOR thread_context;
	s_exception_information exception_information;
	FILE *file;
	bool valid;
};

/* ---------- prototypes */

static long minidump_now_support(char const *minidump_file_name, char const *memory_stream_file_name, unsigned long exception_code, _EXCEPTION_POINTERS *exception_pointers);
bool minidump_initialize_file(char const *file_name, s_minidump_information *information);
void minidump_write_header(s_minidump_information *information);
void minidump_write_stream_directory(s_minidump_information *information);
bool minidump_write_thread_list_stream(s_minidump_information *information);
void minidump_write_module_list_stream(s_minidump_information *information);
void minidump_write_module_list_names(s_minidump_information *information, long *out_loaded_module_count);
void minidump_write_module_list_information(s_minidump_information *information, long module_name_rva);
long virtual_memory_committed_page_count(void);
void minidump_write_virtual_memory_stream(char const *file_name);
void minidump_write_memory_list_stream(s_minidump_information *information);
void minidump_write_memory_block(void const *address, long size, s_minidump_information *information, _MINIDUMP_MEMORY_DESCRIPTOR *memory_descriptor);
void minidump_add_module_sections_to_memory_list(_MINIDUMP_MEMORY_DESCRIPTOR *memory_descriptors, s_minidump_information *information);
void minidump_write_exception_stream(s_minidump_information *information);
void minidump_write_system_info_stream(s_minidump_information *information);
void minidump_write_misc_info_stream(s_minidump_information *information);
void minidump_write_unused_stream(s_minidump_information *information);
void minidump_finalize_file(s_minidump_information *information);
long minidump_get_current_file_position(s_minidump_information *information);
bool minidump_set_current_file_position(long position, s_minidump_information *information);
bool minidump_open_file(char const *file_name, s_minidump_information *information);
bool minidump_close_file(s_minidump_information *information);
bool minidump_write(void const *buffer, unsigned int size, s_minidump_information *information);
void report_error(char const *format, ...);
bool ascii_to_wide(char const *ascii, wchar_t *wide, long count);
unsigned long *get_stack_base_address_from_esp(unsigned long const *esp, unsigned long *stack_size);
static _XBEIMAGE_HEADER *minidump_get_xbe_header(void);
__int64 convert_32bit_address_to_64bit_value(void const *address);

/* ---------- globals */

char const *k_xboxkrnl_name = "xboxkrnl.exe";
char const *k_system_id_string = "Xbox";
char const *k_crash_minidump_file_path = "d:\\minidump.dmp";
char const *k_crash_minidump_memory_stream_file_path = "d:\\minidump_memory_stream.stream";

/* ---------- code */

long upload_minidump_start(long maximum_file_count, s_file_reference *out_file_list)
{
	match_assert(THIS_FILE, 169, maximum_file_count>=1);

	file_reference_create_from_path(&out_file_list[0], k_crash_minidump_file_path, false);
	file_reference_create_from_path(&out_file_list[1], k_crash_minidump_memory_stream_file_path, false);

	return 2;
}

void upload_minidump_complete(void)
{
}

long minidump_from_exception(char const *minidump_file_name, char const *memory_stream_file_name, unsigned long exception_code, s_exception_information const *exception_information)
{
	if (minidump_file_name && memory_stream_file_name && exception_information)
	{
		s_minidump_information information = { 0 };

		information.exception_code = exception_code;
		information.exception_information = *exception_information;
		information.current_stream_index = 0;
		information.valid = true;

		if (minidump_initialize_file(minidump_file_name, &information))
		{
			long end_position;

			minidump_write_virtual_memory_stream(memory_stream_file_name);

			minidump_write_header(&information);
			minidump_write_stream_directory(&information);

			minidump_write_system_info_stream(&information);
			information.current_stream_index++;

			if (minidump_write_thread_list_stream(&information))
			{
				information.current_stream_index++;
				minidump_write_module_list_stream(&information);
				information.current_stream_index++;
				minidump_write_exception_stream(&information);
				information.current_stream_index++;
				minidump_write_misc_info_stream(&information);
				information.current_stream_index++;
				minidump_write_memory_list_stream(&information);
				information.current_stream_index++;
				minidump_write_unused_stream(&information);
				information.current_stream_index++;
				minidump_write_unused_stream(&information);
				information.current_stream_index++;
			}

			/* The directory is complete now: write it again. */
			end_position = minidump_get_current_file_position(&information);
			minidump_set_current_file_position(sizeof(MINIDUMP_HEADER), &information);
			minidump_write_stream_directory(&information);
			minidump_set_current_file_position(end_position, &information);

			minidump_finalize_file(&information);
		}
	}

	return EXCEPTION_CONTINUE_EXECUTION;
}

void minidump_now(char const *minidump_file_name, char const *memory_stream_file_name)
{
	__try
	{
		RaiseException(STACK_DUMP_EXCEPTION_CODE, 0, 0, NULL);
	}
	__except (minidump_now_support(minidump_file_name, memory_stream_file_name, GetExceptionCode(), GetExceptionInformation()))
	{
	}
}

static long minidump_now_support(char const *minidump_file_name, char const *memory_stream_file_name, unsigned long exception_code, _EXCEPTION_POINTERS *exception_pointers)
{
	cache_exception_information(exception_pointers);

	return minidump_from_exception(minidump_file_name, memory_stream_file_name, exception_code, get_cached_exception_information());
}

bool minidump_initialize_file(char const *file_name, s_minidump_information *information)
{
	bool success = false;

	if (file_name && information && information->valid)
	{
		success = minidump_open_file(file_name, information);
	}

	return success;
}

void minidump_write_header(s_minidump_information *information)
{
	if (information && information->valid)
	{
		time_t current_time;
		MINIDUMP_HEADER header;

		time(&current_time);

		header.Signature = MINIDUMP_SIGNATURE;
		header.Version = (k_minidump_implementation_version << 16) | MINIDUMP_VERSION;
		header.NumberOfStreams = k_minidump_stream_count;
		header.StreamDirectoryRva = sizeof(header);
		header.CheckSum = 0;
		header.TimeDateStamp = current_time;
		header.Flags = 0;

		minidump_write(&header, sizeof(header), information);
	}
	else
	{
		report_error("failed to write minidump header");
	}
}

void minidump_write_stream_directory(s_minidump_information *information)
{
	if (information && information->valid)
	{
		minidump_write(information->stream_directory, sizeof(information->stream_directory), information);
	}
}

bool minidump_write_thread_list_stream(s_minidump_information *information)
{
	bool success = false;

	if (information && information->valid)
	{
		long stream_index = information->current_stream_index;
		ULONG32 thread_count = 0;
		MINIDUMP_THREAD minidump_thread = { 0 };
		unsigned long current_thread_id = 0;
		HANDLE current_thread_handle = INVALID_HANDLE_VALUE;
		int priority = THREAD_PRIORITY_ERROR_RETURN;
		CONTEXT const *context = &information->exception_information.context;
		s_windows_context minidump_context = { 0 };

		information->stream_directory[stream_index].StreamType = ThreadListStream;
		information->stream_directory[stream_index].Location.Rva = minidump_get_current_file_position(information);
		information->stream_directory[stream_index].Location.DataSize = sizeof(thread_count) + sizeof(minidump_thread);

		thread_count = 1;
		minidump_write(&thread_count, sizeof(thread_count), information);

		current_thread_id = GetCurrentThreadId();
		current_thread_handle = GetCurrentThread();
		priority = GetThreadPriority(current_thread_handle);

		if (priority == THREAD_PRIORITY_ERROR_RETURN)
		{
			report_error("Failed to get thread info for current thread");
		}
		else
		{
			unsigned long stack_size = 0;
			unsigned long const *esp = (unsigned long const *)context->Esp - 1;

			minidump_thread.ThreadId = current_thread_id;
			minidump_thread.Priority = priority;
			minidump_thread.ThreadContext.DataSize = sizeof(minidump_context);
			minidump_thread.ThreadContext.Rva = minidump_get_current_file_position(information) + sizeof(minidump_thread);
			minidump_thread.Stack.StartOfMemoryRange = convert_32bit_address_to_64bit_value(esp);

			get_stack_base_address_from_esp(esp, &stack_size);

			if (stack_size == 0)
			{
				report_error("can't determine where my stack is, exiting...");
			}
			else
			{
				minidump_thread.Stack.Memory.DataSize = stack_size;
				minidump_thread.Stack.Memory.Rva = minidump_thread.ThreadContext.Rva + sizeof(minidump_context);

				information->thread_context.DataSize = minidump_thread.ThreadContext.DataSize;
				information->thread_context.Rva = minidump_thread.ThreadContext.Rva;
				information->stack_memory.StartOfMemoryRange = minidump_thread.Stack.StartOfMemoryRange;
				information->stack_memory.Memory.DataSize = minidump_thread.Stack.Memory.DataSize;
				information->stack_memory.Memory.Rva = minidump_thread.Stack.Memory.Rva;

				minidump_context.ContextFlags = context->ContextFlags;
				minidump_context.FloatSave.ControlWord = context->FloatSave.ControlWord;
				minidump_context.FloatSave.StatusWord = context->FloatSave.StatusWord;
				minidump_context.FloatSave.TagWord = context->FloatSave.TagWord;
				minidump_context.FloatSave.ErrorOffset = context->FloatSave.ErrorOffset;
				minidump_context.FloatSave.ErrorSelector = context->FloatSave.ErrorSelector;
				minidump_context.FloatSave.DataOffset = context->FloatSave.DataOffset;
				minidump_context.FloatSave.DataSelector = context->FloatSave.DataSelector;
				minidump_context.FloatSave.Cr0NpxState = context->FloatSave.Cr0NpxState;
				minidump_context.Edi = context->Edi;
				minidump_context.Esi = context->Esi;
				minidump_context.Ebx = context->Ebx;
				minidump_context.Edx = context->Edx;
				minidump_context.Ecx = context->Ecx;
				minidump_context.Eax = context->Eax;
				minidump_context.Ebp = context->Ebp;
				minidump_context.Eip = context->Eip;
				minidump_context.SegCs = context->SegCs;
				minidump_context.EFlags = context->EFlags;
				minidump_context.Esp = context->Esp;
				minidump_context.SegSs = context->SegSs;
				csmemcpy(minidump_context.ExtendedRegisters, &context->FloatSave, sizeof(minidump_context.ExtendedRegisters));

				minidump_write(&minidump_thread, sizeof(minidump_thread), information);
				minidump_write(&minidump_context, sizeof(minidump_context), information);
				minidump_write(esp, minidump_thread.Stack.Memory.DataSize, information);

				success = true;
			}
		}
	}

	return success;
}

void minidump_write_module_list_stream(s_minidump_information *information)
{
	if (information && information->valid)
	{
		long stream_index = information->current_stream_index;
		long loaded_module_count = 0;
		long module_name_rva = minidump_get_current_file_position(information);
		ULONG32 module_count;

		minidump_write_module_list_names(information, &loaded_module_count);

		information->stream_directory[stream_index].StreamType = ModuleListStream;
		information->stream_directory[stream_index].Location.Rva = minidump_get_current_file_position(information);
		information->stream_directory[stream_index].Location.DataSize = sizeof(module_count) + loaded_module_count * sizeof(MINIDUMP_MODULE);

		module_count = loaded_module_count;
		minidump_write(&module_count, sizeof(module_count), information);

		minidump_write_module_list_information(information, module_name_rva);
	}
}

void minidump_write_module_list_names(s_minidump_information *information, long *out_loaded_module_count)
{
	long loaded_module_count;
	PDM_WALK_MODULES walk_context;
	DMN_MODLOAD loaded_module;
	HRESULT result;

	match_assert(THIS_FILE, 494, out_loaded_module_count);

	loaded_module_count = 0;
	walk_context = NULL;

	while ((result = DmWalkLoadedModules(&walk_context, &loaded_module)) == XBDM_NOERR)
	{
		unsigned long current_module_name_length = strlen(loaded_module.Name);
		ULONG32 module_name_size = 0;
		unsigned long long_name_length = 0;
		char const *module_name = NULL;
		char long_name[k_minidump_module_name_buffer_size];
		wchar_t wide_module_name[k_minidump_module_name_buffer_size];

		match_assert(THIS_FILE, 511, current_module_name_length < k_minidump_module_name_buffer_size);

		DmGetModuleLongName(loaded_module.Name, long_name, &long_name_length);
		if (long_name_length > 0)
		{
			module_name = long_name;
			current_module_name_length = long_name_length;
		}
		else
		{
			module_name = loaded_module.Name;
		}

		ascii_to_wide(module_name, wide_module_name, current_module_name_length);
		wide_module_name[current_module_name_length] = 0;
		current_module_name_length++;

		module_name_size = current_module_name_length * sizeof(wchar_t);
		minidump_write(&module_name_size, sizeof(module_name_size), information);
		minidump_write(wide_module_name, module_name_size, information);

		loaded_module_count++;
	}

	if (result != XBDM_ENDOFLIST)
	{
		report_error("failed to walk loaded modules");
	}

	DmCloseLoadedModules(walk_context);

	*out_loaded_module_count = loaded_module_count;
}

void minidump_write_module_list_information(s_minidump_information *information, long module_name_rva)
{
	PDM_WALK_MODULES walk_context = NULL;
	DMN_MODLOAD loaded_module;
	HRESULT result;

	walk_context = NULL;

	while ((result = DmWalkLoadedModules(&walk_context, &loaded_module)) == XBDM_NOERR)
	{
		MINIDUMP_MODULE minidump_module = { 0 };
		unsigned long long_name_length = 0;
		unsigned long module_name_length = 0;
		char long_name[k_minidump_module_name_buffer_size];

		DmGetModuleLongName(loaded_module.Name, long_name, &long_name_length);
		if (long_name_length > 0)
		{
			minidump_module.BaseOfImage = (unsigned long)loaded_module.BaseAddress;
			module_name_length = long_name_length;
		}
		else
		{
			minidump_module.BaseOfImage = convert_32bit_address_to_64bit_value(loaded_module.BaseAddress);
			module_name_length = strlen(loaded_module.Name);
		}

		minidump_module.ModuleNameRva = module_name_rva;
		module_name_rva += sizeof(ULONG32) + (module_name_length + 1) * sizeof(wchar_t);

		minidump_module.SizeOfImage = loaded_module.Size;
		minidump_module.CheckSum = loaded_module.CheckSum;
		minidump_module.TimeDateStamp = loaded_module.TimeStamp;

		minidump_write(&minidump_module, sizeof(minidump_module), information);
	}

	if (result != XBDM_ENDOFLIST)
	{
		report_error("failed to walk loaded modules");
	}

	DmCloseLoadedModules(walk_context);
}

long virtual_memory_committed_page_count(void)
{
	byte *address = NULL;
	MEMORY_BASIC_INFORMATION memory_information = { 0 };
	long committed_page_count = 0;

	while (address <= MAXIMUM_VIRTUAL_ADDRESS)
	{
		VirtualQuery(address, &memory_information, sizeof(memory_information));

		if (memory_information.State == MEM_COMMIT)
		{
			byte *next_address = (byte *)offset_pointer(memory_information.BaseAddress, memory_information.RegionSize);

			if (next_address > address && next_address <= MAXIMUM_VIRTUAL_ADDRESS)
			{
				address = next_address;
				committed_page_count++;
			}
		}
		else
		{
			address += k_physical_memory_page_size;
		}
	}

	return committed_page_count;
}

void minidump_write_virtual_memory_stream(char const *file_name)
{
	byte *address = NULL;
	long virtual_memory_block_count = virtual_memory_committed_page_count();
	long physical_memory_block_count = physical_memory_get_minidump_count();
	long total_count = virtual_memory_block_count + physical_memory_block_count;
	c_minidump_stream minidump_stream(file_name, total_count);
	MEMORY_BASIC_INFORMATION memory_information = { 0 };

	while (address <= MAXIMUM_VIRTUAL_ADDRESS)
	{
		VirtualQuery(address, &memory_information, sizeof(memory_information));

		if (memory_information.State == MEM_COMMIT)
		{
			byte *next_address = (byte *)offset_pointer(memory_information.BaseAddress, memory_information.RegionSize);

			if (next_address > address && next_address <= MAXIMUM_VIRTUAL_ADDRESS)
			{
				minidump_stream.write_memory_block_to_stream(address, memory_information.RegionSize);
				address = next_address;
			}
		}
		else
		{
			address += k_physical_memory_page_size;
		}
	}

	for (long block_index = 0; block_index < physical_memory_block_count; block_index++)
	{
		unsigned long block_size = 0;
		void *block_address = physical_memory_get_minidump_block(block_index, &block_size);

		if (block_size > 0 && block_address)
		{
			minidump_stream.write_memory_block_to_stream(block_address, block_size);
		}
	}
}

void minidump_write_memory_list_stream(s_minidump_information *information)
{
	if (information && information->valid)
	{
		long stream_index = information->current_stream_index;
		ULONG32 total_memory_regions = 0;
		long starting_position = 0;
		long memory_end_position = 0;
		MINIDUMP_MEMORY_DESCRIPTOR regions[k_minidump_memory_region_count] = { 0 };
		void const *game_state_base_address = NULL;
		long game_state_size = 0;
		void const *runtime_state_base_address = NULL;
		long runtime_state_size = 0;
		void *network_memory_low_address = NULL;
		void *network_memory_high_address = NULL;
		long memory_index = 0;
		void const *tag_cache_base_address = NULL;
		long tag_cache_size = 0;
		void *geometry_cache_base_address = NULL;
		long geometry_cache_size = 0;

		starting_position = minidump_get_current_file_position(information);
		total_memory_regions = k_minidump_memory_region_count + 1;

		information->stream_directory[stream_index].StreamType = MemoryListStream;
		information->stream_directory[stream_index].Location.Rva = starting_position;
		information->stream_directory[stream_index].Location.DataSize = sizeof(total_memory_regions) + total_memory_regions * sizeof(MINIDUMP_MEMORY_DESCRIPTOR);

		/* Leave room for the regions, which are not known yet. */
		minidump_write(&total_memory_regions, sizeof(total_memory_regions), information);
		minidump_write(&information->stack_memory, sizeof(information->stack_memory), information);
		for (long index = 0; index < k_minidump_memory_region_count; index++)
		{
			minidump_write(&regions[index], sizeof(regions[index]), information);
		}

		game_state_base_address = game_state_get_buffer_address(&game_state_size);
		runtime_state_base_address = runtime_state_get_buffer_address(&runtime_state_size);
		network_memory_get_address_range(&network_memory_low_address, &network_memory_high_address);

		memory_index = 0;
		minidump_write_memory_block(game_state_base_address, game_state_size, information, &regions[memory_index]);
		memory_index++;
		minidump_write_memory_block(runtime_state_base_address, runtime_state_size, information, &regions[memory_index]);
		memory_index++;

		tag_cache_base_address = cache_file_globals_get_tag_cache_base_address();
		tag_cache_size = cache_files_get_total_tags_size();
		if (tag_cache_base_address && tag_cache_size > 0)
		{
			minidump_write_memory_block(tag_cache_base_address, tag_cache_size, information, &regions[memory_index]);
			memory_index++;
		}

		geometry_cache_get_base_address_and_size(&geometry_cache_base_address, &geometry_cache_size);
		if (geometry_cache_base_address && geometry_cache_size > 0)
		{
			minidump_write_memory_block(geometry_cache_base_address, geometry_cache_size, information, &regions[memory_index]);
			memory_index++;
		}

		if (g_hs_syntax_data)
		{
			minidump_write_memory_block(g_hs_syntax_data->data, k_hs_syntax_data_size, information, &regions[memory_index]);
			memory_index++;
		}

		if (network_memory_high_address > network_memory_low_address)
		{
			long network_memory_size = (byte *)network_memory_high_address - (byte *)network_memory_low_address;

			minidump_write_memory_block(network_memory_low_address, network_memory_size, information, &regions[memory_index]);
			memory_index++;
		}

		memory_end_position = minidump_get_current_file_position(information);
		minidump_set_current_file_position(starting_position, information);

		minidump_write(&total_memory_regions, sizeof(total_memory_regions), information);
		minidump_write(&information->stack_memory, sizeof(information->stack_memory), information);
		for (long index = 0; index < k_minidump_memory_region_count; index++)
		{
			minidump_write(&regions[index], sizeof(regions[index]), information);
		}

		minidump_set_current_file_position(memory_end_position, information);
	}
}

void minidump_write_memory_block(void const *address, long size, s_minidump_information *information, _MINIDUMP_MEMORY_DESCRIPTOR *memory_descriptor)
{
	if (address && size > 0 && information && information->valid && memory_descriptor)
	{
		if (IsBadReadPtr(address, size))
		{
			memory_descriptor->StartOfMemoryRange = 0;
			memory_descriptor->Memory.Rva = 0;
			memory_descriptor->Memory.DataSize = 0;
		}
		else
		{
			memory_descriptor->StartOfMemoryRange = convert_32bit_address_to_64bit_value(address);
			memory_descriptor->Memory.Rva = minidump_get_current_file_position(information);
			memory_descriptor->Memory.DataSize = size;

			minidump_write(address, size, information);
		}
	}
}

void minidump_add_module_sections_to_memory_list(_MINIDUMP_MEMORY_DESCRIPTOR *memory_descriptors, s_minidump_information *information)
{
	if (memory_descriptors && information && information->valid)
	{
		_XBEIMAGE_HEADER *xbe_header = minidump_get_xbe_header();

		if (xbe_header)
		{
			long descriptor_index = 0;

			for (long section_index = 0, section_count = xbe_header->NumberOfSections; section_index < section_count; section_index++)
			{
				_XBEIMAGE_SECTION *section = &xbe_header->SectionHeaders[section_index];

				if (section->SectionReferenceCount > 0)
				{
					if (strncmp_debug(section->SectionName, ".data", strlen(".data")) == 0
						|| strncmp_debug(section->SectionName, ".data1", strlen(".data1")) == 0
						|| strncmp_debug(section->SectionName, ".rdata", strlen(".rdata")) == 0)
					{
						if (descriptor_index < k_minidump_module_section_count)
						{
							minidump_write_memory_block(section->VirtualAddress, section->VirtualSize, information, &memory_descriptors[descriptor_index]);
							descriptor_index++;
						}
					}
				}
			}
		}
	}
}

void minidump_write_exception_stream(s_minidump_information *information)
{
	if (information && information->valid)
	{
		long stream_index = information->current_stream_index;
		MINIDUMP_EXCEPTION_STREAM exception_stream = { 0 };

		information->stream_directory[stream_index].StreamType = ExceptionStream;
		information->stream_directory[stream_index].Location.Rva = minidump_get_current_file_position(information);
		information->stream_directory[stream_index].Location.DataSize = sizeof(exception_stream);

		exception_stream.ThreadId = GetCurrentThreadId();
		exception_stream.__alignment = 0;
		exception_stream.ExceptionRecord.ExceptionCode = information->exception_information.ExceptionCode;
		exception_stream.ExceptionRecord.ExceptionFlags = information->exception_information.ExceptionFlags;
		exception_stream.ExceptionRecord.ExceptionRecord = 0;
		exception_stream.ExceptionRecord.ExceptionAddress = (unsigned long)information->exception_information.ExceptionAddress;
		exception_stream.ExceptionRecord.NumberParameters = information->exception_information.NumberParameters;
		exception_stream.ExceptionRecord.ExceptionInformation[0] = information->exception_information.ExceptionInformation[0];
		exception_stream.ThreadContext = information->thread_context;

		minidump_write(&exception_stream, sizeof(exception_stream), information);
	}
}

void minidump_write_system_info_stream(s_minidump_information *information)
{
	if (information && information->valid)
	{
		long stream_index = information->current_stream_index;
		MINIDUMP_SYSTEM_INFO minidump_system_info = { 0 };
		ULONG32 system_id_string_size = strlen(k_system_id_string) * sizeof(wchar_t);
		wchar_t wide_string[k_minidump_system_id_buffer_size];

		minidump_system_info.CSDVersionRva = minidump_get_current_file_position(information);
		ascii_to_wide(k_system_id_string, wide_string, strlen(k_system_id_string));
		minidump_write(&system_id_string_size, sizeof(system_id_string_size), information);
		minidump_write(wide_string, system_id_string_size, information);

		information->stream_directory[stream_index].StreamType = SystemInfoStream;
		information->stream_directory[stream_index].Location.Rva = minidump_get_current_file_position(information);
		information->stream_directory[stream_index].Location.DataSize = sizeof(minidump_system_info);

		/* Windows 2000 on a Pentium III. */
		minidump_system_info.ProcessorArchitecture = PROCESSOR_ARCHITECTURE_INTEL;
		minidump_system_info.ProcessorLevel = 6;
		minidump_system_info.ProcessorRevision = 0x080A;
		minidump_system_info.Reserved0 = 0x0101;
		minidump_system_info.Reserved1 = 0;
		minidump_system_info.Reserved2 = 0;
		minidump_system_info.NumberOfProcessors = 1;
		minidump_system_info.ProductType = 1;
		minidump_system_info.MajorVersion = 5;
		minidump_system_info.MinorVersion = 1;
		minidump_system_info.BuildNumber = 4039;
		minidump_system_info.PlatformId = 2;
		minidump_system_info.SuiteMask = 0;
		minidump_system_info.Cpu.X86CpuInfo.VendorId[0] = 'uneG';
		minidump_system_info.Cpu.X86CpuInfo.VendorId[1] = 'Ieni';
		minidump_system_info.Cpu.X86CpuInfo.VendorId[2] = 'letn';
		minidump_system_info.Cpu.X86CpuInfo.VersionInformation = 0x068A;
		minidump_system_info.Cpu.X86CpuInfo.FeatureInformation = 0x0383F9FF;
		minidump_system_info.Cpu.X86CpuInfo.AMDExtendedCpuFeatures = 0;
		minidump_system_info.Cpu.OtherCpuInfo.ProcessorFeatures[0] = 0x49656E69756E6547;
		minidump_system_info.Cpu.OtherCpuInfo.ProcessorFeatures[1] = 0x0000068A6C65746E;

		minidump_write(&minidump_system_info, sizeof(minidump_system_info), information);
	}
}

void minidump_write_misc_info_stream(s_minidump_information *information)
{
	if (information && information->valid)
	{
		long stream_index = information->current_stream_index;
		MINIDUMP_MISC_INFO misc_info = { 0 };

		information->stream_directory[stream_index].StreamType = MiscInfoStream;
		information->stream_directory[stream_index].Location.Rva = minidump_get_current_file_position(information);
		information->stream_directory[stream_index].Location.DataSize = sizeof(misc_info);

		misc_info.SizeOfInfo = sizeof(misc_info);
		misc_info.Flags1 = MINIDUMP_MISC1_PROCESS_ID;
		misc_info.ProcessId = k_minidump_process_id;
		misc_info.ProcessCreateTime = 0;
		misc_info.ProcessUserTime = 0;
		misc_info.ProcessKernelTime = 0;

		minidump_write(&misc_info, sizeof(misc_info), information);
	}
}

void minidump_write_unused_stream(s_minidump_information *information)
{
	if (information && information->valid)
	{
		long stream_index = information->current_stream_index;

		information->stream_directory[stream_index].StreamType = UnusedStream;
		information->stream_directory[stream_index].Location.Rva = 0;
		information->stream_directory[stream_index].Location.DataSize = 0;
	}
}

void minidump_finalize_file(s_minidump_information *information)
{
	if (information && information->valid)
	{
		minidump_close_file(information);
	}
}

long minidump_get_current_file_position(s_minidump_information *information)
{
	long position = NONE;

	if (information && information->valid)
	{
		position = ftell(information->file);
		if (position < 0)
		{
			report_error("failed to get minidump file position");
		}
	}

	return position;
}

bool minidump_set_current_file_position(long position, s_minidump_information *information)
{
	bool success = false;

	if (information && information->valid)
	{
		if (fseek(information->file, position, SEEK_SET) != 0)
		{
			report_error("failed to seek in minidump file");
		}
		else
		{
			success = true;
		}
	}

	return success;
}

bool minidump_open_file(char const *file_name, s_minidump_information *information)
{
	bool success = false;

	if (file_name)
	{
		information->file = fopen(file_name, "wb");
		if (!information->file)
		{
			report_error("failed to open minidump file %s for writing", file_name);
		}
		else
		{
			success = true;
		}
	}

	return success;
}

bool minidump_close_file(s_minidump_information *information)
{
	bool success = false;

	if (information && information->file && information->valid)
	{
		if (fclose(information->file) != 0)
		{
			report_error("failed to close minidump file");
		}
		else
		{
			success = true;
		}
	}

	return success;
}

bool minidump_write(void const *buffer, unsigned int size, s_minidump_information *information)
{
	bool success = false;

	if (buffer && size > 0 && information && information->valid)
	{
		unsigned int bytes_written = fwrite(buffer, 1, size, information->file);

		if (bytes_written != size)
		{
			report_error("failed to write to minidump file");
		}
		else
		{
			success = true;
		}
	}

	return success;
}

void report_error(char const *format, ...)
{
	error(_error_silent, format);
}

bool ascii_to_wide(char const *ascii, wchar_t *wide, long count)
{
	bool success = false;

	if (ascii && wide && count > 0)
	{
		for (long index = 0; index < count; index++)
		{
			wide[index] = ascii[index];
		}
	}

	return success;
}

unsigned long *get_stack_base_address_from_esp(unsigned long const *esp, unsigned long *stack_size)
{
	unsigned long const *stack_start = esp;
	unsigned long const *stack_base = stack_start;

	while (!IsBadReadPtr(stack_base, sizeof(*stack_base)))
	{
		stack_base++;
	}

	*stack_size = (byte const *)stack_base - (byte const *)stack_start;

	return (unsigned long *)stack_base;
}

static _XBEIMAGE_HEADER *minidump_get_xbe_header(void)
{
	_XBEIMAGE_HEADER *xbe_header = (_XBEIMAGE_HEADER *)XBE_IMAGE_BASE;

	return xbe_header->Signature == XBE_IMAGE_SIGNATURE ? xbe_header : NULL;
}

__int64 convert_32bit_address_to_64bit_value(void const *address)
{
	return (long)address;
}

#else

#include "cseries/cseries.h"
#include "cseries/xbox_minidump.h"
#include "tag_files/files.h"

/* ---------- macros */

#define THIS_FILE "\\halo2\\source\\cseries\\xbox_minidump.cpp"

/* ---------- globals */

char const *k_crash_minidump_file_path = ".\\minidump.dmp";
char const *k_crash_minidump_memory_stream_file_path = ".\\debug_memory_stream.stream";

/* ---------- code */

long upload_minidump_start(long maximum_file_count, s_file_reference *out_file_list)
{
	match_assert(THIS_FILE, 23, maximum_file_count>=1);

	file_reference_create_from_path(&out_file_list[0], k_crash_minidump_file_path, false);
	file_reference_create_from_path(&out_file_list[1], k_crash_minidump_memory_stream_file_path, false);

	return 2;
}

void upload_minidump_complete(void)
{
}

#endif
