//
// TsfBridge.h
// OpenKey <-> OpenKey TSF text service (OpenKeyTSF64.dll / OpenKeyTSF32.dll loaded in applications)
//

#pragma once
#include <windows.h>

void tsfBridgeInit();
void tsfBridgeFree();

//a setting was saved: the text service reloads the settings
void tsfBridgeSettingsChanged();

//give the current language / input type / code table to the text service, then
//returns true if the text service handles the focused text field (the keyboard hook must let the key go)
bool tsfBridgeHandlesFocus();

//"restore word" hot key when the text service handles the focused field
void tsfBridgeRestoreWord();
//Ctrl / Alt pressed alone: temporarily turn off spell checking / OpenKey in the text service too
void tsfBridgeTempOffSpelling();
void tsfBridgeTempOffEngine();
//typing mechanism: 0 Hook (the text service does nothing), 1 TSF
void tsfBridgeSetMechanism(int mechanism);

//use the OpenKey keyboard (TSF) or the normal keyboard layout (Hook)
void tsfActivate(bool tsf);
//TSF mechanism: the OpenKey keyboard again if Windows went to the plain US keyboard (called every few seconds)
void tsfKeepActive();

//false: the installed keyboard uses the DLL of another OpenKey folder (older version)
bool tsfRegisteredForThisApp();

//Windows "switch keyboard layout" hot key (Ctrl + Shift by default): switches between "US" and "OpenKey" (TSF)
bool windowsLayoutHotkeyIsCtrlShift();
void setWindowsLayoutHotkeyOff(bool off);	//off: not assigned, on: Ctrl + Shift

//"US" keyboard of English (United States): not needed with the OpenKey keyboard (Hook mechanism works with it too)
bool usLayoutHidden();
bool setUsLayoutHidden(bool hide);

//text service registered (administrator) and added to the keyboards of the user
bool tsfIsInstalled();
//install / uninstall (asks for administrator rights). Returns true if done
bool tsfInstall(HWND owner);
bool tsfUninstall(HWND owner);
