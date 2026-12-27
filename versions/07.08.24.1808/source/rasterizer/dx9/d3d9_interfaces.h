#ifndef __D3D9_INTERFACES_H__
#define __D3D9_INTERFACES_H__
#pragma once

/* What the rasterizer uses of Direct3D 9, declared by hand: only the headers of DirectX 8 are set up. The types that both versions share come from those. Where a
structure of 8 with the same name has other members, ours ends in 9. The methods have to stay in the order of the virtual tables. */

/* ---------- headers */

/* keeps winsock.h out of windows.h, because cseries/system_headers.h takes winsock2.h */
#ifndef _WINSOCKAPI_
#define _WINSOCKAPI_
#endif

#include "cseries/cseries_platform.h"

/* ---------- constants */

#define D3D9_SDK_VERSION 32

#define D3DCREATE_DISABLE_DRIVER_MANAGEMENT 0x00000100L
#define D3DCOLORWRITEENABLE_ALL (D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA)
#define D3DUSAGE_AUTOGENMIPMAP 0x00000400L
#define D3DPRESENTFLAG_DISCARD_DEPTHSTENCIL 0x00000002
#define D3DSTREAMSOURCE_INDEXEDDATA (1<<30)
#define D3DSTREAMSOURCE_INSTANCEDATA (2<<30)
#define D3DDECL_END() { 0xFF, 0, D3DDECLTYPE_UNUSED, 0, 0, 0 }
#define D3DISSUE_END (1<<0)
#define D3DISSUE_BEGIN (1<<1)
#define D3DGETDATA_FLUSH (1<<0)

#define D3DFMT_G16R16 ((D3DFORMAT)34)
#define D3DFMT_A16B16G16R16 ((D3DFORMAT)36)
#define D3DFMT_L16 ((D3DFORMAT)81)
#define D3DFMT_D32F_LOCKABLE ((D3DFORMAT)82)
#define D3DFMT_D24FS8 ((D3DFORMAT)83)
#define D3DFMT_R16F ((D3DFORMAT)111)
#define D3DFMT_G16R16F ((D3DFORMAT)112)
#define D3DFMT_A16B16G16R16F ((D3DFORMAT)113)
#define D3DFMT_R32F ((D3DFORMAT)114)
#define D3DFMT_G32R32F ((D3DFORMAT)115)
#define D3DFMT_A32B32G32R32F ((D3DFORMAT)116)

#define D3DRS_POSITIONDEGREE ((D3DRENDERSTATETYPE)172)
#define D3DRS_NORMALDEGREE ((D3DRENDERSTATETYPE)173)
#define D3DRS_SCISSORTESTENABLE ((D3DRENDERSTATETYPE)174)
#define D3DRS_SLOPESCALEDEPTHBIAS ((D3DRENDERSTATETYPE)175)
#define D3DRS_ANTIALIASEDLINEENABLE ((D3DRENDERSTATETYPE)176)
#define D3DRS_MINTESSELLATIONLEVEL ((D3DRENDERSTATETYPE)178)
#define D3DRS_MAXTESSELLATIONLEVEL ((D3DRENDERSTATETYPE)179)
#define D3DRS_ADAPTIVETESS_X ((D3DRENDERSTATETYPE)180)
#define D3DRS_ADAPTIVETESS_Y ((D3DRENDERSTATETYPE)181)
#define D3DRS_ADAPTIVETESS_Z ((D3DRENDERSTATETYPE)182)
#define D3DRS_ADAPTIVETESS_W ((D3DRENDERSTATETYPE)183)
#define D3DRS_ENABLEADAPTIVETESSELLATION ((D3DRENDERSTATETYPE)184)
#define D3DRS_TWOSIDEDSTENCILMODE ((D3DRENDERSTATETYPE)185)
#define D3DRS_CCW_STENCILFAIL ((D3DRENDERSTATETYPE)186)
#define D3DRS_CCW_STENCILZFAIL ((D3DRENDERSTATETYPE)187)
#define D3DRS_CCW_STENCILPASS ((D3DRENDERSTATETYPE)188)
#define D3DRS_CCW_STENCILFUNC ((D3DRENDERSTATETYPE)189)
#define D3DRS_COLORWRITEENABLE1 ((D3DRENDERSTATETYPE)190)
#define D3DRS_COLORWRITEENABLE2 ((D3DRENDERSTATETYPE)191)
#define D3DRS_COLORWRITEENABLE3 ((D3DRENDERSTATETYPE)192)
#define D3DRS_BLENDFACTOR ((D3DRENDERSTATETYPE)193)
#define D3DRS_SRGBWRITEENABLE ((D3DRENDERSTATETYPE)194)
#define D3DRS_DEPTHBIAS ((D3DRENDERSTATETYPE)195)
#define D3DRS_WRAP8 ((D3DRENDERSTATETYPE)198)
#define D3DRS_WRAP9 ((D3DRENDERSTATETYPE)199)
#define D3DRS_WRAP10 ((D3DRENDERSTATETYPE)200)
#define D3DRS_WRAP11 ((D3DRENDERSTATETYPE)201)
#define D3DRS_WRAP12 ((D3DRENDERSTATETYPE)202)
#define D3DRS_WRAP13 ((D3DRENDERSTATETYPE)203)
#define D3DRS_WRAP14 ((D3DRENDERSTATETYPE)204)
#define D3DRS_WRAP15 ((D3DRENDERSTATETYPE)205)
#define D3DRS_SEPARATEALPHABLENDENABLE ((D3DRENDERSTATETYPE)206)
#define D3DRS_SRCBLENDALPHA ((D3DRENDERSTATETYPE)207)
#define D3DRS_DESTBLENDALPHA ((D3DRENDERSTATETYPE)208)
#define D3DRS_BLENDOPALPHA ((D3DRENDERSTATETYPE)209)

