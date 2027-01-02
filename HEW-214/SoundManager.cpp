#include "SoundManager.h"

#include <cstddef>
#include <cstdlib>
#include <cstdio>

#include "cri/data/BGM.h"
#include "cri/data/SE.h"

namespace
{
    // BGMとSEの発音枠を完全に分ける。合計は従来の標準8ボイス。
    constexpr CriAtomExVoicePoolIdentifier BGM_POOL_ID = 1;
    constexpr CriAtomExVoicePoolIdentifier SE_POOL_ID = 2;
    constexpr CriSint32 BGM_VOICES = 2;
    constexpr CriSint32 SE_VOICES = 6;

    // データのカテゴリ・ボイスリミットを音の用途ごとに数える。
    // 同一カテゴリやグループに属していてもBGMとSEが競合しない。
    CriAtomExSoundObjectHn CreateSoundScope()
    {
        CriAtomExSoundObjectConfig config{};
        criAtomExSoundObject_SetDefaultConfig(&config);
        config.enable_voice_limit_scope = CRI_TRUE;
        config.enable_category_cue_limit_scope = CRI_TRUE;
        return criAtomExSoundObject_Create(&config, nullptr, 0);
    }

    void ReleaseSoundScope(CriAtomExSoundObjectHn& scope)
    {
        if (!scope) return;
        criAtomExSoundObject_DeleteAllPlayers(scope);
        criAtomExSoundObject_Destroy(scope);
        scope = nullptr;
    }

    void* CRIAPI SoundMalloc(void* obj, CriUint32 size)
    {
        (void)obj;
        return std::malloc(static_cast<std::size_t>(size));
    }

    void CRIAPI SoundFree(void* obj, void* memory)
    {
        (void)obj;
        std::free(memory);
    }
}

SoundManager g_sound;

HRESULT SoundManager::Initialize()
{
    if (m_criInitialized)
    {
        return S_OK;
    }

    // CRIの初期化より前に、メモリ確保・解放関数を登録する。
    criAtomEx_SetUserAllocator(SoundMalloc, SoundFree, nullptr);

    criAtomEx_Initialize_PC(nullptr, nullptr, 0);
    m_criInitialized = true;

    if (criAtomEx_RegisterAcfFile(
        nullptr,
        "cri/data/HEW214.acf",
        nullptr,
        0) != CRI_TRUE)
    {
        Finalize();
        return E_FAIL;
    }
    m_acfRegistered = true;

    // ACB内の音声を使う設定。従来どおりメモリ再生。
    CriAtomExStandardVoicePoolConfig voicePoolConfig{};
    criAtomExVoicePool_SetDefaultConfigForStandardVoicePool(&voicePoolConfig);
    voicePoolConfig.player_config.streaming_flag = CRI_FALSE;

    // 連打でSEの枠が満杯になっても、BGMの枠は奪えない。
    voicePoolConfig.identifier = BGM_POOL_ID;
    voicePoolConfig.num_voices = BGM_VOICES;
    m_bgmVoicePool = criAtomExVoicePool_AllocateStandardVoicePool(
        &voicePoolConfig, nullptr, 0);

    voicePoolConfig.identifier = SE_POOL_ID;
    voicePoolConfig.num_voices = SE_VOICES;
    m_seVoicePool = criAtomExVoicePool_AllocateStandardVoicePool(
        &voicePoolConfig, nullptr, 0);

    if (!m_bgmVoicePool || !m_seVoicePool)
    {
        OutputDebugStringA("[Sound] Voice pool creation failed.\n");
        Finalize();
        return E_FAIL;
    }

    // メモリ再生用に、AWBのパスは指定しない。
    m_bgmAcb = criAtomExAcb_LoadAcbFile(
        nullptr,
        "cri/data/BGM.acb",
        nullptr,
        nullptr,
        nullptr,
        0);

    m_seAcb = criAtomExAcb_LoadAcbFile(
        nullptr,
        "cri/data/SE.acb",
        nullptr,
        nullptr,
        nullptr,
        0);

    if (!m_bgmAcb || !m_seAcb)
    {
        Finalize();
        return E_FAIL;
    }

    m_bgmPlayer = criAtomExPlayer_Create(nullptr, nullptr, 0);
    m_sePlayer = criAtomExPlayer_Create(nullptr, nullptr, 0);

    if (!m_bgmPlayer || !m_sePlayer)
    {
        Finalize();
        return E_FAIL;
    }

    // プレーヤーも、それぞれの専用発音枠に接続する。
    criAtomExPlayer_SetVoicePoolIdentifier(m_bgmPlayer, BGM_POOL_ID);
    criAtomExPlayer_SetVoicePoolIdentifier(m_sePlayer, SE_POOL_ID);

    // プール側の発音制限と、カテゴリ側のキュー制限を別々に保護する。
    criAtomExPlayer_SetVoicePriority(m_bgmPlayer, 255);
    criAtomExPlayer_SetCuePriority(m_bgmPlayer, 255);
    criAtomExPlayer_SetVoiceControlMethod(m_bgmPlayer, CRIATOMEX_PREFER_FIRST);

    criAtomExPlayer_SetVoicePriority(m_sePlayer, 0);
    criAtomExPlayer_SetCuePriority(m_sePlayer, 0);
    criAtomExPlayer_SetVoiceControlMethod(m_sePlayer, CRIATOMEX_PREFER_LAST);

    // BGMとSEで同じACFカテゴリ／ボイスリミットグループを使っていても、
    // 制限を別スコープ内で数えることで互いの再生を停止させない。
    m_bgmScope = CreateSoundScope();
    m_seScope = CreateSoundScope();
    if (m_bgmScope && m_seScope)
    {
        criAtomExSoundObject_AddPlayer(m_bgmScope, m_bgmPlayer);
        criAtomExSoundObject_AddPlayer(m_seScope, m_sePlayer);
    }
    else
    {
        // スコープの作成に失敗しても既存のBGM・SEは再生可能にしておく。
        // この場合はACFのカテゴリ制限が共有のままになるため、出力を確認する。
        FinalizeSoundScopes();
        OutputDebugStringA("[Sound] Independent limit scopes unavailable. Check ACF cue/voice limits.\n");
    }

#ifdef _DEBUG
    // 実際にロードされたACFのカテゴリ制限をVisual Studio出力で確認する。
    const CriSint32 categoryCount = criAtomExAcf_GetNumCategories();
    for (CriSint32 i = 0; i < categoryCount; ++i)
    {
        CriAtomExCategoryInfo info{};
        if (criAtomExAcf_GetCategoryInfo(static_cast<CriUint16>(i), &info))
        {
            char message[256]{};
            std::snprintf(message, sizeof(message),
                "[Sound] Category %s: cue limit=%u\n",
                info.name ? info.name : "(unnamed)",
                static_cast<unsigned>(info.num_cue_limits));
            OutputDebugStringA(message);
        }
    }
#endif
    return S_OK;
}

