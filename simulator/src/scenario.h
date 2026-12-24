// SPDX-License-Identifier: GPL-3.0-or-later
// Scenarios and PNG files, shared by the command-line program and by the window.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>
#include "api_response.h"
#include "uc8179.h"

struct Scenario
{
  std::string name;
  JsonDocument data;

  std::string description() const { return data["description"] | ""; }
  bool isError() const { return data["error"].is<JsonObjectConst>(); }
};

// Reads the scenario and its weather data. Only one scenario is loaded at a time.
bool loadScenario(const std::string &path, const std::string &weatherDirectory,
                  Scenario &scenario);

// Weather data of the scenario loaded last.
const owm_resp_onecall_t &scenarioForecast();
const owm_resp_air_pollution_t &scenarioAir();

// Draws the original dashboard, or its error screen, in the window already selected.
// With changed = true it uses the data after the partial refresh, if there is one.
bool drawClassic(const Scenario &scenario, bool changed);

// Runs the refreshes of the scenario from the start, as the firmware does.
// leftOn: the panel was left powered on after a refresh.
bool playClassic(const Scenario &scenario, bool &leftOn);

bool savePng(const std::string &path, const std::vector<uint8_t> &pixels);
bool savePng(const std::string &path, const Uc8179::Image &image);
int comparePng(const char *path, const char *expectedPath, const char *diffPath);