#define D3DBLEND_BLENDFACTOR ((D3DBLEND)14)
#define D3DBLEND_INVBLENDFACTOR ((D3DBLEND)15)

enum D3DSAMPLERSTATETYPE
{
	D3DSAMP_ADDRESSU = 1,
	D3DSAMP_ADDRESSV,
	D3DSAMP_ADDRESSW,
	D3DSAMP_BORDERCOLOR,
	D3DSAMP_MAGFILTER,
	D3DSAMP_MINFILTER,
	D3DSAMP_MIPFILTER,
	D3DSAMP_MIPMAPLODBIAS,
	D3DSAMP_MAXMIPLEVEL,
	D3DSAMP_MAXANISOTROPY,
	D3DSAMP_SRGBTEXTURE,
	D3DSAMP_ELEMENTINDEX,
	D3DSAMP_DMAPOFFSET,
	D3DSAMP_FORCE_DWORD = 0x7FFFFFFF
};

enum D3DDECLTYPE
{
	D3DDECLTYPE_FLOAT1 = 0,
	D3DDECLTYPE_FLOAT2,
	D3DDECLTYPE_FLOAT3,
	D3DDECLTYPE_FLOAT4,
	D3DDECLTYPE_D3DCOLOR,
	D3DDECLTYPE_UBYTE4,
	D3DDECLTYPE_SHORT2,
	D3DDECLTYPE_SHORT4,
	D3DDECLTYPE_UBYTE4N,
	D3DDECLTYPE_SHORT2N,
	D3DDECLTYPE_SHORT4N,
	D3DDECLTYPE_USHORT2N,
	D3DDECLTYPE_USHORT4N,
	D3DDECLTYPE_UDEC3,
	D3DDECLTYPE_DEC3N,
	D3DDECLTYPE_FLOAT16_2,
	D3DDECLTYPE_FLOAT16_4,
	D3DDECLTYPE_UNUSED
};

enum D3DDECLMETHOD
{
	D3DDECLMETHOD_DEFAULT = 0
};

enum D3DDECLUSAGE
{
	D3DDECLUSAGE_POSITION = 0,
	D3DDECLUSAGE_BLENDWEIGHT,
	D3DDECLUSAGE_BLENDINDICES,
	D3DDECLUSAGE_NORMAL,
	D3DDECLUSAGE_PSIZE,
	D3DDECLUSAGE_TEXCOORD,
	D3DDECLUSAGE_TANGENT,
	D3DDECLUSAGE_BINORMAL,
	D3DDECLUSAGE_TESSFACTOR,
	D3DDECLUSAGE_POSITIONT,
	D3DDECLUSAGE_COLOR,
	D3DDECLUSAGE_FOG,
	D3DDECLUSAGE_DEPTH,
	D3DDECLUSAGE_SAMPLE
};

enum D3DQUERYTYPE
{
	D3DQUERYTYPE_VCACHE = 4,
	D3DQUERYTYPE_RESOURCEMANAGER,
	D3DQUERYTYPE_VERTEXSTATS,
	D3DQUERYTYPE_EVENT = 8,
	D3DQUERYTYPE_OCCLUSION,
	D3DQUERYTYPE_TIMESTAMP,
	D3DQUERYTYPE_TIMESTAMPDISJOINT,
	D3DQUERYTYPE_TIMESTAMPFREQ
};

/* ---------- forward declarations */

struct IDirect3D9;
struct IDirect3DDevice9;
struct IDirect3DSurface9;
struct IDirect3DSwapChain9;
struct IDirect3DVolume9;

/* ---------- types */

struct D3DVERTEXELEMENT9
{
	WORD Stream;
	WORD Offset;
	BYTE Type;
	BYTE Method;
	BYTE Usage;
	BYTE UsageIndex;
};

struct D3DSURFACE_DESC9
{
	D3DFORMAT Format;
	D3DRESOURCETYPE Type;
	DWORD Usage;
	D3DPOOL Pool;
	D3DMULTISAMPLE_TYPE MultiSampleType;
	DWORD MultiSampleQuality;
	UINT Width;
	UINT Height;
};

struct D3DVOLUME_DESC9
{
	D3DFORMAT Format;
	D3DRESOURCETYPE Type;
	DWORD Usage;
	D3DPOOL Pool;
	UINT Width;
	UINT Height;
	UINT Depth;
};

