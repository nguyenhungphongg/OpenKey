/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Import macros (gõ tắt) from other Vietnamese input methods: EVKey, UniKey.
-----------------------------------------------------------*/
#pragma once
#include "stdafx.h"

/**
 * Find macro files of EVKey / UniKey, ask the user and import them into OpenKey.
 * Macro data is saved to registry. Return true if some macros were imported.
 */
bool importMacrosFromOtherIME(HWND owner);
