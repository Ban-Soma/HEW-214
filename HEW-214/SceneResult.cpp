#include "SceneResult.h"
#include "ResultData.h"
#include "Input.h"
#include "DirectX.h"
#include "Sprite.h"
#include "Defines.h"
#include "GameTime.h"
#include "SoundManager.h"
#include <DirectXMath.h>
#include <Xinput.h>
#include <Windows.h>
#include <algorithm>
#include <cstdio>
#include <string>

#pragma comment(lib, "Xinput.lib")

namespace
{
    void RequestGameExit()
    {
        IDXGISwapChain* swap = GetSwapChain();
        if (!swap) return;
        DXGI_SWAP_CHAIN_DESC d = {};
        if (SUCCEEDED(swap->GetDesc(&d)) && d.OutputWindow)
            PostMessage(d.OutputWindow, WM_CLOSE, 0, 0);
    }

    std::string FormatTime(float seconds)
    {
        const int centiseconds = (std::max)(0, static_cast<int>(seconds * 100.0f));
        const int minutes = centiseconds / 6000;
        const int secs = (centiseconds / 100) % 60;
        const int cs = centiseconds % 100;
        char buf[40] = {};
        sprintf_s(buf, "%02d:%02d.%02d", minutes, secs, cs);
        return buf;
    }

    std::string Number(int n) { return std::to_string(n); }

    char GetRank(const ResultData& d)
    {
        if (!d.isClear) return 'D';
        // Sample rank thresholds. Adjust after playtesting.
        int score = 100 - d.damageCount * 12 - d.overheatCount * 8;
        score += (std::min)(d.maxCombo, 60) / 6;
        if (score >= 95) return 'S';
        if (score >= 75) return 'A';
        if (score >= 55) return 'B';
        return 'C';
    }
}

SceneResult::SceneResult()
{
    g_sound.StopBgm();
    m_isClear = ResultStorage::Get().isClear;
    m_rect.Initialize(GetDevice());
    m_font.Initialize(GetDevice(), GetContext(), ASSETFONT, 31);

    // Replace these with artwork later; the old Result.png is a fallback.
    m_pBackground = new Texture();
    const char* path = m_isClear
        ? "Assets/Texture/ResultClear.png"
        : "Assets/Texture/ResultOver.png";
    if (FAILED(m_pBackground->Create(path)))
    {
        delete m_pBackground;
        m_pBackground = new Texture();
        if (FAILED(m_pBackground->Create("Assets/Texture/Result.png")))
        {
            delete m_pBackground;
            m_pBackground = nullptr;
        }
    }
    BuildText();
}

SceneResult::~SceneResult()
{
    // Destroy meshes before shutting down font resources.
    delete m_pBackground;
    m_pBackground = nullptr;
    m_font.Finalize();
    m_rect.Finalize();
}

void SceneResult::BuildText()
{
    const ResultData& d = ResultStorage::Get();
    m_title = m_font.BuildTextMesh(m_isClear ? "GAME CLEAR" : "GAME OVER", 0, 0);
    const std::string rankText = std::string("RANK  ") + GetRank(d);
    m_rank = m_font.BuildTextMesh(rankText, 0, 0);
    m_control = m_font.BuildTextMesh("A / Enter : TITLE     X / Esc : EXIT", 0, 0);

    const char* labels[6] = {
        u8"クリアタイム", 
        u8"被弾数", 
        u8"最大コンボ", 
        u8"総撃破数",
        u8"ブリンク", 
        u8"オーバーヒート"
    };
    const std::string values[6] = {
        FormatTime(d.playTime), Number(d.damageCount), Number(d.maxCombo),
        Number(d.killCount), Number(d.blinkCount), Number(d.overheatCount)
    };
    for (size_t i = 0; i < 6; ++i)
    {
        const char* label = (i == 0 && !m_isClear) ? u8"生存時間" : labels[i];
        m_labels[i] = m_font.BuildTextMesh(label, 0, 0);
        m_values[i] = m_font.BuildTextMesh(values[i], 0, 0);
    }
}

void SceneResult::Update()
{
    m_intro = (std::min)(1.0f, m_intro + GameTime::UnScaleDeltaTime() / 0.55f);
    if (m_IsKeyPut) return;

    XINPUT_STATE state = {};
    if (XInputGetState(0, &state) == ERROR_SUCCESS)
    {
        if (state.Gamepad.wButtons & XINPUT_GAMEPAD_A)
        {
            m_IsKeyPut = true;
            g_sound.PlaySe(SeCue::Button);
            SetNext(0);
            return;
        }
        if (state.Gamepad.wButtons & XINPUT_GAMEPAD_X)
        {
            m_IsKeyPut = true;
            RequestGameExit();
            return;
        }
    }
    if (IsKeyTrigger(VK_ESCAPE))
    {
        m_IsKeyPut = true;
        RequestGameExit();
        return;
    }
    if (IsKeyTrigger(VK_RETURN))
    {
        m_IsKeyPut = true;
        g_sound.PlaySe(SeCue::Button);
        SetNext(0);
    }
}

void SceneResult::DrawPanel(float x, float y, float w, float h,
    float r, float g, float b, float a)
{
    m_rect.Draw(GetContext(), x, y, w, h, r, g, b, a);
}