struct D3DPRESENT_PARAMETERS9
{
	UINT BackBufferWidth;
	UINT BackBufferHeight;
	D3DFORMAT BackBufferFormat;
	UINT BackBufferCount;
	D3DMULTISAMPLE_TYPE MultiSampleType;
	DWORD MultiSampleQuality;
	D3DSWAPEFFECT SwapEffect;
	HWND hDeviceWindow;
	BOOL Windowed;
	BOOL EnableAutoDepthStencil;
	D3DFORMAT AutoDepthStencilFormat;
	DWORD Flags;
	UINT FullScreen_RefreshRateInHz;
	UINT PresentationInterval;
};

struct D3DVSHADERCAPS2_0
{
	DWORD Caps;
	INT DynamicFlowControlDepth;
	INT NumTemps;
	INT StaticFlowControlDepth;
};

struct D3DPSHADERCAPS2_0
{
	DWORD Caps;
	INT DynamicFlowControlDepth;
	INT NumTemps;
	INT StaticFlowControlDepth;
	INT NumInstructionSlots;
};

struct D3DCAPS9
{
	D3DDEVTYPE DeviceType;
	UINT AdapterOrdinal;
	DWORD Caps;
	DWORD Caps2;
	DWORD Caps3;
	DWORD PresentationIntervals;
	DWORD CursorCaps;
	DWORD DevCaps;
	DWORD PrimitiveMiscCaps;
	DWORD RasterCaps;
	DWORD ZCmpCaps;
	DWORD SrcBlendCaps;
	DWORD DestBlendCaps;
	DWORD AlphaCmpCaps;
	DWORD ShadeCaps;
	DWORD TextureCaps;
	DWORD TextureFilterCaps;
	DWORD CubeTextureFilterCaps;
	DWORD VolumeTextureFilterCaps;
	DWORD TextureAddressCaps;
	DWORD VolumeTextureAddressCaps;
	DWORD LineCaps;
	DWORD MaxTextureWidth;
	DWORD MaxTextureHeight;
	DWORD MaxVolumeExtent;
	DWORD MaxTextureRepeat;
	DWORD MaxTextureAspectRatio;
	DWORD MaxAnisotropy;
	float MaxVertexW;
	float GuardBandLeft;
	float GuardBandTop;
	float GuardBandRight;
	float GuardBandBottom;
	float ExtentsAdjust;
	DWORD StencilCaps;
	DWORD FVFCaps;
	DWORD TextureOpCaps;
	DWORD MaxTextureBlendStages;
	DWORD MaxSimultaneousTextures;
	DWORD VertexProcessingCaps;
	DWORD MaxActiveLights;
	DWORD MaxUserClipPlanes;
	DWORD MaxVertexBlendMatrices;
	DWORD MaxVertexBlendMatrixIndex;
	float MaxPointSize;
	DWORD MaxPrimitiveCount;
	DWORD MaxVertexIndex;
	DWORD MaxStreams;
	DWORD MaxStreamStride;
	DWORD VertexShaderVersion;
	DWORD MaxVertexShaderConst;
	DWORD PixelShaderVersion;
	float PixelShader1xMaxValue;
	DWORD DevCaps2;
	float MaxNpatchTessellationLevel;
	DWORD Reserved5;
	UINT MasterAdapterOrdinal;
	UINT AdapterOrdinalInGroup;
	UINT NumberOfAdaptersInGroup;
	DWORD DeclTypes;
	DWORD NumSimultaneousRTs;
	DWORD StretchRectFilterCaps;
	D3DVSHADERCAPS2_0 VS20Caps;
	D3DPSHADERCAPS2_0 PS20Caps;
	DWORD VertexTextureFilterCaps;
	DWORD MaxVShaderInstructionsExecuted;
	DWORD MaxPShaderInstructionsExecuted;
	DWORD MaxVertexShader30InstructionSlots;
	DWORD MaxPixelShader30InstructionSlots;
};

struct D3DDISPLAYMODEEX
{
	UINT Size;
	UINT Width;
	UINT Height;
	UINT RefreshRate;
	D3DFORMAT Format;
	UINT ScanLineOrdering;
};

struct D3DDISPLAYMODEFILTER
{
	UINT Size;
	D3DFORMAT Format;
	UINT ScanLineOrdering;
};

struct D3DADAPTER_IDENTIFIER9
{
	char Driver[512];
	char Description[512];
	char DeviceName[32];
	LARGE_INTEGER DriverVersion;
	DWORD VendorId;
	DWORD DeviceId;
	DWORD SubSysId;
	DWORD Revision;
	GUID DeviceIdentifier;
	DWORD WHQLLevel;
};

struct IDirect3DResource9 : public IUnknown
{
	STDMETHOD(GetDevice)(IDirect3DDevice9 **device)= 0;
	STDMETHOD(SetPrivateData)(REFGUID guid, void const *data, DWORD size, DWORD flags)= 0;
	STDMETHOD(GetPrivateData)(REFGUID guid, void *data, DWORD *size)= 0;
	STDMETHOD(FreePrivateData)(REFGUID guid)= 0;
	STDMETHOD_(DWORD, SetPriority)(DWORD priority)= 0;
	STDMETHOD_(DWORD, GetPriority)(void)= 0;
	STDMETHOD_(void, PreLoad)(void)= 0;
	STDMETHOD_(D3DRESOURCETYPE, GetType)(void)= 0;
};

