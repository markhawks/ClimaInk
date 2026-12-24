// SPDX-License-Identifier: GPL-3.0-or-later
// Screens of the two layouts. The future ClimaInk renderer replaces the placeholders
// here, without changes to the window.
#pragma once
#include <string>
#include <vector>
#include "scenario.h"

enum class Layout { Classic, ClimaInk };

struct Screen
{
  const char *name;
  bool placeholder;
};

const char *layoutName(Layout layout);
const std::vector<Screen> &screensOf(Layout layout);

// Draws one screen in the window already selected on the display.
bool drawScreen(Layout layout, int screen, const Scenario &scenario);

// Draws one screen from the start, including the partial refresh of the scenario.
bool playScreen(Layout layout, int screen, const Scenario &scenario, bool &leftOn);
