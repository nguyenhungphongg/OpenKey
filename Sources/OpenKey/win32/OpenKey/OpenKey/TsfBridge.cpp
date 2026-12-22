//
// TsfBridge.cpp
// OpenKey <-> OpenKey TSF text service, see OpenKeyTSF/TsfShared.h
//

#include "stdafx.h"
#include "TsfBridge.h"
#include "../OpenKeyTSF/TsfShared.h"
#include <shellapi.h>
#include <objbase.h>
#include <msctf.h>

#pragma comment(lib, "uuid.lib")
#include <string>

using namespace std;

static HANDLE _mapping = NULL;
static OpenKeyTsfShared* _shared = NULL;

void tsfBridgeInit() {
	_shared = openKeyTsfOpenShared(_mapping);
	if (_shared == NULL)
		return;
	_shared->language = vLanguage;
	_shared->inputType = vInputType;
	_shared->codeTable = vCodeTable;
	_shared->hookOnly = vTypingMechanism == 1 ? 0 : 1;
	_shared->mainAppProcess = GetCurrentProcessId();
	InterlockedIncrement(&_shared->settingsGeneration);
}

void tsfBridgeSetMechanism(int mechanism) {
	if (_shared != NULL)
		_shared->hookOnly = mechanism == 1 ? 0 : 1;
}

void tsfBridgeFree() {
	if (_shared == NULL)
		return;
	_shared->mainAppProcess = 0;
	UnmapViewOfFile(_shared);
	CloseHandle(_mapping);
	_shared = NULL;
	_mapping = NULL;
}

void tsfBridgeSettingsChanged() {
	if (_shared != NULL)
		InterlockedIncrement(&_shared->settingsGeneration);
}

bool tsfBridgeHandlesFocus() {
	if (_shared == NULL)
		return false;
	_shared->language = vLanguage;
	_shared->inputType = vInputType;
	_shared->codeTable = vCodeTable;
	DWORD active = _shared->activeThread;
	if (active == 0 || _shared->hookOnly)
		return false;
	//thread of the focused window (the thread that receives the keys)
	GUITHREADINFO info = { sizeof(GUITHREADINFO) };
	if (!GetGUIThreadInfo(0, &info))
		return false;
	HWND focus = info.hwndFocus ? info.hwndFocus : info.hwndActive;
	return focus != NULL && GetWindowThreadProcessId(focus, NULL) == active;
}

void tsfBridgeRestoreWord() {
	if (_shared == NULL)
		return;
	_shared->command = OPENKEY_TSF_COMMAND_RESTORE_WORD;
	INPUT input[2] = {};
	for (int i = 0; i < 2; i++) {
		input[i].type = INPUT_KEYBOARD;
		input[i].ki.wVk = VK_F24;
		input[i].ki.dwFlags = i ? KEYEVENTF_KEYUP : 0;
		input[i].ki.dwExtraInfo = OPENKEY_TSF_COMMAND_INFO;
	}
	SendInput(2, input, sizeof(INPUT));
}

void tsfBridgeTempOffSpelling() {
	if (_shared != NULL)
		InterlockedIncrement(&_shared->tempOffSpelling);
}

void tsfBridgeTempOffEngine() {
	if (_shared != NULL)
		InterlockedIncrement(&_shared->tempOffEngine);
}

/*---------------- install ----------------*/
typedef BOOL(WINAPI* InstallLayoutOrTipFunc)(LPCWSTR, DWORD);
#define ILOT_UNINSTALL 0x00000001

static bool installLayoutOrTipString(const wchar_t* profile, bool install) {
	HMODULE input = LoadLibraryW(L"input.dll");
	if (input == NULL)
		return false;
	bool ok = false;
	InstallLayoutOrTipFunc func = (InstallLayoutOrTipFunc)GetProcAddress(input, "InstallLayoutOrTip");
	if (func != NULL)
		ok = func(profile, install ? 0 : ILOT_UNINSTALL) != FALSE;
	FreeLibrary(input);
	return ok;
}

static bool installLayoutOrTip(bool install) {
	bool ok = installLayoutOrTipString(OPENKEY_TSF_PROFILE_STRING, install);
	if (!install) //first test version: Vietnamese language
		installLayoutOrTipString(L"042A:{4FF6930E-3E01-473C-BB0A-B9D54D8B4417}{F595569A-2875-4B5F-BC60-3A4389D83EBB}", false);
	return ok;
}

/*---------------- US keyboard ----------------*/
#define US_LAYOUT L"0409:00000409"
#define USER_PROFILE_EN_US L"Control Panel\\International\\User Profile\\en-US"