struct IDirect3DBaseTexture9 : public IDirect3DResource9
{
	STDMETHOD_(DWORD, SetLOD)(DWORD lod)= 0;
	STDMETHOD_(DWORD, GetLOD)(void)= 0;
	STDMETHOD_(DWORD, GetLevelCount)(void)= 0;
	STDMETHOD(SetAutoGenFilterType)(D3DTEXTUREFILTERTYPE filter)= 0;
	STDMETHOD_(D3DTEXTUREFILTERTYPE, GetAutoGenFilterType)(void)= 0;
	STDMETHOD_(void, GenerateMipSubLevels)(void)= 0;
};

struct IDirect3DTexture9 : public IDirect3DBaseTexture9
{
	STDMETHOD(GetLevelDesc)(UINT level, D3DSURFACE_DESC9 *desc)= 0;
	STDMETHOD(GetSurfaceLevel)(UINT level, IDirect3DSurface9 **surface)= 0;
	STDMETHOD(LockRect)(UINT level, D3DLOCKED_RECT *locked_rect, RECT const *rect, DWORD flags)= 0;
	STDMETHOD(UnlockRect)(UINT level)= 0;
	STDMETHOD(AddDirtyRect)(RECT const *dirty_rect)= 0;
};

struct IDirect3DVolumeTexture9 : public IDirect3DBaseTexture9
{
	STDMETHOD(GetLevelDesc)(UINT level, D3DVOLUME_DESC9 *desc)= 0;
	STDMETHOD(GetVolumeLevel)(UINT level, IDirect3DVolume9 **volume)= 0;
	STDMETHOD(LockBox)(UINT level, D3DLOCKED_BOX *locked_box, D3DBOX const *box, DWORD flags)= 0;
	STDMETHOD(UnlockBox)(UINT level)= 0;
	STDMETHOD(AddDirtyBox)(D3DBOX const *dirty_box)= 0;
};

struct IDirect3DCubeTexture9 : public IDirect3DBaseTexture9
{
	STDMETHOD(GetLevelDesc)(UINT level, D3DSURFACE_DESC9 *desc)= 0;
	STDMETHOD(GetCubeMapSurface)(D3DCUBEMAP_FACES face, UINT level, IDirect3DSurface9 **surface)= 0;
	STDMETHOD(LockRect)(D3DCUBEMAP_FACES face, UINT level, D3DLOCKED_RECT *locked_rect, RECT const *rect, DWORD flags)= 0;
	STDMETHOD(UnlockRect)(D3DCUBEMAP_FACES face, UINT level)= 0;
	STDMETHOD(AddDirtyRect)(D3DCUBEMAP_FACES face, RECT const *dirty_rect)= 0;
};

struct IDirect3DSurface9 : public IDirect3DResource9
{
	STDMETHOD(GetContainer)(REFIID riid, void **container)= 0;
	STDMETHOD(GetDesc)(D3DSURFACE_DESC9 *desc)= 0;
	STDMETHOD(LockRect)(D3DLOCKED_RECT *locked_rect, RECT const *rect, DWORD flags)= 0;
	STDMETHOD(UnlockRect)(void)= 0;
	STDMETHOD(GetDC)(HDC *dc)= 0;
	STDMETHOD(ReleaseDC)(HDC dc)= 0;
};

struct IDirect3DVertexBuffer9 : public IDirect3DResource9
{
	STDMETHOD(Lock)(UINT offset, UINT size, void **data, DWORD flags)= 0;
	STDMETHOD(Unlock)(void)= 0;
	STDMETHOD(GetDesc)(D3DVERTEXBUFFER_DESC *desc)= 0;
};

struct IDirect3DIndexBuffer9 : public IDirect3DResource9
{
	STDMETHOD(Lock)(UINT offset, UINT size, void **data, DWORD flags)= 0;
	STDMETHOD(Unlock)(void)= 0;
	STDMETHOD(GetDesc)(D3DINDEXBUFFER_DESC *desc)= 0;
};

struct IDirect3DVertexDeclaration9 : public IUnknown
{
	STDMETHOD(GetDevice)(IDirect3DDevice9 **device)= 0;
	STDMETHOD(GetDeclaration)(D3DVERTEXELEMENT9 *elements, UINT *element_count)= 0;
};

struct IDirect3DVertexShader9 : public IUnknown
{
	STDMETHOD(GetDevice)(IDirect3DDevice9 **device)= 0;
	STDMETHOD(GetFunction)(void *data, UINT *size)= 0;
};

struct IDirect3DPixelShader9 : public IUnknown
{
	STDMETHOD(GetDevice)(IDirect3DDevice9 **device)= 0;
	STDMETHOD(GetFunction)(void *data, UINT *size)= 0;
};

