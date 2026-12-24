// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#include "bridge.hpp"
#include <d3d11.h>
#include <obs-module.h>
#include <atomic>
#include <cstring>

OBS_DECLARE_MODULE()

namespace {
using namespace hud;

enum View { Combined, Left, Right };

struct Source {
    Subscriber bridge;
    std::atomic<int> view{Combined};
    int renderedView = -1;
    Snapshot last{};
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> writer;
    Canvas canvas;
    gs_texture_t* texture = nullptr;
    ULONGLONG retryAt = 0;

    void release() {
        canvas.release();
        if (texture) gs_texture_destroy(texture);
        texture = nullptr;
        renderedView = -1;
    }

    bool prepare(int mode) {
        if (gs_get_device_type() != GS_DEVICE_DIRECT3D_11) return false;
        if (!factory && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED,factory.GetAddressOf())))
            return false;
        if (!writer && FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(writer.GetAddressOf())))) return false;

        texture = gs_texture_create(mode == Combined ? 960 : 486,420,GS_BGRA_UNORM,1,nullptr,GS_RENDER_TARGET);
        if (!texture) return false;
        auto* native = static_cast<ID3D11Texture2D*>(gs_texture_get_obj(texture));
        ComPtr<IDXGISurface> surface;
        if (!native || FAILED(native->QueryInterface(IID_PPV_ARGS(&surface)))) return false;
        const auto props = RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        if (FAILED(factory->CreateDxgiSurfaceRenderTarget(surface.Get(),props,&canvas.target))) return false;
        return SUCCEEDED(canvas.target->CreateSolidColorBrush(ColorF(paper),&canvas.brush));
    }

    bool refresh(int mode, const Snapshot& frame) {
        if (renderedView != mode) {
            release();
            if (!prepare(mode)) return false;
        }
        canvas.target->BeginDraw();
        canvas.target->Clear(ColorF(0.f,0.f,0.f,0.f));
        canvas.target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        if (!frame.process) {
            canvas.label(writer.Get(),L"Open Sim Control Overlay",0,185,mode == Combined ? 960.f : 486.f,24,paper,true);
        } else {
            for (int hand = 0; hand < 2; ++hand) {
                if (mode != Combined && mode != hand+1) continue;
                const auto& input = frame.sticks[hand];
                if (input.mask & UnassignedPanel) continue;
                auto style = input.appearance;
                style.sanitize();
                drawStick(writer.Get(),canvas,unpack(input),hand,16,true,true,input.mask,
                          mode != Combined,frame.demo != 0,L"Disconnected",style,input.theme);
            }
        }
        if (FAILED(canvas.target->EndDraw())) return false;
        renderedView = mode;
        last = frame;
        return true;
    }

    void tick() {
        const int mode = view.load();
        Snapshot frame{};
        if (GetTickCount64() < retryAt || !bridge.read(frame)) return;
        if (renderedView == mode && last.process == frame.process && last.demo == frame.demo) {
            const int start = mode == Right ? 1 : 0;
            const size_t bytes = sizeof(StickState) * (mode == Combined ? 2 : 1);
            if (!std::memcmp(&last.sticks[start],&frame.sticks[start],bytes)) return;
        }
        obs_enter_graphics();
        if (!refresh(mode,frame)) {
            release();
            retryAt = GetTickCount64()+5000;
            blog(LOG_WARNING,"[Sim Control Overlay] Unable to render the Direct3D 11 overlay");
        }
        obs_leave_graphics();
    }

    void render() {
        if (!texture || renderedView != view.load()) return;
        auto* effect = obs_get_base_effect(OBS_EFFECT_DEFAULT);
        const bool previous = gs_framebuffer_srgb_enabled();
        gs_enable_framebuffer_srgb(false);
        gs_blend_state_push();
        gs_blend_function(GS_BLEND_ONE,GS_BLEND_INVSRCALPHA);
        gs_effect_set_texture(gs_effect_get_param_by_name(effect,"image"),texture);
        while (gs_effect_loop(effect,"Draw")) gs_draw_sprite(texture,0,0,0);
        gs_blend_state_pop();
        gs_enable_framebuffer_srgb(previous);
    }
};

void updateView(void* data, obs_data_t* settings) {
    const auto mode = obs_data_get_int(settings,"view");
    static_cast<Source*>(data)->view = mode == Left ? Left : mode == Right ? Right : Combined;
}

obs_properties_t* properties(void*) {
    auto* props = obs_properties_create();
    auto* list = obs_properties_add_list(props,"view","Show",OBS_COMBO_TYPE_LIST,OBS_COMBO_FORMAT_INT);
    obs_property_list_add_int(list,"Combined",Combined);
    obs_property_list_add_int(list,"Left panel",Left);
    obs_property_list_add_int(list,"Right panel",Right);
    obs_properties_add_text(props,"help","Keep the Sim Control Overlay dashboard running. For split layouts, create two sources and select one panel on each.",OBS_TEXT_INFO);
    return props;
}
}

bool obs_module_load() {
    obs_source_info info{};
    info.id = "control_visualizer_hud";
    info.type = OBS_SOURCE_TYPE_INPUT;
    info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW;
    info.get_name = [](void*) { return "Sim Control Overlay"; };
    info.create = [](obs_data_t* settings, obs_source_t*) -> void* {
        auto* source = new Source;
        updateView(source,settings);
        return source;
    };
    info.destroy = [](void* data) {
        auto* source = static_cast<Source*>(data);
        obs_enter_graphics();
        source->release();
        obs_leave_graphics();
        delete source;
    };
    info.get_properties = properties;
    info.update = updateView;
    info.get_width = [](void* data) { return static_cast<Source*>(data)->view == Combined ? 960u : 486u; };
    info.get_height = [](void*) { return 420u; };
    info.video_tick = [](void* data,float) { static_cast<Source*>(data)->tick(); };
    info.video_render = [](void* data,gs_effect_t*) { static_cast<Source*>(data)->render(); };
    obs_register_source(&info);
    return true;
}


