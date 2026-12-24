// SPDX-License-Identifier: GPL-3.0-or-later
// Tests of the Live Display Simulator logic, without a window.
//
//   climaink-viewer-test <simulator directory>
#include "viewer.h"
#include <filesystem>

static int failures = 0;

static void check(bool ok, const char *what)
{
  if (!ok) printf("FAILED   viewer: %s\n", what);
  failures += !ok;
}
#define CHECK(condition) check(condition, #condition)

int main(int argc, char **argv)
{
  if (argc != 2) return 2;
  using Refresh = Uc8179::Refresh;
  static Viewer viewer(argv[1]);
  CHECK(!viewer.scenarios().empty());
  CHECK(viewer.selectScenario("normal"));
  const Uc8179::Image classic = viewer.image();

  // Classic has one screen.
  viewer.step(1);
  CHECK(viewer.screen() == 0);
  viewer.goTo(2);
  CHECK(viewer.screen() == 0 && viewer.image() == classic);

  // Every scenario can be shown, in any order, and always gives the same image.
  int available = 0;
  for (size_t i = 0; i < viewer.scenarios().size(); ++i) available += viewer.available(i);
  CHECK(available > 10);
  for (int i = 0; i < available; ++i) viewer.stepScenario(1);
  CHECK(viewer.scenarios()[viewer.scenario()] == "normal");
  CHECK(viewer.image() == classic);

  // Scenarios only for ClimaInk are refused by Classic and left when returning to it.
  CHECK(!viewer.selectScenario("on_battery"));
  viewer.selectLayout(Layout::ClimaInk);
  CHECK(viewer.selectScenario("on_battery") && viewer.image() != classic);
  viewer.selectLayout(Layout::Classic);
  CHECK(viewer.scenarios()[viewer.scenario()] == "normal" && viewer.image() == classic);

  // Cyclic navigation, different placeholders.
  viewer.selectLayout(Layout::ClimaInk);
  CHECK(viewer.screens().size() == 4 && viewer.screen() == 0);
  const Uc8179::Image dashboard = viewer.image();
  CHECK(dashboard != classic);
  viewer.toggleLabels();
  CHECK(viewer.labels() && viewer.image() != dashboard);
  viewer.selectLayout(Layout::Classic);
  CHECK(viewer.image() == classic);
  viewer.toggleLabels();
  CHECK(viewer.labels() && viewer.image() == classic);
  viewer.selectLayout(Layout::ClimaInk);
  viewer.toggleLabels();
  CHECK(!viewer.labels() && viewer.image() == dashboard);
  viewer.step(-1);
  CHECK(viewer.screen() == 3 && viewer.image() != dashboard);
  viewer.step(1);
  CHECK(viewer.screen() == 0 && viewer.image() == dashboard);
  viewer.goTo(2);
  CHECK(viewer.screen() == 2);
  viewer.goTo(4);
  CHECK(viewer.screen() == 2);

  // Navigation is not a refresh of the panel.
  CHECK(viewer.count(Refresh::Fast) == 0 && viewer.count(Refresh::Partial) == 0);
  CHECK(!viewer.panelUpToDate());

  // The first refresh is always full, then the panel follows only the refreshes.
  viewer.refresh(true);
  CHECK(viewer.count(Refresh::Fast) == 1 && viewer.count(Refresh::Partial) == 0);
  CHECK(viewer.panelUpToDate());
  viewer.selectLayout(Layout::Classic);
  CHECK(!viewer.panelUpToDate());
  // This scenario leaves the driver in partial mode.
  CHECK(viewer.selectScenario("normal_partial"));
  viewer.refresh(true);
  CHECK(viewer.count(Refresh::Partial) == 1 && viewer.panelUpToDate());
  viewer.refresh(true);
  CHECK(viewer.count(Refresh::Partial) == 2 && viewer.partialInARow() == 2);
  CHECK(viewer.message().find(" 0 pixels") != std::string::npos);
  // After a deliberate mistake the virtual panel still works.
  CHECK(viewer.selectScenario("misuse_lost_image"));
  CHECK(viewer.message().find("Problem") == 0);
  viewer.refresh(true);
  CHECK(viewer.message().find("Problem") == std::string::npos);
  CHECK(viewer.selectScenario("network_missing"));
  viewer.refresh(false);
  CHECK(viewer.count(Refresh::Fast) == 2 && viewer.partialInARow() == 0);
  CHECK(viewer.panelUpToDate());

  // Two exports in the same second are two files.
  const std::string first = viewer.exportPng(), second = viewer.exportPng();
  CHECK(!first.empty() && !second.empty() && first != second);
  const std::string expected = std::string(argv[1]) + "/expected/network_missing.png";
  const std::string diff = first + ".diff";
  CHECK(comparePng(first.c_str(), expected.c_str(), diff.c_str()) == 0);
  for (const auto &file : {first, second, diff})
  {
    std::error_code error;
    std::filesystem::remove(file, error);
  }

  printf("viewer tests: %d failed\n", failures);
  return failures ? 1 : 0;
}
