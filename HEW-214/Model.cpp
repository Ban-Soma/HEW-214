#include "Model.h"
#include "DirectXTex/TextureLoad.h"
#include <algorithm>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include "ShaderList.h"
#include <algorithm>
#include <chrono>
#include <array>
#include <set>
#ifdef _DEBUG
#include "Geometory.h"
#endif

#if _MSC_VER >= 1930
#ifdef _DEBUG
#pragma comment(lib, "assimp-vc143-mtd.lib")
#else
#pragma comment(lib, "assimp-vc143-mt.lib")
#endif // _DEBUG
#elif _MSC_VER >= 1920
#ifdef _DEBUG
#pragma comment(lib, "assimp-vc142-mtd.lib")
#else
#pragma comment(lib, "assimp-vc142-mt.lib")
#endif // _DEBUG
#endif // _MSC_VER

// staticメンバ変数定義
VertexShader*	Model::m_pDefVS		= nullptr;
PixelShader*	Model::m_pDefPS		= nullptr;
Texture*		Model::m_pDefTex	= nullptr;
unsigned int	Model::m_shaderRef	= 0;
#ifdef _DEBUG
std::string		Model::m_errorStr	= "";
#endif

/*
* @brief assimp内の行列をXMMATRIX型に変換
* @param[in] M assimpの行列
* @return 変換後の行列
*/
DirectX::XMMATRIX GetMatrixFromAssimpMatrix(aiMatrix4x4 M)
{
	return DirectX::XMMatrixSet(
		M.a1, M.b1, M.c1, M.d1,
		M.a2, M.b2, M.c2, M.d2,
		M.a3, M.b3, M.c3, M.d3,
		M.a4, M.b4, M.c4, M.d4
	);
}

/*
* @brief デフォルトのシェーダーを作成
* @param[out] vs 頂点シェーダー格納先
* @param[out] ps ピクセルシェーダー格納先
*/
void MakeModelDefault(VertexShader** vs, PixelShader** ps, Texture** tex)
{
	const char* ModelVS = R"EOT(
struct VS_IN {
	float3 pos : POSITION0;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
};
struct VS_OUT {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
};
VS_OUT main(VS_IN vin) {
	VS_OUT vout;
	vout.pos = float4(vin.pos, 1.0f);
	vout.pos.z += 0.5f;
	vout.pos.y -= 0.8f;
	vout.normal = vin.normal;
	vout.uv = vin.uv;
	return vout;
})EOT";
	const char* ModelPS = R"EOT(
struct PS_IN {
	float4 pos : SV_POSITION;
	float3 normal : NORMAL0;
	float2 uv : TEXCOORD0;
};
Texture2D tex : register(t0);
SamplerState samp : register(s0);
float4 main(PS_IN pin) : SV_TARGET
{
	return tex.Sample(samp, pin.uv);
})EOT";
	const int texSize = 256;
	BYTE color[texSize][texSize][4];
	for (int j = 0; j < texSize; ++j) {
		for (int i = 0; i < texSize; ++i) {
			int devI = i / 32;
			int devJ = j / 32;
			int val = 255 * (((devJ % 2) + devI) % 2);
			color[j][i][0] = val;
			color[j][i][1] = val;
			color[j][i][2] = val;
			color[j][i][3] = 255;
		}
	}
	*vs = new VertexShader();
	(*vs)->Compile(ModelVS);
	*ps = new PixelShader();
	(*ps)->Compile(ModelPS);
	*tex = new Texture();
	(*tex)->Create(DXGI_FORMAT_R8G8B8A8_UNORM, texSize, texSize, color);
}



/*
* @brief コンストラクタ
*/
Model::Model()
	: m_loadScale(1.0f)
	, m_loadFlip(None)
	, m_playNo(ANIME_NONE)
	, m_blendNo(ANIME_NONE)
	, m_parametric{ANIME_NONE, ANIME_NONE}
	, m_blendTime(0.0f)
	, m_blendTotalTime(0.0f)
	, m_parametricBlend(0.0f)
{
	// デフォルトシェーダーの適用
	if (m_shaderRef == 0)
	{
		MakeModelDefault(&m_pDefVS, &m_pDefPS, &m_pDefTex);
	}
	m_pVS = m_pDefVS;
	m_pPS = m_pDefPS;
	++m_shaderRef;
}

/*
* @brief デストラクタ
*/
Model::~Model()
{
	Reset();
	--m_shaderRef;
	if (m_shaderRef <= 0)
	{
		delete m_pDefTex;
		delete m_pDefPS;
		delete m_pDefVS;
	}
}

/*
* @brief 内部データ削除
*/
void Model::Reset()
{
	if (!m_sharedAssetOwner)
	{
	auto meshIt = m_meshes.begin();
	while (meshIt != m_meshes.end())
	{
		if (meshIt->pMesh)
		{
			delete meshIt->pMesh;
			meshIt->pMesh = nullptr;
		}
		++meshIt;
	}

	auto matIt = m_materials.begin();
	while (matIt != m_materials.end())
	{
		if (matIt->pTexture != m_pDefTex) {
			if (matIt->pTexture) {
				delete matIt->pTexture;
				matIt->pTexture = nullptr;
			}
		}
		++matIt;
	}
	// ここから追加
	} // shared instances never delete source GPU assets
	m_sharedAssetOwner.reset();
	m_materials.clear();
	m_nodes.clear();
	m_animes.clear();
	for (int k = 0; k < MAX_TRANSFORM; ++k)
	{
		m_nodeTransform[k].clear();
		m_hasAnime[k].clear();
	}
	m_playNo = ANIME_NONE;
	m_blendNo = ANIME_NONE;
	m_parametric[0] = m_parametric[1] = ANIME_NONE;
	m_blendTime = m_blendTotalTime = m_parametricBlend = 0.0f;
	m_meshes.clear();
	m_globalBones.clear();
	m_useGlobalBones = false;
}

/*
* @brief 頂点シェーダー設定
*/
bool Model::CreateSharedInstance(const std::shared_ptr<Model>& source)
{
	if (!source || source.get() == this || source->m_sharedAssetOwner ||
		source->m_meshes.empty())
		return false;

	Reset();
	m_loadScale = source->m_loadScale;
	m_loadFlip = source->m_loadFlip;

	// Keep source alive before copying its GPU resource pointers.
	m_sharedAssetOwner = source;
	// CPU-side containers are copies, allowing independent animation and bones.
	// GPU MeshBuffer and Texture pointers inside them remain source-owned.
	m_meshes = source->m_meshes;
	m_materials = source->m_materials;
	m_nodes = source->m_nodes;
	m_animes = source->m_animes;
	m_globalBones = source->m_globalBones;
	m_useGlobalBones = source->m_useGlobalBones;
	for (int i = 0; i < MAX_TRANSFORM; ++i)
	{
		m_nodeTransform[i] = source->m_nodeTransform[i];
		m_hasAnime[i] = source->m_hasAnime[i];
	}

	m_playNo = ANIME_NONE;
	m_blendNo = ANIME_NONE;
	m_parametric[0] = m_parametric[1] = ANIME_NONE;
	m_blendTime = m_blendTotalTime = m_parametricBlend = 0.0f;
	m_pVS = source->m_pVS;
	m_pPS = source->m_pPS;

	return true;
}

