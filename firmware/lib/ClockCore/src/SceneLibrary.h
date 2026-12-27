#pragma once

#include <cstring>
#include <vector>

#include "Scene.h"

// The scenes that the user saved, next to the built-in ones.
class SceneLibrary {
public:
    static constexpr size_t kCapacity = 12;  // what the settings storage can hold with some margin

    const std::vector<Scene>& saved() const { return m_saved; }

    const Scene* find(const char* id) const {
        if (const Scene* found = scenes::findBuiltIn(id)) return found;
        for (const Scene& s : m_saved) {
            if (std::strcmp(s.id, id) == 0) return &s;
        }
        return nullptr;
    }

    // Adds the scene, or replaces the one with the same id. Returns nullptr, or why it cannot.
    const char* save(const Scene& scene) {
        if (scenes::findBuiltIn(scene.id)) return "built-in scenes cannot be changed";
        for (Scene& s : m_saved) {
            if (std::strcmp(s.id, scene.id) == 0) {
                s = scene;
                return nullptr;
            }
        }
        if (m_saved.size() >= kCapacity) return "12 saved scenes at most";
        m_saved.push_back(scene);
        return nullptr;
    }

    bool remove(const char* id) {
        for (auto it = m_saved.begin(); it != m_saved.end(); ++it) {
            if (std::strcmp(it->id, id) == 0) {
                m_saved.erase(it);
                return true;
            }
        }
        return false;
    }

private:
    std::vector<Scene> m_saved;
};
