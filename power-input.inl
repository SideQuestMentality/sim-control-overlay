// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
// Project any assigned device onto lever slots without changing its stick calibration.
inline bool leverCandidate(const Control& c) {
    return !c.button && !c.hat() && !c.reserved() && c.maximum>c.minimum;
}

inline Reading readPower(const Device* device, const PowerConfig& cfg, bool simulate, int hand, ULONGLONG now) {
    if (!cfg.model || !cfg.valid()) return readStick(device,simulate,hand,now);
    Reading data;
    const auto& view=powerViews[cfg.model];
    if (simulate) {
        data.name=view.name;
        data.simulation=true;
        const float phase=float(now%24000)*2.f*pi/24000.f+hand*.62f;
        for(unsigned i=0;i<view.axes;++i) {
            const float t=phase*(2+i%3)+i*.83f;
            data.axes[i]=.5f+.5f*sinf(t);
        }
        if (pedals(cfg.model)) {
            // Exercise differential braking, both brakes and a neutral release.
            data.axes[0]=.5f+.5f*sinf(phase*2);
            if(view.axes==3) {
                data.axes[1]=std::max(0.f,sinf(phase*3));
                data.axes[2]=std::max(0.f,sinf(phase*3-1.57f));
            }
        } else if ((now/1200)%3==1) data.buttons.push_back(1+unsigned((now/3600)%6));
        if(cfg.model==2) data.hat=int(now/800%9)-1;
    } else if (device && device->ready) {
        data=readStick(device,false,hand,now);
        data.axes={};
        // Prefer the common Rz / X / Y pedal ordering if all are available.
        auto channels=cfg.channels;
        if(pedals(cfg.model)) {
            unsigned rz=0,x=0,y=0;
            for(const auto& c:device->controls) if(leverCandidate(c) && c.page==1) {
                if(c.usage==0x35) rz=unsigned(c.index)+1;
                if(c.usage==0x30) x=unsigned(c.index)+1;
                if(c.usage==0x31) y=unsigned(c.index)+1;
            }
            if(rz && (view.axes==1 || (x && y))) {
                if(!channels[0]) channels[0]=rz;
                if(!channels[1]) channels[1]=x;
                if(!channels[2]) channels[2]=y;
            }
        }
        unsigned next=0;
        for (const auto& c:device->controls) {
            if(!leverCandidate(c)) continue;
            for(unsigned i=0;i<view.axes;++i)
                if(channels[i] ? channels[i]==unsigned(c.index)+1 : i==next)
                    data.axes[i]=c.normalized;
            ++next;
        }
    }
    for(unsigned i=0;i<view.axes;++i)
        if(data.axes[i] && (cfg.invert & (1u<<i))) data.axes[i]=1.f-*data.axes[i];
    data.model=cfg.model;
    return data;
}