void Model::SetVertexShader(VertexShader* vs)
{
	m_pVS = vs;
}

/*
* @brief ピクセルシェーダー設定
*/
void Model::SetPixelShader(PixelShader* ps)
{
	m_pPS = ps;
}

/*
* @brief モデルデータ読み込み
* @param[in] file 読み込むモデルファイルへのパス
* @param[in] scale モデルのサイズ変更
* @param[in] flip 反転設定
* @return 読み込み結果
*/
bool Model::Load(const char* file, float scale, Flip flip)
{
#ifdef _DEBUG
	m_errorStr = "";
#endif
	Reset();

	// assimpの設定
	Assimp::Importer importer;
	int flag = 0;
	flag |= aiProcess_Triangulate;
	flag |= aiProcess_FlipUVs;
	//flag |= aiProcess_MakeLeftHanded;
	
	// assimpで読み込み
	const aiScene* pScene = importer.ReadFile(file, flag);
	if (!pScene) {
#ifdef _DEBUG
		m_errorStr = importer.GetErrorString();
#endif
		return false;
	}

	// 読み込み時の設定を保存
	m_loadScale = scale;
	m_loadFlip = flip;

	// ディレクトリの読み取り
	std::string directory = file;
	auto strIt = directory.begin();
	while (strIt != directory.end()) {
		if (*strIt == '/')
			*strIt = '\\';
		++strIt;
	}
	directory = directory.substr(0, directory.find_last_of('\\') + 1);

	// ノードの作成
	MakeBoneNodes(pScene);
	// メッシュ作成
	MakeMesh(pScene, scale, flip);
	// マテリアルの作成
	MakeMaterial(pScene, directory);

	return true;
}

/*
* @brief 描画
* @param[in] meshNo 描画するメッシュ、-1は全部表示
* @param[in] func メッシュ描画コールバック
*/
void Model::Draw(int meshNo)
{
	// シェーダー設定
	m_pVS->Bind();
	m_pPS->Bind();


	// 描画数設定
	size_t drawNum = m_meshes.size();
	if (meshNo != -1)
		drawNum = meshNo + 1;
	else
		meshNo = 0;


	// 描画
	for (UINT i = meshNo; i < drawNum; ++i)
	{
		
	m_pPS->SetTexture(0, m_materials[m_meshes[i].materialID].pTexture);
	
		m_meshes[i].pMesh->Draw();
	}
}
void Model::DrawShadow(int meshNo)
{
	if (m_pVS == nullptr) return;

	ID3D11DeviceContext* context = GetContext();

	// 頂点シェーダーと入力レイアウトを設定
	m_pVS->Bind();

	// シャドウマップでは色を描画しない
	context->PSSetShader(nullptr, nullptr, 0);

	const int meshCount =
		static_cast<int>(m_meshes.size());

	if (meshNo == -1)
	{
		for (int i = 0; i < meshCount; ++i)
		{
			if (m_meshes[i].pMesh != nullptr)
			{
				m_meshes[i].pMesh->Draw();
			}
		}
	}
	else if (meshNo >= 0 && meshNo < meshCount)
	{
		if (m_meshes[meshNo].pMesh != nullptr)
		{
			m_meshes[meshNo].pMesh->Draw();
		}
	}
}
/*
* @brief メッシュ情報取得
* @param[in] index メッシュ番号
* @return 該当メッシュ情報
*/
const Model::Mesh* Model::GetMesh(unsigned int index)
{
	if (index < GetMeshNum())
	{
		return &m_meshes[index];
	}
	return nullptr;
}

/*
* @brief メッシュ数取得
*/
uint32_t Model::GetMeshNum()
{
	return static_cast<uint32_t>(m_meshes.size());
}

/*
* @brief マテリアル情報取得
* @param[in] index マテリアル番号
* @return 該当マテリアル情報
*/
const Model::Material* Model::GetMaterial(unsigned int index)
{
	if (index < GetMaterialNum())
	{
		return &m_materials[index];
	}
	return nullptr;
}

/*
* @brief マテリアル数取得
*/
uint32_t Model::GetMaterialNum()
{
	return static_cast<uint32_t>(m_materials.size());
}

/*
* @brief アニメーション後の変換行列取得
* @param[in] index ボーン番号
* @return 該当ボーンの変換行列
*/
DirectX::XMMATRIX Model::GetBone(NodeIndex index)
{
	if (index < m_nodes.size())
	{
		return m_nodes[index].mat;
	}
	return DirectX::XMMatrixIdentity();
}

/*
* @brief アニメーション情報取得
* @param[in] no アニメ番号
* @return 該当アニメーション情報
*/
const Model::Animation* Model::GetAnimation(AnimeNo no)
{
	if (AnimeNoCheck(no))
	{
		return &m_animes[no];
	}
	return nullptr;
}


