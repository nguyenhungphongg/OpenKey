/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

Copyright (C) 2019 Mai Vu Tuyen
Contact: maivutuyen.91@gmail.com
Github: https://github.com/tuyenvm/OpenKey
Fanpage: https://www.facebook.com/OpenKeyVN

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.
You can fork, modify, improve this program. If you
redistribute your new version, it MUST be open source.
-----------------------------------------------------------*/
#include "AppDelegate.h"
#include "UITheme.h"
#include "AppRules.h"
#include "GameMode.h"
#include "CaretWord.h"
#include "TsfBridge.h"
#include <tlhelp32.h>
#include <commctrl.h>
#include <set>
#include "MessageDialog.h"
#pragma comment(lib, "comctl32.lib")

extern void OpenKeyResetHooks();

extern void OnAutoSwitchByIMEChanged();

static AppDelegate* _instance;

//see document in Engine.h
int vLanguage = 1;
int vInputType = 0;
int vFreeMark = 0;
int vFreeMarkPosition = 1; //"go dau tu do": mark keys can be typed anywhere in the word
int vCodeTable = 0;
int vCheckSpelling = 1;
int vUseModernOrthography = 1;
int vQuickTelex = 0;
#define DEFAULT_SWITCH_STATUS 0x5A00025A //default option + z
int vSwitchKeyStatus = DEFAULT_SWITCH_STATUS;
int vRestoreIfWrongSpelling = 1;
int vFixRecommendBrowser = 0;
int vUseMacro = 1;
int vUseMacroInEnglishMode = 1;
int vAutoCapsMacro = 0;
int vSendKeyStepByStep = 1;
int vUseSmartSwitchKey = 1;
int vUpperCaseFirstChar = 0;
int vTempOffSpelling = 0;
int vAllowConsonantZFWJ = 0;
int vMinorityNames = 0; //ethnic minority names: Krông Pắc, Chư Prông, M'Đrắk...
int vQuickStartConsonant = 0;
int vQuickEndConsonant = 0;
int vOtherLanguage = 1;
int vRememberCode = 1;
int vTempOffOpenKey = 0;
int vAutoSwitchByIME = 1; //auto turn off Vietnamese with Japanese IME
int vAutoRestoreVietnamese = 1; //turn Vietnamese on again when back to ENG / Latin
int vThemeMode = 0; //0: follow system, 1: light, 2: dark

int vUseGrayIcon = 0;
int vShowOnStartUp = 0;
int vRunWithWindows = 1;

int vSupportMetroApp = 1;
int vCreateDesktopShortcut = 0;
int vRunAsAdmin = 0;
int vCheckNewVersion = 0;
//beta feature
int vFixChromiumBrowser = 0; //new on version 2.0
int vRestoreWordHotKey = 0xFE0000FE;
int vSwitchMechanismHotKey = 0xFE0000FE;
int vFunctionKeyModifiers = 0xFE0009FE; //Ctrl + Shift
int vFunctionKeys = 0;
int vFunctionKeyCodeTable = 1;
int vTypingMechanism = 0;
int vWarnOtherIME = 1;

bool AppDelegate::isDialogMsg(MSG & msg) const {
	return (mainDialog != NULL && IsDialogMessage(mainDialog->getHwnd(), &msg)) ||
		(macroDialog != NULL && IsDialogMessage(macroDialog->getHwnd(), &msg)) || 
		(convertDialog != NULL && IsDialogMessage(convertDialog->getHwnd(), &msg)) || 
		(aboutDialog != NULL && IsDialogMessage(aboutDialog->getHwnd(), &msg));
}

AppDelegate::AppDelegate() {
	_instance = this;
}

AppDelegate * AppDelegate::getInstance() {
	return _instance;
}

