// SPDX-License-Identifier: GPL-3.0-or-later
#include "screens.h"
#include "climaink_data.h"
#include "config.h"
#include "renderer.h"
#include FONT_HEADER

const char *layoutName(Layout layout)
{
  return layout == Layout::Classic ? "Classic" : "ClimaInk";
}

const std::vector<Screen> &screensOf(Layout layout)
{
  static const std::vector<Screen> classic = {{"Dashboard", false}};
  static const std::vector<Screen> climaInk = {{"Dashboard", false},
                                               {"Weather Outlook", true},
                                               {"Climate Observatory", true},
                                               {"Garden Monitor", true}};
  return layout == Layout::Classic ? classic : climaInk;
}

// A placeholder shows no weather values, so that it cannot be mistaken for a real screen.
static void drawPlaceholder(const std::string &title, const std::string &position,
                            const std::string &scenario)
{
  do
  {
    for (int i = 0; i < DISP_WIDTH; i += 16)
    {
      display.fillRect(i, 0, 8, 4, GxEPD_BLACK);
      display.fillRect(i, DISP_HEIGHT - 4, 8, 4, GxEPD_BLACK);
    }
    for (int i = 0; i < DISP_HEIGHT; i += 16)
    {
      display.fillRect(0, i, 4, 8, GxEPD_BLACK);
      display.fillRect(DISP_WIDTH - 4, i, 4, 8, GxEPD_BLACK);
    }
    display.fillRect(250, 90, 300, 50, GxEPD_BLACK);
    display.setFont(&FONT_18pt8b);
    drawString(DISP_WIDTH / 2, 127, "PLACEHOLDER", CENTER, GxEPD_WHITE);
    display.setFont(&FONT_26pt8b);
    drawString(DISP_WIDTH / 2, 225, title.c_str(), CENTER);
    display.setFont(&FONT_14pt8b);
    drawString(DISP_WIDTH / 2, 270, "This ClimaInk screen is not implemented yet", CENTER);
    display.setFont(&FONT_11pt8b);
    drawString(DISP_WIDTH / 2, 345, ("Scenario: " + scenario).c_str(), CENTER);
    drawString(DISP_WIDTH / 2, 440, position.c_str(), CENTER);
  } while (display.nextPage());
}

bool drawScreen(Layout layout, int screen, const Scenario &scenario,
                const climaink::Settings &settings)
{
  if (layout == Layout::Classic) return drawClassic(scenario, true);
  const auto &screens = screensOf(layout);
  if (screen == 0)
  {
    climaink::DashboardData data = dashboardData(scenario, true);
    data.screens = screens.size();
    do
    {
      climaink::Graphics graphics(display);
      climaink::drawDashboard(graphics, data, climaink::textsEnGB(), settings);
    } while (display.nextPage());
    return true;
  }
  drawPlaceholder(screens[screen].name,
                  std::to_string(screen + 1) + "/" + std::to_string(screens.size()),
                  scenario.name);
  return true;
}

bool playScreen(Layout layout, int screen, const Scenario &scenario, bool &leftOn,
                const climaink::Settings &settings)
{
  if (layout == Layout::Classic) return playClassic(scenario, leftOn);
  initDisplay();
  const bool drawn = drawScreen(layout, screen, scenario, settings);
  leftOn = controller.powered();
  return drawn;
}