/*
* @brief アニメーション読み込み
* @param[in] file 読み込むアニメーションファイルへのパス
* @return 内部で割り当てられたアニメーション番号
*/
Model::AnimeNo Model::AddAnimation(const char* file)
{
#ifdef _DEBUG
	m_errorStr = "";
#endif

	// assimpの設定
	Assimp::Importer importer;
	int flag = 0;
	flag |= aiProcess_Triangulate;
	flag |= aiProcess_FlipUVs;
	if (m_loadFlip == Flip::XFlip)  flag |= aiProcess_MakeLeftHanded;

	// assimpで読み込み
	const aiScene* pScene = importer.ReadFile(file, flag);
	if (!pScene)
	{
#ifdef _DEBUG
		m_errorStr += importer.GetErrorString();
#endif
		return ANIME_NONE;
	}

	// アニメーションチェック
	if (!pScene->HasAnimations())
	{
#ifdef _DEBUG
		m_errorStr += "no animation.";
#endif
		return ANIME_NONE;
	}

	// アニメーションデータ確保
	aiAnimation* assimpAnime = pScene->mAnimations[0];
	m_animes.push_back(Animation());
	Animation& anime = m_animes.back();

	// アニメーション設定
	float animeFrame = static_cast<float>(assimpAnime->mTicksPerSecond);
	anime.totalTime = static_cast<float>(assimpAnime->mDuration )/ animeFrame;
	anime.channels.resize(assimpAnime->mNumChannels);
	Channels::iterator channelIt = anime.channels.begin();
	while (channelIt != anime.channels.end())
	{
		// 対応するチャンネル(ボーン)を探索
		uint32_t channelIdx = static_cast<uint32_t>(channelIt - anime.channels.begin());
		aiNodeAnim* assimpChannel = assimpAnime->mChannels[channelIdx];




		Model::Nodes::iterator nodeIt = std::find_if(m_nodes.begin(), m_nodes.end(),
			[assimpChannel](Node& node) {
				return node.name == assimpChannel->mNodeName.data;
			});


		if (nodeIt == m_nodes.end())
		{
			channelIt->index = INDEX_NONE;
			++ channelIt;
			continue;
		}

		// 各キーの値を設定
		channelIt->index = static_cast<NodeIndex>(nodeIt - m_nodes.begin());
		Timeline& timeline = channelIt->timeline;

		// 一度XMVECTOR型で格納
		using XMVectorKey = std::pair<float, DirectX::XMVECTOR>;
		using XMVectorKeys = std::map<float, DirectX::XMVECTOR>;
		XMVectorKeys keys[3];
		// 位置
		for (UINT i = 0; i < assimpChannel->mNumPositionKeys; ++i)
		{
			aiVectorKey& key = assimpChannel->mPositionKeys[i];

			keys[0].insert(XMVectorKey(static_cast<float>(key.mTime) / animeFrame,
					DirectX::XMVectorSet(key.mValue.x, key.mValue.y, key.mValue.z, 0.0f)
			));
		}
		// 回転
		for (UINT i = 0; i < assimpChannel->mNumRotationKeys; ++i)
		{
			aiQuatKey& key = assimpChannel->mRotationKeys[i];
			keys[1].insert(XMVectorKey(static_cast<float>(key.mTime) / animeFrame,
				DirectX::XMVectorSet(key.mValue.x, key.mValue.y, key.mValue.z, key.mValue.w)));
		}
		// 拡縮
		for (UINT i = 0; i < assimpChannel->mNumScalingKeys; ++i)
		{
			aiVectorKey& key = assimpChannel->mScalingKeys[i];
			keys[2].insert(XMVectorKey(static_cast<float>(key.mTime) / animeFrame,
				DirectX::XMVectorSet(key.mValue.x, key.mValue.y, key.mValue.z, 0.0f)));
		}

		// 各タイムラインの先頭の参照を設定
		XMVectorKeys::iterator it[] = {keys[0].begin(), keys[1].begin(), keys[2].begin()};
		for (int i = 0; i < 3; ++i)
		{
			// キーが一つしかない場合は、参照終了
			if (keys[i].size() == 1)
				++ it[i];
		}

		// 各要素ごとのタイムラインではなく、すべての変換を含めたタイムラインの作成
		while (it[0] != keys[0].end() && it[1] != keys[1].end() && it[2] != keys[2].end())
		{
			// 現状の参照位置で一番小さい時間を取得
			float time = anime.totalTime;
			for (int i = 0; i < 3; ++i)
			{
				if (it[i] != keys[i].end())
				{
					time = std::min(it[i]->first, time);
				}
			}

			// 時間に基づいて補間値を計算
			DirectX::XMVECTOR result[3];
			for (int i = 0; i < 3; ++i)
			{
				// 先頭のキーより小さい時間であれば、先頭の値を設定
				if (time < keys[i].begin()->first)
				{
					result[i] = keys[i].begin()->second;
				}
				// 最終キーより大きい時間であれば、最終の値を設定
				else if (keys[i].rbegin()->first <= time)
				{
					result[i] = keys[i].rbegin()->second;
					it[i] = keys[i].end();
				}
				// キー同士に挟まれた時間であれば、補間値を計算
				else
				{
					// 参照している時間と同じであれば、次の参照へキーを進める
					if (it[i]->first <= time)
					{
						++it[i];
					}

					// 補間値の計算
					XMVectorKeys::iterator prev = it[i];
					--prev;
					float rate = (time - prev->first) / (it[i]->first - prev->first);
					result[i] = DirectX::XMVectorLerp(prev->second, it[i]->second, rate);
				}
			}

			// 指定時間に基づいたキーを追加
			Transform transform;
			DirectX::XMStoreFloat3(&transform.translate, result[0]);
			DirectX::XMStoreFloat4(&transform.quaternion, result[1]);
			DirectX::XMStoreFloat3(&transform.scale, result[2]);
			timeline.insert(Key(time, transform));
		}

		++ channelIt;
	}
	// 有効なアニメーションを持つノードを記録
	std::vector<bool> hasChannel(m_nodes.size(), false);

	for (const auto& channel : anime.channels)
	{
		if (channel.index != INDEX_NONE &&
			!channel.timeline.empty())
		{
			hasChannel[channel.index] = true;
		}
	}

	// アニメーションキーを持たないノードの姿勢を補完
	for (size_t i = 0; i < m_nodes.size(); ++i)
	{
		// 既にアニメーションがある場合は変更しない
		if (hasChannel[i])
			continue;

		// ルートノードは除外
		if (m_nodes[i].parent == INDEX_NONE)
			continue;

		// アニメーションFBXから同名ノードを検索
		aiString nodeName;
		nodeName.Set(m_nodes[i].name);

		const aiNode* animNode =
			pScene->mRootNode->FindNode(nodeName);

		if (!animNode || !animNode->mParent)
			continue;

		// 同じ階層のノードであることを確認
		if (m_nodes[m_nodes[i].parent].name !=
			animNode->mParent->mName.C_Str())
			continue;

		// メッシュノードは対象外
		if (animNode->mNumMeshes > 0)
			continue;

		// アニメーションFBX内の固定姿勢を取得
		DirectX::XMMATRIX local =
			GetMatrixFromAssimpMatrix(
				animNode->mTransformation);

		DirectX::XMVECTOR scale;
		DirectX::XMVECTOR rotation;
		DirectX::XMVECTOR position;

		// 行列を位置・回転・拡縮に分解
		if (!DirectX::XMMatrixDecompose(
			&scale, &rotation, &position, local))
		{
			continue;
		}

		Transform transform{};

		DirectX::XMStoreFloat3(
			&transform.translate, position);

		DirectX::XMStoreFloat4(
			&transform.quaternion, rotation);

		DirectX::XMStoreFloat3(
			&transform.scale, scale);

		// 固定姿勢を0秒のキーフレームとして登録
		Channel channel{};
		channel.index = static_cast<NodeIndex>(i);

		channel.timeline.insert(Key(0.0f, transform));

		anime.channels.push_back(channel);
	}

	// アニメ番号を返す
	return static_cast<AnimeNo>(m_animes.size() - 1);
}

