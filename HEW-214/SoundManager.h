#pragma once

#include <Windows.h>
#include <cri_adx2le.h>

enum class BgmCue
{
    Title,
    Game
};

enum class SeCue
{
    Button,
    Kaminari
};

class SoundManager
{
public:
    HRESULT Initialize();
    void Finalize();

    void PlayBgm(BgmCue cue);
    void StopBgm();
    void PlaySe(SeCue cue);

private:
    bool m_criInitialized = false;
    bool m_acfRegistered = false;

    CriAtomExVoicePoolHn m_voicePool = nullptr;
    CriAtomExAcbHn m_bgmAcb = nullptr;
    CriAtomExAcbHn m_seAcb = nullptr;
    CriAtomExPlayerHn m_bgmPlayer = nullptr;
    CriAtomExPlayerHn m_sePlayer = nullptr;
};

extern SoundManager g_sound;