// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer.h"
#include <filesystem>
#include <fstream>
#include "config.h"
#include "renderer.h"

namespace fs = std::filesystem;

// Strictest vendor recommendation, see docs/research/EPAPER.md.
static constexpr int MAX_PARTIAL_IN_A_ROW = 5;

Viewer::Viewer(const std::string &directory) : directory(directory)
{
  setenv("TZ", TIMEZONE, 1);
  tzset();
  framebuffer.fill(0xFF);
  Serial.enabled = false; // the driver prints simulated times at every drawing
  std::error_code error;
  for (const auto &entry : fs::directory_iterator(directory + "/scenarios", error))
  {
    if (entry.path().extension() == ".json") names.push_back(entry.path().stem().string());
  }
  std::sort(names.begin(), names.end());
  // Real data downloaded by the board, if there are any. Next to each other: Up and Down
  // compare the two providers on the same screen.
  for (const char *name : {"board/open-meteo", "board/openweathermap"})
    if (fs::exists(directory + "/scenarios/" + name + ".json")) names.push_back(name);
  for (const std::string &name : names)
  {
    JsonDocument data;
    std::ifstream input(directory + "/scenarios/" + name + ".json");
    deserializeJson(data, input);
    climaInkOnly.push_back(!data["layouts"].isNull());
  }
}

bool Viewer::selectScenario(int index)
{
  if (index < 0 || index >= int(names.size())) return false;
  if (!available(index))
  {
    text = names[index] + " is only for the ClimaInk layout";
    return false;
  }
  Scenario next;
  if (!loadScenario(directory + "/scenarios/" + names[index] + ".json",
                    directory + "/build/weather", next))
  {
    // The weather data of the previous scenario may have been replaced: reload it.
    if (currentScenario >= 0 && currentScenario != index) selectScenario(currentScenario);
    text = "Cannot load the scenario " + names[index];
    return false;
  }
  loaded = std::move(next);
  currentScenario = index;
  text = loaded.description();
  return redraw();
}

bool Viewer::selectScenario(const std::string &name)
{
  const auto found = std::find(names.begin(), names.end(), name);
  return found != names.end() && selectScenario(int(found - names.begin()));
}

void Viewer::stepScenario(int step)
{
  const int count = names.size();
  for (int i = 1; i <= count; ++i)
  {
    const int next = ((currentScenario + step * i) % count + count) % count;
    if (!available(next)) continue;
    selectScenario(next);
    return;
  }
}

void Viewer::selectLayout(Layout layout)
{
  if (layout == currentLayout) return;
  currentLayout = layout;
  currentScreen = 0;
  const bool changed = currentScenario >= 0 && !available(currentScenario);
  if (changed) selectScenario("normal");
  else redraw();
  text = std::string("Layout: ") + layoutName(layout);
  if (changed) text += ". The previous scenario is only for ClimaInk";
}

void Viewer::toggleLabels()
{
  if (currentLayout == Layout::Classic)
  {
    text = "Descriptive labels are an option of the ClimaInk layout";
    return;
  }
  settings.descriptiveLabels = !settings.descriptiveLabels;
  if (redraw())
    text = std::string("Descriptive labels: ") + (settings.descriptiveLabels ? "on" : "off");
}

void Viewer::step(int direction)
{
  const int count = screens().size();
  if (count == 1)
  {
    text = std::string(layoutName(currentLayout)) + " has only one screen";
    return;
  }
  goTo((currentScreen + direction + count) % count);
}

void Viewer::goTo(int screen)
{
  if (screen < 0 || screen >= int(screens().size()))
  {
    text = "Screen " + std::to_string(screen + 1) + " does not exist in " +
           layoutName(currentLayout);
    return;
  }
  currentScreen = screen;
  text = std::string(screens()[screen].name) +
         (screens()[screen].placeholder ? ": placeholder, not implemented yet" : "");
  redraw();
}

// Navigation uses a temporary controller: the virtual panel and its counters do not change.
bool Viewer::redraw()
{
  controller = Uc8179();
  bool leftOn = false;
  if (!playScreen(currentLayout, currentScreen, loaded, leftOn, settings))
  {
    text = "Cannot draw this scenario";
    return false;
  }
  framebuffer = controller.panel();
  if (!controller.problems().empty()) text = "Problem: " + controller.problems().front();
  else if (leftOn) text = "Problem: panel left powered on after a refresh";
  if (controller.powered()) display.powerOff();
  return true;
}

void Viewer::refresh(bool partial)
{
  const bool first = !started;
  controller = virtualPanel;
  const size_t problems = controller.problems().size();
  if (partial && !first)
  {
    // The driver may remember the temporary controller: configure this one again. The
    // previous image stays in the controller memory.
    display.init(0, false, 2, false);
    display.setPartialWindow(0, 0, DISP_WIDTH, DISP_HEIGHT);
    display.firstPage();
  }
  else
  {
    initDisplay();
  }
  drawScreen(currentLayout, currentScreen, loaded, settings);
  if (controller.powered()) display.powerOff();
  virtualPanel = controller;
  started = true;

  const Uc8179::Event &event = virtualPanel.events().back();
  text = std::string("Virtual refresh: ") + Uc8179::name(event.type) + ", " +
         std::to_string(event.changedPixels) + " pixels changed";
  if (partial && first) text += ". The first one cannot be partial";
  if (virtualPanel.problems().size() > problems)
    text = "Problem: " + virtualPanel.problems().back();
  else if (partialInARow() >= MAX_PARTIAL_IN_A_ROW)
    text += ". " + std::to_string(partialInARow()) + " partial in a row: use a full one";
}

int Viewer::count(Uc8179::Refresh type) const
{
  int total = 0;
  for (const auto &event : virtualPanel.events()) total += event.type == type;
  return total;
}

int Viewer::partialInARow() const
{
  int total = 0;
  for (const auto &event : virtualPanel.events())
    total = event.type == Uc8179::Refresh::Partial ? total + 1 : 0;
  return total;
}

std::string Viewer::exportPng()
{
  std::string name = std::string(layoutName(currentLayout)) + "_" +
                     screens()[currentScreen].name + "_" + names[currentScenario];
  if (currentLayout == Layout::ClimaInk && labels()) name += "_labels";
  for (char &c : name) c = c == ' ' ? '-' : tolower(c);
  char stamp[32];
  const time_t now = time(nullptr);
  strftime(stamp, sizeof(stamp), "_%Y%m%d-%H%M%S", localtime(&now));
  name += stamp;

  std::error_code error;
  fs::create_directories(directory + "/out", error);
  std::string file = name + ".png";
  for (int i = 2; fs::exists(directory + "/out/" + file, error); ++i)
    file = name + "-" + std::to_string(i) + ".png";
  if (!savePng(directory + "/out/" + file, framebuffer))
  {
    text = "Cannot save the PNG file";
    return "";
  }
  text = "Saved out/" + file;
  return directory + "/out/" + file;
}
