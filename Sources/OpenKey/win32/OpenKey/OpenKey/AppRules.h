/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Per application settings ("Cài đặt theo ứng dụng"): turn Vietnamese on/off, change code table
or input type when the user is in a given application / window.
-----------------------------------------------------------*/
#pragma once
#include "stdafx.h"

#define APP_RULE_DEFAULT -1		//keep current setting

struct AppRule {
	wstring exe;			//executable file name, lower case: "windowsterminal.exe"
	wstring title;			//window title patterns, optional: * any text, ? one character, ; separates patterns
	int language = APP_RULE_DEFAULT;	//-1: default, 0: English (E), 1: Vietnamese (V)
	int codeTable = APP_RULE_DEFAULT;	//-1: default, 0..4: vCodeTable
	int inputType = APP_RULE_DEFAULT;	//-1: default, 0..2: vInputType
};

extern int vUseAppRules;
extern vector<AppRule> vAppRules;

void appRulesLoad();
void appRulesSave();

/**
 * Called when the foreground window (or its title) changed.
 * Return true if a rule is applied to this window (smart switch must not override it).
 */
bool appRulesApply(HWND hWnd);

//re-check the current window (after rules / option changed)
void appRulesRefresh();

//true if a rule is applied to the current window
bool appRulesActive();

//true if some rule uses a window title (then title changes must be watched)
bool appRulesUseTitle();

//helpers for the UI
wstring appRuleExeOfWindow(HWND hWnd);
bool appRuleMatchTitle(const wstring& patterns, const wstring& title);
