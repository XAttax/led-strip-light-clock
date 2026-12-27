#include <Pairing.h>
#include <SceneLibrary.h>
#include <SettingsJson.h>
#include <unity.h>

#include <string>

void setUp() {}
void tearDown() {}

static const Scene* find(const char* id, void*) { return scenes::findBuiltIn(id); }

static const char* patch(Settings& settings, const std::string& json) {
    JsonDocument doc;
    TEST_ASSERT_FALSE_MESSAGE(deserializeJson(doc, json), json.c_str());
    return settingsjson::apply(doc.as<JsonVariantConst>(), settings, find, nullptr);
}

static void settings_survive_a_round_trip() {
    Settings original;
    TEST_ASSERT_NULL(patch(original, R"({"on":false,"autoBrightness":false,"brightness":73,"boxBrightness":20,
        "roomBrightness":{"night":6,"dark":16.7,"lit":39.9,"bright":53.2},
        "boxLight":{"followScene":true,"colors":["#ffffff","#00ff00"],"spotlight":10,"wave":false,"effects":["steady","candle","water",
        "storm","rainbow","steady","steady","steady","steady","steady","steady","steady","steady","storm"]},
        "transition":"wipe","night":{"enabled":true,"from":1350,"to":420,"warm":false},
        "scene":{"id":"mine","name":"Salon d'été ☀","digits":{"effect":"gradient","colors":["#010203","#FFeeDD"],
        "speed":0,"angle":-90},"boxes":{"effect":"paint","colors":["#000000","#111111","#222222","#333333","#444444",
        "#555555","#666666","#777777","#888888","#999999","#aaaaaa","#bbbbbb","#cccccc","#dddddd"]}}})"));
    std::string json;
    {
        JsonDocument doc;
        settingsjson::write(original, doc.to<JsonObject>());
        serializeJson(doc, json);
    }
    Settings copy;
    TEST_ASSERT_FALSE(copy == original);
    TEST_ASSERT_NULL(patch(copy, json));
    TEST_ASSERT_TRUE(copy == original);
    TEST_ASSERT_EQUAL_STRING("Salon d'été ☀", copy.scene.name);
    TEST_ASSERT_TRUE(json.size() < 1300);  // a string of 4000 bytes at most fits in the storage
}

static void restoring_skips_only_what_is_unknown() {
    JsonDocument doc;
    deserializeJson(doc, R"({"brightness":73,"transition":"from-the-future","hologram":{"on":true},"night":{"from":60},
        "scene":{"id":"mine","name":"À moi","digits":{"effect":"unknown-too"}},"boxBrightness":20})");
    Settings settings, expected;
    settingsjson::restore(doc.as<JsonObjectConst>(), settings, find, nullptr);
    expected.brightness = 73;
    expected.room = RoomBrightness::fromTaste(73);  // saved before version 2.3
    expected.night.from = 60;
    expected.boxBrightness = 20;
    TEST_ASSERT_TRUE(settings == expected);

    std::string names;  // every transition has a name that comes back
    for (int i = 0; i <= static_cast<int>(Transition::Surprise); i++) {
        settings.transition = static_cast<Transition>(i);
        doc.clear();
        settingsjson::write(settings, doc.to<JsonObject>());
        names += doc["transition"].as<std::string>() + " ";
        Settings copy;
        settingsjson::restore(doc.as<JsonObjectConst>(), copy, find, nullptr);
        TEST_ASSERT_TRUE(copy == settings);
    }
    TEST_ASSERT_EQUAL_STRING("none fade wipe morph roll comet sparkle neon surprise ", names.c_str());
}

