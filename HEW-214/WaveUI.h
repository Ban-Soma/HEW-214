
#pragma once

#include <string>
#include "Font/FontSystem.h"
#include "Font/TextObject.h"

class WaveManager;

class WaveUI
{
public:
    bool Initialize(ID3D11Device* device,ID3D11DeviceContext* context,FontSystem& fontsystem);
    void Update(const WaveManager& waveManager);

    void Draw();
    void Finalize();

    

private:
    

    std::unique_ptr<TextObject> m_waveText;
    std::unique_ptr<TextObject> m_timeText;
    std::unique_ptr<TextObject> m_killText;
    std::string m_lastWaveText;
    std::string m_lastTimeText;
    std::string m_lastKillText;


};
