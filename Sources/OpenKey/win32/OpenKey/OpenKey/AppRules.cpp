/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Per application settings ("Cài đặt theo ứng dụng").
-----------------------------------------------------------*/
#include "AppRules.h"
#include "AppDelegate.h"

int vUseAppRules = 1;
vector<AppRule> vAppRules;

//state while a rule is applied: settings to restore when leaving the window
static bool _ruleActive = false;
static int _activeRule = -1;
static int _savedLanguage = 0, _savedCodeTable = 0, _savedInputType = 0;

static wstring lowerOf(wstring s) {
	if (!s.empty()) CharLowerBuffW(&s[0], (DWORD)s.size());
	return s;
}

static wstring trim(const wstring& s) {
	size_t a = s.find_first_not_of(L" \t");
	if (a == wstring::npos) return L"";
	size_t b = s.find_last_not_of(L" \t");
	return s.substr(a, b - a + 1);
}

/*---------------- storage: one rule per line, fields separated by TAB ----------------*/
void appRulesSave() {
	wstring data;
	for (AppRule& r : vAppRules) {
		wchar_t nums[64];
		wsprintfW(nums, L"\t%d\t%d\t%d", r.language, r.codeTable, r.inputType);
		data += r.exe + L"\t" + r.title + nums + L"\n";
	}
	OpenKeyHelper::setRegBinary(_T("appRules"), (const BYTE*)data.c_str(), (int)((data.size() + 1) * sizeof(wchar_t)));
}

void appRulesLoad() {
	vAppRules.clear();
	DWORD size = 0;
	BYTE* raw = OpenKeyHelper::getRegBinary(_T("appRules"), size);
	if (raw == NULL || size < sizeof(wchar_t)) return;
	wstring data((const wchar_t*)raw, size / sizeof(wchar_t));
	size_t start = 0;
	while (start < data.size()) {
		size_t end = data.find(L'\n', start);
		if (end == wstring::npos) end = data.size();
		wstring line = data.substr(start, end - start);
		start = end + 1;
		vector<wstring> f;
		size_t p = 0;
		while (true) {
			size_t t = line.find(L'\t', p);
			f.push_back(line.substr(p, t == wstring::npos ? wstring::npos : t - p));
			if (t == wstring::npos) break;
			p = t + 1;
		}
		if (f.size() < 5 || f[0].empty() || f[0][0] == 0) continue;
		AppRule r;
		r.exe = lowerOf(f[0]);
		r.title = f[1];
		r.language = _wtoi(f[2].c_str());
		r.codeTable = _wtoi(f[3].c_str());
		r.inputType = _wtoi(f[4].c_str());
		vAppRules.push_back(r);
	}
}

/*---------------- matching ----------------*/
static bool wildcardMatch(const wchar_t* p, const wchar_t* s) {
	//iterative * and ? matching (case already lowered)
	const wchar_t* star = NULL, *ss = s;
	while (*s) {
		if (*p == L'?' || *p == *s) { p++; s++; }
		else if (*p == L'*') { star = p++; ss = s; }
		else if (star) { p = star + 1; s = ++ss; }
		else return false;
	}
	while (*p == L'*') p++;
	return *p == 0;
}

bool appRuleMatchTitle(const wstring& patterns, const wstring& title) {
	wstring t = lowerOf(title);
	size_t start = 0;
	while (start <= patterns.size()) {
		size_t end = patterns.find(L';', start);
		wstring one = trim(patterns.substr(start, end == wstring::npos ? wstring::npos : end - start));
		start = (end == wstring::npos) ? patterns.size() + 1 : end + 1;
		if (one.empty()) continue;
		if (wildcardMatch(lowerOf(one).c_str(), t.c_str())) return true;
	}
	return false;
}

