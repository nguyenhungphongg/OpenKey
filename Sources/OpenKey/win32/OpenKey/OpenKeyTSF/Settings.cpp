//
// Settings.cpp
// Engine settings of the TSF text service: the same registry values as OpenKey (HKCU\Software\TuyenMai\OpenKey).
//

#include "Settings.h"
#include "../../../engine/Engine.h"
#include "../../../engine/Macro.h"

//engine settings (declared in Engine.h)
int vLanguage = 1;
int vInputType = 0;
int vFreeMark = 0;
int vFreeMarkPosition = 1;
int vCodeTable = 0;
int vSwitchKeyStatus = 0;
int vCheckSpelling = 1;
int vUseModernOrthography = 0;
int vQuickTelex = 0;
int vRestoreIfWrongSpelling = 1;
int vFixRecommendBrowser = 0; //not needed: the text is changed directly
int vUseMacro = 1;
int vUseMacroInEnglishMode = 0;
int vAutoCapsMacro = 0;
int vUseSmartSwitchKey = 0;
int vUpperCaseFirstChar = 0;
int vTempOffSpelling = 0;
int vAllowConsonantZFWJ = 0;
int vMinorityNames = 0;
int vQuickStartConsonant = 0;
int vQuickEndConsonant = 0;
int vRememberCode = 0;
int vOtherLanguage = 0;
int vTempOffOpenKey = 0;

int tsfEditAtCursor = 1;

static const wchar_t* REG_PATH = L"Software\\TuyenMai\\OpenKey";

static int readInt(HKEY key, const wchar_t* name, int defaultValue) {
	DWORD value = 0, size = sizeof(value), type = 0;
	if (key == NULL || RegQueryValueExW(key, name, NULL, &type, (LPBYTE)&value, &size) != ERROR_SUCCESS || type != REG_DWORD)
		return defaultValue;
	return (int)value;
}

#define WIDEN2(s) L##s
#define WIDEN(s) WIDEN2(s)
#define READ_SETTING(NAME, DEFAULT_VAL) NAME = readInt(key, WIDEN(#NAME), DEFAULT_VAL)

void tsfLoadSettings() {
	HKEY key = NULL;
	if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_PATH, 0, KEY_READ, &key) != ERROR_SUCCESS)
		key = NULL;
	//same defaults as OpenKeyInit()
	READ_SETTING(vLanguage, 1);
	READ_SETTING(vInputType, 0);
	READ_SETTING(vCodeTable, 0);
	READ_SETTING(vCheckSpelling, 1);
	READ_SETTING(vUseModernOrthography, 0);
	READ_SETTING(vQuickTelex, 0);
	READ_SETTING(vRestoreIfWrongSpelling, 1);
	READ_SETTING(vUseMacro, 1);
	READ_SETTING(vUseMacroInEnglishMode, 0);
	READ_SETTING(vAutoCapsMacro, 0);
	READ_SETTING(vUpperCaseFirstChar, 0);
	READ_SETTING(vAllowConsonantZFWJ, 0);
	READ_SETTING(vMinorityNames, 0);
	READ_SETTING(vQuickStartConsonant, 0);
	READ_SETTING(vQuickEndConsonant, 0);
	READ_SETTING(vFreeMarkPosition, 1);
	tsfEditAtCursor = readInt(key, L"vEditAtCursor", 1);

	//keys of the custom input type
	if (key != NULL) {
		int keys[CUSTOM_INPUT_ACTION_COUNT];
		DWORD size = sizeof(keys), type = 0;
		if (RegQueryValueExW(key, L"vCustomInputKeys", NULL, &type, (LPBYTE)keys, &size) == ERROR_SUCCESS && type == REG_BINARY && size == sizeof(keys))
			memcpy(vCustomInputKeys, keys, sizeof(keys));
	}

	//macros
	if (key != NULL) {
		DWORD size = 0, type = 0;
		if (RegQueryValueExW(key, L"macroData", NULL, &type, NULL, &size) == ERROR_SUCCESS && type == REG_BINARY && size > 0) {
			BYTE* data = new BYTE[size];
			if (RegQueryValueExW(key, L"macroData", NULL, &type, data, &size) == ERROR_SUCCESS)
				initMacroMap((Byte*)data, (int)size);
			delete[] data;
		} else {
			initMacroMap(NULL, 0);
		}
		RegCloseKey(key);
	}
}
