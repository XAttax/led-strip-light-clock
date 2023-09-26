#ifndef MEMORY_H
#define MEMORY_H

#include <Preferences.h>

class Memory
{
    public:
        static bool initialize() {
            m_preferences.begin("clock", false);
            
            uint32_t counter = getUInt("STARTUP_COUNT");
            counter++;
            put("STARTUP_COUNT", counter);
        };
        static void put(const char* key, uint8_t value) { m_preferences.putUChar(key, value); };
        static void put(const char* key, uint16_t value) { m_preferences.putUShort(key, value); };
        static void put(const char* key, uint32_t value) { m_preferences.putUInt(key, value); };
        static uint8_t getUChar(const char* key, uint8_t defaultValue = 0) { return m_preferences.getUChar(key, defaultValue); };
        static uint16_t getUShort(const char* key, uint16_t defaultValue = 0) { return m_preferences.getUShort(key, defaultValue); };
        static uint32_t getUInt(const char* key, uint32_t defaultValue = 0) { return m_preferences.getUInt(key, defaultValue); };

    private:
        Memory();

        static Preferences m_preferences;
};

#endif
