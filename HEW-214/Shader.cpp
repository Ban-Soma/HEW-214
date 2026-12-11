#include "Shader.h"
#include <d3dcompiler.h>
#include <stdio.h>
#include <algorithm>
#pragma comment(lib, "d3dcompiler.lib")

//----------
// 基本クラス
Shader::Shader(Kind kind)
	: m_kind(kind)
{
}
Shader::~Shader()
{
	std::vector<ID3D11Buffer*>::iterator it = m_pBuffers.begin();
	while (it != m_pBuffers.end())
	{
		SAFE_RELEASE((*it));
		++it;
	}
}
HRESULT Shader::Load(const char* pFileName)
{
	HRESULT hr = E_FAIL;

	// ファイルを読み込む
	FILE* fp;
	fopen_s(&fp, pFileName, "rb");
	if (!fp) { return hr; }

	// ファイルのサイズを調べる
	int fileSize = 0;
	fseek(fp, 0, SEEK_END);
	fileSize = ftell(fp);

	// メモリに読み込み
	fseek(fp, 0, SEEK_SET);
	char* pData = new char[fileSize];
	fread(pData, fileSize, 1, fp);
	fclose(fp);

	// シェーダー作成
	hr = Make(pData, fileSize);
	
	// 終了処理
	if (pData) { delete[] pData; }
	return hr;
}

HRESULT Shader::Compile(const char* pCode)
{
	static const char* pTargetList[] =
	{
		"vs_5_0",
		"ps_5_0"
	};

	ID3DBlob* pBlob = nullptr;
	ID3DBlob* error = nullptr;

	UINT compileFlag =
		D3DCOMPILE_DEBUG |
		D3DCOMPILE_SKIP_OPTIMIZATION;

	HRESULT hr = D3DCompile(pCode,strlen(pCode),nullptr,nullptr,nullptr,"main",pTargetList[m_kind],compileFlag,0,&pBlob,&error);

	// コンパイルエラー・警告を表示
	if (error != nullptr)
		OutputDebugStringA(static_cast<const char*>(error->GetBufferPointer()));
	

	SAFE_RELEASE(error);

	if (FAILED(hr))
	{
		SAFE_RELEASE(pBlob);
		return hr;
	}

	// シェーダー作成
	hr = Make(pBlob->GetBufferPointer(),static_cast<UINT>(pBlob->GetBufferSize()));

	SAFE_RELEASE(pBlob);

	if (FAILED(hr))
	{
		OutputDebugStringA("Shader::Make() failed.\n");
	}

	return hr;
}

void Shader::WriteBuffer(UINT slot, void* pData)
{
	if (slot >= m_pBuffers.size() ||m_pBuffers[slot] == nullptr ||pData == nullptr)return;
	GetContext()->UpdateSubresource(m_pBuffers[slot],0,nullptr,pData,0,0);
}
void Shader::SetTexture(UINT slot, Texture* tex)
{
	if (slot >= m_pTextures.size())return;

	ID3D11ShaderResourceView* pTex =tex ? tex->GetResource() :nullptr;

	m_pTextures[slot] = pTex;

	switch (m_kind)
	{
	case Vertex:
		GetContext()->VSSetShaderResources(slot, 1, &pTex);
		break;

	case Pixel:
		GetContext()->PSSetShaderResources(slot, 1, &pTex);
		break;
	}
}