int AppDelegate::run(HINSTANCE hInstance) {
	this->hInstance = hInstance;

	//init modern UI (fonts, light/dark theme): dialogs below use it
	APP_GET_DATA(vThemeMode, 0);
	ui::init();

	//check app has already run or not (an older version is closed)
	if (!checkOtherInstance()) {
		PostQuitMessage(0);
		return 0;
	}

	//init OpenKey Engine
	OpenKeyManager::initEngine();

	//typing mechanism: OpenKey keyboard (TSF) or normal keyboard (Hook)
	if (vTypingMechanism < 0) { //first run of this version: TSF if it was installed by the test version
		APP_SET_DATA(vTypingMechanism, tsfIsInstalled() ? 1 : 0);
	}
	tsfBridgeSetMechanism(vTypingMechanism == 1 && tsfIsInstalled() ? 1 : 0);
	if (vTypingMechanism == 1 && tsfIsInstalled())
		tsfActivate(true);
	//(and again whenever Windows goes back to the plain US keyboard: see tsfKeepActive)
	SetTimer(NULL, 0, 2000, [](HWND, UINT, UINT_PTR, DWORD) { tsfKeepActive(); });

	//theme setting is loaded again with all settings
	ui::onThemeSettingChanged();

	//create system tray
	SystemTrayHelper::createSystemTrayIcon(hInstance);
	SystemTrayHelper::updateData();
	PostMessage(SystemTrayHelper::getWindow(), WM_OPENKEY_ACTION, OPENKEY_ACTION_CHECK_TSF, 0);

	//create main control
	if (vShowOnStartUp)
		createMainDialog();
	MessageBeep(MB_OK);

	MSG msg;
	// Main message loop:
	while (GetMessage(&msg, nullptr, 0, 0))	{
		if (msg.message == WM_KEYDOWN) {
			OpenKeyManager::_lastKeyCode = (UINT16)msg.wParam;
		}
		if (!isDialogMsg(msg)) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}
	return 0;
}

void AppDelegate::createMainDialog() {
	if (mainDialog == NULL) {
		mainDialog = new MainControlDialog(hInstance, IDD_DIALOG_MAIN);
		mainDialog->show();
	} else {
		mainDialog->bringOnTop();
	}
}

void AppDelegate::closeDialog(BaseDialog * dialog) {
	dialog->closeDialog();
	if (mainDialog == dialog) {
		delete mainDialog;
		mainDialog = NULL;
	} else if (aboutDialog == dialog) {
		delete aboutDialog;
		aboutDialog = NULL;
	} else if (macroDialog == dialog) {
		delete macroDialog;
		macroDialog = NULL;
	} else if (convertDialog == dialog) {
		delete convertDialog;
		convertDialog = NULL;
	}
}

void AppDelegate::onInputMethodChangedFromHotKey() {
	APP_SET_DATA(vLanguage, vLanguage);
	if (mainDialog) {
		mainDialog->fillData();
	}
	SystemTrayHelper::updateData();
}

void AppDelegate::onDefaultConfig() {
	APP_SET_DATA(vLanguage, 1);
	APP_SET_DATA(vInputType, 0);
	vFreeMark = 0;
	APP_SET_DATA(vCodeTable, 0);
	APP_SET_DATA(vCheckSpelling, 1);
	APP_SET_DATA(vUseModernOrthography, 0);
	APP_SET_DATA(vQuickTelex, 0);
	APP_SET_DATA(vSwitchKeyStatus, DEFAULT_SWITCH_STATUS);
	APP_SET_DATA(vRestoreIfWrongSpelling, 1);
	APP_SET_DATA(vFixRecommendBrowser, 1);
	APP_SET_DATA(vUseMacro, 0);
	APP_SET_DATA(vUseMacroInEnglishMode, 0);
	APP_SET_DATA(vSendKeyStepByStep, 1);
	APP_SET_DATA(vUseSmartSwitchKey, 1);
	APP_SET_DATA(vUpperCaseFirstChar, 0);
	APP_SET_DATA(vAllowConsonantZFWJ, 0);
	APP_SET_DATA(vMinorityNames, 0);
	APP_SET_DATA(vTempOffSpelling, 0);

	APP_SET_DATA(vUseGrayIcon, 0);
	APP_SET_DATA(vShowOnStartUp, 1);
	APP_SET_DATA(vRunWithWindows, 1);

	APP_SET_DATA(vSupportMetroApp, 1);
	APP_SET_DATA(vRememberCode, 1);
	APP_SET_DATA(vOtherLanguage, 1);
	APP_SET_DATA(vTempOffOpenKey, 0);
	APP_SET_DATA(vAutoSwitchByIME, 1);
	APP_SET_DATA(vGameMode, 1);
	APP_SET_DATA(vEditAtCursor, 1);
	APP_SET_DATA(vThemeMode, 0);
	APP_SET_DATA(vAutoRestoreVietnamese, 1);
	APP_SET_DATA(vFreeMarkPosition, 1);
	APP_SET_DATA(vUseAppRules, 1);
	APP_SET_DATA(vFixChromiumBrowser, 0);
	APP_SET_DATA(vRestoreWordHotKey, 0xFE0000FE);
	APP_SET_DATA(vSwitchMechanismHotKey, 0xFE0000FE);
	APP_SET_DATA(vFunctionKeyModifiers, 0xFE0009FE);
	APP_SET_DATA(vFunctionKeys, 0);
	APP_SET_DATA(vFunctionKeyCodeTable, 1);
	APP_SET_DATA(vWarnOtherIME, 1);
	memcpy(vCustomInputKeys, vCustomInputPresets[0], sizeof(vCustomInputKeys));
	saveCustomInputKeys();

	if (mainDialog) {
		mainDialog->fillData();
	}
	SystemTrayHelper::updateData();
}

