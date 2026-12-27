#pragma once

#include "rasterizer_dx11.h"

struct ID3D11ShaderResourceView;
struct ID3D11VertexShader;
struct ID3D11SamplerState;
struct ID3D11InputLayout;
struct ID3D11ClassInstance;
struct ID3D11PixelShader;
struct ID3D11Resource;
enum { D3D11_MAP_READ = 1, D3D11_MAP_WRITE = 2 };

struct D3D11_MAPPED_SUBRESOURCE
{
	void *pData;
	UINT RowPitch;
	UINT DepthPitch;
};

struct ID3D11DeviceChild : IUnknown
{
	virtual void GetDevice(ID3D11Device **) = 0;
	virtual HRESULT GetPrivateData(REFGUID, UINT *, void *) = 0;
	virtual HRESULT SetPrivateData(REFGUID, UINT, void const *) = 0;
	virtual HRESULT SetPrivateDataInterface(REFGUID, IUnknown const *) = 0;
};

struct ID3D11PixelShader : ID3D11DeviceChild {};
struct ID3D11VertexShader : ID3D11DeviceChild {};

struct ID3D11Resource : ID3D11DeviceChild
{
	virtual void GetType(UINT *) = 0;
	virtual void SetEvictionPriority(UINT) = 0;
	virtual UINT GetEvictionPriority(void) = 0;
};

struct ID3D11View : ID3D11DeviceChild
{
	virtual void GetResource(ID3D11Resource **) = 0;
};

struct ID3D11ShaderResourceView : ID3D11View
{
	virtual void GetDesc(D3D11_SHADER_RESOURCE_VIEW_DESC *) = 0;
};

struct ID3D11Asynchronous;
struct ID3D11Predicate;
struct ID3D11BlendState;
struct ID3D11DepthStencilState;
struct ID3D11RasterizerState;
struct D3D11_BOX;
struct ID3D11CommandList;
struct ID3D11HullShader;
struct ID3D11DomainShader;
struct ID3D11ComputeShader;

struct D3D11_VIEWPORT
{
	float TopLeftX;
	float TopLeftY;
	float Width;
	float Height;
	float MinDepth;
	float MaxDepth;
};

