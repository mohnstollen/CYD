// Parser gegen gespeicherte echte Antworten (test/fixtures) und Randfälle.
#include <unity.h>
#include <string.h>
#include <fstream>
#include <sstream>
#include <string>

#include "icons.h"
#include "parse.h"

static std::string fixture(const char* name) {
  std::ifstream f(std::string("test/fixtures/") + name);
  std::stringstream s;
  s << f.rdbuf();
  TEST_ASSERT_TRUE_MESSAGE(s.str().size() > 0, name);
  return s.str();
}

template <typename T>
static bool parse(bool (*fn)(const char*, size_t, T&), const std::string& s, T& out) {
  return fn(s.c_str(), s.size(), out);
}

void setUp() {}
void tearDown() {}

void test_current() {
  CurrentWeather w;
  TEST_ASSERT_TRUE(parse(parseCurrent, fixture("current.json"), w));
  TEST_ASSERT_FLOAT_WITHIN(0.01, 7.1, w.temperature);
  TEST_ASSERT_FLOAT_WITHIN(0.01, 3.7, w.apparent);
  TEST_ASSERT_FLOAT_WITHIN(0.01, 83, w.humidity);
  TEST_ASSERT_FLOAT_WITHIN(0.01, 13.8, w.wind);
  TEST_ASSERT_EQUAL(3, w.code);
  TEST_ASSERT_TRUE(w.isDay);
}

void test_current_night_and_missing_values() {
  CurrentWeather w;
  TEST_ASSERT_TRUE(parse(parseCurrent, std::string(
      R"({"current":{"temperature_2m":-3,"weather_code":0,"is_day":0,"wind_speed_10m":null}})"), w));
  TEST_ASSERT_FALSE(w.isDay);
  TEST_ASSERT_TRUE(isnan(w.wind));
  // null-Werte des Modells: false, damit auf icon_seamless ausgewichen wird
  TEST_ASSERT_FALSE(parse(parseCurrent, std::string(
      R"({"current":{"temperature_2m":null,"weather_code":null}})"), w));
  TEST_ASSERT_FLOAT_WITHIN(0.01, -3, w.temperature);
}

void test_forecast_starts_tomorrow() {
  Forecast f;
  TEST_ASSERT_TRUE(parse(parseForecast, fixture("forecast.json"), f));
  TEST_ASSERT_EQUAL(3, f.count);
  TEST_ASSERT_EQUAL(30, f.days[0].day);
  TEST_ASSERT_EQUAL(3, f.days[0].weekday);   // Mittwoch
  TEST_ASSERT_EQUAL(1, f.days[2].day);       // Jahreswechsel
  TEST_ASSERT_EQUAL(1, f.days[2].month);
  TEST_ASSERT_EQUAL(5, f.days[2].weekday);   // Freitag
  TEST_ASSERT_EQUAL(85, f.days[2].code);
  TEST_ASSERT_FLOAT_WITHIN(0.01, 11.9, f.days[2].precipitation);
}

void test_fuel_fixture() {
  FuelPrices f;
  TEST_ASSERT_TRUE(parse(parseFuel, fixture("fuel.json"), f));
  TEST_ASSERT_EQUAL(3, f.count);
  TEST_ASSERT_EQUAL(1859, f.stations[0].price);
  TEST_ASSERT_EQUAL_STRING("ELO Automatentankstelle", f.stations[0].brand);
  TEST_ASSERT_EQUAL_STRING("Dambachstraße 2", f.stations[0].street);
  TEST_ASSERT_EQUAL_STRING("Autohaus Stadie GmbH", f.stations[1].brand);   // Marke leer -> Name
  TEST_ASSERT_EQUAL(1869, f.stations[2].price);
}

