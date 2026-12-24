// SPDX-License-Identifier: GPL-3.0-or-later
// Draws a scenario with the firmware renderer and saves what the panel shows.
// No window and no SDL: used by the tests and by the CI.
//
//   climaink-sim [--climaink [--labels] [--imperial]] <scenario.json> <weather directory>
//                <output directory>
//   climaink-sim --compare <image.png> <expected.png> <differences.png>
#include "config.h"
#include "renderer.h"
#include "screens.h"

int main(int argc, char **argv)
{
  if (argc == 5 && !strcmp(argv[1], "--compare"))
    return comparePng(argv[2], argv[3], argv[4]);
  Layout layout = Layout::Classic;
  climaink::Settings settings;
  bool valid = true;
  while (argc > 1 && argv[1][0] == '-')
  {
    const std::string option = argv[1];
    if (option == "--climaink") layout = Layout::ClimaInk;
    else if (option == "--labels") settings.descriptiveLabels = true;
    else if (option == "--imperial") settings.units = climaink::Units::Imperial;
    else valid = false;
    --argc;
    ++argv;
  }
  if (!valid || argc != 4)
  {
    fprintf(stderr, "Usage: climaink-sim [--climaink [--labels] [--imperial]] "
                    "<scenario.json> <weather dir> <output dir>\n");
    return 2;
  }

  setenv("TZ", TIMEZONE, 1);
  tzset();

  Scenario scenario;
  bool leftOn = false;
  if (!loadScenario(argv[1], argv[2], scenario) || !playScreen(layout, 0, scenario, leftOn, settings))
    return 2;
  const bool saved = savePng(std::string(argv[3]) + "/" + scenario.name + ".png",
                             controller.panel());
  powerOffDisplay();

  for (const auto &e : controller.events())
  {
    printf("refresh %s %d", Uc8179::name(e.type), e.changedPixels);
    if (e.changedPixels) printf(" (%d,%d)-(%d,%d)", e.x0, e.y0, e.x1, e.y1);
    printf("\n");
  }
  for (const auto &text : controller.problems())
    printf("problem %s\n", text.c_str());
  if (leftOn) printf("problem panel left powered on after a refresh\n");
  if (!saved) return 2;
  return leftOn || !controller.problems().empty() ? 1 : 0;
}