struct IDirect3DStateBlock9 : public IUnknown
{
	STDMETHOD(GetDevice)(IDirect3DDevice9 **device)= 0;
	STDMETHOD(Capture)(void)= 0;
	STDMETHOD(Apply)(void)= 0;
};

struct IDirect3DQuery9 : public IUnknown
{
	STDMETHOD(GetDevice)(IDirect3DDevice9 **device)= 0;
	STDMETHOD_(D3DQUERYTYPE, GetType)(void)= 0;
	STDMETHOD_(DWORD, GetDataSize)(void)= 0;
	STDMETHOD(Issue)(DWORD issue_flags)= 0;
	STDMETHOD(GetData)(void *data, DWORD size, DWORD get_data_flags)= 0;
};

struct IDirect3D9 : public IUnknown
{
	STDMETHOD(RegisterSoftwareDevice)(void *initialize_function)= 0;
	STDMETHOD_(UINT, GetAdapterCount)(void)= 0;
	STDMETHOD(GetAdapterIdentifier)(UINT adapter, DWORD flags, D3DADAPTER_IDENTIFIER9 *identifier)= 0;
	STDMETHOD_(UINT, GetAdapterModeCount)(UINT adapter, D3DFORMAT format)= 0;
	STDMETHOD(EnumAdapterModes)(UINT adapter, D3DFORMAT format, UINT mode, D3DDISPLAYMODE *display_mode)= 0;
	STDMETHOD(GetAdapterDisplayMode)(UINT adapter, D3DDISPLAYMODE *display_mode)= 0;
	STDMETHOD(CheckDeviceType)(UINT adapter, D3DDEVTYPE device_type, D3DFORMAT adapter_format, D3DFORMAT back_buffer_format, BOOL windowed)= 0;
	STDMETHOD(CheckDeviceFormat)(UINT adapter, D3DDEVTYPE device_type, D3DFORMAT adapter_format, DWORD usage, D3DRESOURCETYPE type, D3DFORMAT check_format)= 0;
	STDMETHOD(CheckDeviceMultiSampleType)(UINT adapter, D3DDEVTYPE device_type, D3DFORMAT surface_format, BOOL windowed, D3DMULTISAMPLE_TYPE type, DWORD *quality_levels)= 0;
	STDMETHOD(CheckDepthStencilMatch)(UINT adapter, D3DDEVTYPE device_type, D3DFORMAT adapter_format, D3DFORMAT target_format, D3DFORMAT depth_stencil_format)= 0;
	STDMETHOD(CheckDeviceFormatConversion)(UINT adapter, D3DDEVTYPE device_type, D3DFORMAT source_format, D3DFORMAT target_format)= 0;
	STDMETHOD(GetDeviceCaps)(UINT adapter, D3DDEVTYPE device_type, D3DCAPS9 *caps)= 0;
	STDMETHOD_(HMONITOR, GetAdapterMonitor)(UINT adapter)= 0;
	STDMETHOD(CreateDevice)(UINT adapter, D3DDEVTYPE device_type, HWND focus_window, DWORD behavior_flags, D3DPRESENT_PARAMETERS9 *parameters, IDirect3DDevice9 **device)= 0;
};

