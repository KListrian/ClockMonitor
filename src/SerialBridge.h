#pragma once

#include <Arduino.h>

extern bool serialMonitorMode;

void startSerialMonitorMode(bool uppercaseMode = false);
void runSerialMonitorMode();
bool toggleImplicitLfInEveryCr();
bool isImplicitLfInEveryCrEnabled();
