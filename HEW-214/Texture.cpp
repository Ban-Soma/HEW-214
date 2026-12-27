#include "Texture.h"
#include "DirectXTex/TextureLoad.h"

/// <summary>
/// テクスチャ
/// </summary>
Texture::Texture()
	: m_width(0), m_height(0)
	, m_pTex(nullptr)
	, m_pSRV(nullptr)
{
}
Texture::~Texture()
{
	SAFE_RELEASE(m_pSRV);
	SAFE_RELEASE(m_pTex);
}
HRESULT Texture::Create(const char* fileName, bool isSRGB)
{
	HRESULT hr = S_OK;

	// 文字変換
	wchar_t wPath[MAX_PATH];
	size_t wLen = 0;
	MultiByteToWideChar(0, 0, fileName, -1, wPath, MAX_PATH);

	// ファイル別読み込み
	DirectX::TexMetadata mdata;
	DirectX::ScratchImage image;
	if (strstr(fileName, ".tga"))
	{
		hr = DirectX::LoadFromTGAFile(wPath, &mdata, image);
		if (SUCCEEDED(hr) && isSRGB)
			mdata.format = DirectX::MakeSRGB(mdata.format);
	}
	else
	{
		hr = DirectX::LoadFromWICFile(
			wPath,
			isSRGB ? DirectX::WIC_FLAGS_FORCE_SRGB : DirectX::WIC_FLAGS_IGNORE_SRGB,
			&mdata,
			image);
	}
	if (FAILED(hr)) {
		return E_FAIL;
	}

	// シェーダリソース生成
	if (FAILED(hr))
	{
		return hr;
	}

	// BaseColorをsRGBとして扱う
	if (isSRGB)
	{
		const DXGI_FORMAT srgbFormat =
			DirectX::MakeSRGB(image.GetMetadata().format);

		if (!image.OverrideFormat(srgbFormat))
		{
			return E_FAIL;
		}
	}

	// 画像データと一致するメタデータを使用
	mdata = image.GetMetadata();

	// FBX base-color file textures already pass isSRGB=true.
	// Generate once at load time; keep existing UI and raw/RT textures unchanged.
	DirectX::ScratchImage mipChain;
	const DirectX::ScratchImage* source = &image;
	if (isSRGB && mdata.mipLevels == 1 &&
		(mdata.width > 1 || mdata.height > 1))
	{
		const HRESULT mipHr = DirectX::GenerateMipMaps(
			image.GetImages(), image.GetImageCount(), mdata,
			DirectX::TEX_FILTER_DEFAULT, 0, mipChain);
		if (SUCCEEDED(mipHr))
			source = &mipChain;
	}

	// Use the metadata belonging to the selected image.
	mdata = source->GetMetadata();
	ID3D11ShaderResourceView* newSRV = nullptr;
	hr = DirectX::CreateShaderResourceView(
		GetDevice(), source->GetImages(), source->GetImageCount(),
		mdata, &newSRV);
	// A failed mip upload must not prevent the original texture loading.
	if (FAILED(hr) && source != &image)
	{
		SAFE_RELEASE(newSRV);
		mdata = image.GetMetadata();
		hr = DirectX::CreateShaderResourceView(
			GetDevice(), image.GetImages(), image.GetImageCount(),
			mdata, &newSRV);
	}
	if (SUCCEEDED(hr))
	{
		SAFE_RELEASE(m_pSRV);
		m_pSRV = newSRV;
	}
	else
	{
		SAFE_RELEASE(newSRV);
	}
	if (SUCCEEDED(hr))
	{
		m_width = (UINT)mdata.width;
		m_height = (UINT)mdata.height;

#ifdef _DEBUG
		if (isSRGB && m_pSRV)
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
			m_pSRV->GetDesc(&srvDesc);
			const bool actualSRGB =
				srvDesc.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ||
				srvDesc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB ||
				srvDesc.Format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB ||
				srvDesc.Format == DXGI_FORMAT_BC1_UNORM_SRGB ||
				srvDesc.Format == DXGI_FORMAT_BC2_UNORM_SRGB ||
				srvDesc.Format == DXGI_FORMAT_BC3_UNORM_SRGB ||
				srvDesc.Format == DXGI_FORMAT_BC7_UNORM_SRGB;
			char message[320] = {};

		}
#endif
	}
	return hr;
}
HRESULT Texture::Create(DXGI_FORMAT format, UINT width, UINT height, const void* pData)
{
	D3D11_TEXTURE2D_DESC desc = MakeTexDesc(format, width, height);
	return CreateResource(desc, pData);
}

UINT Texture::GetWidth() const
{
	return m_width;
}
UINT Texture::GetHeight() const
{
	return m_height;
}
ID3D11ShaderResourceView* Texture::GetResource() const
{
	return m_pSRV;
}

