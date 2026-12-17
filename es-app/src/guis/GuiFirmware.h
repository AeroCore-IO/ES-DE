//  SPDX-License-Identifier: MIT

#pragma once

#include <string>

class FileData;

bool promptForFirmware(const std::string& command, FileData* game);
void openFirmwareSettings();
std::string firmwareOverview();
