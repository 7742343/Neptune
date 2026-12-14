// Compile-time verification against the installed Windows/MinGW SDK, not a
// hand-written fake COM vtable. The recovered image is x64.
#if defined(_WIN64)
#define CINTERFACE
#define D3D11_NO_HELPERS
#include <d3d11.h>
#include <cstddef>
static_assert(offsetof(ID3D11DeviceContextVtbl, UpdateSubresource) == 0x180);
static_assert(offsetof(ID3D11DeviceVtbl, CreateTexture2D) == 0x28);
static_assert(offsetof(ID3D11DeviceVtbl, CreateShaderResourceView) == 0x38);
static_assert(offsetof(ID3D11Texture2DVtbl, Release) == 0x10);
static_assert(sizeof(D3D11_BOX) == 24);
static_assert(sizeof(D3D11_TEXTURE2D_DESC) == 44);
#endif