HRESULT Shader::Make(void* pData, UINT size)
{
	ID3D11Device* device = GetDevice();
	printf("Shader device: %p\n",static_cast<void*>(device));
	ID3D11ShaderReflection* reflection = nullptr;

	HRESULT hr = D3DReflect(pData,size,IID_PPV_ARGS(&reflection));

	if (FAILED(hr))return hr;

	D3D11_SHADER_DESC shaderDesc = {};
	hr = reflection->GetDesc(&shaderDesc);

	if (FAILED(hr))
	{
		reflection->Release();
		return hr;
	}

	UINT constantBufferSlots = 0;
	UINT textureSlots = 0;

	// 実際に使用するレジスタ番号を調べる
	for (UINT i = 0; i < shaderDesc.BoundResources; ++i)
	{
		D3D11_SHADER_INPUT_BIND_DESC desc = {};

		hr = reflection->GetResourceBindingDesc(i, &desc);

		if (FAILED(hr))
			continue;

		if (desc.Type == D3D_SIT_CBUFFER)
		{
			constantBufferSlots = (std::max)(constantBufferSlots,desc.BindPoint + desc.BindCount);
		}
		else if (desc.Type == D3D_SIT_TEXTURE)
		{
			textureSlots = (std::max)(textureSlots,desc.BindPoint + desc.BindCount);
		}
	}

	m_pBuffers.resize(constantBufferSlots, nullptr);
	m_pTextures.resize(textureSlots, nullptr);

	// 定数バッファを実際のBindPointに格納する
	for (UINT i = 0; i < shaderDesc.ConstantBuffers; ++i)
	{
		ID3D11ShaderReflectionConstantBuffer* buffer =reflection->GetConstantBufferByIndex(i);

		D3D11_SHADER_BUFFER_DESC bufferDesc = {};

		hr = buffer->GetDesc(&bufferDesc);

		if (FAILED(hr))
			break;

		D3D11_SHADER_INPUT_BIND_DESC bindDesc = {};

		hr = reflection->GetResourceBindingDescByName(bufferDesc.Name,&bindDesc);

		if (FAILED(hr))
			break;

		if (bindDesc.Type != D3D_SIT_CBUFFER ||bindDesc.BindPoint >= m_pBuffers.size())
		{
			continue;
		}

		D3D11_BUFFER_DESC desc = {};
		desc.ByteWidth = bufferDesc.Size;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

		// デバイスとバッファサイズを確認
		if (device == nullptr)
		{
			OutputDebugStringA("Shader::Make: device is null\n");
			hr = E_POINTER;
			break;
		}

		if (desc.ByteWidth == 0 ||
			desc.ByteWidth % 16 != 0)
		{
			OutputDebugStringA(
				"Shader::Make: invalid constant buffer size\n"
			);
			hr = E_INVALIDARG;
			break;
		}

		hr = device->CreateBuffer(
			&desc,
			nullptr,
			&m_pBuffers[bindDesc.BindPoint]
		);

		if (FAILED(hr))
		{
			char message[256];

			sprintf_s(
				message,
				"CreateBuffer failed: HRESULT=0x%08X, "
				"ByteWidth=%u, BindPoint=%u\n",
				static_cast<unsigned int>(hr),
				desc.ByteWidth,
				bindDesc.BindPoint
			);

			OutputDebugStringA(message);
			break;
		}
		if (FAILED(hr))
			break;
	}

	reflection->Release();

	if (FAILED(hr))
	{
		for (auto& buffer : m_pBuffers)
		{
			SAFE_RELEASE(buffer);
		}

		m_pBuffers.clear();
		m_pTextures.clear();

		return hr;
	}

	return MakeShader(pData, size);
}

//----------
// 頂点シェーダ
VertexShader::VertexShader()
	: Shader(Shader::Vertex)
	, m_pVS(nullptr)
	, m_pInputLayout(nullptr)
{
}

VertexShader::~VertexShader()
{
	SAFE_RELEASE(m_pInputLayout);
	SAFE_RELEASE(m_pVS);
}

void VertexShader::Bind(void)
{
	ID3D11DeviceContext* pContext =	GetContext();
	pContext->VSSetShader(m_pVS, NULL, 0);
	pContext->IASetInputLayout(m_pInputLayout);
	for (int i = 0; i < m_pBuffers.size(); ++i)
		pContext->VSSetConstantBuffers(i, 1, &m_pBuffers[i]);
	for (int i = 0; i < m_pTextures.size(); ++i)
		pContext->VSSetShaderResources(i, 1, &m_pTextures[i]);
}