/*
* @brief アニメーションの更新処理
* @param[in] tick アニメーション経過時間
*/
void Model::Step(float tick)
{
	// アニメーションの再生確認
	if (m_playNo == ANIME_NONE) { return; }

	for (int i = 0;i < MAX_TRANSFORM;++i)
	{
		std::fill(m_hasAnime[i].begin(), m_hasAnime[i].end(), false);
	}
	//--- アニメーション行列の更新
	// パラメトリック
	if (m_playNo == PARAMETRIC_ANIME || m_blendNo == PARAMETRIC_ANIME)
	{
		CalcAnime(PARAMETRIC0, m_parametric[0]);
		CalcAnime(PARAMETRIC1, m_parametric[1]);
	}
	// メインアニメ
	if (m_playNo != ANIME_NONE && m_playNo != PARAMETRIC_ANIME)
	{
		CalcAnime(MAIN, m_playNo);
	}
	// ブレンドアニメ
	if (m_blendNo != ANIME_NONE && m_blendNo != PARAMETRIC_ANIME)
	{
		CalcAnime(BLEND, m_blendNo);
	}

	// アニメーション行列に基づいて骨行列を更新
	CalcBones(0, DirectX::XMMatrixScaling(m_loadScale, m_loadScale, m_loadScale));

	//--- アニメーションの時間更新
	// メインアニメ
	UpdateAnime(m_playNo, tick);
	// ブレンドアニメ
	if (m_blendNo != ANIME_NONE)
	{
		UpdateAnime(m_blendNo, tick);
		m_blendTime += tick;
		if (m_blendTime >= m_blendTotalTime)
		{
			// ブレンドアニメの自動終了
			m_blendTime = 0.0f;
			m_blendTotalTime = 0.0f;
			m_playNo = m_blendNo;
			m_blendNo = ANIME_NONE;
		}
	}
	// パラメトリック
	if (m_playNo == PARAMETRIC_ANIME || m_blendNo == PARAMETRIC_ANIME)
	{
		UpdateAnime(m_parametric[0], tick);
		UpdateAnime(m_parametric[1], tick);
	}
}

/*
* @brief アニメーション再生
* @param[in] no 再生するアニメーション番号
* @param[in] loop ループ再生フラグ
* @param[in] speed 再生速度
*/
void Model::Play(AnimeNo no, bool loop, float speed)
{
	// 再生チェック
	if (!AnimeNoCheck(no)) { return; }
	if (m_playNo == no) { return; }

	// 合成アニメーションかチェック
	if (no != PARAMETRIC_ANIME)
	{
		// 通常の初期化
		InitAnime(no);
		m_animes[no].isLoop = loop;
		m_animes[no].speed = speed;
	}
	else
	{
		// 合成アニメーションの元になっているアニメーションを初期化
		InitAnime(m_parametric[0]);
		InitAnime(m_parametric[1]);
		m_animes[m_parametric[0]].isLoop = loop;
		m_animes[m_parametric[1]].isLoop = loop;
		SetParametricBlend(0.0f);
	}

	// 再生アニメーションの設定
	m_playNo = no;
}

/*
* @brief ブレンド再生
* @param[in] no アニメーション番号
* @param[in] blendTime ブレンドに掛ける時間
* @param[in] loop ループフラグ
* @param[in] speed 再生速度
*/
void Model::PlayBlend(AnimeNo no, float blendTime, bool loop, float speed)
{
	// 再生チェック
	if (!AnimeNoCheck(no)) { return; }

	// 合成アニメーションかチェック
	if (no != PARAMETRIC_ANIME)
	{
		InitAnime(no);
		m_animes[no].isLoop = loop;
		m_animes[no].speed = speed;
	}
	else
	{
		// 合成アニメーションの元になっているアニメーションを初期化
		InitAnime(m_parametric[0]);
		InitAnime(m_parametric[1]);
		m_animes[m_parametric[0]].isLoop = loop;
		m_animes[m_parametric[1]].isLoop = loop;
		SetParametricBlend(0.0f);
	}

	// ブレンドの設定
	m_blendTime = 0.0f;
	m_blendTotalTime = blendTime;
	m_blendNo = no;
}

/*
* @brief 合成元アニメーションの設定
* @param[in] no1 合成元アニメ1
* @param[in] no2 合成元アニメ2
*/
void Model::SetParametric(AnimeNo no1, AnimeNo no2)
{
	// アニメーションチェック
	if (!AnimeNoCheck(no1)) { return; }
	if (!AnimeNoCheck(no2)) { return; }

	// 合成設定
	m_parametric[0] = no1;
	m_parametric[1] = no2;
	SetParametricBlend(0.0f);
}

/*
* @brief アニメーションの合成割合設定
* @param[in] blendRate 合成割合
*/
void Model::SetParametricBlend(float blendRate)
{
	// 合成元アニメが設定されているか確認
	if (m_parametric[0] == ANIME_NONE || m_parametric[1] == ANIME_NONE) return;

	// 合成割合設定
	m_parametricBlend = blendRate;

	// 割合に基づいてアニメーションの再生速度を設定
	Animation& anime1 = m_animes[m_parametric[0]];
	Animation& anime2 = m_animes[m_parametric[1]];
	float blendTotalTime = anime1.totalTime * (1.0f - m_parametricBlend) + anime2.totalTime * m_parametricBlend;
	anime1.speed = anime1.totalTime / blendTotalTime;
	anime2.speed = anime2.totalTime / blendTotalTime;
}

/*
* @brief アニメーションの再生時間を変更
* @param[in] no 変更するアニメ
* @param[in] time 新しい再生時間
*/
void Model::SetAnimationTime(AnimeNo no, float time)
{
	// アニメーションチェック
	if (!AnimeNoCheck(no)) { return; }

	// 再生時間変更
	Animation& anime = m_animes[no];
	anime.nowTime = time;
	while (anime.nowTime >= anime.totalTime)
	{
		anime.nowTime -= anime.totalTime;
	}
}

void Model::SetMeshBones(unsigned int meshIndex)
{
	using namespace DirectX;
	using Clock = std::chrono::steady_clock;

	if (meshIndex >= m_meshes.size())
		return;


	constexpr unsigned int MAX_SHADER_BONES = 200;

	static const std::array<XMFLOAT4X4, MAX_SHADER_BONES>identityBones = []()
		{
			std::array<XMFLOAT4X4, MAX_SHADER_BONES>result{};
			for (auto& bone : result)
			{
				XMStoreFloat4x4(&bone, XMMatrixIdentity());
			}
			return result;
		}();
	auto boneMatrices = identityBones;
	const Mesh& mesh = m_meshes[meshIndex];

	const size_t count = (std::min)(mesh.bones.size(), static_cast<size_t>(MAX_BONE));

	for (size_t i = 0;i < count;++i)
	{
		XMMATRIX skin = mesh.bones[i].invOffset * GetBone(mesh.bones[i].index);
		XMStoreFloat4x4(&boneMatrices[i], XMMatrixTranspose(skin));
	}
	ShaderList::SetBones(boneMatrices.data());

}


