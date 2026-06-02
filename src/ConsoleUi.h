#pragma once

#include <Arduino.h>

extern char statusMessage[64];
extern bool uiDirty;

void setStatus(const char* message);
void formatFrequency(char* out, size_t outSize, unsigned long hz);
void printHelp();
void drawUi(const char* input);
