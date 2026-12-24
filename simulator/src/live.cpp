// SPDX-License-Identifier: GPL-3.0-or-later
// ClimaInk Live Display Simulator, Standalone mode: SDL3 window.
//
// This file only reads the framebuffer. The controls are drawn around it, never in it.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <sstream>
#include <string>
#include <vector>
#include "ui_text.h"
#include "viewer.h"

namespace
{
constexpr int EPD_W = Uc8179::WIDTH, EPD_H = Uc8179::HEIGHT;
// Sizes of the controls, before the scale for high-density monitors.
constexpr int TOP = 40, BOTTOM = 80, ARROW = 56, SIDE = 208;
constexpr int FIT = 0;

constexpr SDL_Color BACKGROUND{46, 50, 56, 255}, STAGE{28, 30, 34, 255};
constexpr SDL_Color BUTTON{70, 76, 84, 255}, HOVER{96, 104, 114, 255};
constexpr SDL_Color ACTIVE{38, 110, 160, 255}, DISABLED{54, 58, 64, 255};
constexpr SDL_Color TEXT{236, 238, 240, 255}, DIM{160, 166, 174, 255};

struct Button
{
  SDL_FRect area;
  std::string label;
  bool enabled, active;
  std::function<void()> action;
};

class App
{
public:
  App(Viewer &viewer, SDL_Window *window, SDL_Renderer *renderer)
      : viewer(viewer), window(window), renderer(renderer)
  {
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888,
                                SDL_TEXTUREACCESS_STREAMING, EPD_W, EPD_H);
    if (texture) SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
  }
  ~App() { SDL_DestroyTexture(texture); }

  bool ready() const { return texture; }
  bool running = true;

  void setZoom(int value)
  {
    zoom = value;
    panX = panY = 0;
    if (zoom != FIT) resizeWindow();
    render();
    if (zoom != FIT && (EPD_W * zoom > stage.w || EPD_H * zoom > stage.h))
      viewer.setMessage(std::to_string(zoom) +
                        "x is larger than the window: drag the image to move it");
    else
      viewer.setMessage(zoom == FIT ? "Zoom: fit to window"
                                    : "Zoom: " + std::to_string(zoom) + "x");
  }

  void handle(SDL_Event event)
  {
    SDL_ConvertEventToRenderCoordinates(renderer, &event);
    switch (event.type)
    {
    case SDL_EVENT_QUIT: running = false; break;
    case SDL_EVENT_KEY_DOWN: key(event.key); break;
    case SDL_EVENT_MOUSE_MOTION:
      mouse = {event.motion.x, event.motion.y};
      if (dragging)
      {
        panX += event.motion.x - dragFrom.x;
        panY += event.motion.y - dragFrom.y;
        dragFrom = mouse;
      }
      break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: mouse = {-1, -1}; break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
      if (event.button.button == SDL_BUTTON_LEFT) click({event.button.x, event.button.y});
      break;
    case SDL_EVENT_MOUSE_BUTTON_UP: dragging = false; break;
    default: break;
    }
  }

  void render()
  {
    layOut();
    fill({0, 0, float(width), float(height)}, BACKGROUND);
    fill(stage, STAGE);
    drawFramebuffer();
    for (const Button &button : buttons)
    {
      const bool hover = SDL_PointInRectFloat(&mouse, &button.area);
      fill(button.area, !button.enabled ? DISABLED
                        : button.active ? ACTIVE
                        : hover         ? HOVER
                                        : BUTTON);
      if (button.label == "<" || button.label == ">")
      {
        arrow(button);
        continue;
      }
      const int w = uiTextWidth(button.label, false) * scale;
      label(button.area.x + (button.area.w - w) / 2,
            button.area.y + button.area.h / 2 + 6 * scale, button.label,
            button.enabled ? TEXT : DIM);
    }
    drawInformation();
    SDL_RenderPresent(renderer);
  }