HRESULT VertexShader::MakeShader(void* pData, UINT size)
{
	HRESULT hr;
	ID3D11Device* pDevice = GetDevice();
	
	// シェーダー作成
	hr = pDevice->CreateVertexShader(pData, size, NULL, &m_pVS);
	if(FAILED(hr)) { return hr; }

	/*
	シェーダ作成時にシェーダリフレクションを通してインプットレイアウトを取得
	セマンティクスの配置などから識別子を作成
	識別子が登録済→再利用、なければ新規作成
	https://blog.techlab-xe.net/dxc-shader-reflection/
	*/

	ID3D11ShaderReflection *pReflection;
	D3D11_SHADER_DESC shaderDesc;
	D3D11_INPUT_ELEMENT_DESC* pInputDesc;
	D3D11_SIGNATURE_PARAMETER_DESC sigDesc;

	DXGI_FORMAT formats[][4] =
	{
		{
			DXGI_FORMAT_R32_UINT,
			DXGI_FORMAT_R32G32_UINT,
			DXGI_FORMAT_R32G32B32_UINT,
			DXGI_FORMAT_R32G32B32A32_UINT,
		}, {
			DXGI_FORMAT_R32_SINT,
			DXGI_FORMAT_R32G32_SINT,
			DXGI_FORMAT_R32G32B32_SINT,
			DXGI_FORMAT_R32G32B32A32_SINT,
		}, {
			DXGI_FORMAT_R32_FLOAT,
			DXGI_FORMAT_R32G32_FLOAT,
			DXGI_FORMAT_R32G32B32_FLOAT,
			DXGI_FORMAT_R32G32B32A32_FLOAT,
		},
	};

	hr = D3DReflect(pData, size, IID_PPV_ARGS(&pReflection));
	if (FAILED(hr)) { return hr; }

	pReflection->GetDesc(&shaderDesc);
	pInputDesc = new D3D11_INPUT_ELEMENT_DESC[shaderDesc.InputParameters];
	for(UINT i = 0; i < shaderDesc.InputParameters; ++ i)
	{
		pReflection->GetInputParameterDesc(i, &sigDesc);
		pInputDesc[i].SemanticName = sigDesc.SemanticName;
		pInputDesc[i].SemanticIndex = sigDesc.SemanticIndex;

		// http://marupeke296.com/TIPS_No17_Bit.html
		BYTE elementCount = sigDesc.Mask;
		elementCount = (elementCount & 0x05) + ((elementCount >> 1) & 0x05);
		elementCount = (elementCount & 0x03) + ((elementCount >> 2) & 0x03);

		switch (sigDesc.ComponentType)
		{
			case D3D_REGISTER_COMPONENT_UINT32:
				pInputDesc[i].Format = formats[0][elementCount - 1];
				break;
			case D3D_REGISTER_COMPONENT_SINT32:
				pInputDesc[i].Format = formats[1][elementCount - 1];
				break;
			case D3D_REGISTER_COMPONENT_FLOAT32:
				pInputDesc[i].Format = formats[2][elementCount - 1];
				break;
		}
		pInputDesc[i].InputSlot = 0;
		pInputDesc[i].AlignedByteOffset = i == 0 ? 0 : D3D11_APPEND_ALIGNED_ELEMENT;
		pInputDesc[i].InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
		pInputDesc[i].InstanceDataStepRate = 0;
	}

	hr = pDevice->CreateInputLayout(
		pInputDesc, shaderDesc.InputParameters,
		pData, size, &m_pInputLayout
	);
	
	delete[] pInputDesc;
	return hr;
}

//----------
// ピクセルシェーダ
PixelShader::PixelShader()
	: Shader(Shader::Pixel)
	, m_pPS(nullptr)
{
}
PixelShader::~PixelShader()
{
	SAFE_RELEASE(m_pPS);
}
void PixelShader::Bind(void)
{
	ID3D11DeviceContext* pContext = GetContext();
	pContext->PSSetShader(m_pPS, nullptr, 0);
	for (int i = 0; i < m_pBuffers.size(); ++i)
		pContext->PSSetConstantBuffers(i, 1, &m_pBuffers[i]);
	for (int i = 0; i < m_pTextures.size(); ++i)
		pContext->PSSetShaderResources(i, 1, &m_pTextures[i]);
}
HRESULT PixelShader::MakeShader(void* pData, UINT size)
{
	return GetDevice()->CreatePixelShader(pData, size, NULL, &m_pPS);
}