/*
* @brief 再生フラグの取得
* @param[in] no 調べるアニメ番号
* @return 現在再生中ならtrue
*/
bool Model::IsPlay(AnimeNo no)
{
	// アニメーションチェック
	if (!AnimeNoCheck(no)) { return false; }

	// パラメトリックは合成元のアニメを基準に判断
	if (no == PARAMETRIC_ANIME) { no = m_parametric[0]; }

	// 再生時間の判定
	if (m_animes[no].totalTime < m_animes[no].nowTime) { return false; }

	// それぞれの再生番号に設定されているか確認
	if (m_playNo == no) { return true; }
	if (m_blendNo == no) { return true; }
	if (m_playNo == PARAMETRIC_ANIME || m_blendNo == PARAMETRIC_ANIME)
	{
		if (m_parametric[0] == no) { return true; }
		if (m_parametric[1] == no) { return true; }
	}

	// 再生中でない
	return false;
}

/*
* @brief 再生中の番号の取得
* @return アニメ番号
*/
Model::AnimeNo Model::GetPlayNo()
{
	return m_playNo;
}

/*
* @brief 再生中のブレンドアニメの取得
* @return アニメ番号
*/
Model::AnimeNo Model::GetBlendNo()
{
	return m_blendNo;
}

bool Model::BuildGlobalBonePalette()
{
	m_globalBones.clear();
	for (Mesh& mesh : m_meshes)
	{
		std::vector<unsigned int>remap;
		remap.resize(mesh.bones.size());
		for (size_t i = 0;i < mesh.bones.size();++i)
		{
			if (m_globalBones.size() >= MAX_BONE)
			{
			
			m_globalBones.clear();
			return false;
			}
			remap[i] = static_cast<unsigned int>(m_globalBones.size());
			m_globalBones.push_back(mesh.bones[i]);

		}
		for (Vertex& vertex : mesh.vertices)
		{
			for (int j = 0;j < 4;++j)
			{
				if (vertex.weight[j] <= 0.0f)
				{
					vertex.index[j] = 0;
					continue;
				}
				const unsigned int localIndex = vertex.index[j];
				if (localIndex >= remap.size())
				{
					m_globalBones.clear();
					return false;
				}
				vertex.index[j] = remap[localIndex];
					
			}
		}
	}
	return true;
}

void Model::SetGlobalBones()
{
	using namespace DirectX;

	static const std::array<XMFLOAT4X4, MAX_BONE>
		identityBones = []()
		{
			std::array<XMFLOAT4X4, MAX_BONE> result{};

			for (auto& mat : result)
			{
				XMStoreFloat4x4(
					&mat,
					XMMatrixIdentity()
				);
			}

			return result;
		}();

	auto matrices = identityBones;

	for (size_t i = 0; i < m_globalBones.size(); ++i)
	{
		const Bone& bone = m_globalBones[i];

		XMMATRIX skin =
			bone.invOffset *
			GetBone(bone.index);

		XMStoreFloat4x4(
			&matrices[i],
			XMMatrixTranspose(skin)
		);
	}

	// 敵1体につき1回の転送
	ShaderList::SetBones(matrices.data());

}

bool Model::UsesGlobalBones() const
{
	return m_useGlobalBones;
}


#ifdef _DEBUG

/*
* @brief エラーメッセージ取得
* @returnn エラーメッセージ
*/
std::string Model::GetError()
{
	return m_errorStr;
}

/*
* @brief ボーンデバッグ描画
*/
void Model::DrawBone()
{
	// 再帰処理
	std::function<void(int, DirectX::XMFLOAT3)> FuncDrawBone =
		[&FuncDrawBone, this](int idx, DirectX::XMFLOAT3 parent)
	{
		// 親ノードから現在位置まで描画
		DirectX::XMFLOAT3 pos;
		DirectX::XMStoreFloat3(&pos, DirectX::XMVector3TransformCoord(DirectX::XMVectorZero(), m_nodes[idx].mat));
		Geometory::AddLine(parent, pos, DirectX::XMFLOAT4(1.0f, 0.0f, 0.0f, 1.0f));

		// 子ノードの描画
		auto it = m_nodes[idx].children.begin();
		while (it != m_nodes[idx].children.end())
		{
			FuncDrawBone(*it, pos);
			++it;
		}
	};

	// 描画実行
	FuncDrawBone(0, DirectX::XMFLOAT3());
	Geometory::DrawLines();
}

#endif


void Model::MakeBoneNodes(const void* ptr)
{
	// 再帰処理でAssimpのノード情報を読み取り
	std::function<NodeIndex(aiNode*, NodeIndex, DirectX::XMMATRIX mat)> FuncAssimpNodeConvert =
		[&FuncAssimpNodeConvert, this](aiNode* assimpNode, NodeIndex parent, DirectX::XMMATRIX mat)
	{
		DirectX::XMMATRIX transform = GetMatrixFromAssimpMatrix(assimpNode->mTransformation);
		std::string name = assimpNode->mName.data;
		if (false&&name.find("$AssimpFbx") != std::string::npos)
		{
			mat = transform * mat;
			return FuncAssimpNodeConvert(assimpNode->mChildren[0], parent, mat);
		}
		else
		{
			// Assimpのノード情報をモデルクラスへ格納
			Node node;
			node.name = assimpNode->mName.data;
			node.parent = parent;
			node.children.resize(assimpNode->mNumChildren);
			node.bindLocal = transform * mat;
			node.mat = node.bindLocal;

			// ノードリストに追加
			m_nodes.push_back(node);
			NodeIndex nodeIndex = static_cast<NodeIndex>(m_nodes.size() - 1);

			// 子要素も同様に変換
			for (UINT i = 0; i < assimpNode->mNumChildren; ++i)
			{
				m_nodes[nodeIndex].children[i] = FuncAssimpNodeConvert(
					assimpNode->mChildren[i], nodeIndex, DirectX::XMMatrixIdentity());
			}
			return nodeIndex;
		}
	};

	// ノード作成
	m_nodes.clear();
	FuncAssimpNodeConvert(reinterpret_cast<const aiScene*>(ptr)->mRootNode, INDEX_NONE, DirectX::XMMatrixIdentity());

	// アニメーション計算領域に、ノード数分の初期データを作成
	Transform init = {
		DirectX::XMFLOAT3(0.0f, 0.0f, 0.0f),
		DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f),
		DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f)
	};
	for (int i = 0; i < MAX_TRANSFORM; ++i)
	{
		m_nodeTransform[i].resize(m_nodes.size(), init);

		m_hasAnime[i].assign(m_nodes.size(), false);
	}
}