struct IDirect3DDevice9 : public IUnknown
{
	STDMETHOD(TestCooperativeLevel)(void)= 0;
	STDMETHOD_(UINT, GetAvailableTextureMem)(void)= 0;
	STDMETHOD(EvictManagedResources)(void)= 0;
	STDMETHOD(GetDirect3D)(IDirect3D9 **d3d)= 0;
	STDMETHOD(GetDeviceCaps)(D3DCAPS9 *caps)= 0;
	STDMETHOD(GetDisplayMode)(UINT swap_chain, D3DDISPLAYMODE *mode)= 0;
	STDMETHOD(GetCreationParameters)(D3DDEVICE_CREATION_PARAMETERS *parameters)= 0;
	STDMETHOD(SetCursorProperties)(UINT x, UINT y, IDirect3DSurface9 *bitmap)= 0;
	STDMETHOD_(void, SetCursorPosition)(int x, int y, DWORD flags)= 0;
	STDMETHOD_(BOOL, ShowCursor)(BOOL show)= 0;
	STDMETHOD(CreateAdditionalSwapChain)(D3DPRESENT_PARAMETERS9 *parameters, IDirect3DSwapChain9 **swap_chain)= 0;
	STDMETHOD(GetSwapChain)(UINT index, IDirect3DSwapChain9 **swap_chain)= 0;
	STDMETHOD_(UINT, GetNumberOfSwapChains)(void)= 0;
	STDMETHOD(Reset)(D3DPRESENT_PARAMETERS9 *parameters)= 0;
	STDMETHOD(Present)(RECT const *source_rect, RECT const *dest_rect, HWND dest_window, RGNDATA const *dirty_region)= 0;
	STDMETHOD(GetBackBuffer)(UINT swap_chain, UINT index, D3DBACKBUFFER_TYPE type, IDirect3DSurface9 **surface)= 0;
	STDMETHOD(GetRasterStatus)(UINT swap_chain, D3DRASTER_STATUS *status)= 0;
	STDMETHOD(SetDialogBoxMode)(BOOL enable)= 0;
	STDMETHOD_(void, SetGammaRamp)(UINT swap_chain, DWORD flags, D3DGAMMARAMP const *ramp)= 0;
	STDMETHOD_(void, GetGammaRamp)(UINT swap_chain, D3DGAMMARAMP *ramp)= 0;
	STDMETHOD(CreateTexture)(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9 **texture, HANDLE *shared_handle)= 0;
	STDMETHOD(CreateVolumeTexture)(UINT width, UINT height, UINT depth, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DVolumeTexture9 **texture, HANDLE *shared_handle)= 0;
	STDMETHOD(CreateCubeTexture)(UINT edge_length, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DCubeTexture9 **texture, HANDLE *shared_handle)= 0;
	STDMETHOD(CreateVertexBuffer)(UINT length, DWORD usage, DWORD fvf, D3DPOOL pool, IDirect3DVertexBuffer9 **buffer, HANDLE *shared_handle)= 0;
	STDMETHOD(CreateIndexBuffer)(UINT length, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DIndexBuffer9 **buffer, HANDLE *shared_handle)= 0;
	STDMETHOD(CreateRenderTarget)(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD multisample_quality, BOOL lockable, IDirect3DSurface9 **surface, HANDLE *shared_handle)= 0;
	STDMETHOD(CreateDepthStencilSurface)(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD multisample_quality, BOOL discard, IDirect3DSurface9 **surface, HANDLE *shared_handle)= 0;
	STDMETHOD(UpdateSurface)(IDirect3DSurface9 *source, RECT const *source_rect, IDirect3DSurface9 *dest, POINT const *dest_point)= 0;
	STDMETHOD(UpdateTexture)(IDirect3DBaseTexture9 *source, IDirect3DBaseTexture9 *dest)= 0;
	STDMETHOD(GetRenderTargetData)(IDirect3DSurface9 *render_target, IDirect3DSurface9 *dest)= 0;
	STDMETHOD(GetFrontBufferData)(UINT swap_chain, IDirect3DSurface9 *dest)= 0;
	STDMETHOD(StretchRect)(IDirect3DSurface9 *source, RECT const *source_rect, IDirect3DSurface9 *dest, RECT const *dest_rect, D3DTEXTUREFILTERTYPE filter)= 0;
	STDMETHOD(ColorFill)(IDirect3DSurface9 *surface, RECT const *rect, D3DCOLOR color)= 0;
	STDMETHOD(CreateOffscreenPlainSurface)(UINT width, UINT height, D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9 **surface, HANDLE *shared_handle)= 0;
	STDMETHOD(SetRenderTarget)(DWORD index, IDirect3DSurface9 *render_target)= 0;
	STDMETHOD(GetRenderTarget)(DWORD index, IDirect3DSurface9 **render_target)= 0;
	STDMETHOD(SetDepthStencilSurface)(IDirect3DSurface9 *z_stencil)= 0;
	STDMETHOD(GetDepthStencilSurface)(IDirect3DSurface9 **z_stencil)= 0;
	STDMETHOD(BeginScene)(void)= 0;
	STDMETHOD(EndScene)(void)= 0;
	STDMETHOD(Clear)(DWORD count, D3DRECT const *rects, DWORD flags, D3DCOLOR color, float z, DWORD stencil)= 0;
	STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE state, D3DMATRIX const *matrix)= 0;
	STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE state, D3DMATRIX *matrix)= 0;
	STDMETHOD(MultiplyTransform)(D3DTRANSFORMSTATETYPE state, D3DMATRIX const *matrix)= 0;
	STDMETHOD(SetViewport)(D3DVIEWPORT8 const *viewport)= 0;
	STDMETHOD(GetViewport)(D3DVIEWPORT8 *viewport)= 0;
	STDMETHOD(SetMaterial)(D3DMATERIAL8 const *material)= 0;
	STDMETHOD(GetMaterial)(D3DMATERIAL8 *material)= 0;
	STDMETHOD(SetLight)(DWORD index, D3DLIGHT8 const *light)= 0;
	STDMETHOD(GetLight)(DWORD index, D3DLIGHT8 *light)= 0;
	STDMETHOD(LightEnable)(DWORD index, BOOL enable)= 0;
	STDMETHOD(GetLightEnable)(DWORD index, BOOL *enable)= 0;
	STDMETHOD(SetClipPlane)(DWORD index, float const *plane)= 0;
	STDMETHOD(GetClipPlane)(DWORD index, float *plane)= 0;
	STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE state, DWORD value)= 0;
	STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE state, DWORD *value)= 0;
	STDMETHOD(CreateStateBlock)(D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9 **state_block)= 0;
	STDMETHOD(BeginStateBlock)(void)= 0;
	STDMETHOD(EndStateBlock)(IDirect3DStateBlock9 **state_block)= 0;
	STDMETHOD(SetClipStatus)(D3DCLIPSTATUS8 const *clip_status)= 0;
	STDMETHOD(GetClipStatus)(D3DCLIPSTATUS8 *clip_status)= 0;
	STDMETHOD(GetTexture)(DWORD stage, IDirect3DBaseTexture9 **texture)= 0;
	STDMETHOD(SetTexture)(DWORD stage, IDirect3DBaseTexture9 *texture)= 0;
	STDMETHOD(GetTextureStageState)(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD *value)= 0;
	STDMETHOD(SetTextureStageState)(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value)= 0;
	STDMETHOD(GetSamplerState)(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD *value)= 0;
	STDMETHOD(SetSamplerState)(DWORD sampler, D3DSAMPLERSTATETYPE type, DWORD value)= 0;
	STDMETHOD(ValidateDevice)(DWORD *pass_count)= 0;
	STDMETHOD(SetPaletteEntries)(UINT palette_number, PALETTEENTRY const *entries)= 0;
	STDMETHOD(GetPaletteEntries)(UINT palette_number, PALETTEENTRY *entries)= 0;
	STDMETHOD(SetCurrentTexturePalette)(UINT palette_number)= 0;
	STDMETHOD(GetCurrentTexturePalette)(UINT *palette_number)= 0;
	STDMETHOD(SetScissorRect)(RECT const *rect)= 0;
	STDMETHOD(GetScissorRect)(RECT *rect)= 0;
	STDMETHOD(SetSoftwareVertexProcessing)(BOOL software)= 0;
	STDMETHOD_(BOOL, GetSoftwareVertexProcessing)(void)= 0;
	STDMETHOD(SetNPatchMode)(float segments)= 0;
	STDMETHOD_(float, GetNPatchMode)(void)= 0;
	STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE type, UINT start_vertex, UINT primitive_count)= 0;
	STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE type, INT base_vertex_index, UINT min_vertex_index, UINT vertex_count, UINT start_index, UINT primitive_count)= 0;
	STDMETHOD(DrawPrimitiveUP)(D3DPRIMITIVETYPE type, UINT primitive_count, void const *vertex_data, UINT vertex_stride)= 0;
	STDMETHOD(DrawIndexedPrimitiveUP)(D3DPRIMITIVETYPE type, UINT min_vertex_index, UINT vertex_count, UINT primitive_count, void const *index_data, D3DFORMAT index_format, void const *vertex_data, UINT vertex_stride)= 0;
	STDMETHOD(ProcessVertices)(UINT source_start_index, UINT dest_index, UINT vertex_count, IDirect3DVertexBuffer9 *dest_buffer, IDirect3DVertexDeclaration9 *declaration, DWORD flags)= 0;
	STDMETHOD(CreateVertexDeclaration)(D3DVERTEXELEMENT9 const *elements, IDirect3DVertexDeclaration9 **declaration)= 0;
	STDMETHOD(SetVertexDeclaration)(IDirect3DVertexDeclaration9 *declaration)= 0;
	STDMETHOD(GetVertexDeclaration)(IDirect3DVertexDeclaration9 **declaration)= 0;
	STDMETHOD(SetFVF)(DWORD fvf)= 0;
	STDMETHOD(GetFVF)(DWORD *fvf)= 0;
	STDMETHOD(CreateVertexShader)(DWORD const *function, IDirect3DVertexShader9 **shader)= 0;
	STDMETHOD(SetVertexShader)(IDirect3DVertexShader9 *shader)= 0;
	STDMETHOD(GetVertexShader)(IDirect3DVertexShader9 **shader)= 0;
	STDMETHOD(SetVertexShaderConstantF)(UINT start_register, float const *data, UINT vector4f_count)= 0;
	STDMETHOD(GetVertexShaderConstantF)(UINT start_register, float *data, UINT vector4f_count)= 0;
	STDMETHOD(SetVertexShaderConstantI)(UINT start_register, int const *data, UINT vector4i_count)= 0;
	STDMETHOD(GetVertexShaderConstantI)(UINT start_register, int *data, UINT vector4i_count)= 0;
	STDMETHOD(SetVertexShaderConstantB)(UINT start_register, BOOL const *data, UINT bool_count)= 0;
	STDMETHOD(GetVertexShaderConstantB)(UINT start_register, BOOL *data, UINT bool_count)= 0;
	STDMETHOD(SetStreamSource)(UINT stream_number, IDirect3DVertexBuffer9 *buffer, UINT offset, UINT stride)= 0;
	STDMETHOD(GetStreamSource)(UINT stream_number, IDirect3DVertexBuffer9 **buffer, UINT *offset, UINT *stride)= 0;
	STDMETHOD(SetStreamSourceFreq)(UINT stream_number, UINT setting)= 0;
	STDMETHOD(GetStreamSourceFreq)(UINT stream_number, UINT *setting)= 0;
	STDMETHOD(SetIndices)(IDirect3DIndexBuffer9 *indices)= 0;
	STDMETHOD(GetIndices)(IDirect3DIndexBuffer9 **indices)= 0;
	STDMETHOD(CreatePixelShader)(DWORD const *function, IDirect3DPixelShader9 **shader)= 0;
	STDMETHOD(SetPixelShader)(IDirect3DPixelShader9 *shader)= 0;
	STDMETHOD(GetPixelShader)(IDirect3DPixelShader9 **shader)= 0;
	STDMETHOD(SetPixelShaderConstantF)(UINT start_register, float const *data, UINT vector4f_count)= 0;
	STDMETHOD(GetPixelShaderConstantF)(UINT start_register, float *data, UINT vector4f_count)= 0;
	STDMETHOD(SetPixelShaderConstantI)(UINT start_register, int const *data, UINT vector4i_count)= 0;
	STDMETHOD(GetPixelShaderConstantI)(UINT start_register, int *data, UINT vector4i_count)= 0;
	STDMETHOD(SetPixelShaderConstantB)(UINT start_register, BOOL const *data, UINT bool_count)= 0;
	STDMETHOD(GetPixelShaderConstantB)(UINT start_register, BOOL *data, UINT bool_count)= 0;
	STDMETHOD(DrawRectPatch)(UINT handle, float const *segment_counts, D3DRECTPATCH_INFO const *info)= 0;
	STDMETHOD(DrawTriPatch)(UINT handle, float const *segment_counts, D3DTRIPATCH_INFO const *info)= 0;
	STDMETHOD(DeletePatch)(UINT handle)= 0;
	STDMETHOD(CreateQuery)(D3DQUERYTYPE type, IDirect3DQuery9 **query)= 0;
};

