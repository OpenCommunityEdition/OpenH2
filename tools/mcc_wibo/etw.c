typedef unsigned long long etw_handle;
__declspec(dllexport) unsigned long __stdcall EventRegister(const void *guid, void *callback, void *context,
                                                            etw_handle *handle)
{
    *handle = 0;
    return 0;
}
__declspec(dllexport) unsigned long __stdcall EventWrite(etw_handle handle, const void *descriptor, unsigned long count,
                                                         const void *data)
{
    return 0;
}
__declspec(dllexport) unsigned long __stdcall EventUnregister(etw_handle handle)
{
    return 0;
}
long __stdcall RegOpenKeyExW(void *a, void *b, int c, int d, void *e)
{
    return 2;
}
long __stdcall RegGetValueW(void *a, void *b, void *c, int d, void *e, void *f, void *g)
{
    return 2;
}
long __stdcall RegCreateKeyExW(void *a, void *b, int c, void *d, int e, int f, void *g, void *h, void *i)
{
    return 5;
}
/* The /c build uses this only when naming its intermediate files. Each invocation
   needs a separate temporary directory. This DLL is for the local compiler only. */
typedef unsigned char byte;

int __stdcall CryptAcquireContextW(unsigned long *provider, char const *container, char const *name, unsigned long type,
                                   unsigned long flags)
{
    *provider = 1;
    return 1;
}

int __stdcall CryptGenRandom(unsigned long provider, unsigned long size, byte *buffer)
{
    unsigned long index;

    for (index = 0; index < size; index++)
    {
        buffer[index] = (byte)(index + 1);
    }
    return 1;
}

int __stdcall CryptReleaseContext(unsigned long provider, unsigned long flags)
{
    return 1;
}
