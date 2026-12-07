#include "../src/boards/touch349/gadget/PluginRegistry.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr); std::exit(1); } } while (0)
struct TestApp { const char *key; };
using Registry = phosphor::PluginRegistry<TestApp, 4>;

static void registers_and_finds_enabled_app()
{
  Registry registry;
  const TestApp app{"clock"};
  CHECK(registry.add(&app, phosphor::PluginMenu::Tools, 1, true));
  CHECK(registry.find("clock") == &app);
  CHECK(registry.count(phosphor::PluginMenu::Tools) == 1);
  CHECK(registry.at(phosphor::PluginMenu::Tools, 0) == &app);
}

static void rejects_invalid_registration_without_changing_menu()
{
  Registry registry;
  const char *invalid[] = {nullptr, "", "Upper", "two words", "../path", "-leading", "123", "abcdefghijklmnopqrstuvwxyz1234567"};
  CHECK(!registry.add(nullptr, phosphor::PluginMenu::Tools, 1, true));
  for (const char *key : invalid) {
    const TestApp app{key};
    CHECK(!registry.add(&app, phosphor::PluginMenu::Tools, 1, true));
  }
  const TestApp app{"valid-id_1"};
  CHECK(!registry.add(&app, phosphor::PluginMenu::Tools, 0, true));
  CHECK(!registry.add(&app, phosphor::PluginMenu::Tools, 2, true));
  CHECK(!registry.add(&app, static_cast<phosphor::PluginMenu>(99), 1, true));
  CHECK(registry.count(phosphor::PluginMenu::Tools) == 0);
  CHECK(registry.find(nullptr) == nullptr);
  CHECK(registry.find("missing") == nullptr);
  CHECK(registry.add(&app, phosphor::PluginMenu::Tools, 1, true));
}

static void disabled_ids_stay_reserved_and_can_be_enabled()
{
  Registry registry;
  const TestApp app{"pet"}, duplicate{"pet"};
  CHECK(registry.add(&app, phosphor::PluginMenu::Play, 1, false));
  CHECK(registry.find("pet") == nullptr);
  CHECK(registry.count(phosphor::PluginMenu::Play) == 0);
  CHECK(registry.at(phosphor::PluginMenu::Play, 0) == nullptr);
  CHECK(!registry.add(&duplicate, phosphor::PluginMenu::Tools, 1, true));
  CHECK(registry.setEnabled("pet", true));
  CHECK(registry.find("pet") == &app);
  CHECK(registry.count(phosphor::PluginMenu::Play) == 1);
  CHECK(registry.setEnabled("pet", false));
  CHECK(registry.find("pet") == nullptr);
  CHECK(!registry.setEnabled("unknown", true));
  CHECK(!registry.setEnabled(nullptr, true));
}

static void rejects_capacity_overflow_without_losing_existing_entries()
{
  phosphor::PluginRegistry<TestApp, 1> registry;
  const TestApp first{"first"}, second{"second"};
  CHECK(registry.add(&first, phosphor::PluginMenu::Tools, 1, false));
  CHECK(!registry.add(&second, phosphor::PluginMenu::Play, 1, true));
  CHECK(registry.setEnabled("first", true));
  CHECK(registry.find("first") == &first);
  CHECK(registry.find("second") == nullptr);
  CHECK(registry.at(phosphor::PluginMenu::Tools, 1) == nullptr);
  phosphor::PluginRegistry<TestApp, 0> empty;
  CHECK(!empty.add(&first, phosphor::PluginMenu::Tools, 1, true));
}