struct IDirect3DDevice9Ex : public IDirect3DDevice9
{
	STDMETHOD(SetConvolutionMonoKernel)(UINT width, UINT height, float *rows, float *columns)= 0;
	STDMETHOD(ComposeRects)(IDirect3DSurface9 *source, IDirect3DSurface9 *dest, IDirect3DVertexBuffer9 *source_rect_descs, UINT rect_count, IDirect3DVertexBuffer9 *dest_rect_descs, DWORD operation, INT x_offset, INT y_offset)= 0;
	STDMETHOD(PresentEx)(RECT const *source_rect, RECT const *dest_rect, HWND dest_window, RGNDATA const *dirty_region, DWORD flags)= 0;
	STDMETHOD(GetGPUThreadPriority)(INT *priority)= 0;
	STDMETHOD(SetGPUThreadPriority)(INT priority)= 0;
	STDMETHOD(WaitForVBlank)(UINT swap_chain)= 0;
	STDMETHOD(CheckResourceResidency)(IDirect3DResource9 **resources, UINT32 resource_count)= 0;
	STDMETHOD(SetMaximumFrameLatency)(UINT max_latency)= 0;
	STDMETHOD(GetMaximumFrameLatency)(UINT *max_latency)= 0;
	STDMETHOD(CheckDeviceState)(HWND dest_window)= 0;
	STDMETHOD(CreateRenderTargetEx)(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD multisample_quality, BOOL lockable, IDirect3DSurface9 **surface, HANDLE *shared_handle, DWORD usage)= 0;
	STDMETHOD(CreateOffscreenPlainSurfaceEx)(UINT width, UINT height, D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9 **surface, HANDLE *shared_handle, DWORD usage)= 0;
	STDMETHOD(CreateDepthStencilSurfaceEx)(UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE multisample, DWORD multisample_quality, BOOL discard, IDirect3DSurface9 **surface, HANDLE *shared_handle, DWORD usage)= 0;
	STDMETHOD(ResetEx)(D3DPRESENT_PARAMETERS9 *parameters, D3DDISPLAYMODEEX *fullscreen_display_mode)= 0;
	STDMETHOD(GetDisplayModeEx)(UINT swap_chain, D3DDISPLAYMODEEX *mode, UINT *rotation)= 0;
};