wstring appRuleExeOfWindow(HWND hWnd) {
	DWORD pid = 0;
	GetWindowThreadProcessId(hWnd, &pid);
	wstring name;
	HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
	if (h) {
		wchar_t path[MAX_PATH];
		DWORD len = MAX_PATH;
		if (QueryFullProcessImageNameW(h, 0, path, &len)) {
			name = path;
			size_t slash = name.find_last_of(L"\\/");
			if (slash != wstring::npos) name = name.substr(slash + 1);
		}
		CloseHandle(h);
	}
	return lowerOf(name);
}

bool appRulesActive() {
	return _ruleActive;
}

bool appRulesUseTitle() {
	if (!vUseAppRules) return false;
	for (AppRule& r : vAppRules)
		if (!trim(r.title).empty()) return true;
	return false;
}

//rules with a title pattern win over rules for the whole application
static int findRule(HWND hWnd) {
	if (hWnd == NULL || vAppRules.empty()) return -1;
	wstring exe = appRuleExeOfWindow(hWnd);
	if (exe.empty()) return -1;
	wchar_t titleBuffer[512] = { 0 };
	GetWindowTextW(hWnd, titleBuffer, 512);
	int appWide = -1;
	for (size_t i = 0; i < vAppRules.size(); i++) {
		AppRule& r = vAppRules[i];
		if (r.exe != exe) continue;
		if (trim(r.title).empty()) {
			if (appWide < 0) appWide = (int)i;
		} else if (appRuleMatchTitle(r.title, titleBuffer)) {
			return (int)i;
		}
	}
	return appWide;
}

/*---------------- apply ----------------*/
static void updateUI(const bool& languageChanged) {
	if (languageChanged) {
		AppDelegate::getInstance()->onInputMethodChangedFromHotKey();	//saves language, updates tray & main window
	} else {
		SystemTrayHelper::updateData();
		AppDelegate::getInstance()->onSettingsChangedOutside();
	}
	startNewSession();
}

static void restoreSettings() {
	if (!_ruleActive) return;
	AppRule* r = (_activeRule >= 0 && _activeRule < (int)vAppRules.size()) ? &vAppRules[_activeRule] : NULL;
	bool languageChanged = false;
	//restore only what the rule changed (rules may have been edited meanwhile: restore everything then)
	if ((!r || r->language != APP_RULE_DEFAULT) && vLanguage != _savedLanguage) {
		vLanguage = _savedLanguage;
		languageChanged = true;
	}
	if (!r || r->codeTable != APP_RULE_DEFAULT) vCodeTable = _savedCodeTable;
	if (!r || r->inputType != APP_RULE_DEFAULT) vInputType = _savedInputType;
	_ruleActive = false;
	_activeRule = -1;
	updateUI(languageChanged);
}

bool appRulesApply(HWND hWnd) {
	int index = vUseAppRules ? findRule(hWnd) : -1;
	if (index < 0) {
		restoreSettings();
		return false;
	}
	if (_ruleActive && _activeRule == index)
		return true; //same rule: keep (user may have switched V/E manually inside this window)
	if (_ruleActive)
		restoreSettings(); //another rule: go back to the user settings first
	_savedLanguage = vLanguage;
	_savedCodeTable = vCodeTable;
	_savedInputType = vInputType;
	_ruleActive = true;
	_activeRule = index;

	AppRule& r = vAppRules[index];
	bool languageChanged = false;
	if (r.language != APP_RULE_DEFAULT && vLanguage != r.language) {
		vLanguage = r.language;
		languageChanged = true;
	}
	if (r.codeTable != APP_RULE_DEFAULT) vCodeTable = r.codeTable;
	if (r.inputType != APP_RULE_DEFAULT) vInputType = r.inputType;
	updateUI(languageChanged);
	return true;
}

void appRulesRefresh() {
	//force re-apply: rules may have changed
	if (_ruleActive) restoreSettings();
	HWND fg = GetForegroundWindow();
	DWORD pid = 0;
	GetWindowThreadProcessId(fg, &pid);
	if (pid != GetCurrentProcessId()) appRulesApply(fg);
}