static void one_effect_can_stand_for_all_the_boxes() {
    Settings settings;
    TEST_ASSERT_NULL(patch(settings, R"({"boxLight":{"effects":["candle"]}})"));
    for (CaseEffect effect : settings.boxLight.effects) TEST_ASSERT_TRUE(effect == CaseEffect::Candle);
    TEST_ASSERT_TRUE(settings.boxLight.own == Settings{}.boxLight.own && settings.boxLight.wave);
    JsonDocument doc;
    settingsjson::write(settings, doc.to<JsonObject>());
    TEST_ASSERT_EQUAL(1, doc["boxLight"]["effects"].size());
    settings.boxLight.effects[13] = CaseEffect::Storm;
    settingsjson::write(settings, doc.to<JsonObject>());
    TEST_ASSERT_EQUAL(14, doc["boxLight"]["effects"].size());
    TEST_ASSERT_EQUAL_STRING("storm", doc["boxLight"]["effects"][13]);
}

static void a_patch_only_changes_what_it_names() {
    Settings settings, expected;
    TEST_ASSERT_NULL(patch(settings, R"({"brightness":10})"));
    expected.brightness = 10;
    TEST_ASSERT_TRUE(settings == expected);

    TEST_ASSERT_NULL(patch(settings, R"({"scene":"ocean"})"));
    TEST_ASSERT_EQUAL_STRING("ocean", settings.scene.id);
    // Painting the digits of a known scene makes it a new, unsaved one.
    TEST_ASSERT_NULL(patch(settings, R"({"scene":{"digits":{"effect":"paint","colors":["#ff0000"]}}})"));
    TEST_ASSERT_EQUAL_STRING("", settings.scene.id);
    TEST_ASSERT_EQUAL(1, settings.scene.digits.count);
    TEST_ASSERT_TRUE(settings.scene.boxes == scenes::findBuiltIn("ocean")->boxes);
}

static void invalid_patches_change_nothing() {
    for (const char* json : {
             R"([])", R"(12)", R"({"on":"yes"})", R"({"brightness":101})", R"({"brightness":-1})", R"({"brightness":"50"})",
             R"({"roomBrightness":50})",
             R"({"roomBrightness":{"dark":101}})", R"({"roomBrightness":{"night":-0.1}})", R"({"roomBrightness":{"lit":"40"}})", R"({"boxLight":true})", R"({"boxLight":{"followScene":1}})", R"({"boxLight":{"colors":[]}})",
             R"({"boxLight":{"effects":["fire"]}})", R"({"boxLight":{"effects":["candle","water"]}})", R"({"boxLight":{"effects":"candle"}})",
             R"({"boxLight":{"effects":[]}})", R"({"boxLight":{"effects":[1]}})", R"({"boxLight":{"spotlight":2}})",
             R"({"boxLight":{"spotlight":61}})", R"({"boxLight":{"spotlight":true}})", R"({"boxLight":{"wave":1}})",
             R"({"boxLight":{"colors":["white"]}})", R"({"transition":3})", R"({"night":true})",
             R"({"night":{"from":1440}})", R"({"scene":"nope"})", R"({"scene":null})", R"({"scene":{"digits":[]}})",
             R"({"scene":{"digits":{"effect":"fire"}}})", R"({"scene":{"digits":{"colors":[]}}})",
             R"({"scene":{"digits":{"colors":"#ffffff"}}})", R"({"scene":{"digits":{"colors":["red"]}}})",
             R"({"scene":{"digits":{"colors":["#12345g"]}}})", R"({"scene":{"digits":{"colors":[1]}}})",
             R"({"scene":{"digits":{"speed":200}}})", R"({"scene":{"id":"No Way"}})",
             R"({"scene":{"id":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"}})",
             R"({"scene":{"name":"a name that is much, much too long to be kept"}})",
             R"({"brightness":20,"scene":{"digits":{"colors":["#000000","#000000","#000000","#000000","#000000","#000000",
                 "#000000","#000000","#000000","#000000","#000000","#000000","#000000","#000000","#000000"]}}})"}) {
        Settings settings;
        TEST_ASSERT_NOT_NULL_MESSAGE(patch(settings, json), json);
        TEST_ASSERT_TRUE_MESSAGE(settings == Settings{}, json);
    }
}

