// SPDX-License-Identifier: GPL-3.0-or-later
// State of the Live Display Simulator in Standalone mode. It does not know about SDL, so
// it is tested without a window.
//
// Two images are kept separate:
//   image()   the screen drawn by the renderer, updated at once by the navigation;
//   panel()   what a panel would show, updated only by a virtual refresh.
#pragma once
#include <string>
#include <vector>
#include "screens.h"

class Viewer
{
public:
  // directory: the simulator directory, with scenarios/, build/weather/ and out/.
  explicit Viewer(const std::string &directory);

  bool selectScenario(int index);
  bool selectScenario(const std::string &name);
  void stepScenario(int step);
  void selectLayout(Layout layout);
  void toggleLabels();       // descriptive labels, only for ClimaInk
  void step(int direction);  // cyclic
  void goTo(int screen);     // from 0
  void refresh(bool partial);
  std::string exportPng();   // path, empty if it failed

  const Uc8179::Image &image() const { return framebuffer; }
  const Uc8179::Image &panel() const { return virtualPanel.panel(); }
  bool panelUpToDate() const { return started && panel() == framebuffer; }
  int count(Uc8179::Refresh type) const;
  int partialInARow() const;

  bool labels() const { return settings.descriptiveLabels; }
  Layout layout() const { return currentLayout; }
  int screen() const { return currentScreen; }
  const std::vector<Screen> &screens() const { return screensOf(currentLayout); }
  const std::vector<std::string> &scenarios() const { return names; }
  // Some scenarios have data only for the ClimaInk layout.
  bool available(int index) const
  {
    return currentLayout == Layout::ClimaInk || !climaInkOnly[index];
  }
  int scenario() const { return currentScenario; }
  const std::string &message() const { return text; }
  void setMessage(const std::string &message) { text = message; }

private:
  bool redraw();

  std::string directory;
  std::vector<std::string> names;
  std::vector<bool> climaInkOnly;
  Scenario loaded;
  Uc8179::Image framebuffer;
  Uc8179 virtualPanel;
  bool started = false; // the virtual panel had its first full refresh
  Layout currentLayout = Layout::Classic;
  climaink::Settings settings; // not saved: the window always starts from the defaults
  int currentScreen = 0;
  int currentScenario = -1;
  std::string text;
};