void SoundManager::FinalizeSoundScopes()
{
    ReleaseSoundScope(m_bgmScope);
    ReleaseSoundScope(m_seScope);
}

void SoundManager::Finalize()
{
    // スコープから登録を解除してからプレーヤーを破棄する。
    if (m_bgmPlayer) criAtomExPlayer_Stop(m_bgmPlayer);
    if (m_sePlayer) criAtomExPlayer_Stop(m_sePlayer);
    FinalizeSoundScopes();

    if (m_bgmPlayer)
    {
        criAtomExPlayer_Destroy(m_bgmPlayer);
        m_bgmPlayer = nullptr;
    }

    if (m_sePlayer)
    {
        criAtomExPlayer_Destroy(m_sePlayer);
        m_sePlayer = nullptr;
    }

    if (m_bgmAcb)
    {
        criAtomExAcb_Release(m_bgmAcb);
        m_bgmAcb = nullptr;
    }

    if (m_seAcb)
    {
        criAtomExAcb_Release(m_seAcb);
        m_seAcb = nullptr;
    }

    if (m_bgmVoicePool)
    {
        criAtomExVoicePool_Free(m_bgmVoicePool);
        m_bgmVoicePool = nullptr;
    }
    if (m_seVoicePool)
    {
        criAtomExVoicePool_Free(m_seVoicePool);
        m_seVoicePool = nullptr;
    }

    if (m_acfRegistered)
    {
        criAtomEx_UnregisterAcf();
        m_acfRegistered = false;
    }

    if (m_criInitialized)
    {
        criAtomEx_Finalize_PC();
        m_criInitialized = false;
    }
}

void SoundManager::PlayBgm(BgmCue cue)
{
    if (!m_bgmPlayer || !m_bgmAcb)
    {
        return;
    }

    CriAtomExCueId cueId;

    switch (cue)
    {
    case BgmCue::Title:
        cueId = CRI_BGM_TITLE_BGM;
        break;

    case BgmCue::Game:
        cueId = CRI_BGM_GAMEBGM;
        break;

    default:
        return;
    }

    criAtomExPlayer_Stop(m_bgmPlayer);
    criAtomExPlayer_SetCueId(m_bgmPlayer, m_bgmAcb, cueId);
    // シーン切り替えなどで明示的にBGMを変更するときだけ停止・再生する。
    if (criAtomExPlayer_Start(m_bgmPlayer) == CRIATOMEX_INVALID_PLAYBACK_ID)
        OutputDebugStringA("[Sound] BGM start failed.\n");
}

void SoundManager::StopBgm()
{
    if (m_bgmPlayer)
    {
        criAtomExPlayer_Stop(m_bgmPlayer);
    }
}

void SoundManager::PlaySe(SeCue cue)
{
    if (!m_sePlayer || !m_seAcb)
    {
        return;
    }

    CriAtomExCueId cueId;

    switch (cue)
    {
    case SeCue::Button:
        cueId = CRI_SE_BUTTON;
        break;

    case SeCue::Kaminari:
        cueId = CRI_SE_KAMINARI;
        break;

    default:
        return;
    }

    criAtomExPlayer_SetCueId(m_sePlayer, m_seAcb, cueId);
    // SE側の再生だけを開始する。BGMのプレーヤーは操作しない。
    if (criAtomExPlayer_Start(m_sePlayer) == CRIATOMEX_INVALID_PLAYBACK_ID)
        OutputDebugStringA("[Sound] SE start rejected. Check cue/voice limits.\n");
}