void AppDelegate::onToggleVietnamese() {
	APP_SET_DATA(vLanguage, vLanguage ? 0 : 1);
	if (mainDialog) {
		mainDialog->fillData();
	}
	
	if (vUseSmartSwitchKey) {
		string& exe = OpenKeyHelper::getLastAppExecuteName();
		setAppInputMethodStatus(exe, vLanguage | (vCodeTable << 1));
		saveSmartSwitchKeyData();
	}
}

void AppDelegate::onToggleCheckSpelling() {
	APP_SET_DATA(vCheckSpelling, vCheckSpelling ? 0 : 1);
	if (mainDialog) {
		mainDialog->fillData();
	}
	vSetCheckSpelling();
}

void AppDelegate::onToggleUseSmartSwitchKey() {
	APP_SET_DATA(vUseSmartSwitchKey, vUseSmartSwitchKey ? 0 : 1);
	if (mainDialog) {
		mainDialog->fillData();
	}
}

void AppDelegate::onToggleAutoSwitchByIME() {
	APP_SET_DATA(vAutoSwitchByIME, vAutoSwitchByIME ? 0 : 1);
	OnAutoSwitchByIMEChanged();
	if (mainDialog) {
		mainDialog->fillData();
	}
}

void AppDelegate::onToggleUseMacro() {
	APP_SET_DATA(vUseMacro, vUseMacro ? 0 : 1);
	if (mainDialog) {
		mainDialog->fillData();
	}
}

void AppDelegate::onMacroTable() {
	if (macroDialog == NULL) {
		macroDialog = new MacroDialog(hInstance, IDD_DIALOG_MACRO);
		macroDialog->show();
	} else {
		macroDialog->bringOnTop();
	}
}

void AppDelegate::onSettingsChangedOutside() {
	if (mainDialog) {
		mainDialog->fillData();
	}
}

void AppDelegate::onMacroDataChanged() {
	if (macroDialog) {
		macroDialog->fillData();
	}
}

void AppDelegate::onConvertTool() {
	if (convertDialog == NULL) {
		convertDialog = new ConvertToolDialog(hInstance, IDD_DIALOG_CONVERT_TOOL);
		convertDialog->show();
	} else {
		convertDialog->bringOnTop();
	}
}

void AppDelegate::onQuickConvert() {
	if (OpenKeyHelper::quickConvert()) {
		//alert when complete
		if (!convertToolDontAlertWhenCompleted) {
			TCHAR msg[256];
			LoadString(hInstance, IDS_STRING_CONVERT_COMPLETED, msg, 256);
			ui::messageBox(NULL, msg, _T("OpenKey"), MB_OK);
		}
	}
}

void AppDelegate::onInputType(const int & type) {
	APP_SET_DATA(vInputType, type);
	if (mainDialog) {
		mainDialog->fillData();
	}
}

void AppDelegate::onTableCode(const int & code) {
	APP_SET_DATA(vCodeTable, code);
	if (mainDialog) {
		mainDialog->fillData();
	}
	if (vRememberCode) {
		setAppInputMethodStatus(OpenKeyHelper::getFrontMostAppExecuteName(), vLanguage | (vCodeTable << 1));
		saveSmartSwitchKeyData();
	}
}

