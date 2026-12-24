// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include "power.hpp"
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace hud {
using ActionLabels = std::array<std::array<wchar_t,17>,14>;
struct PanelOptions {
    unsigned transparency=101; // 101 retains each theme's original background.
    unsigned showName=0;
    bool valid() const {return transparency<=101 && showName<=1;}
    unsigned percent(unsigned theme) const;
};
using PanelOptionsPair=std::array<PanelOptions,2>;

struct Reading {
    PanelOptions options{};
    unsigned model = 0;
    bool simulation = false;
    ActionLabels actions{};
    std::wstring name;
    std::array<std::optional<float>, 6> axes;
    int hat = -2;
    std::vector<unsigned> buttons;
};

using Microsoft::WRL::ComPtr;
using namespace D2D1;
using Color = unsigned;
constexpr Color paper = 0xf0f5fc, muted = 0xa3b5ca, grid = 0x35485e, panel = 0x132132;
constexpr Color base = 0x09121e, cyan = 0x51e4ce, gold = 0xffbc67;
constexpr Color keyColor = 0xff00ff;
constexpr float pi = 3.14159265f;

struct Appearance {
    Color accent = cyan;
    Color lines = 0x92a7bf;
    Color text = paper;
    unsigned stroke = 100;
    unsigned marker = 100;
    wchar_t labels[6][21] = {L"LEFT",L"POV",L"MINI",L"Z",L"TWIST",L"BUTTONS"};

    void sanitize() {
        stroke = std::clamp(stroke,50u,250u);
        marker = std::clamp(marker,50u,180u);
        for (auto& label : labels) label[20] = 0;
    }
};

enum Theme : unsigned { Classic, Alpine, NightVector, Orbital, ThemeCount };

inline unsigned PanelOptions::percent(unsigned theme) const {
    if(transparency<=100) return transparency;
    return theme==Alpine?10u:theme==Orbital?18u:100u;
}

inline Appearance defaults(int hand, Theme theme = Classic) {
    Appearance result;
    if (hand) {
        result.accent = gold;
        wcscpy_s(result.labels[0],L"RIGHT");
    }
    if (theme == Alpine) {
        result.accent = 0xff4524;
        result.lines = 0xe4e9f0;
        result.text = 0xffffff;
    } else if (theme == NightVector) {
        result.accent = 0xc2ff42;
        result.lines = 0x76ff65;
        result.text = 0x9aff83;
        result.stroke = 85;
    } else if (theme == Orbital) {
        result.accent = hand ? 0xffae40 : 0x20f9f2;
        result.lines = hand ? 0xe5b884 : 0x85ccd9;
        result.text = hand ? 0xffebd3 : 0xd9fcff;
    }
    return result;
}

struct Canvas {
    bool keyedOutput = false;
    bool mono = false;
    float strokeScale = 1;
    ComPtr<ID2D1RenderTarget> target;
    ComPtr<ID2D1HwndRenderTarget> hwndTarget;
    ComPtr<ID2D1SolidColorBrush> brush;
    std::map<int, ComPtr<IDWriteTextFormat>> fonts;
    float scale = 1, dx = 0, dy = 0;

    void release() {
        brush.Reset();
        target.Reset();
        hwndTarget.Reset();
    }

    bool start(HWND window, ID2D1Factory* factory, bool overlay, bool keyed, bool single) {
        RECT rc{};
        GetClientRect(window, &rc);
        if (!rc.right || !rc.bottom) return false;
        const auto size = SizeU(rc.right, rc.bottom);
        if (!target) {
            auto props = RenderTargetProperties();
            props.dpiX = props.dpiY = 96;
            if (FAILED(factory->CreateHwndRenderTarget(props, HwndRenderTargetProperties(window, size),
                                                       &hwndTarget))) return false;
            target = hwndTarget;
            if (FAILED(target->CreateSolidColorBrush(ColorF(paper), &brush))) {
                release();
                return false;
            }
        }
        const float height = overlay ? 420.f : 680.f;
        const float width = single ? 486.f : 960.f;
        scale = std::min(rc.right / width, rc.bottom / height);
        dx = (rc.right - scale * width) / 2;
        dy = (rc.bottom - scale * height) / 2;
        keyedOutput = keyed;
        target->BeginDraw();
        target->SetTransform(Matrix3x2F::Scale(scale, scale) * Matrix3x2F::Translation(dx, dy));
        target->Clear(ColorF(keyed ? keyColor : base));
        // OBS must remove the key before filtering edges. Blending here would
        // permanently mix the background color into the captured foreground.
        target->SetAntialiasMode(keyed ? D2D1_ANTIALIAS_MODE_ALIASED :
                                        D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        target->SetTextAntialiasMode(keyed ? D2D1_TEXT_ANTIALIAS_MODE_ALIASED :
                                            D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        return true;
    }

    ID2D1Brush* ink(Color color) {
        brush->SetColor(ColorF(color));
        return brush.Get();
    }

    void plate(float x, float y, float w, float h, float radius, Color color, float alpha) {
        auto* fill = ink(color);
        fill->SetOpacity(keyedOutput ? 1.f : alpha);
        target->FillRoundedRectangle(RoundedRect(RectF(x,y,x+w,y+h),radius,radius),fill);
        fill->SetOpacity(1.f);
    }

    void diamond(float x, float y, float r, Color color) {
        line(x-r,y,x,y-r,color,2);
        line(x,y-r,x+r,y,color,2);
        line(x+r,y,x,y+r,color,2);
        line(x,y+r,x-r,y,color,2);
    }

    void box(float x, float y, float w, float h, Color color, float radius = 6) {
        target->FillRoundedRectangle(RoundedRect(RectF(x,y,x+w,y+h),radius,radius),ink(color));
    }

    void line(float x, float y, float u, float v, Color color, float width = 1) {
        target->DrawLine(Point2F(x,y),Point2F(u,v),ink(color),width*strokeScale);
    }

    void dot(float x, float y, float r, Color color, float stroke = 0) {
        const auto circle = Ellipse(Point2F(x,y),r,r);
        if (stroke) target->DrawEllipse(circle,ink(color),stroke*strokeScale);
        else target->FillEllipse(circle,ink(color));
    }

    // Measure custom labels once per text/size combination, then reuse the fit.
    struct Fit {
        std::wstring text;
        float width = 0;
    };
    std::array<Fit,92> fits;
    void caption(IDWriteFactory* writer, int slot, const wchar_t* title, float x, float y,
                 float width, int pixels, Color color, bool centered = false) {
        if (!*title) return;
        auto& fit = fits[slot + (mono ? 46 : 0)];
        if (fit.text != title) {
            fit.text = title;
            ComPtr<IDWriteTextFormat> format;
            ComPtr<IDWriteTextLayout> layout;
            DWRITE_TEXT_METRICS metrics{};
            if (SUCCEEDED(writer->CreateTextFormat(mono ? L"Consolas" : L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(pixels),L"en-us",&format)) &&
                SUCCEEDED(writer->CreateTextLayout(title,UINT32(fit.text.size()),format.Get(),1024,64,&layout)) &&
                SUCCEEDED(layout->GetMetrics(&metrics))) fit.width = metrics.width + 1;
            else fit.width = 0;
        }
        if (fit.width <= width) {
            label(writer,fit.text,x,y,width,pixels,color,centered);
            return;
        }
        D2D1_MATRIX_3X2_F previous{};
        target->GetTransform(&previous);
        target->SetTransform(Matrix3x2F::Scale(width/fit.width,1.f,Point2F(x,y)) * previous);
        label(writer,fit.text,x,y,fit.width,pixels,color,centered);
        target->SetTransform(previous);
    }

    void label(IDWriteFactory* writer, const std::wstring& title, float x, float y, float w,
               int pixels, Color color, bool centered = false) {
        auto& font = fonts[mono ? -pixels : pixels];
        if (!font) {
            if (FAILED(writer->CreateTextFormat(mono ? L"Consolas" : L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,
                    DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(pixels),L"en-us",&font))) return;
            font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        font->SetTextAlignment(centered ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_LEADING);
        target->DrawText(title.c_str(),UINT32(title.size()),font.Get(),RectF(x,y,x+w,y+pixels*1.6f),
                         ink(color),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
};

enum Instrument : unsigned { Main = 1, Twist = 2, Pov = 4, Mini = 8, Throttle = 16, Buttons = 32, All = 63, Expanded = 64 };
constexpr float miniRadius = 31.f;

inline D2D1_POINT_2F miniOffset(float rx, float ry) {
    // Clamp the marker center to the ring, independent of marker and stroke size.
    const float x = 2*rx - 1;
    const float y = 1 - 2*ry;
    const float scale = miniRadius / std::max(1.f, std::sqrt(x*x + y*y));
    return Point2F(x*scale,y*scale);
}

inline void dial(Canvas& g, float cx, float cy, Theme theme, const Appearance& style,
                 const Reading& data, IDWriteFactory* writer) {
    const auto rule = style.lines;
    if (theme == Classic) {
        for (int i = -2; i <= 2; ++i) {
            const float offset = i * 55.f;
            g.line(cx-110,cy+offset,cx+110,cy+offset,rule,i ? 1.5f : 2.f);
            g.line(cx+offset,cy-110,cx+offset,cy+110,rule,i ? 1.5f : 2.f);
        }
        g.dot(cx,cy,110,rule,1.5f);
        g.dot(cx,cy,7,style.text,1.5f);
        return;
    }

    const float reach = theme == Alpine ? 80.f : 110.f;
    g.line(cx-reach,cy,cx+reach,cy,rule,1.5f);
    g.line(cx,cy-reach,cx,cy+reach,rule,1.5f);
    if (theme == Alpine) {
        g.dot(cx,cy,110,rule,2);
        g.line(cx-7,cy,cx+7,cy,style.text,4);
        g.line(cx,cy-7,cx,cy+7,style.text,4);
        constexpr const wchar_t* points[]{L"N",L"E",L"S",L"W"};
        for (int i = 0; i < 4; ++i) {
            const float u = sinf(i*pi/2), v = -cosf(i*pi/2);
            g.line(cx+104*u,cy+104*v,cx+115*u,cy+115*v,rule,3);
            g.label(writer,points[i],cx+92*u-11,cy+92*v-10,22,14,style.text,true);
        }
        return;
    }

    for (int i = -4; i <= 4; ++i) {
        const float tick = i % 2 ? 3.f : 6.f;
        g.line(cx+i*22,cy-tick,cx+i*22,cy+tick,rule,1.5f);
        g.line(cx-tick,cy+i*22,cx+tick,cy+i*22,rule,1.5f);
    }
    if (theme == NightVector) {
        for (float sign : {-1.f,1.f}) {
            g.line(cx-94,cy+110*sign,cx+94,cy+110*sign,rule,2);
            g.line(cx+110*sign,cy-94,cx+110*sign,cy+94,rule,2);
            for (float side : {-1.f,1.f})
                g.line(cx+94*side,cy+110*sign,cx+110*side,cy+94*sign,rule,2);
        }
        return;
    }

    g.dot(cx,cy,110,rule,1.5f);
    // Each bank shows displacement from center along its corresponding axis.
    for (int bank = 0; bank < 2; ++bank) {
        const float deflection = std::abs(data.axes[bank].value_or(.5f) - .5f)*2;
        for (int i = 0; i < 16; ++i) {
            // Positive screen Y is down, so segment zero starts at the bottom.
            const float a = (7.5f-i)*.116f;
            const float u = (bank ? 1.f : -1.f)*cosf(a), v = sinf(a);
            const bool lit = deflection*16 >= i+.5f;
            g.line(cx+138*u,cy+138*v,cx+148*u,cy+148*v,
                   lit ? style.accent : grid, std::min(11.f,13.f/g.strokeScale));
        }
    }
    for (int i = -3; i <= 3; ++i)
        for (int j = -3; j <= 3; ++j)
            if (i && j && i*i+j*j < 17) g.dot(cx+i*24.f,cy+j*24.f,1,rule);
}

#include "power-draw.inl"
#include "pedals.inl"

inline void drawStick(IDWriteFactory* writer, Canvas& g, const Reading& data, int hand, float y, bool stream, bool transparent,
                  unsigned mask, bool split, bool demo, const wchar_t* missing, const Appearance& style, Theme theme,
                  bool setupPreview=false) {
    const float x = 16.f + (stream && split ? 0 : hand) * 474.f;
    const Color accent = style.accent;
    const float marker = style.marker / 100.f;
    g.strokeScale = style.stroke / 100.f;
    const auto& labels = style.labels;
    const Color secondary = style.text;
    const Color rule = style.lines;

    const auto& axis = data.axes;
    g.mono = theme == NightVector;
    const float opacity=1.f-data.options.percent(theme)*.01f;
    auto backdrop=[&](float top,float height,float corner,Color color) {
        if (!stream && data.options.transparency==101 && (theme==Classic || theme==NightVector))
            g.box(x,y,454,388,color,corner);
        else if(opacity>0) g.plate(x,top,454,height,corner,color,opacity);
        else if(!transparent && theme==Classic && !stream) g.box(x,y,454,388,panel,16);
    };
    if (theme == Alpine) {
        backdrop(y+4,384,24,0x101317);
        g.line(x+20,y+47,x+434,y+47,rule,1);
        g.box(x+18,y+20,10,19,accent,2);
    } else if (theme == Orbital) {
        backdrop(y+3,382,44,hand ? 0x221510 : 0x081d2c);
        g.target->DrawRoundedRectangle(RoundedRect(RectF(x,y+3,x+454,y+385),44,44),
                                       g.ink(rule),g.strokeScale);
        g.box(x+42,y+45,102,2,accent);
    } else if (theme == NightVector) {
        backdrop(y,388,6,0x07160f);
        g.line(x+20,y+21,x+20,y+39,accent,2);
        g.line(x+20,y+21,x+30,y+21,accent,2);
    } else {
        backdrop(y,388,16,panel);
        g.box(x+20,y+18,6,24,accent,3);
    }
    const bool power=data.model>0 && data.model<powerCount;
    const auto* panelTitle=power && !setupPreview ? powerViews[data.model].title : labels[0];
    const bool nameOn=stream && data.options.showName && !data.name.empty();
    const bool badge=data.simulation || (demo && stream);
    const bool stacked=nameOn && (power || data.name.size()>30);
    const float titleWidth=stacked ? 310.f : nameOn ? (badge ? 144.f : 171.f) : (stream || power ? 310.f : 220.f);
    g.caption(writer,hand*6,panelTitle,x+38,y+(stacked?3:15),titleWidth,20,theme == Alpine ? secondary : accent);
    if(stacked) {
        g.caption(writer,42+hand,data.name.c_str(),x+38,y+25,badge?310.f:382.f,14,secondary);
    } else if(nameOn) {
        const float start=panelTitle[0] ? titleWidth+51 : 38;
        const float width=(badge ? 350.f : 424.f)-start;
        g.caption(writer,42+hand,data.name.c_str(),x+start,y+19,width,14,secondary,true);
    }
    if (!stream && !power && !setupPreview) g.label(writer,data.name,x+264,y+18,182,14,secondary);
    if (data.simulation || (demo && stream)) g.label(writer,L"DEMO",x+360,y+16,80,18,paper);
    else if (power && !stream && !setupPreview) g.label(writer,hand ? L"RIGHT" : L"LEFT",x+360,y+19,75,14,secondary,true);
    if (data.name.empty()) {
        g.label(writer,missing,x,y+165,454,23,secondary,true);
        return;
    }

    float row;
    if (power) {
        if(pedals(data.model)) {
            drawPedals(writer,g,data,x,y,y+368,style,theme);
            return;
        }
        const int rows=(mask & Buttons) ? (mask & Expanded ? 2 : 1) : 0;
        row=y+390-rows*34.f;
        drawPower(writer,g,data,x,y,row-22,style,theme);
    } else {
    const int auxiliaryCount = int(bool(mask & Pov)) + int(bool(mask & Mini)) + int(bool(mask & Throttle));
    const bool expanded = (mask & Buttons) && (mask & Expanded);
    const int rows = int(bool(mask & Twist)) + int(bool(mask & Buttons)) + int(expanded);
    const float fieldHeight = 322.f - rows * 34.f;
    const float cy = y + 54 + fieldHeight / 2;
    // Reserve both rows even when idle. Keep source dimensions and dial aspect ratio fixed.
    D2D1_MATRIX_3X2_F original{};
    if (rows == 3) {
        g.target->GetTransform(&original);
        const float scale = fieldHeight / 254.f;
        g.target->SetTransform(Matrix3x2F::Scale(scale,scale,Point2F(x+227,cy))*original);
    }
    if (mask & Main) {
        const float cx = x + (auxiliaryCount ? 152 : 227);
        if (theme == Classic && !transparent) g.box(cx-125,cy-125,250,250,base,12);
        dial(g,cx,cy,theme,style,data,writer);
        if (axis[0] && axis[1]) {
            const float px = cx + (*axis[0] - .5f) * 220;
            const float py = cy + (*axis[1] - .5f) * 220;
            g.line(cx,cy,px,py,accent,theme == Classic ? 4.f : 2.f);
            if (theme == Orbital) g.dot(px,py,14*marker,accent,2);
            if (theme == Classic || theme == Orbital) g.dot(px,py,13*marker,base);
            g.dot(px,py,10*marker,accent);
            if (theme == Classic) g.dot(px,py,3*marker,base);
        } else g.label(writer,L"Awaiting X / Y",x+35,cy+20,230,16,secondary,true);
    }

    // Stack auxiliary instruments next to X/Y, or spread across the full panel.
    int index = 0;
    const float total = 115.f * (int(bool(mask & Pov)) + int(bool(mask & Mini)));
    const float height = total + ((mask & Throttle) ? 32.f : 0.f);
    float top = cy - height / 2;
    auto position = [&](float h) {
        if (!(mask & Main)) {
            const float u = x + (index++ + .5f) * 454 / auxiliaryCount;
            return Point2F(u,cy);
        }
        const auto point = Point2F(x+360,top+h/2);
        top += h;
        return point;
    };
    if (mask & Pov) {
        const auto p = position(115);
        g.caption(writer,hand*6+1,labels[1],p.x-70,p.y-54,140,15,secondary,true);
        for (int i = 0; i < 8; ++i) {
            const float a = i * pi / 4;
            if (theme == NightVector && data.hat == i) {
                g.diamond(p.x+32*sinf(a),p.y+10-32*cosf(a),9*marker,accent);
                continue;
            }
            g.dot(p.x+32*sinf(a),p.y+10-32*cosf(a),data.hat == i ? 9.f*marker : 5.f,
                  data.hat == i ? accent : rule);
        }
        g.dot(p.x,p.y+10,5,data.hat == -1 ? secondary : rule);
    }
    if (mask & Mini) {
        const auto p = position(115);
        const float v = p.y+10;
        g.caption(writer,hand*6+2,labels[2],p.x-70,p.y-54,140,15,secondary,true);
        g.dot(p.x,v,miniRadius,rule,2);
        g.line(p.x-miniRadius,v,p.x+miniRadius,v,rule,1.5f);
        g.line(p.x,v-miniRadius,p.x,v+miniRadius,rule,1.5f);
        // The VKB mini-stick reports positive Ry for upward deflection.
        if (axis[4] && axis[5]) {
            const float radius = 6*marker;
            const auto offset = miniOffset(*axis[4],*axis[5]);
            g.dot(p.x+offset.x,v+offset.y,radius,accent);
        }
    }
    if (mask & Throttle) {
        const auto p = position(32);
        g.caption(writer,hand*6+3,labels[3],p.x-72,p.y-11,70,14,secondary);
        g.box(p.x,p.y-3*g.strokeScale,70,6*g.strokeScale,rule);
        if (axis[3]) g.box(p.x,p.y-3*g.strokeScale,70 * *axis[3],6*g.strokeScale,accent);
    }
    if (rows == 3) g.target->SetTransform(original);
    row = (mask & Main) || auxiliaryCount ? y+390-rows*34.f : y+214-(rows-1)*17.f;
    if (mask & Twist) {
        g.caption(writer,hand*6+4,labels[4],x+18,row-11,108,15,secondary);
        const float pos = x+132+294*axis[2].value_or(.5f);
        if (theme == NightVector) {
            for (int i = 0; i < 21; ++i) {
                const float u = x+132+i*14.f;
                g.target->DrawRectangle(RectF(u,row-5,u+12,row+5),g.ink(rule),g.strokeScale);
            }
            if (axis[2]) g.diamond(pos,row,9*marker,accent);
        } else if (theme == Alpine) {
            g.target->DrawRoundedRectangle(RoundedRect(RectF(x+127,row-7,x+431,row+7),7,7),
                                           g.ink(rule),1.5f*g.strokeScale);
            g.line(x+279,row-10,x+279,row+10,secondary,2);
            if (axis[2]) {
                g.box(std::min(x+279,pos),row-4,std::abs(pos-x-279),8,accent);
                g.dot(pos,row,4*marker,accent);
            }
        } else {
            g.line(x+132,row,x+426,row,rule,theme == Orbital ? 1.f : 4.f);
            g.line(x+279,row-8,x+279,row+8,secondary,2);
            if (theme == Orbital) {
                for (int i = 0; i <= 24; ++i) {
                    const float u = x+132+i*12.25f;
                    g.line(u,row-4,u,row+4,rule);
                }
                if (axis[2]) g.box(pos-4*marker,row-10,8*marker,20,accent);
            } else if (axis[2]) g.dot(pos,row,7*marker,accent);
        }
        row += 34;
    }
    }
    if (!(mask & Buttons)) return;
    g.caption(writer,hand*6+5,labels[5],x+18,row-11,96,15,secondary);
    if (data.buttons.empty()) g.line(x+120,row,x+143,row,rule,3);
    float bx = x+116;
    bool lastRow = !(mask & Expanded);
    for (size_t i = 0; i < data.buttons.size() && i < data.actions.size(); ++i) {
        const auto* title = data.actions[i].data();
        const float desired = std::max(41.f,14.f+9.f*float(wcslen(title)));
        if (!lastRow && bx+desired > x+437) {
            row += 34;
            bx = x+116;
            lastRow = true;
        }
        const float remaining = x+437-bx;
        const bool more = i+1 < data.buttons.size();
        const bool overflow = lastRow && remaining < desired + (more ? 46.f : 0.f);
        const float width = overflow ? 41.f : desired;
        const bool outlined = theme == Orbital || theme == NightVector;
        if (outlined) {
            const float corner = theme == Orbital ? 9.f : 0.f;
            g.target->DrawRoundedRectangle(RoundedRect(RectF(bx,row-14,bx+width,row+13),corner,corner),
                                           g.ink(accent),1.5f*g.strokeScale);
        } else g.box(bx,row-14,width,27,accent);
        const auto number = overflow ? L"+" + std::to_wstring(data.buttons.size()-i) :
            (*title ? std::wstring(title) : std::to_wstring(data.buttons[i]));
        const unsigned luma = ((accent >> 16) & 255)*3 + ((accent >> 8) & 255)*6 + (accent & 255);
        g.caption(writer,12+14*hand+int(i),number.c_str(),bx+4,row-12,width-8,16,
                  outlined ? accent : (luma > 1400 ? base : paper),true);
        if (overflow) break;
        bx += width+5;
    }
}

} // namespace hud




