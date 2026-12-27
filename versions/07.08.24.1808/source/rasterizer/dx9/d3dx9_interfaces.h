#ifndef __D3DX9_INTERFACES_H__
#define __D3DX9_INTERFACES_H__
#pragma once

/* What the rasterizer uses of D3DX 9. The header of version 8, which cseries/system_headers.h includes, has the same names: a file that needs this one with that, for other reasons, has to include this one last. */

/* ---------- headers */

#include "rasterizer/dx9/d3d9_interfaces.h"

/* ---------- types */

#ifndef __D3DX8CORE_H__
struct ID3DXBuffer : public IUnknown
{
	STDMETHOD_(void *, GetBufferPointer)(void)= 0;
	STDMETHOD_(DWORD, GetBufferSize)(void)= 0;
};
#endif

enum D3DXIMAGE_FILEFORMAT
{
	D3DXIFF_BMP = 0
};

struct D3DXMACRO;
struct ID3DXConstantTable;
struct ID3DXInclude;

/* ---------- prototypes */

extern "C"
{
	HRESULT WINAPI D3DXSaveSurfaceToFileA(char const *file_name, D3DXIMAGE_FILEFORMAT format, IDirect3DSurface9 *source, PALETTEENTRY const *source_palette, RECT const *source_rect);
	HRESULT WINAPI D3DXSaveSurfaceToFileW(WCHAR const *file_name, D3DXIMAGE_FILEFORMAT format, IDirect3DSurface9 *source, PALETTEENTRY const *source_palette, RECT const *source_rect);
	HRESULT WINAPI D3DXCompileShader(char const *source, UINT source_length, D3DXMACRO const *defines, ID3DXInclude *include, char const *function_name, char const *profile, DWORD flags, ID3DXBuffer **shader, ID3DXBuffer **error_messages, ID3DXConstantTable **constant_table);
#ifndef __D3DX8TEX_H__
	HRESULT WINAPI D3DXLoadSurfaceFromSurface(IDirect3DSurface9 *dest, PALETTEENTRY const *dest_palette, RECT const *dest_rect, IDirect3DSurface9 *source, PALETTEENTRY const *source_palette, RECT const *source_rect, DWORD filter, D3DCOLOR color_key);
#endif
}

#endif // __D3DX9_INTERFACES_H__