void AppDelegate::onControlPanel() {
	createMainDialog();
}

void AppDelegate::onOpenKeyAbout() {
	if (aboutDialog == NULL) {
		aboutDialog = new AboutDialog(hInstance, IDD_ABOUTBOX);
		aboutDialog->show();
	} else {
		aboutDialog->bringOnTop();
	}
}

/*---------------- typing mechanism ----------------*/
void AppDelegate::setTypingMechanism(const int& mechanism, HWND owner) {
	if (mechanism == 1) {
		if (!tsfIsInstalled()) {
			//first time: register the text service (administrator rights, one UAC prompt)
			if (!tsfInstall(owner)) {
				ui::messageBox(owner, L"Chưa cài được bộ gõ TSF. Cần cho phép quyền Admin, và hai tệp OpenKeyTSF64.dll, OpenKeyTSF32.dll phải nằm cùng thư mục với OpenKey.",
					L"OpenKey", MB_OK | MB_ICONWARNING);
				if (mainDialog) mainDialog->fillData();
				return;
			}
			tsfActivate(true);
			APP_SET_DATA(vTypingMechanism, 1);
			tsfBridgeSetMechanism(1);
			blockWindowsLayoutHotkey();
			ui::messageBox(owner, L"Đã chuyển sang cơ chế TSF.\n\nOpenKey đã thêm bàn phím \"OpenKey\" vào mục ENG (không cần thêm ngôn ngữ tiếng Việt) và bật nó. "
				L"Phím Ctrl + Shift đổi bàn phím của Windows đã được tắt để không đổi nhầm sang bàn phím US (bật lại được trong mục Bộ gõ). "
				L"Từ giờ chuyển qua lại Hook / TSF không cần quyền Admin nữa (có thể đặt phím tắt trong mục Phím tắt).\n\n"
				L"Ứng dụng đang mở cần khởi động lại để dùng TSF. Ứng dụng không hỗ trợ TSF vẫn tự dùng Hook.",
				L"OpenKey", MB_OK | MB_ICONINFORMATION);
		} else {
			if (!tsfRegisteredForThisApp() &&
				ui::messageBox(owner, L"Bàn phím OpenKey (TSF) đang dùng bộ gõ của một thư mục OpenKey khác (có thể là bản cũ).\n\n"
					L"Cập nhật để dùng bộ gõ TSF của bản này? Cần quyền Admin.", L"OpenKey", MB_YESNO | MB_ICONQUESTION) == IDYES) {
				if (!tsfInstall(owner))
					ui::messageBox(owner, L"Chưa cập nhật được bộ gõ TSF (cần cho phép quyền Admin).", L"OpenKey", MB_OK | MB_ICONWARNING);
			}
			tsfActivate(true);
			APP_SET_DATA(vTypingMechanism, 1);
			tsfBridgeSetMechanism(1);
		}
	} else {
		//the OpenKey keyboard stays (no need of the US keyboard): the text service does nothing
		APP_SET_DATA(vTypingMechanism, 0);
		tsfBridgeSetMechanism(0);
	}
	if (mainDialog) mainDialog->fillData();
	SystemTrayHelper::updateData();
}

void AppDelegate::uninstallTsf(HWND owner) {
	if (!tsfIsInstalled())
		return;
	if (ui::messageBox(owner, L"Gỡ bàn phím \"OpenKey\" (TSF) khỏi Windows và quay về cơ chế Hook?\n\nCần cho phép quyền Admin.",
		L"OpenKey", MB_YESNO | MB_ICONQUESTION) != IDYES)
		return;
	tsfBridgeSetMechanism(0);
	if (usLayoutHidden())
		setUsLayoutHidden(false); //English (United States) needs a keyboard again
	tsfActivate(false);
	if (tsfUninstall(owner)) {
		APP_SET_DATA(vTypingMechanism, 0);
		if (OpenKeyHelper::getRegInt(_T("vLayoutHotkeyHandled"), 0)) { //Windows default again
			setWindowsLayoutHotkeyOff(false);
			OpenKeyHelper::setRegInt(_T("vLayoutHotkeyHandled"), 0);
		}
		ui::messageBox(owner, L"Đã gỡ bộ gõ TSF.", L"OpenKey", MB_OK | MB_ICONINFORMATION);
	} else {
		ui::messageBox(owner, L"Chưa gỡ được bộ gõ TSF (cần cho phép quyền Admin).", L"OpenKey", MB_OK | MB_ICONWARNING);
	}
	if (mainDialog) mainDialog->fillData();
	SystemTrayHelper::updateData();
}

