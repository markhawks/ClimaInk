// SPDX-License-Identifier: GPL-3.0-or-later
// Text for the desktop controls, with the fonts already in the project.
#pragma once
#include <functional>
#include <string>

// Calls point(x, y) for each pixel, from the baseline. Returns the width.
int uiText(const std::string &text, bool small, const std::function<void(int, int)> &point);
int uiTextWidth(const std::string &text, bool small);