void Model::MakeWeight(const void* ptr, int meshIdx)
{
	const aiScene* pScene = reinterpret_cast<const aiScene*>(ptr);

	// メッシュに対応するボーンがあるか
	aiMesh* assimpMesh = pScene->mMeshes[meshIdx];
	Mesh& mesh = m_meshes[meshIdx];
	if (assimpMesh->HasBones())
	{
		// メッシュ内の頂点領域作成
		struct WeightPair
		{
			unsigned int idx;
			float weight;
		};
		std::vector<std::vector<WeightPair>> weights;
		weights.resize(mesh.vertices.size());


		// メッシュに割り当てられているボーン領域確保
		mesh.bones.resize(assimpMesh->mNumBones);
		for (auto boneIt = mesh.bones.begin(); boneIt != mesh.bones.end(); ++boneIt)
		{
			UINT boneIdx = static_cast<UINT>(boneIt - mesh.bones.begin());
			aiBone* assimpBone = assimpMesh->mBones[boneIdx];
			// 構築済みのボーンノードから該当ノードを取得
			std::string boneName = assimpBone->mName.data;
			auto nodeIt = std::find_if(m_nodes.begin(), m_nodes.end(),
				[boneName](const Node& val) {
				return val.name == boneName;
			});
			// メッシュに割り当てられているボーンが、ノードに存在しない
			if (nodeIt == m_nodes.end())
			{
				boneIt->index = INDEX_NONE;
				continue;
			}

			// メッシュのボーンとノードの紐づけ
			boneIt->index = static_cast<NodeIndex>(nodeIt - m_nodes.begin());
			boneIt->invOffset = GetMatrixFromAssimpMatrix(assimpBone->mOffsetMatrix);
			boneIt->invOffset.r[3].m128_f32[0] *= m_loadScale;
			boneIt->invOffset.r[3].m128_f32[1] *= m_loadScale;
			boneIt->invOffset.r[3].m128_f32[2] *= m_loadScale;
			boneIt->invOffset =
				DirectX::XMMatrixScaling(m_loadFlip == ZFlipUseAnime ? -1.0f : 1.0f, 1.0f, 1.0f) *
				boneIt->invOffset * 
				DirectX::XMMatrixScaling(1.f / m_loadScale, 1.f / m_loadScale, 1.f / m_loadScale);

			// ウェイトの設定
			UINT weightNum = assimpBone->mNumWeights;
			for (UINT i = 0; i < weightNum; ++i)
			{
				aiVertexWeight weight = assimpBone->mWeights[i];
				weights[weight.mVertexId].push_back({boneIdx, weight.mWeight});
			}
		}

		// 取得してきた頂点ウェイトを設定
		for (int i = 0; i < weights.size(); ++i)
		{
			if (weights[i].size() >= 4)
			{
				std::sort(weights[i].begin(), weights[i].end(), [](WeightPair& a, WeightPair& b) {
					return a.weight > b.weight;
				});
				// ウェイト数4に合わせて正規化
				float total = 0.0f;
				for (int j = 0; j < 4; ++j)
					total += weights[i][j].weight;
				for (int j = 0; j < 4; ++j)
					weights[i][j].weight /= total;
			}
			for (int j = 0; j < weights[i].size() && j < 4; ++j)
			{
				mesh.vertices[i].index[j] = weights[i][j].idx;
				mesh.vertices[i].weight[j] = weights[i][j].weight;
			}
		}
	}
	//else
	//{
	//	// メッシュの親ノードをトランスフォーム元として計算
	//	std::string nodeName = assimpMesh->mName.data;
	//	auto nodeIt = std::find_if(m_nodes.begin(), m_nodes.end(),
	//		[nodeName](const Node& val) {
	//			return val.name == nodeName;
	//		});
	//	if (nodeIt == m_nodes.end())
	//	{
	//		return;	// ボーンデータなし
	//	}

	//	// メッシュでない親ノードを再帰探索
	//	std::function<int(int)> FuncFindNode =
	//		[&FuncFindNode, this, pScene](NodeIndex parent)
	//	{
	//		std::string name = m_nodes[parent].name;
	//		for (UINT i = 0; i < pScene->mNumMeshes; ++i)
	//		{
	//			if (name == pScene->mMeshes[i]->mName.data)
	//			{
	//				return FuncFindNode(m_nodes[parent].parent);
	//			}
	//		}
	//		return parent;
	//	};

	//	Bone bone;
	//	bone.index = FuncFindNode(nodeIt->parent);
	//	bone.invOffset = DirectX::XMMatrixInverse(nullptr, m_nodes[bone.index].mat);
	//	for (auto vtxIt = mesh.vertices.begin(); vtxIt != mesh.vertices.end(); ++vtxIt)
	//	{
	//		vtxIt->weight[0] = 1.0f;
	//	}

	//	mesh.bones.resize(1);
	//	mesh.bones[0] = bone;
	//}

else
{
	using namespace DirectX;

	// メッシュ番号から所属ノードを探す
	std::function<const aiNode* (const aiNode*)> FindMeshNode;

	FindMeshNode = [&](const aiNode* node) -> const aiNode*
		{
			if (node == nullptr) return nullptr;

			// このノードが対象メッシュを持っているか
			for (unsigned int i = 0; i < node->mNumMeshes; ++i)
			{
				if (node->mMeshes[i] ==
					static_cast<unsigned int>(meshIdx))
				{
					return node;
				}
			}

			// 子ノードを再帰的に探索
			for (unsigned int i = 0; i < node->mNumChildren; ++i)
			{
				const aiNode* result =
					FindMeshNode(node->mChildren[i]);

				if (result != nullptr)
					return result;
			}

			return nullptr;
		};

	const aiNode* ownerNode =
		FindMeshNode(pScene->mRootNode);

	if (ownerNode == nullptr)
	{
		return;
	}

	// Modelクラスのノード番号を探す
	// Assimpの補助ノードはMakeBoneNodesで
	// 統合しているため、親方向にも探索する
	NodeIndex nodeIndex = INDEX_NONE;

	const aiNode* current = ownerNode;

	while (current != nullptr)
	{
		const std::string nodeName =
			current->mName.C_Str();

		auto it = std::find_if(
			m_nodes.begin(),
			m_nodes.end(),
			[&](const Node& node)
			{
				return node.name == nodeName;
			}
		);

		if (it != m_nodes.end())
		{
			nodeIndex = static_cast<NodeIndex>(
				it - m_nodes.begin()
				);
			break;
		}

		current = current->mParent;
	}

	if (nodeIndex == INDEX_NONE)
	{
		OutputDebugStringA(
			"Corresponding model node not found.\n");
		return;
	}

	// ボーンを持たないメッシュは
	// 所属ノードに追従する剛体として扱う
	Bone bone = {};

	bone.index = nodeIndex;

	// 頂点はMakeMeshで既にスケール済み。
	// CalcBones側のルートスケールを相殺する
	// （通常の非反転モデルを想定）
	if (m_loadScale == 0.0f)
		return;

	bone.invOffset = XMMatrixScaling(
		1.0f / m_loadScale,
		1.0f / m_loadScale,
		1.0f / m_loadScale
	);

	mesh.bones.resize(1);
	mesh.bones[0] = bone;

	// 全頂点をこのノードに100%追従させる
	for (auto& vertex : mesh.vertices)
	{
		for (int j = 0; j < 4; ++j)
		{
			vertex.weight[j] = 0.0f;
			vertex.index[j] = 0;
		}

		vertex.weight[0] = 1.0f;
	}
	}

}