void SceneResult::DrawText(const TextMesh& mesh,float centerX, float centerY,float r, float g, float b, float a)
{
    if (!mesh.IsValid() || mesh.vertices.empty())
        return;

    D3D11_VIEWPORT viewport = {};
    UINT count = 1;

    GetContext()->RSGetViewports(&count, &viewport);

    if (count == 0 || viewport.Width <= 0.0f)
        return;

    // 文字メッシュの上下端を取得
    float minY = mesh.vertices[0].y;
    float maxY = mesh.vertices[0].y;

    for (const auto& vertex : mesh.vertices)
    {
        minY = (std::min)(minY, vertex.y);
        maxY = (std::max)(maxY, vertex.y);
    }

    // 文字自体の中心位置
    const float textCenterY = (minY + maxY) * 0.5f;

    // 座標補正
    const float x = centerX - viewport.Width * 0.5f;
    const float y = centerY - textCenterY;

    m_font.DrawMesh(mesh, x, y, r, g, b, a);
}
void SceneResult::Draw()
{
    const float w = static_cast<float>(GetDefaultRTV()->GetWidth());
    const float h = static_cast<float>(GetDefaultRTV()->GetHeight());
    const float sx = w / 1280.0f;
    const float sy = h / 720.0f;
    const float cx = w * 0.5f;
    const float panelX = 292.0f * sx;
    const float panelW = 696.0f * sx;
    const float alpha = m_intro * m_intro * (3.0f - 2.0f * m_intro);
    const float cr = m_isClear ? 0.18f : 0.90f;
    const float cg = m_isClear ? 0.85f : 0.20f;
    const float cb = m_isClear ? 1.00f : 0.28f;

    // Draw background before any UI. Art can be pre-blurred and replaced later.
    if (m_pBackground)
    {
        DirectX::XMFLOAT4X4 mat;
        DirectX::XMStoreFloat4x4(&mat, DirectX::XMMatrixIdentity());
        DirectX::XMFLOAT4X4 proj;
        DirectX::XMStoreFloat4x4(&proj,
            DirectX::XMMatrixOrthographicLH(w, h, 0.0f, 1.0f));
        Sprite::SetWorld(mat);
        Sprite::SetView(mat);
        Sprite::SetProjection(proj);
        Sprite::SetOffset({ 0.0f, 0.0f });
        Sprite::SetSize({ w, h });
        Sprite::SetUVPos({ 0.0f, 0.0f });
        Sprite::SetUVScale({ 1.0f, 1.0f });
        Sprite::SetColor({ 1.0f, 1.0f, 1.0f, 1.0f });
        Sprite::SetTexture(m_pBackground);
        Sprite::Draw();
    }
    // Opaque temporary fallback when no background artwork exists.
    else
        DrawPanel(0, 0, w, h, 0.025f, 0.045f, 0.070f, 1.0f);

    DrawPanel(0, 0, w, h, 0.015f, 0.020f, 0.032f, 0.70f);

    // Subtle reveal from top.
    const float yShift = (1.0f - alpha) * 16.0f * sy;
    const float py = 55.0f * sy + yShift;
    const float ph = 575.0f * sy;
    DrawPanel(panelX - 2 * sx, py - 2 * sy, panelW + 4 * sx, ph + 4 * sy,
        cr, cg, cb, 0.54f * alpha);
    DrawPanel(panelX, py, panelW, ph, 0.022f, 0.039f, 0.060f, 0.94f * alpha);
    DrawPanel(panelX, py, panelW, 5 * sy, cr, cg, cb, alpha);
    DrawPanel(panelX, py + ph - 5 * sy, panelW, 5 * sy, cr, cg, cb, alpha);

    DrawText(m_title, cx, 102.0f * sy + yShift,cr, cg, cb, alpha);
    DrawPanel(panelX + 45 * sx, 148 * sy + yShift, panelW - 90 * sx, 2 * sy,
        cr, cg, cb, alpha * 0.7f);

    for (int i = 0; i < 6; ++i)
    {
        const float rowY = (173.0f + i * 58.0f) * sy + yShift;
        const float rowX = panelX + 34 * sx;
        const float rowW = panelW - 68 * sx;
        DrawPanel(rowX, rowY, rowW, 51 * sy,
            0.075f, 0.11f, 0.16f, (i & 1 ? 0.70f : 0.92f) * alpha);
        DrawPanel(rowX, rowY, 3 * sx, 51 * sy, cr, cg, cb, 0.7f * alpha);
        const float textY = rowY + 51.0f * sy * 0.5f;
        // ラベル
        DrawText(m_labels[i],panelX + 240 * sx, textY,0.87f, 0.93f, 0.98f, alpha);
        // 数値
        DrawText(m_values[i],panelX + 550 * sx, textY,cr, cg, cb, alpha);
    }
    DrawText(m_rank, cx, 572.0f * sy + yShift,cr, cg, cb, alpha);

    DrawPanel(50 * sx, 659 * sy, 1180 * sx, 44 * sy,
        0.02f, 0.045f, 0.065f, 0.88f * alpha);
    DrawPanel(50 * sx, 659 * sy, 1180 * sx, 2 * sy, cr, cg, cb, alpha);
    DrawText(m_control, cx, 681.0f * sy,0.86f, 0.94f, 0.98f, alpha);
}