static void builtins_keep_order_and_reserve_ids_across_menus()
{
  const TestApp level{"level"}, game{"game"}, plugin{"plugin"}, collision{"level"};
  const TestApp *tools[] = {&level};
  const TestApp *play[] = {&game};
  Registry registry(tools, 1, play, 1);
  CHECK(registry.count(phosphor::PluginMenu::Tools) == 1);
  CHECK(registry.find("level") == &level);
  CHECK(registry.find("game") == &game);
  CHECK(!registry.add(&collision, phosphor::PluginMenu::Play, 1, true));
  CHECK(!registry.setEnabled("level", false));
  CHECK(registry.add(&plugin, phosphor::PluginMenu::Tools, 1, true));
  CHECK(registry.count(phosphor::PluginMenu::Tools) == 2);
  CHECK(registry.at(phosphor::PluginMenu::Tools, 0) == &level);
  CHECK(registry.at(phosphor::PluginMenu::Tools, 1) == &plugin);
  CHECK(registry.at(phosphor::PluginMenu::Tools, 2) == nullptr);
  CHECK(registry.at(phosphor::PluginMenu::Play, 0) == &game);
  CHECK(registry.count(static_cast<phosphor::PluginMenu>(99)) == 0);
  CHECK(registry.at(static_cast<phosphor::PluginMenu>(99), 0) == nullptr);
}

static void enumerates_registered_plugins_including_disabled_but_not_builtins()
{
  const TestApp builtin{"builtin"}, disabled{"disabled"}, enabled{"enabled"};
  const TestApp *tools[] = {&builtin};
  Registry registry(tools, 1);
  CHECK(registry.add(&disabled, phosphor::PluginMenu::Play, 1, false));
  CHECK(registry.add(&enabled, phosphor::PluginMenu::Tools, 1, true));
  CHECK(registry.registeredCount() == 2);
  CHECK(registry.registeredAt(0) == &disabled);
  CHECK(registry.registeredAt(1) == &enabled);
  CHECK(registry.registeredAt(2) == nullptr);
}

static void reserves_visible_menu_slots_even_when_disabled()
{
  const TestApp builtin{"builtin"}, first{"first"}, second{"second"}, third{"third"};
  const TestApp *tools[] = {&builtin};
  phosphor::PluginRegistry<TestApp, 4, 2> registry(tools, 1);
  CHECK(registry.add(&first, phosphor::PluginMenu::Tools, 1, false));
  CHECK(!registry.add(&second, phosphor::PluginMenu::Tools, 1, true));
  CHECK(registry.add(&second, phosphor::PluginMenu::Play, 1, true));
  CHECK(registry.add(&third, phosphor::PluginMenu::Play, 1, true));
  CHECK(registry.setEnabled("first", true));
  CHECK(registry.count(phosphor::PluginMenu::Tools) == 2);
  CHECK(registry.count(phosphor::PluginMenu::Play) == 2);
}

#ifdef PHOSPHOR_APPS_INTEGRATION
#include "Apps.h"
#include "state.h"
#include "ToolApps.h"
#include "GameFener.h"
#include "GameBlackjack.h"
#include "GameRunner.h"
#include "Vfd.h"
#include "Theme.h"
#include "Settings.h"
#include "LittleFS.h"


// Hardware/UI doubles; Apps.cpp and all its public declarations are compiled unchanged.
DeviceState state;

namespace theme { Id current() { return VFD; } }
namespace vfd {
uint16_t BG=0, GHOST=1, HALO=2, LIT=3, DIM=4;
Ink LIT_INK;
static Style testStyle;
const Style &style() { return testStyle; }
void clear(uint16_t) {}
void rect(int, int, int, int, uint16_t) {}
void frame(int, int, int, int, uint16_t) {}
int text(const char *, int, int, int, int, const Ink &) { return 0; }
int textWidth(const char *, int) { return 12; }
const Font VFD_FONT = {5, 7, 6, 0, nullptr};
}
static bool radioOn = false;
static int stopped = 0, resumed = 0;
bool Radio_On() { return radioOn; }
void Radio_Stop() { radioOn = false; ++stopped; }
void Radio_Play(int) { radioOn = true; ++resumed; }
int Radio_Station() { return 2; }
static void noopIcon(int, int, uint16_t) {}
static void noopDraw(const DateTime &) {}
static App descriptor(const char *key) {
  App a{};
  a.key = key; a.en = key; a.tr = key;
  a.icon = noopIcon; a.draw = noopDraw;
  return a;
}
const App APP_LEVEL = descriptor("level"), APP_COIN = descriptor("coin"),
          APP_BREATHE = descriptor("breathe"), APP_SCORE = descriptor("score"),
          APP_LAMP = descriptor("lamp"), APP_FENER = descriptor("fener"),
          APP_BLACKJACK = descriptor("blackjack"), APP_RUNNER = descriptor("runner");