bool usLayoutHidden() {
	HKEY key = NULL;
	if (RegOpenKeyExW(HKEY_CURRENT_USER, USER_PROFILE_EN_US, 0, KEY_READ, &key) != ERROR_SUCCESS)
		return false; //no English (United States) language
	bool hidden = RegQueryValueExW(key, US_LAYOUT, NULL, NULL, NULL, NULL) != ERROR_SUCCESS;
	RegCloseKey(key);
	return hidden;
}

bool setUsLayoutHidden(bool hide) {
	if (hide) {
		//the OpenKey keyboard stays in English (United States): enable and use it first
		if (!tsfIsInstalled() || !installLayoutOrTip(true))
			return false;
		tsfActivate(true);
		installLayoutOrTipString(US_LAYOUT, false);
	} else {
		installLayoutOrTipString(US_LAYOUT, true);
	}
	return usLayoutHidden() == hide;
}

bool tsfIsInstalled() {
	wchar_t clsid[64];
	StringFromGUID2(CLSID_OpenKeyTextService, clsid, 64);
	wchar_t profile[64];
	StringFromGUID2(GUID_OpenKeyProfile, profile, 64);
	wchar_t language[16];
	swprintf_s(language, L"0x%08x", (unsigned)OPENKEY_TSF_LANGID);
	//the keyboard itself (the "Category" keys can stay after an uninstall)
	wstring path = wstring(L"SOFTWARE\\Microsoft\\CTF\\TIP\\") + clsid + L"\\LanguageProfile\\" + language + L"\\" + profile;
	HKEY key = NULL;
	if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &key) != ERROR_SUCCESS)
		return false;
	RegCloseKey(key);
	return true;
}

static wstring appDirectory() {
	wchar_t path[MAX_PATH];
	DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH);
	wstring dir(path, n);
	size_t slash = dir.find_last_of(L'\\');
	return slash == wstring::npos ? L"" : dir.substr(0, slash + 1);
}

//regsvr32 for the 64-bit and 32-bit DLLs in one administrator command (one UAC prompt)
static bool runRegsvr32(HWND owner, bool unregister) {
	wstring dir = appDirectory();
	wchar_t windows[MAX_PATH];
	GetWindowsDirectoryW(windows, MAX_PATH);
	BOOL wow64 = FALSE;
	IsWow64Process(GetCurrentProcess(), &wow64);
	wstring system64 = wstring(windows) + (wow64 ? L"\\Sysnative\\" : L"\\System32\\");
	wstring system32 = wstring(windows) + L"\\SysWOW64\\";
	const wchar_t* flag = unregister ? L" /s /u " : L" /s ";
	wstring commands;
	wstring dll64 = dir + L"OpenKeyTSF64.dll", dll32 = dir + L"OpenKeyTSF32.dll";
	if (GetFileAttributesW(dll64.c_str()) != INVALID_FILE_ATTRIBUTES)
		commands += L"\"" + system64 + L"regsvr32.exe\"" + flag + L"\"" + dll64 + L"\"";
	if (GetFileAttributesW(dll32.c_str()) != INVALID_FILE_ATTRIBUTES && GetFileAttributesW(system32.c_str()) != INVALID_FILE_ATTRIBUTES) {
		if (!commands.empty()) commands += L" & ";
		commands += L"\"" + system32 + L"regsvr32.exe\"" + flag + L"\"" + dll32 + L"\"";
	}
	if (commands.empty())
		return false;
	wstring parameters = L"/c \"" + commands + L"\"";
	SHELLEXECUTEINFOW info = { sizeof(info) };
	info.fMask = SEE_MASK_NOCLOSEPROCESS;
	info.hwnd = owner;
	info.lpVerb = L"runas";
	info.lpFile = L"cmd.exe";
	info.lpParameters = parameters.c_str();
	info.nShow = SW_HIDE;
	if (!ShellExecuteExW(&info) || info.hProcess == NULL)
		return false; //UAC cancelled
	WaitForSingleObject(info.hProcess, 30000);
	CloseHandle(info.hProcess);
	return true;
}

//the normal keyboard layout to go back to: English (United States) if the user has it
static HKL normalKeyboardLayout() {
	HKL layouts[32];
	int count = GetKeyboardLayoutList(32, layouts);
	for (int i = 0; i < count; i++)
		if (LOWORD((UINT_PTR)layouts[i]) == OPENKEY_TSF_LANGID) return layouts[i];
	return count > 0 ? layouts[0] : (HKL)(UINT_PTR)0x04090409;
}

