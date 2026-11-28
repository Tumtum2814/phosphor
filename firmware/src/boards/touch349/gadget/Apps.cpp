#ifdef BOARD_TOUCH349

#include "Apps.h"
#include "PluginRegistry.h"
#include "../../../core/state.h"
#include "Radio.h"
#include "GameBlackjack.h"
#include "GameRunner.h"
#include "Settings.h"
#include "Theme.h"
#include "GameFener.h"
#include "ToolApps.h"
#include "Vfd.h"

using namespace vfd;

static const App *const TOOLS[] = { &APP_LEVEL, &APP_COIN, &APP_BREATHE, &APP_SCORE, &APP_LAMP };
// The Play page joins the ring once this lists a game.
static const App *const PLAY[] = {
  &APP_FENER,
  &APP_BLACKJACK,
  &APP_RUNNER,
};
static constexpr int TOOLS_COUNT = sizeof(TOOLS) / sizeof(TOOLS[0]);
static constexpr int PLAY_COUNT = sizeof(PLAY) / sizeof(PLAY[0]);
static constexpr int MAX_TILES = 6;

static_assert(TOOLS_COUNT <= MAX_TILES && PLAY_COUNT <= MAX_TILES, "Built-in menus must fit");
using Registry = phosphor::PluginRegistry<App, 2 * MAX_TILES - TOOLS_COUNT - PLAY_COUNT, MAX_TILES>;
static Registry &plugins()
{
  // Function-local construction also permits registration from compiled-in initializers.
  static Registry registry(TOOLS, TOOLS_COUNT, PLAY, PLAY_COUNT);
  return registry;
}

static phosphor::PluginMenu pluginMenu(Mode m)
{
  return m == Mode::Play ? phosphor::PluginMenu::Play : phosphor::PluginMenu::Tools;
}

bool Apps_RegisterPlugin(const App *app, Mode menu, uint16_t api_version, bool enabled)
{
  if ((menu != Mode::Tools && menu != Mode::Play) || !app || !app->icon || !app->draw || !app->en || !app->tr)
    return false;
  if (!plugins().add(app, pluginMenu(menu), api_version, settings::pluginEnabled(app->key, enabled))) return false;
  state.dirty = true;
  return true;
}

static const App *menuAt(Mode menu, int index)
{
  return plugins().at(pluginMenu(menu), index);
}

int Apps_Count(Mode menu)
{
  if (menu != Mode::Tools && menu != Mode::Play) return 0;
  return plugins().count(pluginMenu(menu));
}

// ---------------------------------------------------------------------------------------------------------------------
// Menu
// ---------------------------------------------------------------------------------------------------------------------

static constexpr int TILE_Y = 14, TILE_H = 144, TILE_GAP = 8, EDGE = 18, TILE_MAX_W = 116;

static void tileSpan(int i, int n, int &x, int &w)
{
  w = min(TILE_MAX_W, (W - 2 * EDGE - TILE_GAP * (n - 1)) / n);
  x = (W - (n * w + (n - 1) * TILE_GAP)) / 2 + i * (w + TILE_GAP);
}

void Apps_Disc(int cx, int cy, int r, uint16_t color)
{
  for (int dy = -r; dy <= r; dy++) {
    int dx = (int)sqrtf((float)(r * r - dy * dy) + 0.5f);
    rect(cx - dx, cy + dy, 2 * dx + 1, 1, color);
  }
}

void Apps_DrawMenu(Mode menu)
{
  int n = Apps_Count(menu);
  clear();
  bool c64 = theme::current() == theme::C64;
  uint16_t fill = c64 ? HALO : GHOST;
  for (int i = 0; i < n; i++) {
    const App &a = *menuAt(menu, i);
    int x, w;
    tileSpan(i, n, x, w);
    rect(x, TILE_Y, w, TILE_H, fill);
    frame(x, TILE_Y, w, TILE_H, DIM);
    int ix = x + (w - 48) / 2, iy = TILE_Y + 26;
    if (style().glow) {
      a.icon(ix - 1, iy, HALO);
      a.icon(ix + 1, iy, HALO);
      a.icon(ix, iy - 1, HALO);
      a.icon(ix, iy + 1, HALO);
    }
    a.icon(ix, iy, LIT);
    const char *name = L(a.en, a.tr);
    int p = 2;
    int tw = textWidth(name, p);
    text(name, x + (w - tw) / 2, TILE_Y + TILE_H - 36, p, LIT_INK);
  }
}