static void compiled_plugins_join_existing_lifecycle()
{
  CHECK(Apps_Count(Mode::Tools) == 5);
  CHECK(Apps_Count(Mode::Play) == 3);
  CHECK(Apps_Open("level"));
  CHECK(!std::strcmp(Apps_Key(), "level"));
  Apps_Close();
  static int entered = 0, exited = 0, drawn = 0, ticked = 0, icons = 0;
  static App plugin = descriptor("test-plugin");
  plugin.enter = [] { ++entered; };
  plugin.exit = [] { ++exited; };
  plugin.draw = [](const DateTime &) { ++drawn; };
  plugin.tick = [] { ++ticked; };
  plugin.icon = [](int, int, uint16_t) { ++icons; };
  String err;
  CHECK(settings::apply("plugin=test-plugin|0\n", err));
  CHECK(Apps_RegisterPlugin(&plugin, Mode::Tools, APPS_PLUGIN_API_VERSION, true));
  CHECK(Apps_Count(Mode::Tools) == 5);
  CHECK(!Apps_Open("test-plugin"));
  CHECK(settings::apply("plugin=test-plugin|1\n", err));
  CHECK(Apps_Count(Mode::Tools) == 6);
  Apps_DrawMenu(Mode::Tools);
  CHECK(icons > 0);
  // The final tile centre of the six-tile row must open the registered app.
  Apps_TapMenu(Mode::Tools, 576, 70);
  CHECK(!std::strcmp(Apps_Key(), "test-plugin"));
  CHECK(entered == 1);
  Apps_Draw(DateTime{});
  Apps_Tick();
  CHECK(drawn == 1 && ticked == 1);
  CHECK(Apps_Gesture(Gesture::SwipeLeft, 0, 0));
  CHECK(exited == 1 && !Apps_Active());
  CHECK(state.mode == Mode::Tools);
}

static void apps_reject_unsafe_descriptors_and_invalid_menus()
{
  static App invalid = descriptor("invalid");
  CHECK(!Apps_RegisterPlugin(&invalid, Mode::Clock, APPS_PLUGIN_API_VERSION, true));
  CHECK(!Apps_RegisterPlugin(nullptr, Mode::Play, APPS_PLUGIN_API_VERSION, true));
  invalid.icon = nullptr;
  CHECK(!Apps_RegisterPlugin(&invalid, Mode::Play, APPS_PLUGIN_API_VERSION, true));
  invalid = descriptor("invalid"); invalid.draw = nullptr;
  CHECK(!Apps_RegisterPlugin(&invalid, Mode::Play, APPS_PLUGIN_API_VERSION, true));
  invalid = descriptor("invalid"); invalid.en = nullptr;
  CHECK(!Apps_RegisterPlugin(&invalid, Mode::Play, APPS_PLUGIN_API_VERSION, true));
  invalid = descriptor("invalid"); invalid.tr = nullptr;
  CHECK(!Apps_RegisterPlugin(&invalid, Mode::Play, APPS_PLUGIN_API_VERSION, true));
  invalid = descriptor("invalid");
  CHECK(!Apps_RegisterPlugin(&invalid, Mode::Play, APPS_PLUGIN_API_VERSION + 1, true));
  invalid = descriptor("runner");
  CHECK(!Apps_RegisterPlugin(&invalid, Mode::Tools, APPS_PLUGIN_API_VERSION, true));
  CHECK(!Apps_Open(nullptr));
  CHECK(!Apps_Open("not-registered"));
  CHECK(Apps_Count(Mode::Tools) == 5 && Apps_Count(Mode::Play) == 3);
  CHECK(Apps_Count(Mode::Clock) == 0);
}