bool Model::AnimeNoCheck(AnimeNo no)
{
	// パラメトリックアニメーション確認
	if (no == PARAMETRIC_ANIME)
	{
		// パラメトリックのアニメーションが両方正しく設定されているか
		return
			m_parametric[0] != ANIME_NONE &&
			m_parametric[1] != ANIME_NONE;
	}
	else
	{
		// 問題ないアニメーション番号かどうか
		return 0 <= no && no < m_animes.size();
	}
}
void Model::InitAnime(AnimeNo no)
{
	// アニメの設定なし、パラメトリックで設定されているなら初期化しない
	if (no == ANIME_NONE || no == PARAMETRIC_ANIME) { return; }

	Animation& anime = m_animes[no];
	anime.nowTime = 0.0f;
	anime.speed = 1.0f;
	anime.isLoop = false;
}
void Model::CalcAnime(AnimeTransform kind, AnimeNo no)
{
	Animation& anime = m_animes[no];
	Channels::iterator channelIt = anime.channels.begin();
	while (channelIt != anime.channels.end())
	{
		// 一致するボーンがなければスキップ
		Timeline& timeline = channelIt->timeline;
		if (channelIt->index == INDEX_NONE || timeline.empty())
		{
			++channelIt;
			continue;
		}

		m_hasAnime[kind][channelIt->index] = true;
		//--- 該当ノードの姿勢をアニメーションで更新
		Transform& transform = m_nodeTransform[kind][channelIt->index];
		if (timeline.size() <= 1)
		{
			// キーが一つしかないので値をそのまま使用
			transform = channelIt->timeline[0];
		}
		else
		{
			Timeline::iterator startIt = timeline.begin();
			if (anime.nowTime <= startIt->first)
			{
				// 先頭キーよりも前の時間なら、先頭の値を使用
				transform = startIt->second;
			}
			else if (timeline.rbegin()->first <= anime.nowTime)
			{
				// 最終キーよりも後の時間なら、最後の値を使用
				transform = timeline.rbegin()->second;
			}
			else
			{
				// 指定された時間を挟む2つのキーから、補間された値を計算
				Timeline::iterator nextIt = timeline.upper_bound(anime.nowTime);
				startIt = nextIt;
				--startIt;
				float rate = (anime.nowTime - startIt->first) / (nextIt->first - startIt->first);
				LerpTransform(&transform, startIt->second, nextIt->second, rate);
			}
		}

		++channelIt;
	}
}
void Model::UpdateAnime(AnimeNo no, float tick)
{
	if (no == PARAMETRIC_ANIME) { return; }

	Animation& anime = m_animes[no];
	anime.nowTime += anime.speed * tick;
	if (anime.isLoop)
	{
		while (anime.nowTime >= anime.totalTime)
		{
			anime.nowTime -= anime.totalTime;
		}
	}
}
//void Model::CalcBones(NodeIndex index, const DirectX::XMMATRIX parent)
//{
//	//--- アニメーションごとのパラメータを合成
//	Transform transform;
//	// パラメトリック
//	if (m_playNo == PARAMETRIC_ANIME || m_blendNo == PARAMETRIC_ANIME)
//	{
//		LerpTransform(&transform, m_nodeTransform[PARAMETRIC0][index], m_nodeTransform[PARAMETRIC1][index], m_parametricBlend);
//		if (m_playNo == PARAMETRIC_ANIME)
//		{
//			m_nodeTransform[MAIN][index] = transform;
//		}
//		if (m_blendNo == PARAMETRIC_ANIME)
//		{
//			m_nodeTransform[BLEND][index] = transform;
//		}
//	}
//	// ブレンドアニメ
//	if (m_blendNo != ANIME_NONE)
//	{
//		LerpTransform(&transform, m_nodeTransform[MAIN][index], m_nodeTransform[BLEND][index], m_blendTime / m_blendTotalTime);
//	}
//	else
//	{
//		// メインアニメのみ
//		transform = m_nodeTransform[MAIN][index];
//	}
//
//	// 該当ノードの姿勢行列を計算
//	Node& node = m_nodes[index];
//	DirectX::XMMATRIX local;
//
//	if (!hasAnimation)
//	{
//		local = node.bindLocal;
//	}
//	else
//	{
//		DirectX::XMMATRIX T = DirectX::XMMatrixTranslationFromVector(DirectX::XMLoadFloat3(&transform.translate));
//		DirectX::XMMATRIX R = DirectX::XMMatrixRotationQuaternion(DirectX::XMLoadFloat4(&transform.quaternion));
//		DirectX::XMMATRIX S = DirectX::XMMatrixScalingFromVector(DirectX::XMLoadFloat3(&transform.scale));
//		local = S * R * T;
//	}
//	node.mat = local* parent;
//
//	// 子要素の姿勢を更新
//	Children::iterator it = node.children.begin();
//	while (it != node.children.end())
//	{
//		CalcBones(*it, node.mat);
//		++it;
//	}
//}

