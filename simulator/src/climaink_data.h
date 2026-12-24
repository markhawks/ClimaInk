// SPDX-License-Identifier: GPL-3.0-or-later
// Data of the ClimaInk Dashboard for a scenario. Values of hardware and modules that do not
// exist yet are simulated here, never in the Dashboard.
#pragma once
#include "climaink/dashboard.h"
#include "scenario.h"

climaink::DashboardData dashboardData(const Scenario &scenario, bool changed);
