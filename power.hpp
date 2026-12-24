// Copyright (C) 2026 SideQuestMentality
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
namespace hud {
// The model is also the wire ID. Keep zero as the existing stick view.
struct PowerView {
    const wchar_t* name;
    const wchar_t* title;
    unsigned levers;
    unsigned axes;
    std::array<const wchar_t*,6> labels;
};
inline constexpr PowerView powerViews[] = {
    {L"Joystick",L"",0,0,{}},
    {L"Logitech G X56 Throttle",L"X56   /   THROTTLE",2,4,{L"LEFT",L"RIGHT",L"MINI X",L"MINI Y"}},
    {L"Thrustmaster TWCS",L"TWCS   /   THROTTLE",1,5,{L"POWER",L"MINI X",L"MINI Y",L"RUDDER",L"ANTENNA"}},
    {L"Honeycomb Bravo Throttle Quadrant",L"BRAVO   /   QUADRANT",6,6,{L"THR 1",L"THR 2",L"PROP 1",L"PROP 2",L"MIX 1",L"MIX 2"}},
    {L"Thrustmaster TCA Quadrant Boeing Edition",L"BOEING   /   QUADRANT",3,3,{L"THR 1",L"THR 2",L"FLAPS"}},
    {L"Thrustmaster TCA Quadrant Airbus Edition",L"AIRBUS   /   QUADRANT",2,2,{L"ENG 1",L"ENG 2"}},
    {L"Generic single throttle",L"THROTTLE",1,1,{L"POWER"}},
    {L"Generic twin throttle",L"TWIN THROTTLE",2,2,{L"LEFT",L"RIGHT"}},
    {L"Generic 3-lever quadrant",L"QUADRANT",3,3,{L"1",L"2",L"3"}},
    {L"Generic 4-lever quadrant",L"QUADRANT",4,4,{L"1",L"2",L"3",L"4"}},
    {L"Generic 5-lever quadrant",L"QUADRANT",5,5,{L"1",L"2",L"3",L"4",L"5"}},
    {L"Generic 6-lever quadrant",L"QUADRANT",6,6,{L"1",L"2",L"3",L"4",L"5",L"6"}},
    {L"Thrustmaster T.Flight Rudder Pedals (TFRP)",L"TFRP   /   PEDALS",0,3,{L"Rudder",L"Left brake",L"Right brake"}},
    {L"Logitech Pro Flight Rudder Pedals",L"PRO FLIGHT   /   PEDALS",0,3,{L"Rudder",L"Left brake",L"Right brake"}},
    {L"Generic rudder + toe brakes",L"RUDDER PEDALS",0,3,{L"Rudder",L"Left brake",L"Right brake"}},
    {L"Generic rudder only",L"RUDDER",0,1,{L"Rudder"}}
};
constexpr unsigned powerCount = sizeof(powerViews)/sizeof(powerViews[0]);
constexpr unsigned firstPedal=12;
constexpr bool pedals(unsigned id) {return id>=firstPedal && id<powerCount;}
struct PowerConfig {
    unsigned model=0;
    // 0 = automatic, otherwise HID data index plus one.
    std::array<unsigned,6> channels{};
    unsigned invert=0;
    bool valid() const {
        if(model>=powerCount || invert>63) return false;
        for(auto c:channels) if(c>65536) return false;
        return true;
    }
};
}