  // Used by the tests: a real mouse event on the control with this label.
  bool clickOn(const std::string &name)
  {
    render();
    for (const Button &button : buttons)
    {
      if (button.label != name) continue;
      SDL_FPoint p{button.area.x + button.area.w / 2, button.area.y + button.area.h / 2};
      SDL_Event event{};
      event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
      event.button.windowID = SDL_GetWindowID(window);
      event.button.button = SDL_BUTTON_LEFT;
      SDL_RenderCoordinatesToWindow(renderer, p.x, p.y, &event.button.x, &event.button.y);
      handle(event);
      event.type = SDL_EVENT_MOUSE_BUTTON_UP;
      handle(event);
      return true;
    }
    return false;
  }

  bool saveWindow(const char *path)
  {
    render();
    SDL_Surface *surface = SDL_RenderReadPixels(renderer, nullptr);
    const bool saved = surface && SDL_SavePNG(surface, path);
    SDL_DestroySurface(surface);
    return saved;
  }

  std::string zoomName() const { return zoom == FIT ? "fit" : std::to_string(zoom) + "x"; }

private:
  void resizeWindow()
  {
    if (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_MAXIMIZED)) return;
    updateScale();
    const float density = SDL_GetWindowPixelDensity(window);
    int w = std::ceil((EPD_W * zoom + (2 * ARROW + SIDE) * scale) / density);
    int h = std::ceil((EPD_H * zoom + (TOP + BOTTOM) * scale) / density);
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &usable))
    {
      w = std::min(w, usable.w);
      h = std::min(h, usable.h);
    }
    SDL_SetWindowSize(window, w, h);
    SDL_SyncWindow(window);
  }

  void updateScale()
  {
    scale = std::max(1, int(std::lround(SDL_GetWindowDisplayScale(window))));
  }

  void toggleFullscreen()
  {
    const bool on = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
    if (!SDL_SetWindowFullscreen(window, !on))
      viewer.setMessage(std::string("Full screen: ") + SDL_GetError());
    else
      SDL_SyncWindow(window);
  }

  void key(const SDL_KeyboardEvent &event)
  {
    if (event.mod & SDL_KMOD_CTRL)
    {
      if (event.key == SDLK_Q) running = false;
      return;
    }
    if (event.mod & (SDL_KMOD_ALT | SDL_KMOD_GUI)) return;
    switch (event.key)
    {
    case SDLK_LEFT: viewer.step(-1); return;
    case SDLK_RIGHT: viewer.step(1); return;
    case SDLK_UP: viewer.stepScenario(-1); return;
    case SDLK_DOWN: viewer.stepScenario(1); return;
    default: break;
    }
    if (event.repeat) return; // the other actions run once for each key press
    // Numbers: main keyboard by position, so they work without Shift on every layout.
    if (event.scancode >= SDL_SCANCODE_1 && event.scancode <= SDL_SCANCODE_4)
      return viewer.goTo(event.scancode - SDL_SCANCODE_1);
    if (event.scancode >= SDL_SCANCODE_KP_1 && event.scancode <= SDL_SCANCODE_KP_4)
      return viewer.goTo(event.scancode - SDL_SCANCODE_KP_1);
    switch (event.key)
    {
    case SDLK_L: viewer.selectLayout(viewer.layout() == Layout::Classic
                                              ? Layout::ClimaInk
                                              : Layout::Classic); break;
    case SDLK_D: viewer.toggleLabels(); break;
    case SDLK_R: viewer.refresh(false); break;
    case SDLK_P: viewer.refresh(true); break;
    case SDLK_S: viewer.exportPng(); break;
    case SDLK_PLUS:
    case SDLK_EQUALS:
    case SDLK_KP_PLUS: setZoom(std::min(3, zoom + 1)); break;
    case SDLK_MINUS:
    case SDLK_KP_MINUS: setZoom(std::max(1, zoom - 1)); break;
    case SDLK_0:
    case SDLK_KP_0: setZoom(FIT); break;
    case SDLK_F:
    case SDLK_F11: toggleFullscreen(); break;
    case SDLK_ESCAPE:
      if (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) toggleFullscreen();
      break;
    default: break;
    }
  }

  void click(SDL_FPoint p)
  {
    mouse = p;
    layOut();
    for (const Button &button : buttons)
    {
      if (!SDL_PointInRectFloat(&p, &button.area)) continue;
      const auto action = button.action; // the list is rebuilt by the action
      action();
      return;
    }
    if (SDL_PointInRectFloat(&p, &stage))
    {
      dragging = true;
      dragFrom = p;
    }
  }

  void add(float x, float y, float w, float h, const std::string &name, bool active,
           std::function<void()> action, bool enabled = true)
  {
    buttons.push_back({{x, y, w, h}, name, enabled, active, std::move(action)});
  }

  void layOut()
  {
    updateScale();
    SDL_GetCurrentRenderOutputSize(renderer, &width, &height);
    const float s = scale;
    const float right = width - SIDE * s;
    stage = {ARROW * s, TOP * s, std::max(1.f, right - 2 * ARROW * s),
             std::max(1.f, height - (TOP + BOTTOM) * s)};
    buttons.clear();

    // Navigation. With one screen the arrows are gray, a click explains why.
    const bool many = int(viewer.screens().size()) > 1;
    add(6 * s, stage.y, (ARROW - 12) * s, stage.h, "<", false,
        [this] { viewer.step(-1); }, many);
    add(stage.x + stage.w + 6 * s, stage.y, (ARROW - 12) * s, stage.h, ">", false,
        [this] { viewer.step(1); }, many);

    float x = 6 * s;
    for (const Layout layout : {Layout::Classic, Layout::ClimaInk})
    {
      add(x, 6 * s, 86 * s, 28 * s, layoutName(layout), layout == viewer.layout(),
          [this, layout] { viewer.selectLayout(layout); });
      x += 90 * s;
    }

    // Indicators of the current screen, also for direct access.
    float y = height - (BOTTOM - 6) * s;
    std::vector<float> widths;
    float total = 0;
    for (int i = 0; i < int(viewer.screens().size()); ++i)
    {
      widths.push_back((uiTextWidth(screenLabel(i), false) + 20) * s);
      total += widths.back() + 6 * s;
    }
    x = std::max(6 * s, (right - total) / 2);
    for (int i = 0; i < int(viewer.screens().size()); ++i)
    {
      add(x, y, widths[i], 28 * s, screenLabel(i), i == viewer.screen(),
          [this, i] { viewer.goTo(i); });
      x += widths[i] + 6 * s;
    }

    y += 36 * s;
    x = 6 * s;
    const auto tool = [&](float w, const std::string &name, bool active,
                          std::function<void()> action) {
      add(x, y, w * s, 28 * s, name, active, std::move(action));
      x += (w + 6) * s;
    };
    tool(120, "Full refresh", false, [this] { viewer.refresh(false); });
    tool(130, "Partial refresh", false, [this] { viewer.refresh(true); });
    tool(96, "Save PNG", false, [this] { viewer.exportPng(); });
    x += 18 * s;
    for (int i = 1; i <= 3; ++i)
      tool(40, std::to_string(i) + "x", zoom == i, [this, i] { setZoom(i); });
    tool(48, "Fit", zoom == FIT, [this] { setZoom(FIT); });
    x += 18 * s;
    tool(104, "Full screen", SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN,
         [this] { toggleFullscreen(); });
    const bool climaInk = viewer.layout() == Layout::ClimaInk;
    add(x, y, 76 * s, 28 * s, "Labels", climaInk && viewer.labels(),
        [this] { viewer.toggleLabels(); }, climaInk);

    y = (TOP + 26) * s;
    const int count = std::max(1, int(viewer.scenarios().size()));
    // Rows become lower when there are many, to leave room for the counters.
    const float row = std::clamp((height - y - 110 * s) / count, 17 * s, 25 * s);
    for (int i = 0; i < int(viewer.scenarios().size()); ++i)
    {
      add(right + 4 * s, y, (SIDE - 10) * s, row - s, viewer.scenarios()[i],
          i == viewer.scenario(), [this, i] { viewer.selectScenario(i); }, viewer.available(i));
      y += row;
    }
    counters = {right + 8 * s, y + 24 * s};
  }

  std::string screenLabel(int i) const
  {
    return std::to_string(i + 1) + "  " + viewer.screens()[i].name;
  }

  void drawFramebuffer()
  {
    const Uc8179::Image &image = viewer.image();
    void *pixels;
    int pitch;
    if (SDL_LockTexture(texture, nullptr, &pixels, &pitch))
    {
      for (int y = 0; y < EPD_H; ++y)
      {
        auto *row = reinterpret_cast<Uint32 *>(static_cast<Uint8 *>(pixels) + y * pitch);
        for (int x = 0; x < EPD_W; ++x)
        {
          const bool white = image[y * Uc8179::STRIDE + x / 8] & (0x80 >> (x % 8));
          row[x] = white ? 0xFFFFFF : 0;
        }
      }
      SDL_UnlockTexture(texture);
    }
    const float factor =
        zoom == FIT ? std::min(stage.w / EPD_W, stage.h / EPD_H) : float(zoom);
    const float w = std::round(EPD_W * factor), h = std::round(EPD_H * factor);
    const float limitX = std::max(0.f, (w - stage.w) / 2);
    const float limitY = std::max(0.f, (h - stage.h) / 2);
    panX = std::clamp(panX, -limitX, limitX);
    panY = std::clamp(panY, -limitY, limitY);
    const SDL_FRect target{std::round(stage.x + (stage.w - w) / 2 + panX),
                           std::round(stage.y + (stage.h - h) / 2 + panY), w, h};
    const SDL_Rect clip{int(stage.x), int(stage.y), int(stage.w), int(stage.h)};
    SDL_SetRenderClipRect(renderer, &clip);
    SDL_RenderTexture(renderer, texture, nullptr, &target);
    SDL_SetRenderClipRect(renderer, nullptr);
  }

  void drawInformation()
  {
    const float s = scale, right = width - SIDE * s;
    const SDL_Rect clip{0, 0, int(right), int(TOP * s)};
    SDL_SetRenderClipRect(renderer, &clip);
    label(196 * s, 26 * s, viewer.message(), TEXT);
    SDL_SetRenderClipRect(renderer, nullptr);
    label(right + 8 * s, 26 * s, "STANDALONE", DIM);
    label(right + 8 * s, (TOP + 16) * s, "Scenario", DIM, true);

    float y = counters.y;
    const auto line = [&](const std::string &text, SDL_Color color) {
      label(counters.x, y, text, color, true);
      y += 19 * s;
    };
    line("Virtual refreshes", DIM);
    line("Full (fast): " + std::to_string(viewer.count(Uc8179::Refresh::Fast)), TEXT);
    if (viewer.count(Uc8179::Refresh::Complete))
      line("Full (complete): " + std::to_string(viewer.count(Uc8179::Refresh::Complete)), TEXT);
    line("Partial: " + std::to_string(viewer.count(Uc8179::Refresh::Partial)) + ", in a row: " +
             std::to_string(viewer.partialInARow()), TEXT);
    line(viewer.panelUpToDate() ? "Panel: up to date" : "Panel: not refreshed", TEXT);
  }

  void arrow(const Button &button)
  {
    const float s = scale, x = button.area.x + button.area.w / 2;
    const float y = button.area.y + button.area.h / 2;
    for (int i = 0; i < 16; ++i) // columns, from the point to the base
    {
      const float column = button.label == "<" ? x + (i - 8) * s : x + (7 - i) * s;
      fill({std::round(column), std::round(y - (i + 1) * s), s, 2 * (i + 1) * s},
           button.enabled ? TEXT : DIM);
    }
  }

  void fill(const SDL_FRect &area, SDL_Color c)
  {
    SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(renderer, &area);
  }

  void label(float x, float y, const std::string &text, SDL_Color c, bool small = false)
  {
    std::vector<SDL_FRect> dots;
    const float s = scale;
    x = std::round(x);
    y = std::round(y);
    uiText(text, small, [&](int px, int py) { dots.push_back({x + px * s, y + py * s, s, s}); });
    SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
    if (!dots.empty()) SDL_RenderFillRects(renderer, dots.data(), int(dots.size()));
  }

  Viewer &viewer;
  SDL_Window *window;
  SDL_Renderer *renderer;
  SDL_Texture *texture = nullptr;
  std::vector<Button> buttons;
  SDL_FRect stage{};
  SDL_FPoint counters{}, mouse{-1, -1}, dragFrom{};
  int width = 0, height = 0, scale = 1, zoom = 1;
  float panX = 0, panY = 0;
  bool dragging = false;
};