static void disabling_active_plugin_closes_it_and_restores_radio()
{
  static int entered = 0, exited = 0, gestures = 0, presses = 0, touches = 0;
  static App plugin = descriptor("audio-plugin");
  plugin.needs_speaker = true; plugin.full_screen = true;
  plugin.enter = [] { ++entered; };
  plugin.exit = [] { ++exited; };
  plugin.gesture = [](Gesture, int, int) { ++gestures; return true; };
  plugin.touch_down = [](int, int) { ++presses; return true; };
  plugin.touch = [](bool, int, int) { ++touches; };
  plugin.frame_ms = []() -> uint32_t { return 25; };
  plugin.swipes_locked = [] { return true; };
  CHECK(Apps_RegisterPlugin(&plugin, Mode::Play, APPS_PLUGIN_API_VERSION, false));
  CHECK(Apps_Count(Mode::Play) == 3);
  CHECK(!Apps_Open("audio-plugin"));
  state.dirty = false;
  CHECK(Apps_SetPluginEnabled("audio-plugin", true));
  CHECK(state.dirty);
  CHECK(Apps_Count(Mode::Play) == 4);
  radioOn = true;
  CHECK(Apps_Open("audio-plugin"));
  CHECK(entered == 1 && stopped == 1 && !radioOn);
  CHECK(Apps_FullScreen() && Apps_FrameMs() == 25);
  CHECK(Apps_Gesture(Gesture::Tap, 10, 20) && gestures == 1);
  CHECK(Apps_TouchDown(10, 20) && presses == 1);
  Apps_Touch(true, 10, 20);
  CHECK(touches == 1);
  CHECK(Apps_Gesture(Gesture::SwipeLeft, 0, 0));
  CHECK(Apps_Active()); // locked game swipes do not close it
  CHECK(!Apps_SetPluginEnabled("runner", false));
  CHECK(!Apps_SetPluginEnabled(nullptr, false));
  CHECK(!Apps_SetPluginEnabled("unknown", false));
  CHECK(Apps_Active());
  CHECK(Apps_SetPluginEnabled("audio-plugin", false));
  CHECK(!Apps_Active() && exited == 1);
  CHECK(radioOn && resumed == 1 && state.mode == Mode::Play);
  CHECK(Apps_Count(Mode::Play) == 3 && !Apps_Open("audio-plugin"));
  CHECK(Apps_SetPluginEnabled("audio-plugin", false));
  CHECK(exited == 1 && resumed == 1);
  CHECK(Apps_SetPluginEnabled("audio-plugin", true));
  CHECK(Apps_Open("audio-plugin"));
  state.mode = Mode::Clock;
  Apps_Tick();
  CHECK(!Apps_Active() && exited == 2 && resumed == 2);
  CHECK(state.mode == Mode::Clock);
  CHECK(Apps_Open("audio-plugin"));
  CHECK(!radioOn);
  CHECK(Apps_Open("level"));
  CHECK(radioOn && exited == 3 && resumed == 3);
  Apps_Close();
  CHECK(resumed == 3); // switching apps must not lose or duplicate paused-radio cleanup
  CHECK(Apps_SetPluginEnabled("audio-plugin", false));
}

static void runtime_registration_marks_menu_dirty_and_stays_within_six_tiles()
{
  static const App extraTools = descriptor("extra-tools");
  static const App playOne = descriptor("play-one"), playTwo = descriptor("play-two"), overflow = descriptor("overflow");
  CHECK(!Apps_RegisterPlugin(&extraTools, Mode::Tools, APPS_PLUGIN_API_VERSION, true));
  state.dirty = false;
  CHECK(Apps_RegisterPlugin(&playOne, Mode::Play, APPS_PLUGIN_API_VERSION, true));
  CHECK(state.dirty);
  CHECK(Apps_RegisterPlugin(&playTwo, Mode::Play, APPS_PLUGIN_API_VERSION, true));
  CHECK(!Apps_RegisterPlugin(&overflow, Mode::Play, APPS_PLUGIN_API_VERSION, true));
  CHECK(!Apps_RegisterPlugin(&playOne, Mode::Tools, APPS_PLUGIN_API_VERSION, false));
  CHECK(Apps_Count(Mode::Tools) == 6 && Apps_Count(Mode::Play) == 5);
  CHECK(Apps_SetPluginEnabled("audio-plugin", true));
  CHECK(Apps_Count(Mode::Play) == 6);
  Apps_DrawMenu(Mode::Play);
  Apps_TapMenu(Mode::Play, 576, 70);
  CHECK(!std::strcmp(Apps_Key(), "play-two"));
  CHECK(Apps_FrameMs() == 50);
  CHECK(!Apps_FullScreen());
  CHECK(!Apps_Gesture(Gesture::Tap, 0, 0));
  CHECK(!Apps_TouchDown(0, 0));
  Apps_Touch(true, 0, 0);
  Apps_Tick();
  Apps_Close();
  CHECK(state.mode == Mode::Play);
  CHECK(Apps_SetPluginEnabled("audio-plugin", false));
  CHECK(Apps_SetPluginEnabled("test-plugin", false));
  CHECK(Apps_Count(Mode::Tools) == 5);
  CHECK(!Apps_Open("test-plugin"));
  const char *builtins[] = {"level", "coin", "breathe", "score", "lamp", "fener", "blackjack", "runner"};
  for (const char *key : builtins) {
    CHECK(Apps_Open(key));
    CHECK(!std::strcmp(Apps_Key(), key));
    Apps_Close();
  }
  CHECK(Apps_FrameMs() == 0 && !Apps_Active());
  CHECK(!Apps_Open("overflow"));
}

