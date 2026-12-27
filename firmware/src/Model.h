#pragma once

#include <ArduinoJson.h>
#include <BrightnessWish.h>
#include <Output.h>
#include <SceneLibrary.h>
#include <Settings.h>

#include <atomic>
#include <mutex>
#include <string>

// What the clock remembers: settings, saved scenes, wiring order of the boxes. Safe to use from any
// task. Changes apply at once and reach the flash a little later, so that dragging a slider does not
// wear it out.
class Model {
public:
    // `defaults`: ignore what is stored, in case that is what keeps crashing the clock.
    void begin(bool defaults);
    void loop();

    uint32_t revision() const { return m_revision; }  // changes with anything below
    Settings settings() const;
    Output::BoxOrder boxOrder() const;
    bool boxesMapped() const { return m_boxesMapped; }
    bool saved() const { return !m_settingsDirty && !m_scenesDirty; }  // false: a power cut would lose something

    // Both ways, "brightness" is the one that the wall shows in this light.
    void describeSettings(JsonObject out, const Room& room) const;
    void describeScenes(JsonObject out) const;

    // These return nullptr, or what is wrong with the request.
    const char* patchSettings(JsonVariantConst patch, const Room& room);
    const char* saveScene(const char* id, JsonVariantConst scene);
    const char* removeScene(const char* id);
    const char* setBoxOrder(JsonVariantConst order);  // cell of each LED along the wire, or null to forget

private:
    void changed();
    void load();
    void saveSettings();
    void saveScenes();

    mutable std::mutex m_lock;
    Settings m_settings;
    BrightnessWish m_wish;
    SceneLibrary m_library;
    Output::BoxOrder m_boxOrder{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13};
    std::atomic<bool> m_boxesMapped{false};
    std::atomic<uint32_t> m_revision{1};
    std::atomic<bool> m_settingsDirty{false}, m_scenesDirty{false};
    std::atomic<uint32_t> m_changedAt{0};
    uint32_t m_firstChangeAt = 0;
};
