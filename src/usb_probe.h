#pragma once

#include <windows.h>
#include <cfgmgr32.h>

void probeUsbConfiguration(DEVINST device, DWORD port);
bool testUsbConfiguration();