// Actions of --run: key names as in SDL ("Right", "3", "F11") or click:<label>.
bool runActions(App &app, Viewer &viewer, const std::string &actions)
{
  std::istringstream input(actions);
  std::string action;
  while (std::getline(input, action, ','))
  {
    if (action.rfind("click:", 0) == 0)
    {
      if (!app.clickOn(action.substr(6)))
      {
        SDL_Log("No control named %s", action.c_str() + 6);
        return false;
      }
    }
    else
    {
      SDL_Event event{};
      event.type = SDL_EVENT_KEY_DOWN;
      event.key.key = SDL_GetKeyFromName(action.c_str());
      event.key.scancode = SDL_GetScancodeFromName(action.c_str());
      if (event.key.key == SDLK_UNKNOWN)
      {
        SDL_Log("Unknown key %s", action.c_str());
        return false;
      }
      app.handle(event);
    }
    app.render();
    SDL_Log("%s -> %s %d/%d %s, zoom %s, fast %d, partial %d, %s", action.c_str(),
            layoutName(viewer.layout()), viewer.screen() + 1,
            int(viewer.screens().size()), viewer.scenarios()[viewer.scenario()].c_str(),
            app.zoomName().c_str(), viewer.count(Uc8179::Refresh::Fast), viewer.count(Uc8179::Refresh::Partial),
            viewer.message().c_str());
  }
  return true;
}
}

