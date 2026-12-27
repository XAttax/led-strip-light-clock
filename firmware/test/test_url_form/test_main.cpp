#include <UrlForm.h>
#include <unity.h>

void setUp() {}
void tearDown() {}

static void check(const char* expected, const char* body, const char* key) {
    TEST_ASSERT_EQUAL_STRING(expected, urlform::value(body, key).c_str());
}

static void reads_each_field() {
    check("Livebox-1234", "ssid=Livebox-1234&password=secret", "ssid");
    check("secret", "ssid=Livebox-1234&password=secret", "password");
    check("", "ssid=Livebox-1234&password=", "password");
    check("", "ssid=Livebox-1234", "password");
    check("", "", "password");
}

static void decodes_awkward_passwords() {
    check("a b+c&d=e%f", "password=a+b%2Bc%26d%3De%25f", "password");
    check("caf\xc3\xa9 \xf0\x9f\x95\x92", "password=caf%C3%A9+%F0%9F%95%92", "password");
    check("ssid=x", "a=1&password=ssid%3dx&ssid=y", "password");
}

static void survives_malformed_input() {
    check("100%", "password=100%", "password");
    check("%4", "password=%4", "password");
    check("%zz", "password=%zz", "password");
    check("", "&&&=&password", "password");
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(reads_each_field);
    RUN_TEST(decodes_awkward_passwords);
    RUN_TEST(survives_malformed_input);
    return UNITY_END();
}