static void saved_preferences_restore_registered_plugins_on_reload()
{
  CHECK(!Apps_Open("test-plugin")); // temporarily disabled by prior test
  settings::begin();
  CHECK(Apps_Count(Mode::Tools) == 6);
  CHECK(Apps_Open("test-plugin"));
  String err;
  hostFailWrites() = true;
  CHECK(!settings::apply("plugin=test-plugin|0\n", err));
  hostFailWrites() = false;
  CHECK(Apps_Active() && !std::strcmp(Apps_Key(), "test-plugin"));
  CHECK(settings::apply("plugin=test-plugin|0\n", err));
  CHECK(!Apps_Active() && state.mode == Mode::Tools);
  CHECK(Apps_Count(Mode::Tools) == 5);
  CHECK(Apps_SetPluginEnabled("test-plugin", true));
  settings::begin();
  CHECK(Apps_Count(Mode::Tools) == 5 && !Apps_Open("test-plugin"));
}

static void uninstalled_plugin_preferences_persist_across_settings_reload()
{
  settings::begin();
  CHECK(settings::text().find("plugin_available=") == String::npos);
  String err;
  CHECK(settings::apply("plugin=not-installed|0\nplugin=future-enabled|1\n", err));
  CHECK(settings::text().find("plugin=not-installed|0\n") != String::npos);
  File saved = LittleFS.open("/settings.txt", "r");
  CHECK(bool(saved));
  CHECK(saved.readString().find("plugin=not-installed|0\n") != String::npos);
  saved.close();
  settings::begin(); // model reboot by reloading the real saved file
  CHECK(settings::text().find("plugin=not-installed|0\n") != String::npos);
  CHECK(settings::apply("city=Test City\n", err));
  CHECK(settings::text().find("plugin=future-enabled|1\n") != String::npos);
}
static void settings_advertise_only_registered_plugins_including_disabled()
{
  String text = settings::text();
  CHECK(text.find("plugin_available=test-plugin|test-plugin|test-plugin|0\n") != String::npos);
  CHECK(text.find("plugin_available=audio-plugin|audio-plugin|audio-plugin|0\n") != String::npos);
  CHECK(text.find("plugin_available=not-installed|") == String::npos);
  CHECK(text.find("plugin_available=runner|") == String::npos);
  CHECK(text.find("plugin_available=overflow|") == String::npos);
  String err;
  CHECK(settings::apply("plugin_available=spoof|Spoof|Spoof|1\n", err));
  CHECK(settings::text().find("plugin_available=spoof|") == String::npos);
  File saved = LittleFS.open("/settings.txt", "r");
  CHECK(saved.readString().find("plugin_available=") == String::npos);
  saved.close();
}

static void failed_settings_save_keeps_memory_and_file_unchanged()
{
  const String before = settings::text();
  const uint32_t version = settings::version();
  String err;
  hostFailWrites() = true;
  CHECK(!settings::apply("plugin=not-installed|1\n", err));
  hostFailWrites() = false;
  CHECK(settings::text() == before && settings::version() == version);
  settings::begin();
  CHECK(settings::text() == before);
}

