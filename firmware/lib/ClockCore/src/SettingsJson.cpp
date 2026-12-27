#include "SettingsJson.h"

#include <cstdio>
#include <cstring>

namespace {

constexpr const char* kColons[] = {"off", "steady", "pulse"};
constexpr const char* kTransitions[] = {"none",  "fade",    "wipe", "morph",   "roll",
                                        "comet", "sparkle", "neon", "surprise"};
static_assert(sizeof kTransitions / sizeof *kTransitions == static_cast<size_t>(Transition::Surprise) + 1, "names");

void writeColor(JsonVariant out, Rgb8 c) {
    char text[8];
    std::snprintf(text, sizeof text, "#%02x%02x%02x", c.r, c.g, c.b);
    out.set(text);  // copied: `text` is not a literal
}

bool readColor(JsonVariantConst in, Rgb8& out) {
    const char* text = in.as<const char*>();
    if (!text || std::strlen(text) != 7 || text[0] != '#') return false;
    uint32_t value = 0;
    for (const char* p = text + 1; *p; p++) {
        const char c = *p | 0x20;
        if (*p >= '0' && *p <= '9') value = value << 4 | (*p - '0');
        else if (c >= 'a' && c <= 'f') value = value << 4 | (c - 'a' + 10);
        else return false;
    }
    out = rgb8(value);
    return true;
}

// Each reader returns false when the field is present but invalid.
bool readBool(JsonVariantConst in, bool& out) {
    if (in.isUnbound()) return true;
    if (!in.is<bool>()) return false;
    out = in.as<bool>();
    return true;
}

template <typename T>
bool readNumber(JsonVariantConst in, T& out, int least, int most) {
    if (in.isUnbound()) return true;
    if (!in.is<int>()) return false;
    const int value = in.as<int>();
    if (value < least || value > most) return false;
    out = static_cast<T>(value);
    return true;
}

bool readPercent(JsonVariantConst in, float& out) {
    if (in.isUnbound()) return true;
    if (!in.is<float>()) return false;
    const float value = in.as<float>();
    if (!(value >= 0 && value <= 100)) return false;
    out = value;
    return true;
}

template <typename T, size_t N>
bool readChoice(JsonVariantConst in, T& out, const char* const (&names)[N]) {
    if (in.isUnbound()) return true;
    const char* text = in.as<const char*>();
    for (size_t i = 0; text && i < N; i++) {
        if (std::strcmp(text, names[i]) == 0) {
            out = static_cast<T>(i);
            return true;
        }
    }
    return false;
}

template <size_t N>
bool readText(JsonVariantConst in, char (&out)[N]) {
    if (in.isUnbound()) return true;
    const char* text = in.as<const char*>();
    if (!text || std::strlen(text) >= N) return false;
    std::memset(out, 0, N);
    std::strcpy(out, text);
    return true;
}

void writeColors(const Layer& layer, JsonArray out) {
    for (int i = 0; i < layer.count; i++) writeColor(out.add<JsonVariant>(), layer.colors[i]);
}

void writeLayer(const Layer& layer, JsonObject out) {
    out["effect"] = effectName(layer.effect);
    writeColors(layer, out["colors"].to<JsonArray>());
    out["speed"] = layer.speed;
    out["angle"] = layer.angle;
}

const char* readColors(JsonVariantConst in, Layer& layer) {
    if (in.isUnbound()) return nullptr;
    const JsonArrayConst list = in.as<JsonArrayConst>();
    if (list.size() < 1 || list.size() > Layer::kMaxColors) return "colors: 1 to 14 are expected";
    int count = 0;
    for (JsonVariantConst color : list) {
        if (!readColor(color, layer.colors[count++])) return "a color must look like #ff8800";
    }
    layer.count = count;
    return nullptr;
}

const char* readLayer(JsonVariantConst in, Layer& layer) {
    if (in.isUnbound()) return nullptr;
    if (!in.is<JsonObjectConst>()) return "a layer must be an object";
    const JsonVariantConst effect = in["effect"];
    if (!effect.isUnbound() && !effectFromName(effect.as<const char*>(), layer.effect)) return "unknown effect";
    if (const char* error = readColors(in["colors"], layer)) return error;
    if (!readNumber(in["speed"], layer.speed, 0, 100)) return "speed: 0 to 100";
    if (!readNumber(in["angle"], layer.angle, -360, 360)) return "angle: -360 to 360";
    return nullptr;
}

}  // namespace

namespace settingsjson {

bool validId(const char* id) {
    if (!id || !*id || std::strlen(id) >= sizeof Scene::id) return false;
    for (const char* p = id; *p; p++) {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '-')) return false;
    }
    return true;
}

void write(const Scene& scene, JsonObject out) {
    out["id"] = const_cast<char*>(scene.id);  // char*: ArduinoJson makes a copy
    out["name"] = const_cast<char*>(scene.name);
    writeLayer(scene.digits, out["digits"].to<JsonObject>());
    writeLayer(scene.boxes, out["boxes"].to<JsonObject>());
    writeColor(out["colon"].to<JsonVariant>(), scene.colon);
}

