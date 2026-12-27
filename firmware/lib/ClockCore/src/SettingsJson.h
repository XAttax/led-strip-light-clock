#pragma once

#include <ArduinoJson.h>

#include "Settings.h"

// The JSON contract with the app, described in docs/protocol.md.
namespace settingsjson {

void write(const Settings& settings, JsonObject out);
void write(const Scene& scene, JsonObject out);

// Applies the fields present in `patch`, and leaves the others alone. Returns nullptr, or what is
// wrong: in that case nothing is changed. "scene" is an object, or the id of one that `find` knows.
using FindScene = const Scene* (*)(const char* id, void* context);
const char* apply(JsonVariantConst patch, Settings& settings, FindScene find, void* context);
const char* apply(JsonVariantConst patch, Scene& scene);

// For settings that another version may have saved: what it does not understand is skipped, and only that.
void restore(JsonObjectConst saved, Settings& settings, FindScene find, void* context);

bool validId(const char* id);

}  // namespace settingsjson