static void every_built_in_scene_is_valid() {
    for (const Scene& scene : scenes::builtIn()) {
        TEST_ASSERT_TRUE(settingsjson::validId(scene.id));
        JsonDocument doc;
        settingsjson::write(scene, doc.to<JsonObject>());
        Scene copy;
        TEST_ASSERT_NULL(settingsjson::apply(doc.as<JsonVariantConst>(), copy));
        TEST_ASSERT_TRUE(copy == scene);
    }
}

static void saved_scenes_are_limited_and_replaceable() {
    SceneLibrary library;
    Scene scene;
    for (size_t i = 0; i < SceneLibrary::kCapacity; i++) {
        std::snprintf(scene.id, sizeof scene.id, "mine-%d", static_cast<int>(i));
        TEST_ASSERT_NULL(library.save(scene));
    }
    std::strcpy(scene.name, "changed");
    TEST_ASSERT_NULL(library.save(scene));  // same id: replaced, even when the library is full
    TEST_ASSERT_EQUAL_STRING("changed", library.find(scene.id)->name);
    std::strcpy(scene.id, "one-more");
    TEST_ASSERT_NOT_NULL(library.save(scene));
    TEST_ASSERT_TRUE(library.remove("mine-3"));
    TEST_ASSERT_FALSE(library.remove("mine-3"));
    TEST_ASSERT_NULL(library.save(scene));
    std::strcpy(scene.id, "ocean");
    TEST_ASSERT_NOT_NULL(library.save(scene));
    TEST_ASSERT_FALSE(library.remove("ocean"));
}

static void a_pairing_code_expires_and_resists_guessing() {
    using Result = Pairing::Result;
    Pairing pairing;
    TEST_ASSERT_TRUE(pairing.submit(0, 1000) == Result::Closed);  // nobody asked for a code
    pairing.open(987654321, 1000);
    TEST_ASSERT_EQUAL(4321, pairing.code());
    TEST_ASSERT_TRUE(pairing.submit(1, 2000) == Result::Wrong);
    TEST_ASSERT_TRUE(pairing.submit(4321, 3000) == Result::Accepted);
    TEST_ASSERT_TRUE(pairing.submit(4321, 3000) == Result::Closed);  // single use

    TEST_ASSERT_TRUE(pairing.open(4321, 10'000));
    TEST_ASSERT_TRUE(pairing.submit(0, 11'000) == Result::Wrong);
    TEST_ASSERT_TRUE(pairing.open(1111, 12'000));  // asking again does not give fresh attempts
    TEST_ASSERT_EQUAL(4321, pairing.code());
    for (int i = 1; i < 4; i++) TEST_ASSERT_TRUE(pairing.submit(i, 12'000) == Result::Wrong);
    TEST_ASSERT_TRUE(pairing.submit(5, 12'000) == Result::Closed);
    TEST_ASSERT_TRUE(pairing.submit(4321, 12'000) == Result::Closed);
    TEST_ASSERT_FALSE(pairing.open(2222, 13'000));
    TEST_ASSERT_FALSE(pairing.active(13'000));
    TEST_ASSERT_TRUE(pairing.open(2222, 10'000 + Pairing::kLifeMs));
    TEST_ASSERT_EQUAL(2222, pairing.code());

    Pairing late;
    late.open(4321, 0xfffffff0);  // the millisecond counter wraps after 49 days
    TEST_ASSERT_TRUE(late.active(100));
    TEST_ASSERT_TRUE(late.submit(4321, 0xfffffff0 + Pairing::kLifeMs) == Result::Closed);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(settings_survive_a_round_trip);
    RUN_TEST(restoring_skips_only_what_is_unknown);
    RUN_TEST(one_effect_can_stand_for_all_the_boxes);
    RUN_TEST(a_patch_only_changes_what_it_names);
    RUN_TEST(invalid_patches_change_nothing);
    RUN_TEST(every_built_in_scene_is_valid);
    RUN_TEST(saved_scenes_are_limited_and_replaceable);
    RUN_TEST(a_pairing_code_expires_and_resists_guessing);
    return UNITY_END();
}
