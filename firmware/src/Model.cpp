#include "Model.h"

#include <Arduino.h>
#include <Preferences.h>
#include <SettingsJson.h>

#include "FlashGuard.h"

namespace {

constexpr const char* kStore = "model";
constexpr const char* kSettings = "settings";
constexpr const char* kBoxOrder = "boxes";
constexpr uint32_t kQuietMs = 2'000;
constexpr uint32_t kLongestMs = 30'000;

std::string sceneKey(size_t index) { return "scene" + std::to_string(index); }

// Only writes what differs from the flash.
void put(Preferences& store, const char* key, const JsonDocument& doc) {
    std::string text;
    serializeJson(doc, text);
    if (store.isKey(key) && text == store.getString(key).c_str()) return;
    store.putString(key, text.c_str());
}

const Scene* findScene(const char* id, void* library) { return static_cast<SceneLibrary*>(library)->find(id); }

}  // namespace

void Model::begin(bool defaults) {
    if (defaults) {
        Serial.println("[model] repeated crashes: starting with the default settings");
    } else {
        load();
    }
}

void Model::load() {
    std::lock_guard<std::mutex> lock(m_lock);
    Preferences store;
    store.begin(kStore, true);
    JsonDocument doc;
    for (size_t i = 0; i < SceneLibrary::kCapacity && store.isKey(sceneKey(i).c_str()); i++) {
        Scene scene;
        if (!deserializeJson(doc, store.getString(sceneKey(i).c_str())) &&
            !settingsjson::apply(doc.as<JsonVariantConst>(), scene) && *scene.id) {
            m_library.save(scene);
        }
    }
    if (store.isKey(kSettings) && !deserializeJson(doc, store.getString(kSettings))) {
        settingsjson::restore(doc.as<JsonObjectConst>(), m_settings, findScene, &m_library);
    }
    if (store.getBytesLength(kBoxOrder) == m_boxOrder.size()) {
        store.getBytes(kBoxOrder, m_boxOrder.data(), m_boxOrder.size());
        for (uint8_t& cell : m_boxOrder) cell %= geometry::kBoxes;
        m_boxesMapped = true;
    }
    store.end();
}

void Model::changed() {
    m_changedAt = millis();
    m_revision++;
}

void Model::loop() {
    if (!m_settingsDirty && !m_scenesDirty) {
        m_firstChangeAt = millis();
        return;
    }
    if (millis() - m_changedAt < kQuietMs && millis() - m_firstChangeAt < kLongestMs) return;
    const uint32_t revision = m_revision;
    if (m_scenesDirty) saveScenes();
    if (m_settingsDirty) saveSettings();
    std::lock_guard<std::mutex> lock(m_lock);
    if (revision == m_revision) m_settingsDirty = m_scenesDirty = false;  // else, changed meanwhile: save again
}

void Model::saveSettings() {
    JsonDocument doc;
    settingsjson::write(settings(), doc.to<JsonObject>());
    FlashGuard guard;
    Preferences store;
    store.begin(kStore, false);
    put(store, kSettings, doc);
    store.end();
}

void Model::saveScenes() {
    std::vector<Scene> scenes;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        scenes = m_library.saved();
    }
    FlashGuard guard;
    Preferences store;
    store.begin(kStore, false);
    for (size_t i = 0; i < SceneLibrary::kCapacity; i++) {
        if (i < scenes.size()) {
            JsonDocument doc;
            settingsjson::write(scenes[i], doc.to<JsonObject>());
            put(store, sceneKey(i).c_str(), doc);
        } else if (store.isKey(sceneKey(i).c_str())) {
            store.remove(sceneKey(i).c_str());
        }
    }
    store.end();
}

Settings Model::settings() const {
    std::lock_guard<std::mutex> lock(m_lock);
    return m_settings;
}

Output::BoxOrder Model::boxOrder() const {
    std::lock_guard<std::mutex> lock(m_lock);
    return m_boxOrder;
}

void Model::describeSettings(JsonObject out, const Room& room) const {
    const Settings now = settings();
    settingsjson::write(now, out);
    out["brightness"] = lroundf(now.shownBrightness(room));
}

void Model::describeScenes(JsonObject out) const {
    JsonArray builtIn = out["builtIn"].to<JsonArray>();
    for (const Scene& scene : scenes::builtIn()) settingsjson::write(scene, builtIn.add<JsonObject>());
    JsonArray saved = out["saved"].to<JsonArray>();
    std::lock_guard<std::mutex> lock(m_lock);
    for (const Scene& scene : m_library.saved()) settingsjson::write(scene, saved.add<JsonObject>());
}

const char* Model::patchSettings(JsonVariantConst patch, const Room& room) {
    std::lock_guard<std::mutex> lock(m_lock);
    const Settings before = m_settings;
    if (const char* error = settingsjson::apply(patch, m_settings, findScene, &m_library)) return error;
    m_wish.settle(before, m_settings, !patch["brightness"].isUnbound(), room, millis());
    if (!(before == m_settings)) {
        m_settingsDirty = true;
        changed();
    }
    return nullptr;
}

const char* Model::saveScene(const char* id, JsonVariantConst json) {
    std::lock_guard<std::mutex> lock(m_lock);
    if (!settingsjson::validId(id)) return "id: 1 to 24 characters among a-z, 0-9 and -";
    Scene scene = m_settings.scene;  // what the body does not mention is taken from the current look
    if (const char* error = settingsjson::apply(json, scene)) return error;
    strncpy(scene.id, id, sizeof scene.id - 1);
    if (!*scene.name) return "name: a saved scene needs one";
    if (const char* error = m_library.save(scene)) return error;
    if (m_settings.scene.sameLook(scene) || strcmp(m_settings.scene.id, id) == 0) {
        m_settings.scene = scene;
        m_settingsDirty = true;
    }
    m_scenesDirty = true;
    changed();
    return nullptr;
}

const char* Model::removeScene(const char* id) {
    std::lock_guard<std::mutex> lock(m_lock);
    if (!m_library.remove(id)) return "no saved scene has this id";
    if (strcmp(m_settings.scene.id, id) == 0) {  // keep showing it, as an unsaved one
        memset(m_settings.scene.id, 0, sizeof m_settings.scene.id);
        m_settingsDirty = true;
    }
    m_scenesDirty = true;
    changed();
    return nullptr;
}

const char* Model::setBoxOrder(JsonVariantConst json) {
    Output::BoxOrder order;
    const bool forget = json.isNull();
    const JsonArrayConst cells = json.as<JsonArrayConst>();
    if (!forget && cells.size() != order.size()) return "order: 14 cells are expected";
    uint32_t seen = 0;
    for (size_t i = 0; i < order.size(); i++) {
        const int cell = forget ? static_cast<int>(i) : cells[i] | -1;
        if (cell < 0 || cell >= geometry::kBoxes || seen >> cell & 1) return "order: each cell from 0 to 13, once";
        seen |= 1u << cell;
        order[i] = cell;
    }
    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_boxOrder = order;
        m_boxesMapped = !forget;
        changed();
    }
    FlashGuard guard;
    Preferences store;
    store.begin(kStore, false);
    if (forget) store.remove(kBoxOrder);
    else store.putBytes(kBoxOrder, order.data(), order.size());
    store.end();
    return nullptr;
}