void test_fuel_sorts_and_skips_closed() {
  FuelPrices f;
  TEST_ASSERT_TRUE(parse(parseFuel, std::string(R"({"ok":true,"stations":[
    {"name":"zu","price":1.500,"dist":1,"isOpen":false},
    {"name":"null","price":null,"dist":1,"isOpen":true},
    {"name":"teuer","price":1.999,"dist":1,"isOpen":true},
    {"name":"fern","price":1.709,"dist":3,"isOpen":true},
    {"name":"mittel","price":1.759,"dist":1,"isOpen":true},
    {"name":"nah","price":1.709,"dist":2,"place":"GROSSENSEEBACH","street":"MÜHLWEG","houseNumber":"3a","isOpen":true}
  ]})"), f));
  TEST_ASSERT_EQUAL(3, f.count);
  TEST_ASSERT_EQUAL_STRING("nah", f.stations[0].brand);
  TEST_ASSERT_EQUAL_STRING("Grossenseebach", f.stations[0].place);
  TEST_ASSERT_EQUAL_STRING("Mühlweg 3a", f.stations[0].street);
  TEST_ASSERT_EQUAL_STRING("fern", f.stations[1].brand);
  TEST_ASSERT_EQUAL_STRING("mittel", f.stations[2].brand);
}

void test_fuel_none_open_is_valid_but_error_is_not() {
  FuelPrices f;
  TEST_ASSERT_TRUE(parse(parseFuel, std::string(R"({"ok":true,"stations":[]})"), f));
  TEST_ASSERT_EQUAL(0, f.count);
  TEST_ASSERT_FALSE(parse(parseFuel, std::string(R"({"ok":false,"message":"apikey nicht angegeben"})"), f));
}

void test_yahoo() {
  Quote q;
  TEST_ASSERT_TRUE(parse(parseYahoo, fixture("yahoo.json"), q));
  TEST_ASSERT_EQUAL_STRING("EUR", q.currency);
  TEST_ASSERT_FLOAT_WITHIN(0.01, 139.46, q.price);
  TEST_ASSERT_FLOAT_WITHIN(0.01, 1.205, q.changePct);   // wie regularMarketChangePercent
  TEST_ASSERT_EQUAL(HISTORY_POINTS, q.historyCount);
  TEST_ASSERT_FLOAT_WITHIN(0.01, 137.8, q.history[HISTORY_POINTS - 2]);
  TEST_ASSERT_FLOAT_WITHIN(0.01, 139.46, q.history[HISTORY_POINTS - 1]);
  TEST_ASSERT_EQUAL(1798539554, q.time);
}

void test_tradegate_text_numbers() {
  Quote q;
  TEST_ASSERT_TRUE(parse(parseTradegate, fixture("tradegate.json"), q));
  TEST_ASSERT_FLOAT_WITHIN(0.01, 321.50, q.price);
  TEST_ASSERT_FLOAT_WITHIN(0.01, -0.25, q.changePct);
  TEST_ASSERT_EQUAL(0, q.historyCount);
  TEST_ASSERT_TRUE(parse(parseTradegate, std::string(R"({"last":"1.234,50","close":1200})"), q));
  TEST_ASSERT_FLOAT_WITHIN(0.01, 1234.5, q.price);
}

void test_garbage_is_rejected() {
  CurrentWeather w; Forecast f; FuelPrices p; Quote q;
  for (const char* s : {"", "Too Many Requests", "{}", "[]", R"({"chart":{"result":null}})", R"({"last":0})"}) {
    std::string t = s;
    TEST_ASSERT_FALSE(parse(parseCurrent, t, w));
    TEST_ASSERT_FALSE(parse(parseForecast, t, f));
    TEST_ASSERT_FALSE(parse(parseFuel, t, p));
    TEST_ASSERT_FALSE(parse(parseYahoo, t, q));
    TEST_ASSERT_FALSE(parse(parseTradegate, t, q));
  }
}

void test_day_code_hides_dry_rain() {
  TEST_ASSERT_EQUAL(3, dayCode(61, 0.0f));
  TEST_ASSERT_EQUAL(61, dayCode(61, 0.1f));
  TEST_ASSERT_EQUAL(3, dayCode(80, NAN));
  TEST_ASSERT_EQUAL(0, dayCode(0, 0.0f));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_current);
  RUN_TEST(test_current_night_and_missing_values);
  RUN_TEST(test_forecast_starts_tomorrow);
  RUN_TEST(test_fuel_fixture);
  RUN_TEST(test_fuel_sorts_and_skips_closed);
  RUN_TEST(test_fuel_none_open_is_valid_but_error_is_not);
  RUN_TEST(test_yahoo);
  RUN_TEST(test_tradegate_text_numbers);
  RUN_TEST(test_garbage_is_rejected);
  RUN_TEST(test_day_code_hides_dry_rain);
  return UNITY_END();
}
