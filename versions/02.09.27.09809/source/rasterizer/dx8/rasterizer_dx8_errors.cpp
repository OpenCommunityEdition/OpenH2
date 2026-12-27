/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "rasterizer/dx8/rasterizer_dx8.h"
#include "rasterizer/dx8/rasterizer_dx8_errors.h"

#include <d3dx8.h>
#include <stdarg.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\rasterizer\\dx8\\rasterizer_dx8_errors.cpp"

/* ---------- public code */

void rasterizer_error(long hr, char const *format, ...)
{
	char const *error_name_string= "<unknown error>";
	char error_line_string[1024];
	char error_desc_string[1024];
	HRESULT result;
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(error_line_string, sizeof(error_line_string), format, arglist);
	va_end(arglist);

	result= D3DXGetErrorStringA(hr, error_desc_string, sizeof(error_desc_string) - 1);
	if (FAILED(result))
	{
		csstrnzcpy(error_desc_string, "<can't get description>", sizeof(error_desc_string));
	}

	switch (hr)
	{
	case D3DERR_WRONGTEXTUREFORMAT:
		error_name_string= "D3DERR_WRONGTEXTUREFORMAT";
		break;
	case D3DERR_UNSUPPORTEDCOLOROPERATION:
		error_name_string= "D3DERR_UNSUPPORTEDCOLOROPERATION";
		break;
	case D3DERR_UNSUPPORTEDCOLORARG:
		error_name_string= "D3DERR_UNSUPPORTEDCOLORARG";
		break;
	case D3DERR_UNSUPPORTEDALPHAOPERATION:
		error_name_string= "D3DERR_UNSUPPORTEDALPHAOPERATION";
		break;
	case D3DERR_UNSUPPORTEDALPHAARG:
		error_name_string= "D3DERR_UNSUPPORTEDALPHAARG";
		break;
	case D3DERR_TOOMANYOPERATIONS:
		error_name_string= "D3DERR_TOOMANYOPERATIONS";
		break;
	case D3DERR_CONFLICTINGTEXTUREFILTER:
		error_name_string= "D3DERR_CONFLICTINGTEXTUREFILTER";
		break;
	case D3DERR_UNSUPPORTEDFACTORVALUE:
		error_name_string= "D3DERR_UNSUPPORTEDFACTORVALUE";
		break;
	case D3DERR_CONFLICTINGRENDERSTATE:
		error_name_string= "D3DERR_CONFLICTINGRENDERSTATE";
		break;
	case D3DERR_UNSUPPORTEDTEXTUREFILTER:
		error_name_string= "D3DERR_UNSUPPORTEDTEXTUREFILTER";
		break;
	case D3DERR_CONFLICTINGTEXTUREPALETTE:
		error_name_string= "D3DERR_CONFLICTINGTEXTUREPALETTE";
		break;
	case D3DERR_DRIVERINTERNALERROR:
		error_name_string= "D3DERR_DRIVERINTERNALERROR";
		break;
	case D3DERR_NOTFOUND:
		error_name_string= "D3DERR_NOTFOUND";
		break;
	case D3DERR_MOREDATA:
		error_name_string= "D3DERR_MOREDATA";
		break;
	case D3DERR_DEVICELOST:
		error_name_string= "D3DERR_DEVICELOST";
		break;
	case D3DERR_DEVICENOTRESET:
		error_name_string= "D3DERR_DEVICENOTRESET";
		break;
	case D3DERR_NOTAVAILABLE:
		error_name_string= "D3DERR_NOTAVAILABLE";
		break;
	case D3DERR_OUTOFVIDEOMEMORY:
		error_name_string= "D3DERR_OUTOFVIDEOMEMORY";
		break;
	case D3DERR_INVALIDDEVICE:
		error_name_string= "D3DERR_INVALIDDEVICE";
		break;
	case D3DERR_INVALIDCALL:
		error_name_string= "D3DERR_INVALIDCALL";
		break;
	case E_FAIL:
		error_name_string= "E_FAIL";
		break;
	case E_INVALIDARG:
		error_name_string= "E_INVALIDARG";
		break;
	case E_OUTOFMEMORY:
		error_name_string= "E_OUTOFMEMORY";
		break;
	}

	error(_error_silent, "%s in %s (code=%d, error=%s)", error_name_string, error_line_string, hr, error_desc_string);

	if (hr == E_OUTOFMEMORY)
	{
		debug_dump_out_of_memory(THIS_FILE, 156);
	}
}
