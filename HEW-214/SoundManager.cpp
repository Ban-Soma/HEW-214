#include "SoundManager.h"

#include <cstddef>
#include <cstdlib>

#include "cri/data/BGM.h"
#include "cri/data/SE.h"

namespace
{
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

    // ACB内の音声を使う設定。AWBのストリーミング再生は無効。
    CriAtomExStandardVoicePoolConfig voicePoolConfig{};
    criAtomExVoicePool_SetDefaultConfigForStandardVoicePool(
        &voicePoolConfig);
    voicePoolConfig.player_config.streaming_flag = CRI_FALSE;

    // ユーザーアロケーター登録済みなので、CRI側でワークメモリを確保する。
    m_voicePool =
        criAtomExVoicePool_AllocateStandardVoicePool(
            &voicePoolConfig,
            nullptr,
            0);

    if (!m_voicePool)
    {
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

    return S_OK;
}

void SoundManager::Finalize()
{
    if (m_bgmPlayer)
    {
        criAtomExPlayer_Stop(m_bgmPlayer);
        criAtomExPlayer_Destroy(m_bgmPlayer);
        m_bgmPlayer = nullptr;
    }

    if (m_sePlayer)
    {
        criAtomExPlayer_Stop(m_sePlayer);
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

    if (m_voicePool)
    {
        criAtomExVoicePool_Free(m_voicePool);
        m_voicePool = nullptr;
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
    criAtomExPlayer_Start(m_bgmPlayer);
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
    criAtomExPlayer_Start(m_sePlayer);
}