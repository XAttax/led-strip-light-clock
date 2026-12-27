#pragma once

#include <cstdint>

#include "RoomBrightness.h"
#include "Scene.h"
#include "Transitions.h"

enum class Colon : uint8_t { Off, Steady, Pulse };

struct Night {  // very dim and warm when the room is dark during these hours
    bool enabled = true;
    uint16_t from = 0;  // minutes since midnight
    uint16_t to = 8 * 60;
    bool warm = true;

    bool includes(int minuteOfDay) const {
        if (!enabled || minuteOfDay < 0) return false;
        return from <= to ? minuteOfDay >= from && minuteOfDay < to : minuteOfDay >= from || minuteOfDay < to;
    }
    bool operator==(const Night& o) const {
        return enabled == o.enabled && from == o.from && to == o.to && warm == o.warm;
    }
};

// The boxes are display cases: a single LED at the top of each one lights the object it holds. So by
// default they keep a steady light of their own, whatever the digits are doing.
struct BoxLight {
    bool followScene = false;  // true: they take part in the animation of the scene
    Layer own = plain();       // one colour for all, or one per box

    static Layer plain() {
        Layer layer;
        layer.colors[0] = scenes::builtIn()[0].boxes.colors[0];
        return layer;
    }
    bool operator==(const BoxLight& o) const { return followScene == o.followScene && own == o.own; }
};

// Everything that the user can choose.
struct Settings {
    bool on = true;
    bool autoBrightness = true;
    uint8_t brightness = 50;       // 0..100, when it is not automatic
    RoomBrightness room;           // when it is, and at night
    uint8_t boxBrightness = 100;   // 0..100, 0 turns the boxes off
    BoxLight boxLight;
    Colon colon = Colon::Off;      // in the two middle boxes: it would disturb the objects there
    Transition transition = Transition::Fade;
    Night night;
    Scene scene = scenes::builtIn()[0];

    // How bright the digits are in this light, from 0 to 100.
    float shownBrightness(const Room& now) const {
        return now.night ? room.night : autoBrightness ? room.at(now.reading) : brightness;
    }

    bool operator==(const Settings& o) const {
        return on == o.on && autoBrightness == o.autoBrightness && brightness == o.brightness && room == o.room &&
               boxBrightness == o.boxBrightness && boxLight == o.boxLight && colon == o.colon &&
               transition == o.transition && night == o.night && scene == o.scene;
    }
};
