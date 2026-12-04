/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Game mode ("Chế độ game"): detect full screen games, turn Vietnamese off while playing
and send keys with scan codes (games using DirectInput / Raw Input ignore virtual key only events).
-----------------------------------------------------------*/
#pragma once
#include "stdafx.h"

extern int vGameMode;

//true if this window looks like a game: exclusive full screen (Direct3D), or a borderless window
//covering the whole monitor which is not a browser, video player, remote desktop...
bool gameModeIsGameWindow(HWND hWnd);