void Model::CalcBones(
	NodeIndex index,
	const DirectX::XMMATRIX parent)
{
	using namespace DirectX;

	Node& node = m_nodes[index];

	// アニメーション姿勢を行列に変換
	auto MakeMatrix = [](const Transform& tr) -> XMMATRIX
		{
			XMMATRIX S = XMMatrixScalingFromVector(XMLoadFloat3(&tr.scale));
			//XMMATRIX S = XMMatrixIdentity();
			XMVECTOR q = XMQuaternionNormalize(XMLoadFloat4(&tr.quaternion));
			XMMATRIX R = XMMatrixRotationQuaternion(q);

			XMMATRIX T = XMMatrixTranslationFromVector(
				XMLoadFloat3(&tr.translate));

			return S * R * T;
		};

	XMMATRIX local = node.bindLocal;

	// メインアニメーションがあるか
	bool hasMain = m_hasAnime[MAIN][index];

	// ブレンドアニメーションがあるか
	bool hasBlend =
		m_blendNo != ANIME_NONE &&
		m_hasAnime[BLEND][index];

	if (hasMain && hasBlend)
	{
		// 2つのアニメーションを補間
		float rate = 1.0f;

		if (m_blendTotalTime > 0.0f)
		{
			rate = m_blendTime / m_blendTotalTime;
		}

		rate = (std::max)(0.0f,
			(std::min)(rate, 1.0f));

		Transform blended;

		LerpTransform(
			&blended,
			m_nodeTransform[MAIN][index],
			m_nodeTransform[BLEND][index],
			rate
		);

		local = MakeMatrix(blended);
	}
	else if (hasBlend)
	{
		local = MakeMatrix(
			m_nodeTransform[BLEND][index]);
	}
	else if (hasMain)
	{
		local = MakeMatrix(
			m_nodeTransform[MAIN][index]);
	}

	// 初期姿勢またはアニメーション姿勢に
	// 親ノードの変換を反映
	node.mat = local * parent;

	// 子ノードを再帰的に更新
	for (NodeIndex child : node.children)
	{
		CalcBones(child, node.mat);
	}
}


//void Model::LerpTransform(Transform* pOut, const Transform& a, const Transform& b, float rate)
//{
//	DirectX::XMVECTOR vec[][2] = {
//		{ DirectX::XMLoadFloat3(&a.translate),	DirectX::XMLoadFloat3(&b.translate) },
//		{ DirectX::XMLoadFloat4(&a.quaternion),	DirectX::XMLoadFloat4(&b.quaternion) },
//		{ DirectX::XMLoadFloat3(&a.scale),		DirectX::XMLoadFloat3(&b.scale) },
//	};
//	for (int i = 0; i < 3; ++i)
//	{
//		vec[i][0] = DirectX::XMVectorLerp(vec[i][0], vec[i][1], rate);
//	}
//	DirectX::XMStoreFloat3(&pOut->translate, vec[0][0]);
//	DirectX::XMStoreFloat4(&pOut->quaternion, vec[1][0]);
//	DirectX::XMStoreFloat3(&pOut->scale, vec[2][0]);
//}


void Model::LerpTransform(
	Transform* pOut,
	const Transform& a,
	const Transform& b,
	float rate)
{
	using namespace DirectX;

	rate = (std::max)(0.0f,
		(std::min)(rate, 1.0f));

	// 位置は線形補間
	XMVECTOR posA = XMLoadFloat3(&a.translate);
	XMVECTOR posB = XMLoadFloat3(&b.translate);

	XMVECTOR pos = XMVectorLerp(
		posA, posB, rate);

	// 回転は球面線形補間
	XMVECTOR rotA = XMQuaternionNormalize(
		XMLoadFloat4(&a.quaternion));

	XMVECTOR rotB = XMQuaternionNormalize(
		XMLoadFloat4(&b.quaternion));

	XMVECTOR rot = XMQuaternionSlerp(
		rotA, rotB, rate);

	rot = XMQuaternionNormalize(rot);

	// スケールは線形補間
	XMVECTOR scaleA = XMLoadFloat3(&a.scale);
	XMVECTOR scaleB = XMLoadFloat3(&b.scale);

	XMVECTOR scale = XMVectorLerp(
		scaleA, scaleB, rate);

	XMStoreFloat3(&pOut->translate, pos);
	XMStoreFloat4(&pOut->quaternion, rot);
	XMStoreFloat3(&pOut->scale, scale);
}

bool Model::OptimizeMeshes()
{
	using namespace DirectX;
	std::vector<Bone> globalBones;
	std::vector<Mesh> mergedMeshes;

	std::map<unsigned int, size_t> materialMap;
	auto SameBone = [](const Bone& a, const Bone& b)
		{
			if (a.index != b.index)
				return false;
			XMFLOAT4X4 ma, mb;
			XMStoreFloat4x4(&ma, a.invOffset);
			XMStoreFloat4x4(&mb, b.invOffset);

			const float* pa = &ma._11;
			const float* pb = &mb._11;

			for (int i = 0; i < 16; ++i)
			{
				if (fabsf(pa[i] - pb[i]) > 0.00001f)
					return false;
			}

			return true;
		};
	for (const Mesh& src : m_meshes)
	{
		std::vector<unsigned int> remap(src.bones.size(), 0);
		for (size_t i=0;i<src.bones.size();++i)
		{
			size_t globalIndex = globalBones.size();
			for (size_t j = 0;j < globalBones.size();++j)
			{
				if (SameBone(src.bones[i], globalBones[j]))
				{
					globalIndex = j;
					break;
				}
			}

			if (globalIndex == globalBones.size())
			{
				if (globalBones.size() >= MAX_BONE)
				{
					return false;
				}
				globalBones.push_back(src.bones[i]);
			}
			remap[i] = static_cast<unsigned int>(globalIndex);
		}
		size_t targetIndex;
		auto found = materialMap.find(src.materialID);
		if (found == materialMap.end())
		{
			targetIndex = mergedMeshes.size();
			materialMap[src.materialID] = targetIndex;

			mergedMeshes.emplace_back();
			Mesh& dst = mergedMeshes.back();
			dst.pMesh = nullptr;
			dst.materialID = src.materialID;
		}
		else
		{
			targetIndex = found->second;
		}
		Mesh& dst = mergedMeshes[targetIndex];
		const size_t vertexOffset = dst.vertices.size();

		for (const Vertex& srcVertex : src.vertices)
		{
			Vertex vertex = srcVertex;

			for (int j = 0; j < 4; ++j)
			{
				if (vertex.weight[j] <= 0.0f)
				{
					vertex.index[j] = 0;
					continue;
				}

				const unsigned int localIndex =
					vertex.index[j];

				if (localIndex >= remap.size())
				{
					return false;
				}

				vertex.index[j] = remap[localIndex];
			}

			dst.vertices.push_back(vertex);
		}

		// インデックスを統合後の頂点番号に変更
		for (unsigned long index : src.indices)
		{
			dst.indices.push_back(
				static_cast<unsigned long>(
					vertexOffset + index
					)
			);
		}
	}

	// すべての処理が成功してから反映
	m_globalBones = std::move(globalBones);
	m_meshes.swap(mergedMeshes);

	return true;
}