const char* apply(JsonVariantConst patch, Scene& scene) {
    if (!patch.is<JsonObjectConst>()) return "a scene must be an object";
    Scene next = scene;
    std::memset(next.id, 0, sizeof next.id);  // edited by hand, unless told otherwise
    if (!readText(patch["id"], next.id)) return "id: 24 characters at most";
    if (*next.id && !validId(next.id)) return "id: only a-z, 0-9 and -";
    if (!readText(patch["name"], next.name)) return "name: 40 bytes at most";
    if (const char* error = readLayer(patch["digits"], next.digits)) return error;
    if (const char* error = readLayer(patch["boxes"], next.boxes)) return error;
    const JsonVariantConst colon = patch["colon"];
    if (!colon.isUnbound() && !readColor(colon, next.colon)) return "a color must look like #ff8800";
    scene = next;
    return nullptr;
}

void write(const Settings& s, JsonObject out) {
    out["on"] = s.on;
    out["autoBrightness"] = s.autoBrightness;
    out["brightness"] = s.brightness;
    JsonObject room = out["roomBrightness"].to<JsonObject>();
    room["night"] = s.room.night;
    room["dark"] = s.room.dark;
    room["lit"] = s.room.lit;
    room["bright"] = s.room.bright;
    out["boxBrightness"] = s.boxBrightness;
    JsonObject boxLight = out["boxLight"].to<JsonObject>();
    boxLight["followScene"] = s.boxLight.followScene;
    writeColors(s.boxLight.own, boxLight["colors"].to<JsonArray>());
    out["colon"] = kColons[static_cast<int>(s.colon)];
    out["transition"] = kTransitions[static_cast<int>(s.transition)];
    JsonObject night = out["night"].to<JsonObject>();
    night["enabled"] = s.night.enabled;
    night["from"] = s.night.from;
    night["to"] = s.night.to;
    night["warm"] = s.night.warm;
    write(s.scene, out["scene"].to<JsonObject>());
}

const char* apply(JsonVariantConst patch, Settings& settings, FindScene find, void* context) {
    if (!patch.is<JsonObjectConst>()) return "a JSON object is expected";
    Settings next = settings;
    if (!readBool(patch["on"], next.on)) return "on: true or false";
    if (!readBool(patch["autoBrightness"], next.autoBrightness)) return "autoBrightness: true or false";
    if (!readNumber(patch["brightness"], next.brightness, 0, 100)) return "brightness: 0 to 100";
    if (!readNumber(patch["boxBrightness"], next.boxBrightness, 0, 100)) return "boxBrightness: 0 to 100";
    if (!readChoice(patch["colon"], next.colon, kColons)) return "colon: off, steady or pulse";
    if (!readChoice(patch["transition"], next.transition, kTransitions)) return "unknown transition";

    const JsonVariantConst room = patch["roomBrightness"];
    if (!room.isUnbound()) {
        if (!room.is<JsonObjectConst>() || !readPercent(room["night"], next.room.night) || !readPercent(room["dark"], next.room.dark) ||
            !readPercent(room["lit"], next.room.lit) || !readPercent(room["bright"], next.room.bright)) {
            return "roomBrightness: night, dark, lit and bright, from 0 to 100";
        }
    }

    const JsonVariantConst boxLight = patch["boxLight"];
    if (!boxLight.isUnbound()) {
        if (!boxLight.is<JsonObjectConst>()) return "boxLight: an object is expected";
        if (!readBool(boxLight["followScene"], next.boxLight.followScene)) return "followScene: true or false";
        if (const char* error = readColors(boxLight["colors"], next.boxLight.own)) return error;
    }

    const JsonVariantConst night = patch["night"];
    if (!night.isUnbound()) {
        if (!night.is<JsonObjectConst>()) return "night: an object is expected";
        if (!readBool(night["enabled"], next.night.enabled) || !readBool(night["warm"], next.night.warm) ||
            !readNumber(night["from"], next.night.from, 0, 1439) || !readNumber(night["to"], next.night.to, 0, 1439)) {
            return "night: enabled and warm are booleans, from and to are minutes since midnight";
        }
    }

    const JsonVariantConst scene = patch["scene"];
    if (scene.is<const char*>()) {
        const Scene* found = find ? find(scene.as<const char*>(), context) : nullptr;
        if (!found) return "unknown scene";
        next.scene = *found;
    } else if (!scene.isUnbound()) {
        if (const char* error = apply(scene, next.scene)) return error;
    }
    settings = next;
    return nullptr;
}

void restore(JsonObjectConst saved, Settings& settings, FindScene find, void* context) {
    for (JsonPairConst field : saved) {
        JsonDocument one;
        one[field.key()] = field.value();
        apply(one.as<JsonVariantConst>(), settings, find, context);
    }
    if (saved["roomBrightness"].isUnbound()) settings.room = RoomBrightness::fromTaste(settings.brightness);
}

}  // namespace settingsjson