void Apps_TapMenu(Mode menu, int x, int y)
{
  int n = Apps_Count(menu);
  if (n <= 0) return;
  int x0, w;
  tileSpan(0, n, x0, w);
  int i = constrain((x - x0 + TILE_GAP / 2) / (w + TILE_GAP), 0, n - 1);
  if (x < x0 - EDGE) return;
  Apps_Open(menuAt(menu, i)->key);
}

// ---------------------------------------------------------------------------------------------------------------------
// Running an app
// ---------------------------------------------------------------------------------------------------------------------

static const App *cur = nullptr;
static Mode from_menu = Mode::Tools;
static bool radio_paused = false;

bool Apps_Active() { return cur != nullptr; }
bool Apps_FullScreen() { return cur && cur->full_screen; }
const char *Apps_Key() { return cur ? cur->key : ""; }

static const App *find(const char *key, Mode &menu)
{
  if (!key) return nullptr;
  for (int m = 0; m < 2; m++) {
    Mode mm = m ? Mode::Play : Mode::Tools;
    int n = Apps_Count(mm);
    for (int i = 0; i < n; i++) {
      const App *app = menuAt(mm, i);
      if (!strcmp(app->key, key)) {
        menu = mm;
        return app;
      }
    }
  }
  return nullptr;
}

static void finish();

bool Apps_Open(const char *key)
{
  Mode menu;
  const App *a = find(key, menu);
  if (!a) return false;
  if (cur) finish();  // /cmd switches apps: preserve exit and paused-radio cleanup
  from_menu = menu;
  cur = a;
  radio_paused = false;
  if (a->needs_speaker && Radio_On()) {
    radio_paused = true;
    Radio_Stop();
  }
  if (a->enter) a->enter();
  state.mode = Mode::App;
  state.mode_until_ms = 0;
  state.dirty = true;
  return true;
}

// Ends the app (exit callback, radio back); the caller decides which page is shown next.
static void finish()
{
  if (!cur) return;
  if (cur->exit) cur->exit();
  cur = nullptr;
  if (radio_paused) {
    radio_paused = false;
    Radio_Play(Radio_Station());
  }
}

void Apps_Close()
{
  finish();
  if (state.mode == Mode::App) state.mode = from_menu;
  state.dirty = true;
}

bool Apps_SetPluginEnabled(const char *key, bool enabled)
{
  if (!plugins().setEnabled(key, enabled)) return false;
  if (!enabled && cur && !strcmp(cur->key, key)) Apps_Close();
  state.dirty = true;
  return true;
}

void Apps_ApplyPluginPreferences()
{
  for (size_t i = 0; i < plugins().registeredCount(); ++i) {
    const App *app = plugins().registeredAt(i);
    Apps_SetPluginEnabled(app->key, settings::pluginEnabled(app->key, plugins().find(app->key) != nullptr));
  }
}

static String pluginLabel(const char *label)
{
  String s(label);
  s.replace("|", " "); s.replace("\r", " "); s.replace("\n", " ");
  return s;
}

String Apps_PluginSettings()
{
  String out;
  for (size_t i = 0; i < plugins().registeredCount(); ++i) {
    const App *app = plugins().registeredAt(i);
    out += "plugin_available=" + String(app->key) + "|" + pluginLabel(app->en) + "|" + pluginLabel(app->tr) +
           "|" + (plugins().find(app->key) ? "1" : "0") + "\n";
  }
  return out;
}

void Apps_Draw(const DateTime &now)
{
  if (!cur) {  // /page app without an app: show the menu
    state.mode = Mode::Tools;
    Apps_DrawMenu(Mode::Tools);
    return;
  }
  cur->draw(now);
}

bool Apps_Gesture(Gesture g, int x, int y)
{
  if (!cur) return false;
  if (g == Gesture::SwipeLeft || g == Gesture::SwipeRight) {
    if (cur->swipes_locked && cur->swipes_locked()) return true;  // a game in play: a sideways slide is no exit
    Apps_Close();
    return true;
  }
  return cur->gesture && cur->gesture(g, x, y);
}

bool Apps_TouchDown(int x, int y) { return cur && cur->touch_down && cur->touch_down(x, y); }

void Apps_Tick()
{
  if (!cur) return;
  if (state.mode != Mode::App) {  // the page was changed from outside (alarm, /page): the app is over
    finish();
    return;
  }
  if (cur->tick) cur->tick();
}

void Apps_Touch(bool down, int x, int y)
{
  if (cur && cur->touch && state.mode == Mode::App) cur->touch(down, x, y);
}

uint32_t Apps_FrameMs()
{
  if (!cur) return 0;
  return cur->frame_ms ? cur->frame_ms() : 50;
}

#endif