int main(int argc, char **argv)
{
  std::string scenario = "normal", layout = "ClimaInk", actions, shot;
  bool batch = false;
  for (int i = 1; i < argc; ++i)
  {
    const std::string option = argv[i];
    const bool value = i + 1 < argc;
    if (option == "--scenario" && value) scenario = argv[++i];
    else if (option == "--layout" && value) layout = argv[++i];
    else if (option == "--run" && value) { actions = argv[++i]; batch = true; }
    else if (option == "--shot" && value) { shot = argv[++i]; batch = true; }
    else
    {
      SDL_Log("Usage: climaink-live [--scenario NAME] [--layout Classic|ClimaInk]\n"
              "Tests: [--run ACTION,ACTION...] [--shot WINDOW.png], then it exits");
      return 2;
    }
  }

  SDL_SetAppMetadata("ClimaInk Live Display Simulator", nullptr, "climaink-live");
  if (!SDL_Init(SDL_INIT_VIDEO))
  {
    SDL_Log("SDL: %s", SDL_GetError());
    return 1;
  }
  // The program is in simulator/build/.
  Viewer viewer(std::string(SDL_GetBasePath()) + "..");
  const bool climaInk = layout == layoutName(Layout::ClimaInk);
  if (climaInk) viewer.selectLayout(Layout::ClimaInk);
  if ((!climaInk && layout != layoutName(Layout::Classic)) ||
      !viewer.selectScenario(scenario))
  {
    SDL_Log("Layout or scenario not found: %s, %s", layout.c_str(), scenario.c_str());
    SDL_Quit();
    return 2;
  }


  SDL_Window *window = nullptr;
  SDL_Renderer *renderer = nullptr;
  int result = 0;
  if (!SDL_CreateWindowAndRenderer("ClimaInk Live Display Simulator",
                                   EPD_W + 2 * ARROW + SIDE, EPD_H + TOP + BOTTOM,
                                   SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY,
                                   &window, &renderer))
  {
    SDL_Log("SDL: %s", SDL_GetError());
    SDL_Quit();
    return 1;
  }
  {
    App app(viewer, window, renderer);
    const std::string description = viewer.message();
    app.setZoom(1);
    viewer.setMessage(description);
    if (!app.ready()) result = 1;
    else if (batch)
    {
      if (!runActions(app, viewer, actions)) result = 1;
      if (!shot.empty() && !app.saveWindow(shot.c_str())) result = 1;
    }
    else
    {
      app.render();
      SDL_Event event;
      while (app.running && SDL_WaitEvent(&event))
      {
        do app.handle(event);
        while (app.running && SDL_PollEvent(&event));
        app.render();
      }
    }
  }
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return result;
}
