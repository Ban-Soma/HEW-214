#include "Model.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>


void Model::MakeMesh(const void* ptr, float scale, Flip flip)
{
	// 事前準備
	aiVector3D zero3(0.0f, 0.0f, 0.0f);
	aiColor4D one4(1.0f, 1.0f, 1.0f, 1.0f);
	const aiScene* pScene = reinterpret_cast<const aiScene*>(ptr);
	float xFlip = flip == Flip::XFlip ? -1.0f : 1.0f;
	float zFlip = (flip == Flip::ZFlip || flip == Flip::ZFlipUseAnime) ? -1.0f : 1.0f;
	int idx1 = (flip == Flip::XFlip || flip == Flip::ZFlip) ? 2 : 1;
	int idx2 = (flip == Flip::XFlip || flip == Flip::ZFlip) ? 1 : 2;

	// メッシュの作成
	m_meshes.resize(pScene->mNumMeshes);

	for (unsigned int i = 0; i < m_meshes.size(); ++i)
	{
		m_meshes[i].pMesh = nullptr;
		// 頂点書き込み先の領域を用意
		m_meshes[i].vertices.resize(pScene->mMeshes[i]->mNumVertices);

		// 頂点データの書き込み
		for (unsigned int j = 0; j < m_meshes[i].vertices.size(); ++j) {

			// ☆モデルデータから値の取得
			//座標の取得
			aiVector3D pos = pScene->mMeshes[i]->mVertices[j];
			//法線情報の取得(データのないモデルもあるため、データがあるか判定)
			aiVector3D normal = pScene->mMeshes[i]->HasNormals() ?
				pScene->mMeshes[i]->mNormals[j] : zero3;
			//テクスチャ情報の取得(データのないモデルもあるため、データがあるか判定)
			aiVector3D uv = pScene->mMeshes[i]->HasTextureCoords(0) ?
				pScene->mMeshes[i]->mTextureCoords[0][j] : zero3;
			//色情報の取得(データのないモデルもあるため、データがあるか判定)
			aiColor4D color = pScene->mMeshes[i]->HasVertexColors(0) ?
				pScene->mMeshes[i]->mColors[0][j] : one4;

			// ☆値を設定
			m_meshes[i].vertices[j] = {
				DirectX::XMFLOAT3(pos.x * scale * xFlip, pos.y * scale, pos.z * scale * zFlip),
				DirectX::XMFLOAT3(normal.x, normal.y, normal.z),
				DirectX::XMFLOAT2(uv.x, uv.y),
				DirectX::XMFLOAT4(color.r, color.g, color.b, color.a)
			};

		}

		// ボーン生成
		MakeWeight(pScene, i);

		// インデックスの書き込み先の用意
		// mNumFacesはポリゴンの数を表す(１ポリゴンで3インデックス
		m_meshes[i].indices.resize(pScene->mMeshes[i]->mNumFaces * 3);

		// インデックスの書き込み
		for (unsigned int j = 0; j < pScene->mMeshes[i]->mNumFaces; ++j) {
			// ☆モデルデータから値の取得
			aiFace face = pScene->mMeshes[i]->mFaces[j]; //faceはポリゴンデータを指す

			// ☆値の設定
			int idx = j * 3;  //ポリゴンは三角形で構成されるため、1ポリゴンに3インデックス含まれる
			m_meshes[i].indices[idx + 0] = face.mIndices[0];
			m_meshes[i].indices[idx + 1] = face.mIndices[idx1];
			m_meshes[i].indices[idx + 2] = face.mIndices[idx2];

		}

		// マテリアルの割り当て
		m_meshes[i].materialID = pScene->mMeshes[i]->mMaterialIndex;

	}
	const size_t before = m_meshes.size();
	m_useGlobalBones = OptimizeMeshes();
	const size_t after = m_meshes.size();
	char buf[256];

	sprintf_s(
		buf,
		"Mesh Optimization: %zu -> %zu / Bones: %zu / Success: %d\n",
		before,
		after,
		m_globalBones.size(),
		m_useGlobalBones ? 1 : 0
	);

	OutputDebugStringA(buf);
	for (Mesh& mesh : m_meshes)
	{
		MeshBuffer::Description desc = {};
		desc.pVtx = mesh.vertices.data();
		desc.vtxSize = sizeof(Vertex);
		desc.vtxCount = mesh.vertices.size();

		desc.pIdx = mesh.indices.data();
		desc.idxSize = sizeof(unsigned long);
		desc.idxCount = mesh.indices.size();

		desc.topology =D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;

		mesh.pMesh = new MeshBuffer();
		mesh.pMesh->Create(desc);
	}
}

