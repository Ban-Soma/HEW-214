
#pragma once

#include <string>
#include "Font/FontSystem.h"
#include "Font/TextObject.h"

class WaveManager;

class WaveUI
{
public:
    bool Initialize(ID3D11Device* device,ID3D11DeviceContext* context,const std::string& fontPath);
    void Update(const WaveManager& waveManager);

    void Draw();
    void Finalize();

    

private:
    FontSystem m_fontSystem;

    std::unique_ptr<TextObject> m_waveText;
    std::unique_ptr<TextObject> m_timeText;
    std::unique_ptr<TextObject> m_killText;


};