void tsfActivate(bool tsf) {
	HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	ITfInputProcessorProfileMgr* profileMgr = NULL;
	if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, NULL, CLSCTX_INPROC_SERVER, IID_ITfInputProcessorProfileMgr, (void**)&profileMgr))) {
		if (tsf) {
			profileMgr->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR, OPENKEY_TSF_LANGID, CLSID_OpenKeyTextService, GUID_OpenKeyProfile,
				NULL, TF_IPPMF_FORSESSION | TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
		} else {
			HKL hkl = normalKeyboardLayout();
			profileMgr->ActivateProfile(TF_PROFILETYPE_KEYBOARDLAYOUT, LOWORD((UINT_PTR)hkl), CLSID_NULL, GUID_NULL,
				hkl, TF_IPPMF_FORSESSION | TF_IPPMF_DONTCARECURRENTINPUTLANGUAGE);
		}
		profileMgr->Release();
	}
	if (SUCCEEDED(init))
		CoUninitialize();
}

//With the TSF mechanism the OpenKey keyboard has to be the active one: Windows or another program (a language switcher, the
//sign-in) can go back to the plain US keyboard of the same language, and then the text service is not loaded anywhere and
//every key silently goes through the hook. The US keyboard is not needed in this mode (OpenKey switches E/V itself and the
//Ctrl + Shift layout key is turned off for that reason), so the OpenKey keyboard is put back. Other languages (a Japanese IME)
//are left alone.
void tsfKeepActive() {
	if (vTypingMechanism != 1)
		return;
	HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	ITfInputProcessorProfileMgr* profileMgr = NULL;
	bool usActive = false;
	if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, NULL, CLSCTX_INPROC_SERVER, IID_ITfInputProcessorProfileMgr, (void**)&profileMgr))) {
		TF_INPUTPROCESSORPROFILE profile = {};
		if (SUCCEEDED(profileMgr->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD, &profile)))
			usActive = profile.dwProfileType == TF_PROFILETYPE_KEYBOARDLAYOUT && profile.langid == OPENKEY_TSF_LANGID;
		profileMgr->Release();
	}
	if (SUCCEEDED(init))
		CoUninitialize();
	if (usActive && tsfIsInstalled())
		tsfActivate(true);
}

bool tsfRegisteredForThisApp() {
	wstring dll = appDirectory() + L"OpenKeyTSF64.dll";
	if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES)
		return true; //nothing to update with
	wchar_t clsid[64];
	StringFromGUID2(CLSID_OpenKeyTextService, clsid, 64);
	wstring path = wstring(L"SOFTWARE\\Classes\\CLSID\\") + clsid + L"\\InprocServer32";
	wchar_t value[MAX_PATH * 2];
	DWORD size = sizeof(value);
	if (RegGetValueW(HKEY_LOCAL_MACHINE, path.c_str(), NULL, RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL, value, &size) != ERROR_SUCCESS)
		return false;
	return _wcsicmp(value, dll.c_str()) == 0;
}

#define TOGGLE_KEY L"Keyboard Layout\\Toggle"

bool windowsLayoutHotkeyIsCtrlShift() {
	wchar_t value[8] = {};
	DWORD size = sizeof(value);
	if (RegGetValueW(HKEY_CURRENT_USER, TOGGLE_KEY, L"Layout Hotkey", RRF_RT_REG_SZ, NULL, value, &size) != ERROR_SUCCESS)
		return true; //Windows default
	return wcscmp(value, L"2") == 0;
}

void setWindowsLayoutHotkeyOff(bool off) {
	HKEY key = NULL;
	if (RegCreateKeyExW(HKEY_CURRENT_USER, TOGGLE_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &key, NULL) != ERROR_SUCCESS)
		return;
	const wchar_t* value = off ? L"3" : L"2"; //3: not assigned, 2: Ctrl + Shift
	RegSetValueExW(key, L"Layout Hotkey", 0, REG_SZ, (const BYTE*)value, (DWORD)((wcslen(value) + 1) * sizeof(wchar_t)));
	RegCloseKey(key);
	SystemParametersInfoW(SPI_SETLANGTOGGLE, 0, NULL, SPIF_SENDCHANGE); //read the hot keys again
}

bool tsfInstall(HWND owner) {
	if (!runRegsvr32(owner, false) || !tsfIsInstalled())
		return false;
	return installLayoutOrTip(true);
}

bool tsfUninstall(HWND owner) {
	if (usLayoutHidden()) //English (United States) needs a keyboard again
		installLayoutOrTipString(US_LAYOUT, true);
	installLayoutOrTip(false);
	runRegsvr32(owner, true);
	return !tsfIsInstalled();
}
