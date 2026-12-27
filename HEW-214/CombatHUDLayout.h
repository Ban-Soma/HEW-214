#pragma once
#include <algorithm>
#include <d3d11.h>

// Bottom-left life core and bottom-center blink/fever resource layout.
// All coordinates except TextObject positions are absolute viewport pixels.
namespace CombatHUD
{
    struct Layout
    {
        float u, left, right, bottom, coreSize, coreX, coreY;
        float contentX, contentW, contentCenter;
        float lampY, lampCenter, lampAreaW, blinkLabelX, blinkLabelY;
        float feverLabelY, feverBarY, feverBarH;
    };
    inline Layout Get(const D3D11_VIEWPORT& vp)
    {
        Layout l = {};
        l.u = (std::min)(vp.Height/1080.0f, vp.Width/640.0f);
        const float u=l.u;
        // Life core: bottom-left. Blink and fever: independently centered.
        l.left=vp.TopLeftX+32.0f*u;
        l.right=vp.TopLeftX+vp.Width-32.0f*u;
        l.bottom=vp.TopLeftY+vp.Height-28.0f*u;
        l.coreSize=200.0f*u;
        l.coreX=l.left+l.coreSize*0.5f;
        l.coreY=l.bottom-l.coreSize*0.5f;
        l.contentCenter=vp.TopLeftX+vp.Width*0.5f;
        l.contentW=229.0f*u;
        l.contentX=l.contentCenter-l.contentW*0.5f;
        l.lampCenter=l.contentCenter;
        l.lampAreaW=l.contentW;
        l.lampY=l.bottom-92.0f*u;
        l.blinkLabelY=l.bottom-128.0f*u;
        l.blinkLabelX=l.contentCenter;
        l.feverLabelY=l.bottom-44.0f*u;
        l.feverBarY=l.bottom-21.0f*u;
        l.feverBarH=8.0f*u;
        return l;
    }
    // TextObject uses a viewport-centered x offset and top-relative y.
    inline float TextX(float centerX,const D3D11_VIEWPORT& vp)
    { return centerX-vp.TopLeftX-vp.Width*0.5f; }
    inline float TextX(const Layout& l,const D3D11_VIEWPORT& vp)
    { return TextX(l.contentCenter,vp); }
    inline float TextY(float centerY,float scale,const D3D11_VIEWPORT& vp)
    { return centerY-vp.TopLeftY-72.0f*scale; }
}