static void failed_settings_rename_preserves_previous_saved_preferences()
{
  const String before = settings::text();
  String err;
  hostFailRename() = true;
  CHECK(!settings::apply("plugin=not-installed|1\n", err));
  hostFailRename() = false;
  CHECK(settings::text() == before);
  settings::begin();
  CHECK(settings::text() == before);
}

static void plugin_preferences_reject_malformed_ids_without_changing_settings()
{
  const String before = settings::text();
  const uint32_t version = settings::version();
  const char *invalid[] = {"plugin=Upper|0\n", "plugin=../path|1\n", "plugin=|0\n",
    "plugin=two words|1\n", "plugin=abcdefghijklmnopqrstuvwxyz1234567|1\n",
    "plugin=valid|2\n", "plugin=valid|true\n", "plugin=valid|0|1\n"};
  for (const char *body : invalid) {
    String err;
    CHECK(!settings::apply(body, err));
    CHECK(err.length() > 0);
    CHECK(settings::text() == before && settings::version() == version);
  }
}

static void plugin_preference_capacity_is_bounded_and_updates_do_not_consume_slots()
{
  String text = settings::text(), body;
  size_t n = 0, p = 0;
  while ((p = text.find("\nplugin=", p)) != String::npos) { ++n; ++p; }
  for (size_t i = n; i < settings::MAX_PLUGIN_PREFERENCES; ++i)
    body += "plugin=pref-" + String(i) + "|0\n";
  String err;
  CHECK(settings::apply(body, err));
  const String before = settings::text();
  CHECK(!settings::apply("plugin=one-too-many|1\n", err));
  CHECK(settings::text() == before);
  CHECK(settings::apply("plugin=future-enabled|0\n", err));
  CHECK(!settings::pluginEnabled("future-enabled", true));
  CHECK(settings::pluginEnabled("absent", true));
  CHECK(!settings::pluginEnabled("absent", false));
  CHECK(settings::pluginEnabled(nullptr, true));
  settings::begin();
  CHECK(!settings::pluginEnabled("future-enabled", true));
}

static void screen_orientation_setting_roundtrips_and_rejects_invalid_values()
{
  settings::begin();
  String err;
  CHECK(settings::apply("rotate180=0\n", err));
  CHECK(settings::text().find("rotate180=0\n") != String::npos);
  CHECK(settings::apply("rotate180=1\n", err));
  CHECK(settings::text().find("rotate180=1\n") != String::npos);
  settings::begin();
  CHECK(settings::text().find("rotate180=1\n") != String::npos);
  const String before = settings::text();
  const uint32_t version = settings::version();
  for (const char *invalid : {"rotate180=2\n", "rotate180=true\n", "rotate180=-1\n"}) {
    CHECK(!settings::apply(invalid, err));
    CHECK(err.length() > 0);
    CHECK(settings::text() == before && settings::version() == version);
  }
}
#endif

int main()
{
  enumerates_registered_plugins_including_disabled_but_not_builtins();
  reserves_visible_menu_slots_even_when_disabled();
  builtins_keep_order_and_reserve_ids_across_menus();
  rejects_capacity_overflow_without_losing_existing_entries();
  disabled_ids_stay_reserved_and_can_be_enabled();
  rejects_invalid_registration_without_changing_menu();
  registers_and_finds_enabled_app();
#ifdef PHOSPHOR_APPS_INTEGRATION
  uninstalled_plugin_preferences_persist_across_settings_reload();
  plugin_preferences_reject_malformed_ids_without_changing_settings();
  failed_settings_save_keeps_memory_and_file_unchanged();
  failed_settings_rename_preserves_previous_saved_preferences();
  apps_reject_unsafe_descriptors_and_invalid_menus();
  compiled_plugins_join_existing_lifecycle();
  disabling_active_plugin_closes_it_and_restores_radio();
  runtime_registration_marks_menu_dirty_and_stays_within_six_tiles();
  saved_preferences_restore_registered_plugins_on_reload();
  settings_advertise_only_registered_plugins_including_disabled();
  plugin_preference_capacity_is_bounded_and_updates_do_not_consume_slots();
  screen_orientation_setting_roundtrips_and_rejects_invalid_values();
  std::puts("Apps plugin integration tests passed");
#endif
  std::puts("plugin registry tests passed");
}
