/* HostX86 c1xx uses the NT directory APIs to find source files. Return one
   FILE_DIRECTORY_INFORMATION record per query using wibo's Win32 APIs. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct
{
    USHORT bytes, max;
    const WCHAR *name;
} UString;
typedef struct
{
    DWORD size;
    HANDLE root;
    UString *path;
} Attr;
typedef struct
{
    LONG status;
    ULONG bytes;
} IoStatus;
typedef struct
{
    HANDLE search;
    unsigned n;
    WCHAR base[MAX_PATH * 2];
} Dir;
typedef struct
{
    DWORD unused[14];
    DWORD attr, length;
    WCHAR name[1];
} Entry;

int __stdcall RtlCreateUnicodeString(UString *s, const WCHAR *input)
{
    unsigned n = 0;
    while (input[n])
        n++;
    s->bytes = n * 2;
    s->max = n * 2 + 2;
    s->name = input;
    return 1;
}

void __stdcall RtlFreeUnicodeString(UString *s)
{
}

LONG __stdcall NtCreateFile(Dir **out, ULONG access, Attr *attr, IoStatus *io, void *alloc, ULONG attrs, ULONG share,
                            ULONG disposition, ULONG options, void *ea, ULONG len)
{
    const WCHAR *s = attr->path->name;
    if (s[0] == L'\\' && s[1] == L'?' && s[2] == L'?' && s[3] == L'\\')
        s += 4;
    Dir *d = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Dir));
    if (!d)
        return 0xc0000017;
    unsigned n = 0;
    while (*s && n < MAX_PATH - 1)
        d->base[n++] = *s++;
    if (*s)
    {
        HeapFree(GetProcessHeap(), 0, d);
        return 0xc0000106;
    }
    if (n && d->base[n - 1] != L'\\' && d->base[n - 1] != L'/')
        d->base[n++] = L'\\';
    d->n = n;
    d->search = INVALID_HANDLE_VALUE;
    *out = d;
    io->bytes = 1;
    return io->status = 0;
}

LONG __stdcall NtClose(Dir *d)
{
    if (d->search != INVALID_HANDLE_VALUE)
        FindClose(d->search);
    HeapFree(GetProcessHeap(), 0, d);
    return 0;
}

LONG __stdcall NtQueryDirectoryFile(Dir *d, void *event, void *apc, void *ctx, IoStatus *io, Entry *entry, ULONG size,
                                    ULONG cls, BOOL single, UString *pattern, BOOL restart)
{
    WIN32_FIND_DATAW file;
    if (size < 64)
        return io->status = 0xc0000023;
    if (restart || d->search == INVALID_HANDLE_VALUE)
    {
        if (d->search != INVALID_HANDLE_VALUE)
            FindClose(d->search);
        const WCHAR *p = pattern ? pattern->name : L"*";
        unsigned n = d->n;
        while (*p && n < MAX_PATH * 2 - 1)
            d->base[n++] = *p++;
        d->base[n] = 0;
        d->search = FindFirstFileW(d->base, &file);
        if (d->search == INVALID_HANDLE_VALUE)
            return io->status = 0x80000006;
    }
    else if (!FindNextFileW(d->search, &file))
        return io->status = 0x80000006;
    unsigned n = 0;
    ZeroMemory(entry, 64);
    while (file.cFileName[n] && 64 + 2 * (n + 1) <= size)
    {
        entry->name[n] = file.cFileName[n];
        ++n;
    }
    if (file.cFileName[n])
        return io->status = 0x80000005;
    entry->attr = file.dwFileAttributes;
    entry->length = n * 2;
    io->bytes = 64 + n * 2;
    return io->status = 0;
}

BOOL WINAPI query_file_info(HANDLE h, FILE_INFO_BY_HANDLE_CLASS cls, LPVOID buf, DWORD size)
{
    SetLastError(ERROR_INVALID_PARAMETER);
    return FALSE;
}

USHORT WINAPI query_depth(PSLIST_HEADER p)
{
    return p->Depth;
}
PSLIST_ENTRY WINAPI flush_list(PSLIST_HEADER p)
{
    PSLIST_ENTRY first = InterlockedPopEntrySList(p);
    while (InterlockedPopEntrySList(p))
    {
    }
    return first;
}

unsigned __cdecl start_thread(void *security, unsigned stack, LPTHREAD_START_ROUTINE entry, void *arg, unsigned flags,
                              DWORD *id)
{
    return (unsigned)CreateThread(security, stack, entry, arg, flags, id);
}
void __cdecl end_thread(unsigned code)
{
    ExitThread(code);
}