struct ID3D11DeviceContext : ID3D11DeviceChild
{
	virtual void VSSetConstantBuffers(UINT, UINT, ID3D11Buffer *const *) = 0;
	virtual void PSSetShaderResources(UINT, UINT, ID3D11ShaderResourceView *const *) = 0;
	virtual void PSSetShader(ID3D11PixelShader *, ID3D11ClassInstance *const *, UINT) = 0;
	virtual void PSSetSamplers(UINT, UINT, ID3D11SamplerState *const *) = 0;
	virtual void VSSetShader(ID3D11VertexShader *, ID3D11ClassInstance *const *, UINT) = 0;
	virtual void DrawIndexed(UINT, UINT, INT) = 0;
	virtual void Draw(UINT, UINT) = 0;
	virtual HRESULT Map(ID3D11Resource *, UINT, UINT, UINT, D3D11_MAPPED_SUBRESOURCE *) = 0;
	virtual void Unmap(ID3D11Resource *, UINT) = 0;
	virtual void PSSetConstantBuffers(UINT, UINT, ID3D11Buffer *const *) = 0;
	virtual void IASetInputLayout(ID3D11InputLayout *) = 0;
	virtual void IASetVertexBuffers(UINT, UINT, ID3D11Buffer *const *, UINT const *, UINT const *) = 0;
	virtual void IASetIndexBuffer(ID3D11Buffer *, UINT, UINT) = 0;
	virtual void DrawIndexedInstanced(UINT, UINT, UINT, INT, UINT) = 0;
	virtual void DrawInstanced(UINT, UINT, UINT, UINT) = 0;
	virtual void GSSetConstantBuffers(UINT, UINT, ID3D11Buffer *const *) = 0;
	virtual void GSSetShader(ID3D11GeometryShader *, ID3D11ClassInstance *const *, UINT) = 0;
	virtual void IASetPrimitiveTopology(UINT) = 0;
	virtual void VSSetShaderResources(UINT, UINT, ID3D11ShaderResourceView *const *) = 0;
	virtual void VSSetSamplers(UINT, UINT, ID3D11SamplerState *const *) = 0;
	virtual void Begin(ID3D11Asynchronous *) = 0;
	virtual void End(ID3D11Asynchronous *) = 0;
	virtual HRESULT GetData(ID3D11Asynchronous *, void *, UINT, UINT) = 0;
	virtual void SetPredication(ID3D11Predicate *, BOOL) = 0;
	virtual void GSSetShaderResources(UINT, UINT, ID3D11ShaderResourceView *const *) = 0;
	virtual void GSSetSamplers(UINT, UINT, ID3D11SamplerState *const *) = 0;
	virtual void OMSetRenderTargets(UINT, ID3D11RenderTargetView *const *, ID3D11DepthStencilView *) = 0;
	virtual void OMSetRenderTargetsAndUnorderedAccessViews(UINT, ID3D11RenderTargetView *const *, ID3D11DepthStencilView *, UINT, UINT, ID3D11UnorderedAccessView *const *, UINT const *) = 0;
	virtual void OMSetBlendState(ID3D11BlendState *, float const *, UINT) = 0;
	virtual void OMSetDepthStencilState(ID3D11DepthStencilState *, UINT) = 0;
	virtual void SOSetTargets(UINT, ID3D11Buffer *const *, UINT const *) = 0;
	virtual void DrawAuto(void) = 0;
	virtual void DrawIndexedInstancedIndirect(ID3D11Buffer *, UINT) = 0;
	virtual void DrawInstancedIndirect(ID3D11Buffer *, UINT) = 0;
	virtual void Dispatch(UINT, UINT, UINT) = 0;
	virtual void DispatchIndirect(ID3D11Buffer *, UINT) = 0;
	virtual void RSSetState(ID3D11RasterizerState *) = 0;
	virtual void RSSetViewports(UINT, D3D11_VIEWPORT const *) = 0;
	virtual void RSSetScissorRects(UINT, RECT const *) = 0;
	virtual void CopySubresourceRegion(ID3D11Resource *, UINT, UINT, UINT, UINT, ID3D11Resource *, UINT, D3D11_BOX const *) = 0;
	virtual void CopyResource(ID3D11Resource *, ID3D11Resource *) = 0;
	virtual void UpdateSubresource(ID3D11Resource *, UINT, D3D11_BOX const *, void const *, UINT, UINT) = 0;
	virtual void CopyStructureCount(ID3D11Buffer *, UINT, ID3D11UnorderedAccessView *) = 0;
	virtual void ClearRenderTargetView(ID3D11RenderTargetView *, float const *) = 0;
	virtual void ClearUnorderedAccessViewUint(ID3D11UnorderedAccessView *, UINT const *) = 0;
	virtual void ClearUnorderedAccessViewFloat(ID3D11UnorderedAccessView *, float const *) = 0;
	virtual void ClearDepthStencilView(ID3D11DepthStencilView *, UINT, float, byte) = 0;
	virtual void GenerateMips(ID3D11ShaderResourceView *) = 0;
	virtual void SetResourceMinLOD(ID3D11Resource *, float) = 0;
	virtual float GetResourceMinLOD(ID3D11Resource *) = 0;
	virtual void ResolveSubresource(ID3D11Resource *, UINT, ID3D11Resource *, UINT, UINT) = 0;
	virtual void ExecuteCommandList(ID3D11CommandList *, BOOL) = 0;
	virtual void HSSetShaderResources(UINT, UINT, ID3D11ShaderResourceView *const *) = 0;
	virtual void HSSetShader(ID3D11HullShader *, ID3D11ClassInstance *const *, UINT) = 0;
	virtual void HSSetSamplers(UINT, UINT, ID3D11SamplerState *const *) = 0;
	virtual void HSSetConstantBuffers(UINT, UINT, ID3D11Buffer *const *) = 0;
	virtual void DSSetShaderResources(UINT, UINT, ID3D11ShaderResourceView *const *) = 0;
	virtual void DSSetShader(ID3D11DomainShader *, ID3D11ClassInstance *const *, UINT) = 0;
	virtual void DSSetSamplers(UINT, UINT, ID3D11SamplerState *const *) = 0;
	virtual void DSSetConstantBuffers(UINT, UINT, ID3D11Buffer *const *) = 0;
	virtual void CSSetShaderResources(UINT, UINT, ID3D11ShaderResourceView *const *) = 0;
	virtual void CSSetUnorderedAccessViews(UINT, UINT, ID3D11UnorderedAccessView *const *, UINT const *) = 0;
	virtual void CSSetShader(ID3D11ComputeShader *, ID3D11ClassInstance *const *, UINT) = 0;
	virtual void CSSetSamplers(UINT, UINT, ID3D11SamplerState *const *) = 0;
	virtual void CSSetConstantBuffers(UINT, UINT, ID3D11Buffer *const *) = 0;
	virtual void VSGetConstantBuffers(UINT, UINT, ID3D11Buffer **) = 0;
	virtual void PSGetShaderResources(UINT, UINT, ID3D11ShaderResourceView **) = 0;
	virtual void PSGetShader(ID3D11PixelShader **, ID3D11ClassInstance **, UINT *) = 0;
	virtual void PSGetSamplers(UINT, UINT, ID3D11SamplerState **) = 0;
	virtual void VSGetShader(ID3D11VertexShader **, ID3D11ClassInstance **, UINT *) = 0;
	virtual void PSGetConstantBuffers(UINT, UINT, ID3D11Buffer **) = 0;
	virtual void IAGetInputLayout(ID3D11InputLayout **) = 0;
	virtual void IAGetVertexBuffers(UINT, UINT, ID3D11Buffer **, UINT *, UINT *) = 0;
	virtual void IAGetIndexBuffer(ID3D11Buffer **, UINT *, UINT *) = 0;
	virtual void GSGetConstantBuffers(UINT, UINT, ID3D11Buffer **) = 0;
	virtual void GSGetShader(ID3D11GeometryShader **, ID3D11ClassInstance **, UINT *) = 0;
	virtual void IAGetPrimitiveTopology(UINT *) = 0;
	virtual void VSGetShaderResources(UINT, UINT, ID3D11ShaderResourceView **) = 0;
	virtual void VSGetSamplers(UINT, UINT, ID3D11SamplerState **) = 0;
	virtual void GetPredication(ID3D11Predicate **, BOOL *) = 0;
	virtual void GSGetShaderResources(UINT, UINT, ID3D11ShaderResourceView **) = 0;
	virtual void GSGetSamplers(UINT, UINT, ID3D11SamplerState **) = 0;
	virtual void OMGetRenderTargets(UINT, ID3D11RenderTargetView **, ID3D11DepthStencilView **) = 0;
	virtual void OMGetRenderTargetsAndUnorderedAccessViews(UINT, ID3D11RenderTargetView **, ID3D11DepthStencilView **, UINT, UINT, ID3D11UnorderedAccessView **) = 0;
	virtual void OMGetBlendState(ID3D11BlendState **, float *, UINT *) = 0;
	virtual void OMGetDepthStencilState(ID3D11DepthStencilState **, UINT *) = 0;
	virtual void SOGetTargets(UINT, ID3D11Buffer **) = 0;
	virtual void RSGetState(ID3D11RasterizerState **) = 0;
	virtual void RSGetViewports(UINT *, D3D11_VIEWPORT *) = 0;
};

void **rasterizer_get_device_address(void);

inline ID3D11DeviceContext *rasterizer_get_context(void)
{
	return (ID3D11DeviceContext *)*rasterizer_get_device_address();
}