struct IDirect3D9Ex : public IDirect3D9
{
	STDMETHOD_(UINT, GetAdapterModeCountEx)(UINT adapter, D3DDISPLAYMODEFILTER const *filter)= 0;
	STDMETHOD(EnumAdapterModesEx)(UINT adapter, D3DDISPLAYMODEFILTER const *filter, UINT mode, D3DDISPLAYMODEEX *display_mode)= 0;
	STDMETHOD(GetAdapterDisplayModeEx)(UINT adapter, D3DDISPLAYMODEEX *display_mode, UINT *rotation)= 0;
	STDMETHOD(CreateDeviceEx)(UINT adapter, D3DDEVTYPE device_type, HWND focus_window, DWORD behavior_flags, D3DPRESENT_PARAMETERS9 *parameters, D3DDISPLAYMODEEX *fullscreen_display_mode, IDirect3DDevice9Ex **device)= 0;
	STDMETHOD(GetAdapterLUID)(UINT adapter, LUID *luid)= 0;
};

/* ---------- prototypes */

extern "C"
{
	IDirect3D9 *WINAPI Direct3DCreate9(UINT sdk_version);
	HRESULT WINAPI Direct3DCreate9Ex(UINT sdk_version, IDirect3D9Ex **d3d);
}

#endif // __D3D9_INTERFACES_H__
