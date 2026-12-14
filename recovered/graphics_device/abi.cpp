#define CINTERFACE
#define D3D11_NO_HELPERS
#include <d3d11.h>
#include <dxgi1_6.h>
#include <cstddef>
static_assert(offsetof(ID3D11DeviceVtbl,CreateBuffer)==0x18);
static_assert(offsetof(ID3D11DeviceContextVtbl,IASetVertexBuffers)==0x90);
static_assert(offsetof(ID3D11DeviceContextVtbl,IASetIndexBuffer)==0x98);
static_assert(offsetof(IDXGIFactory6Vtbl,EnumAdapterByGpuPreference)==0xe8);
static_assert(offsetof(IDXGIAdapter1Vtbl,GetDesc)==0x40);
static_assert(offsetof(IDXGISwapChainVtbl,GetBuffer)==0x48);
static_assert(sizeof(DXGI_SWAP_CHAIN_DESC)==72);
static_assert(sizeof(D3D11_INPUT_ELEMENT_DESC)==32);
static_assert(sizeof(D3D11_SAMPLER_DESC)==52);
static_assert(offsetof(ID3D11DeviceContextVtbl,Map)==0x70);
static_assert(offsetof(ID3D11DeviceContextVtbl,Unmap)==0x78);
static_assert(offsetof(ID3D11DeviceContextVtbl,HSSetShader)==0x1e0);
static_assert(offsetof(ID3D11DeviceContextVtbl,DSSetShader)==0x200);
static_assert(offsetof(ID3D11DeviceContextVtbl,GSSetShader)==0xb8);
static_assert(offsetof(ID3D11DeviceContextVtbl,SOSetTargets)==0x128);
static_assert(offsetof(ID3D11DeviceContextVtbl,ClearRenderTargetView)==0x190);
static_assert(offsetof(ID3D11DeviceContextVtbl,DrawIndexed)==0x60);
