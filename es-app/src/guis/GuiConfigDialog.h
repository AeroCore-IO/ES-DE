//  SPDX-License-Identifier: MIT

#pragma once

#include <functional>
#include <string>

void openStartupWarning(const std::string& request, std::function<void(bool)> done);
void openConfigDialog(const std::string& section, const std::string& title,
                      std::function<void(int)> onExit = {});
