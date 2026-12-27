#include "SpotShadowMap.h"
#include <algorithm>
#include <cmath>
using namespace DirectX;

bool SpotShadowMap::Init(unsigned resolution)
{
    Uninit();
    if (!GetDevice() || resolution < 64 || resolution > 4096) return false;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = td.Height = resolution;
    td.MipLevels = td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R32_TYPELESS;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(GetDevice()->CreateTexture2D(&td, nullptr, &m_texture))) { Uninit(); return false; }
    D3D11_DEPTH_STENCIL_VIEW_DESC dd = {};
    dd.Format = DXGI_FORMAT_D32_FLOAT;
    dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    if (FAILED(GetDevice()->CreateDepthStencilView(m_texture, &dd, &m_dsv))) { Uninit(); return false; }
    D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
    sd.Format = DXGI_FORMAT_R32_FLOAT;
    sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sd.Texture2D.MipLevels = 1;
    if (FAILED(GetDevice()->CreateShaderResourceView(m_texture, &sd, &m_srv))) { Uninit(); return false; }
    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_BACK;
    rd.DepthClipEnable = TRUE;
    // Receiver bias is also applied by FloorRenderer. Excess bias detaches shadows.
    rd.DepthBias = 100;
    rd.SlopeScaledDepthBias = 1.0f;
    if (FAILED(GetDevice()->CreateRasterizerState(&rd, &m_shadowRaster))) { Uninit(); return false; }
    D3D11_DEPTH_STENCIL_DESC depthDesc = {};
    depthDesc.DepthEnable = TRUE;
    depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    depthDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(GetDevice()->CreateDepthStencilState(&depthDesc, &m_shadowDepthState))) { Uninit(); return false; }
    m_resolution = resolution;
    Configure({ 0,6,0 }, { 0,-1,0 }, 30.0f, 0.1f, 15.0f);
    return true;
}
void SpotShadowMap::Uninit()
{
    if (m_inPass) EndDepthPass();
    SAFE_RELEASE(m_shadowRaster);
    SAFE_RELEASE(m_shadowDepthState);
    SAFE_RELEASE(m_srv);
    SAFE_RELEASE(m_dsv);
    SAFE_RELEASE(m_texture);
    m_resolution = 0;
}
void SpotShadowMap::Configure(const XMFLOAT3& position, const XMFLOAT3& direction,
    float halfAngle, float nearZ, float farZ)
{
    XMVECTOR eye = XMLoadFloat3(&position);
    XMVECTOR d = XMLoadFloat3(&direction);
    if (XMVectorGetX(XMVector3LengthSq(d)) < 1e-8f) d = XMVectorSet(0, -1, 0, 0);
    d = XMVector3Normalize(d);
    XMVECTOR up = XMVectorSet(0, 1, 0, 0);
    if (std::abs(XMVectorGetX(XMVector3Dot(d, up))) > 0.99f)
        up = XMVectorSet(0, 0, 1, 0);
    XMMATRIX view = XMMatrixLookToLH(eye, d, up);
    const float fov = (std::max)(0.02f, (std::min)(halfAngle, 88.0f)) * 2.0f * XM_PI / 180.0f;
    XMMATRIX proj = XMMatrixPerspectiveFovLH(fov, 1.0f, (std::max)(0.01f, nearZ), (std::max)(nearZ + 0.1f, farZ));
    XMStoreFloat4x4(&m_lightView, view);
    XMStoreFloat4x4(&m_lightProj, proj);
    // Receiver shader declares column_major float4x4 and uses mul(rowVector, matrix).
    XMStoreFloat4x4(&m_lightVP, XMMatrixTranspose(view * proj));
}
bool SpotShadowMap::BeginDepthPass()
{
    if (m_inPass || !GetContext() || !m_dsv) return false;
    auto* ctx = GetContext();
    // Avoid SRV/DSV read-write hazard from previous frame.
    ID3D11ShaderResourceView* nullSRVs[8] = {};
    ctx->PSSetShaderResources(5, 8, nullSRVs);
    ctx->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, m_oldRTVs, &m_oldDSV);
    ctx->RSGetState(&m_oldRaster);
    ctx->OMGetDepthStencilState(&m_oldDepthState, &m_oldStencilRef);
    m_oldViewportCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    ctx->RSGetViewports(&m_oldViewportCount, m_oldViewports);
    ctx->OMSetRenderTargets(0, nullptr, m_dsv);
    ctx->ClearDepthStencilView(m_dsv, D3D11_CLEAR_DEPTH, 1.0f, 0);
    D3D11_VIEWPORT vp = { 0.0f,0.0f,(float)m_resolution,(float)m_resolution,0.0f,1.0f };
    ctx->RSSetViewports(1, &vp);
    ctx->RSSetState(m_shadowRaster);
    ctx->OMSetDepthStencilState(m_shadowDepthState, 0);
    m_inPass = true;
    return true;
}
void SpotShadowMap::EndDepthPass()
{
    if (!m_inPass || !GetContext()) return;
    auto* ctx = GetContext();
    ctx->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, m_oldRTVs, m_oldDSV);
    if (m_oldViewportCount) ctx->RSSetViewports(m_oldViewportCount, m_oldViewports);
    ctx->RSSetState(m_oldRaster);
    ctx->OMSetDepthStencilState(m_oldDepthState, m_oldStencilRef);
    for (auto& rtv : m_oldRTVs) SAFE_RELEASE(rtv);
    SAFE_RELEASE(m_oldDSV);
    SAFE_RELEASE(m_oldRaster);
    SAFE_RELEASE(m_oldDepthState);
    m_oldViewportCount = 0;
    m_inPass = false;
}