//Windows switches between the "US" and "OpenKey" keyboards with Ctrl + Shift: OpenKey changes mechanism by itself,
//and Ctrl + Shift hot keys of OpenKey switch the keyboard too. Turned off once (the user can turn it on again).
void AppDelegate::blockWindowsLayoutHotkey() {
	if (OpenKeyHelper::getRegInt(_T("vLayoutHotkeyHandled"), 0))
		return;
	OpenKeyHelper::setRegInt(_T("vLayoutHotkeyHandled"), 1);
	if (windowsLayoutHotkeyIsCtrlShift())
		setWindowsLayoutHotkeyOff(true);
}

void AppDelegate::checkTsf() {
	if (!tsfIsInstalled())
		return;
	blockWindowsLayoutHotkey();
	if (tsfRegisteredForThisApp())
		return;
	if (ui::messageBox(NULL, L"Bàn phím OpenKey (TSF) đang dùng bộ gõ của một thư mục OpenKey khác (có thể là bản cũ), "
		L"nên các tính năng mới (phím khôi phục từ...) chưa dùng được trong TSF.\n\n"
		L"Cập nhật để dùng bộ gõ TSF của bản này? Cần quyền Admin. Ứng dụng đang mở cần khởi động lại sau khi cập nhật.",
		L"OpenKey", MB_YESNO | MB_ICONQUESTION | MB_SETFOREGROUND) != IDYES)
		return;
	if (tsfInstall(NULL)) {
		if (vTypingMechanism == 1) tsfActivate(true);
		ui::messageBox(NULL, L"Đã cập nhật bộ gõ TSF. Hãy khởi động lại các ứng dụng đang mở để dùng bản mới.", L"OpenKey", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
	} else {
		ui::messageBox(NULL, L"Chưa cập nhật được bộ gõ TSF (cần cho phép quyền Admin).", L"OpenKey", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
	}
}

/*---------------- hot keys (WM_OPENKEY_ACTION) ----------------*/
static void setLanguage(AppDelegate* app, const int& language) {
	if (vLanguage != language)
		app->onToggleVietnamese();
	SystemTrayHelper::updateData();
}

void AppDelegate::onAction(const int& action) {
	switch (action) {
	case OPENKEY_ACTION_SWITCH_MECHANISM:
		setTypingMechanism(vTypingMechanism == 1 && tsfIsInstalled() ? 0 : 1);
		return;
	case OPENKEY_ACTION_MECHANISM_HOOK:
	case OPENKEY_ACTION_MECHANISM_TSF:
		setTypingMechanism(action == OPENKEY_ACTION_MECHANISM_TSF ? 1 : 0);
		return;
	case OPENKEY_ACTION_CHECK_OTHER_IME:
		checkOtherInputMethods();
		return;
	case OPENKEY_ACTION_CHECK_TSF:
		checkTsf();
		return;
	}
	switch (action - OPENKEY_ACTION_F1 + 1) { //function key number
	case 1: setLanguage(this, 1); break;
	case 2: setLanguage(this, 0); break;
	case 3: onTableCode(0); SystemTrayHelper::updateData(); break;
	case 4: onTableCode(vFunctionKeyCodeTable); SystemTrayHelper::updateData(); break;
	case 5: onControlPanel(); break;
	case 6: onConvertTool(); break;
	case 7: onQuickConvert(); break;
	case 8: onMacroTable(); break;
	case 9: onToggleUseMacro(); SystemTrayHelper::updateData(); break;
	case 10: onToggleCheckSpelling(); SystemTrayHelper::updateData(); break;
	case 11: onToggleUseSmartSwitchKey(); SystemTrayHelper::updateData(); break;
	case 12:
		OpenKeyResetHooks();
		MessageBeep(MB_OK);
		break;
	}
}

/*---------------- other OpenKey instance ----------------*/
static ULONGLONG fileVersionOf(const wstring& path) {
	DWORD dummy;
	DWORD size = GetFileVersionInfoSizeW(path.c_str(), &dummy);
	if (size == 0) return 0;
	std::vector<BYTE> data(size);
	if (!GetFileVersionInfoW(path.c_str(), 0, size, &data[0])) return 0;
	VS_FIXEDFILEINFO* info = NULL;
	UINT len = 0;
	if (!VerQueryValueW(&data[0], L"\\", (LPVOID*)&info, &len) || info == NULL || info->dwSignature != 0xfeef04bd) return 0;
	return ((ULONGLONG)info->dwFileVersionMS << 32) | info->dwFileVersionLS;
}

static wstring versionText(const ULONGLONG& v) {
	wchar_t buffer[64];
	swprintf_s(buffer, L"%u.%u.%u", (unsigned)(v >> 48), (unsigned)((v >> 32) & 0xFFFF), (unsigned)((v >> 16) & 0xFFFF));
	return buffer;
}

static ULONGLONG fileTimeOf(const wstring& path) {
	WIN32_FILE_ATTRIBUTE_DATA data;
	if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) return 0;
	return ((ULONGLONG)data.ftLastWriteTime.dwHighDateTime << 32) | data.ftLastWriteTime.dwLowDateTime;
}

static wstring processPath(HANDLE process) {
	wchar_t path[MAX_PATH * 2];
	DWORD size = MAX_PATH * 2;
	if (!QueryFullProcessImageNameW(process, 0, path, &size)) return L"";
	return wstring(path, size);
}

bool AppDelegate::checkOtherInstance() {
	HWND previous = FindWindow(APP_CLASS, NULL);
	if (previous != NULL && wcsstr(GetCommandLineW(), L"--restart") != NULL) {
		//restarted by OpenKey itself (administrator mode): wait until the old process is closed
		for (int i = 0; i < 50 && previous != NULL; i++) {
			Sleep(100);
			previous = FindWindow(APP_CLASS, NULL);
		}
	}
	if (previous == NULL)
		return true;
	DWORD pid = 0;
	GetWindowThreadProcessId(previous, &pid);
	HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
	if (process == NULL)
		process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
	wstring otherPath = process ? processPath(process) : L"";
	wchar_t myPathBuffer[MAX_PATH * 2];
	DWORD n = GetModuleFileNameW(NULL, myPathBuffer, MAX_PATH * 2);
	wstring myPath(myPathBuffer, n);
	ULONGLONG otherVersion = otherPath.empty() ? 0 : fileVersionOf(otherPath);
	ULONGLONG myVersion = fileVersionOf(myPath);
	//older: lower version, or the same version built earlier (other folder)
	bool older = !otherPath.empty() && otherVersion != 0 && myVersion != 0 &&
		(otherVersion < myVersion ||
		 (otherVersion == myVersion && _wcsicmp(otherPath.c_str(), myPath.c_str()) != 0 && fileTimeOf(otherPath) < fileTimeOf(myPath)));
	if (!older) {
		//same or newer version: show it
		if (process) CloseHandle(process);
		MessageBeep(MB_OK);
		SendMessage(previous, WM_USER + 2019, 0, 0);
		return false;
	}
	wstring message = L"Đang có OpenKey " + versionText(otherVersion) + L" chạy, cũ hơn bản bạn vừa mở (" + versionText(myVersion) +
		L").\n\nOpenKey sẽ tắt bản cũ và chạy bản mới.\n\nBản cũ: " + otherPath + L"\nBản mới: " + myPath;
	if (ui::messageBox(NULL, message.c_str(), L"OpenKey", MB_OKCANCEL | MB_ICONINFORMATION | MB_SETFOREGROUND) != IDOK) {
		CloseHandle(process);
		return false;
	}
	//remove its tray icon (a killed process leaves it until the mouse goes over it)
	NOTIFYICONDATAW nid = { sizeof(nid) };
	nid.hWnd = previous;
	nid.uID = 100; //TRAY_ICONUID
	bool killed = false;
	if (TerminateProcess(process, 0)) {
		WaitForSingleObject(process, 5000);
		Shell_NotifyIconW(NIM_DELETE, &nid);
		killed = true;
	}
	CloseHandle(process);
	if (!killed) {
		ui::messageBox(NULL, L"Không tắt được bản OpenKey cũ (có thể nó đang chạy với quyền Admin). Hãy tắt nó rồi mở lại bản mới.",
			L"OpenKey", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
		return false;
	}
	return true;
}

/*---------------- other Vietnamese input methods ----------------*/
struct OtherInputMethod {
	const wchar_t* prefix; //executable name, lower case
	const wchar_t* name;
};
static const OtherInputMethod OTHER_INPUT_METHODS[] = {
	{ L"evkey", L"EVKey" },
	{ L"unikey", L"UniKey" },
	{ L"gotiengviet", L"GoTiengViet" },
	{ L"vietkey", L"Vietkey" },
	{ L"vpskeys", L"VPSKeys" },
	{ L"winvnkey", L"WinVNKey" },
	{ L"labankey", L"Laban Key" },
};
static std::set<DWORD> _warnedProcesses;

void AppDelegate::checkOtherInputMethods() {
	if (!vWarnOtherIME || otherImeDialogShown)
		return;
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE)
		return;
	std::vector<DWORD> pids;
	wstring names;
	std::set<DWORD> running;
	PROCESSENTRY32W entry = { sizeof(entry) };
	for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry)) {
		wstring exe = entry.szExeFile;
		for (wchar_t& c : exe) c = towlower(c);
		for (const OtherInputMethod& ime : OTHER_INPUT_METHODS) {
			if (exe.compare(0, wcslen(ime.prefix), ime.prefix) != 0) continue;
			running.insert(entry.th32ProcessID);
			if (_warnedProcesses.count(entry.th32ProcessID) == 0) {
				pids.push_back(entry.th32ProcessID);
				if (names.find(ime.name) == wstring::npos) names += (names.empty() ? L"" : L", ") + wstring(ime.name);
			}
			break;
		}
	}
	CloseHandle(snapshot);
	//forget closed processes (an id can be used again)
	for (auto it = _warnedProcesses.begin(); it != _warnedProcesses.end();)
		it = running.count(*it) ? std::next(it) : _warnedProcesses.erase(it);
	if (pids.empty())
		return;
	for (DWORD pid : pids) _warnedProcesses.insert(pid);

	ui::MessageOptions dialog;
	dialog.icon = ui::MSG_WARNING;
	dialog.heading = L"Phát hiện bộ gõ tiếng Việt khác đang chạy";
	dialog.text = names + L" đang chạy cùng lúc với OpenKey. Hai bộ gõ cùng chạy sẽ làm chữ bị gõ sai, lặp dấu hoặc nhảy chữ.\n\n"
		L"Bạn nên tắt " + names + L" khi dùng OpenKey.";
	dialog.footer = L"Có thể bật lại thông báo này trong Cài đặt > Hệ thống.";
	dialog.buttons = { { 100, L"Tắt ngay", true }, { 101, L"Không báo lại", false }, { IDCANCEL, L"Để sau", false } };
	dialog.cancelId = IDCANCEL;
	otherImeDialogShown = true;
	int button = ui::showMessage(NULL, dialog);
	otherImeDialogShown = false;
	if (button == 100) {
		wstring failed;
		for (DWORD pid : pids) {
			HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
			bool ok = process != NULL && TerminateProcess(process, 0);
			if (ok) WaitForSingleObject(process, 3000);
			if (process) CloseHandle(process);
			if (!ok) failed = names;
		}
		if (!failed.empty())
			ui::messageBox(NULL, (L"Không tắt được " + failed + L" (có thể nó đang chạy với quyền Admin). Hãy chạy OpenKey với quyền Admin hoặc tắt nó thủ công.").c_str(),
				L"OpenKey", MB_OK | MB_ICONWARNING);
	} else if (button == 101) {
		APP_SET_DATA(vWarnOtherIME, 0);
		if (mainDialog) mainDialog->fillData();
	}
}

void AppDelegate::onOpenKeyExit() {
	OpenKeyManager::freeEngine();
	SystemTrayHelper::removeSystemTray();
	PostQuitMessage(0);
}