D3D11_TEXTURE2D_DESC Texture::MakeTexDesc(DXGI_FORMAT format, UINT width, UINT height)
{
	D3D11_TEXTURE2D_DESC desc = {};
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.Format = format;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.Width = width;
	desc.Height = height;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.SampleDesc.Count = 1;
	return desc;
}
HRESULT Texture::CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
{
	HRESULT hr = E_FAIL;

	// テクスチャ作成
	D3D11_SUBRESOURCE_DATA data = {};
	data.pSysMem = pData;
	data.SysMemPitch = desc.Width * 4;
	hr = GetDevice()->CreateTexture2D(&desc, pData ? &data : nullptr, &m_pTex);
	if (FAILED(hr)) { return hr; }

	// 設定
	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	switch (desc.Format)
	{
	default:						srvDesc.Format = desc.Format;			break;
	case DXGI_FORMAT_R32_TYPELESS: 	srvDesc.Format = DXGI_FORMAT_R32_FLOAT;	break;
	}
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;
	// 生成
	hr = GetDevice()->CreateShaderResourceView(m_pTex, &srvDesc, &m_pSRV);
	if (SUCCEEDED(hr))
	{
		m_width = desc.Width;
		m_height = desc.Height;
	}
	return hr;
}

/// <summary>
/// レンダーターゲット
/// </summary>
RenderTarget::RenderTarget()
	: m_pRTV(nullptr)
{
}
RenderTarget::~RenderTarget()
{
	SAFE_RELEASE(m_pRTV);
}
void RenderTarget::Clear()
{
	static float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	Clear(color);
}
void RenderTarget::Clear(const float* color)
{
	GetContext()->ClearRenderTargetView(m_pRTV, color);
}
HRESULT RenderTarget::Create(DXGI_FORMAT format, UINT width, UINT height)
{
	D3D11_TEXTURE2D_DESC desc = MakeTexDesc(format, width, height);
	desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
	return CreateResource(desc);
}
HRESULT RenderTarget::CreateFromScreen()
{
	HRESULT hr;

	// バックバッファのポインタを取得
	ID3D11Texture2D* pBackBuffer = NULL;
	hr = GetSwapChain()->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&m_pTex);
	if (FAILED(hr)) { return hr; }

	// バックバッファへのポインタを指定してレンダーターゲットビューを作成
	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
	rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	rtvDesc.Texture2D.MipSlice = 0;
	hr = GetDevice()->CreateRenderTargetView(m_pTex, &rtvDesc, &m_pRTV);
	if (SUCCEEDED(hr))
	{
		D3D11_TEXTURE2D_DESC desc;
		m_pTex->GetDesc(&desc);
		m_width = desc.Width;
		m_height = desc.Height;
	}
	return hr;
}
ID3D11RenderTargetView* RenderTarget::GetView() const
{
	return m_pRTV;
}
HRESULT RenderTarget::CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
{
	// テクスチャリソース作成
	HRESULT hr = Texture::CreateResource(desc, nullptr);
	if (FAILED(hr)) { return hr; }

	// 設定
	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
	rtvDesc.Format = desc.Format;
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;

	// 生成
	return GetDevice()->CreateRenderTargetView(m_pTex, &rtvDesc, &m_pRTV);
}

/// <summary>
/// 深度テクスチャ
/// </summary>
DepthStencil::DepthStencil()
	: m_pDSV(nullptr)
{
}
DepthStencil::~DepthStencil()
{
	SAFE_RELEASE(m_pDSV);
}
void DepthStencil::Clear()
{
	GetContext()->ClearDepthStencilView(m_pDSV, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}
HRESULT DepthStencil::Create(UINT width, UINT height, bool useStencil)
{
	D3D11_TEXTURE2D_DESC desc = MakeTexDesc(useStencil ? DXGI_FORMAT_R24G8_TYPELESS : DXGI_FORMAT_R32_TYPELESS, width, height);
	desc.BindFlags |= D3D11_BIND_DEPTH_STENCIL;
	return CreateResource(desc);
}
ID3D11DepthStencilView* DepthStencil::GetView() const
{
	return m_pDSV;
}
HRESULT DepthStencil::CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
{
	// ステンシル使用判定
	bool useStencil = (desc.Format == DXGI_FORMAT_R24G8_TYPELESS);

	// リソース生成
	desc.BindFlags |= D3D11_BIND_DEPTH_STENCIL;
	HRESULT hr = Texture::CreateResource(desc, nullptr);
	if (FAILED(hr)) { return hr; }

	// 設定
	D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
	dsvDesc.Format = useStencil ? DXGI_FORMAT_D24_UNORM_S8_UINT : DXGI_FORMAT_D32_FLOAT;
	dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;

	// 生成
	return GetDevice()->CreateDepthStencilView(m_pTex, &dsvDesc, &m_pDSV);
}