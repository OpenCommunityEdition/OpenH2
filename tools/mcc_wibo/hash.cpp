/* Source checksum for cl.exe. This compiler requests MD5 for the /c build. */
#include <boost/uuid/detail/md5.hpp>
#include <new>
#include <windows.h>
using Hash = boost::uuids::detail::md5;
extern "C"
{
    int __stdcall hash_create(unsigned provider, unsigned alg, unsigned key, unsigned flags, Hash **hash)
    {
        if (alg != 0x8003)
            return 0;
        void *p = HeapAlloc(GetProcessHeap(), 0, sizeof(Hash));
        if (!p)
            return 0;
        *hash = new (p) Hash();
        return 1;
    }
    int __stdcall hash_destroy(Hash *hash)
    {
        return HeapFree(GetProcessHeap(), 0, hash);
    }
    int __stdcall hash_data(Hash *hash, void *data, unsigned len, unsigned flags)
    {
        hash->process_bytes(data, len);
        return 1;
    }
    int __stdcall hash_param(Hash *hash, unsigned param, unsigned char *data, unsigned *size, unsigned flags)
    {
        if (param == 4 && *size >= 4)
        {
            *(unsigned *)data = 16;
            *size = 4;
            return 1;
        }
        if (param != 2 || (data && *size < 16))
            return 0;
        if (data)
            hash->get_digest(*(Hash::digest_type *)data);
        *size = 16;
        return 1;
    }
}