void Model::MakeMaterial(const void* ptr, std::string directory)
{
	// 事前準備
	aiColor3D color(0.0f, 0.0f, 0.0f);
	float shininess = 0.0f;
	const aiScene* pScene = reinterpret_cast<const aiScene*>(ptr);

	// マテリアルの作成
	m_materials.resize(pScene->mNumMaterials);
	for (unsigned int i = 0; i < m_materials.size(); ++i)
	{
		// ☆各種マテリアルパラメーターの読み取り
		// 拡散光の読み取り
		if (pScene->mMaterials[i]->Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS)
			m_materials[i].diffuse = DirectX::XMFLOAT4(color.r, color.g, color.b, 1.0f);
		else
			m_materials[i].diffuse = DirectX::XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
#ifdef _DEBUG
		{
			const auto& diffuse = m_materials[i].diffuse;

			char buffer[256];
			sprintf_s(
				buffer,
				"[Material %u] Diffuse: R=%.3f G=%.3f B=%.3f\n",
				i,
				diffuse.x,
				diffuse.y,
				diffuse.z
			);

			OutputDebugStringA(buffer);
		}
#endif
		// 環境光の読み取り
		if (pScene->mMaterials[i]->Get(AI_MATKEY_COLOR_AMBIENT, color) == AI_SUCCESS)
			m_materials[i].ambient = DirectX::XMFLOAT4(color.r, color.g, color.b, 1.0f);
		else
			m_materials[i].ambient = DirectX::XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f);

		// 反射光の読み取り
		if (pScene->mMaterials[i]->Get(AI_MATKEY_COLOR_SPECULAR, color) == AI_SUCCESS)
			m_materials[i].specular = DirectX::XMFLOAT4(color.r, color.g, color.b, 0.0f);
		else
			m_materials[i].specular = DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);

		//反射光の強さを読み取り
		if (pScene->mMaterials[i]->Get(AI_MATKEY_SHININESS, shininess) == AI_SUCCESS)
			m_materials[i].specular.w = shininess;

		// テクスチャ読み込み処理
		HRESULT hr;
		aiString path;

		// テクスチャのパス情報を読み込み
		m_materials[i].pTexture = nullptr; //nullptr
		if (pScene->mMaterials[i]->Get(AI_MATKEY_TEXTURE_DIFFUSE(0), path) != AI_SUCCESS) {
#ifdef _DEBUG
			OutputDebugStringA("[Texture] No Diffuse Texture\n");
#endif
			continue;
		}


#ifdef _DEBUG
		OutputDebugStringA("[Texture] Diffuse Texture Found: ");
		OutputDebugStringA(path.C_Str());
		OutputDebugStringA("\n");
#endif
		// テクスチャ領域確保
		m_materials[i].pTexture = new Texture;

		// そのまま読み込み
		hr = m_materials[i].pTexture->Create(path.C_Str(),true);
#ifdef _DEBUG
		if (SUCCEEDED(hr))
		{
			OutputDebugStringA("[Texture] Load Success\n");
		}
		else
		{
			OutputDebugStringA("[Texture] Load Failed\n");
		}
#endif
#ifdef _DEBUG
		if (m_materials[i].pTexture->GetResource())
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC desc = {};
			m_materials[i].pTexture->GetResource()->GetDesc(&desc);

			char buffer[128];
			sprintf_s(
				buffer,
				"[Texture] SRV Format: %d\n",
				static_cast<int>(desc.Format)
			);
			OutputDebugStringA(buffer);
		}
#endif
		if (SUCCEEDED(hr)) { continue; }

		// ディレクトリと連結して探索
		hr = m_materials[i].pTexture->Create((directory + path.C_Str()).c_str(),true);
#ifdef _DEBUG
		if (m_materials[i].pTexture->GetResource())
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC desc = {};
			m_materials[i].pTexture->GetResource()->GetDesc(&desc);

			char buffer[128];
			sprintf_s(
				buffer,
				"[Texture] SRV Format: %d\n",
				static_cast<int>(desc.Format)
			);
			OutputDebugStringA(buffer);
		}
#endif
		if (SUCCEEDED(hr)) { continue; }

		// モデルと同じ階層を探索
		// パスからファイル名のみ取得
		std::string fullPath = path.C_Str();
		std::string::iterator strIt = fullPath.begin();
		while (strIt != fullPath.end()) {
			if (*strIt == '/')
				*strIt = '\\';
			++strIt;
		}
		size_t find = fullPath.find_last_of("\\");
		std::string fileName = fullPath;
		if (find != std::string::npos)
			fileName = fileName.substr(find + 1);
		// テクスチャの読込
		hr = m_materials[i].pTexture->Create((directory + fileName).c_str(),true);
#ifdef _DEBUG
		if (m_materials[i].pTexture->GetResource())
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC desc = {};
			m_materials[i].pTexture->GetResource()->GetDesc(&desc);

			char buffer[128];
			sprintf_s(
				buffer,
				"[Texture] SRV Format: %d\n",
				static_cast<int>(desc.Format)
			);
			OutputDebugStringA(buffer);
		}
#endif
		if (SUCCEEDED(hr)) { continue; }

		// テクスチャが見つからなかった
		delete m_materials[i].pTexture;
		m_materials[i].pTexture = m_pDefTex;
#ifdef _DEBUG
		m_errorStr += path.C_Str();
#endif
	}
}