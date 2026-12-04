/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.

Import macros (gõ tắt) from other Vietnamese input methods: EVKey, UniKey.

EVKey  (evkmacro.txt): UTF-8 with BOM, first line is a marker line "\x03<<...>>\x03",
                       then one macro per line: "name||content". Emoji are saved as
                       CESU-8 (each UTF-16 surrogate encoded separately).
UniKey (ukmacro.txt):  first line is a comment ";...", then "name:content".
-----------------------------------------------------------*/
#include "MacroImport.h"
#include <TlHelp32.h>
#include <commdlg.h>
#include <fstream>
#include <set>

struct MacroSource {
	wstring program;	//EVKey / UniKey
	wstring path;		//macro file
};

struct MacroEntry {
	wstring name, content;
};

static bool fileExists(const wstring& path) {
	DWORD attr = GetFileAttributesW(path.c_str());
	return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

static wstring folderOf(const wstring& path) {
	size_t pos = path.find_last_of(L"\\/");
	return pos == wstring::npos ? L"" : path.substr(0, pos);
}

static wstring lowerOf(wstring s) {
	if (!s.empty()) CharLowerBuffW(&s[0], (DWORD)s.size());
	return s;
}

static void addSource(vector<MacroSource>& list, const wstring& program, const wstring& file) {
	if (!fileExists(file)) return;
	wstring key = lowerOf(file);
	for (MacroSource& s : list)
		if (lowerOf(s.path) == key) return;
	list.push_back({ program, file });
}

//macro file name in a program folder
static void addProgramFolder(vector<MacroSource>& list, const wstring& folder, const wstring& exeName = L"") {
	if (folder.empty()) return;
	wstring exe = lowerOf(exeName);
	bool isUniKey = exe.find(L"unikey") != wstring::npos;
	bool isEVKey = exe.find(L"evkey") != wstring::npos;
	if (!isUniKey) addSource(list, L"EVKey", folder + L"\\evkmacro.txt");
	if (!isEVKey) addSource(list, L"UniKey", folder + L"\\ukmacro.txt");
}

static vector<MacroSource> findMacroSources() {
	vector<MacroSource> list;

	//1. running EVKey / UniKey
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snap != INVALID_HANDLE_VALUE) {
		PROCESSENTRY32W pe = { sizeof(pe) };
		if (Process32FirstW(snap, &pe)) {
			do {
				wstring name = lowerOf(pe.szExeFile);
				if (name.find(L"evkey") == 0 || name.find(L"unikey") == 0) {
					HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
					if (h) {
						wchar_t path[MAX_PATH];
						DWORD size = MAX_PATH;
						if (QueryFullProcessImageNameW(h, 0, path, &size))
							addProgramFolder(list, folderOf(path), name);
						CloseHandle(h);
					}
				}
			} while (Process32NextW(snap, &pe));
		}
		CloseHandle(snap);
	}

	//2. auto start entries
	HKEY roots[2] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
	for (HKEY root : roots) {
		HKEY key;
		if (RegOpenKeyExW(root, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &key) != ERROR_SUCCESS)
			continue;
		wchar_t valueName[256], data[MAX_PATH * 2];
		for (DWORD i = 0;; i++) {
			DWORD nameSize = 256, dataSize = sizeof(data), type = 0;
			if (RegEnumValueW(key, i, valueName, &nameSize, NULL, &type, (BYTE*)data, &dataSize) != ERROR_SUCCESS) break;
			if (type != REG_SZ && type != REG_EXPAND_SZ) continue;
			wstring cmd = data;
			wstring lower = lowerOf(cmd);
			if (lower.find(L"evkey") == wstring::npos && lower.find(L"unikey") == wstring::npos) continue;
			if (!cmd.empty() && cmd[0] == L'"') {
				size_t end = cmd.find(L'"', 1);
				cmd = cmd.substr(1, end == wstring::npos ? wstring::npos : end - 1);
			} else {
				size_t exePos = lower.find(L".exe");
				if (exePos != wstring::npos) cmd = cmd.substr(0, exePos + 4);
			}
			size_t slash = cmd.find_last_of(L"\\/");
			addProgramFolder(list, folderOf(cmd), slash == wstring::npos ? cmd : cmd.substr(slash + 1));
		}
		RegCloseKey(key);
	}

	//3. common install folders on all fixed drives
	static LPCWSTR folders[] = {
		L"Program Files\\EVKey", L"Program Files (x86)\\EVKey", L"Program File\\EVKey", L"EVKey",
		L"Program Files\\UniKey", L"Program Files (x86)\\UniKey", L"Program File\\UniKey", L"UniKey",
	};
	DWORD drives = GetLogicalDrives();
	for (int d = 0; d < 26; d++) {
		if (!(drives & (1 << d))) continue;
		wchar_t root[4] = { (wchar_t)(L'A' + d), L':', L'\\', 0 };
		if (GetDriveTypeW(root) != DRIVE_FIXED) continue;
		for (LPCWSTR f : folders)
			addProgramFolder(list, wstring(root) + f, f);
	}
	return list;
}

/**
 * Decode UTF-8, also accepting CESU-8 (surrogates encoded as 3-byte sequences)
 */
static wstring decodeUtf8(const string& bytes) {
	wstring out;
	size_t i = 0, n = bytes.size();
	if (n >= 3 && (BYTE)bytes[0] == 0xEF && (BYTE)bytes[1] == 0xBB && (BYTE)bytes[2] == 0xBF) i = 3;
	while (i < n) {
		BYTE c = (BYTE)bytes[i];
		if (c < 0x80) {
			out += (wchar_t)c; i++;
		} else if ((c & 0xE0) == 0xC0 && i + 1 < n) {
			out += (wchar_t)(((c & 0x1F) << 6) | (bytes[i + 1] & 0x3F)); i += 2;
		} else if ((c & 0xF0) == 0xE0 && i + 2 < n) {
			//also covers CESU-8 surrogates (ED A0..BF xx), which become valid UTF-16 pairs
			out += (wchar_t)(((c & 0x0F) << 12) | ((bytes[i + 1] & 0x3F) << 6) | (bytes[i + 2] & 0x3F)); i += 3;
		} else if ((c & 0xF8) == 0xF0 && i + 3 < n) {
			DWORD cp = ((c & 0x07) << 18) | ((bytes[i + 1] & 0x3F) << 12) | ((bytes[i + 2] & 0x3F) << 6) | (bytes[i + 3] & 0x3F);
			cp -= 0x10000;
			out += (wchar_t)(0xD800 + (cp >> 10));
			out += (wchar_t)(0xDC00 + (cp & 0x3FF));
			i += 4;
		} else {
			out += L'?'; i++;
		}
	}
	return out;
}

static vector<MacroEntry> readMacroFile(const MacroSource& source) {
	vector<MacroEntry> list;
	std::ifstream file(source.path.c_str(), std::ios::binary);
	if (!file.is_open()) return list;
	string bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
	wstring text = decodeUtf8(bytes);

	bool evkey = (source.program == L"EVKey");
	size_t start = 0;
	bool firstLine = true;
	while (start <= text.size()) {
		size_t end = text.find(L'\n', start);
		wstring line = text.substr(start, end == wstring::npos ? wstring::npos : end - start);
		start = (end == wstring::npos) ? text.size() + 1 : end + 1;
		if (!line.empty() && line.back() == L'\r') line.pop_back();
		if (firstLine) {
			firstLine = false;
			//EVKey marker line / UniKey comment line
			if ((!line.empty() && line[0] == 0x03) || line.find(L"<<") != wstring::npos || (!line.empty() && line[0] == L';'))
				continue;
		}
		if (line.empty()) continue;
		size_t sep = evkey ? line.find(L"||") : line.find(L':', 1);
		if (sep == wstring::npos || sep == 0) continue;
		MacroEntry e;
		e.name = line.substr(0, sep);
		e.content = line.substr(sep + (evkey ? 2 : 1));
		if (e.name.empty() || e.content.empty()) continue;
		list.push_back(e);
	}
	return list;
}

static bool chooseFile(HWND owner, MacroSource& source) {
	wchar_t file[MAX_PATH] = { 0 };
	OPENFILENAMEW ofn = { sizeof(ofn) };
	ofn.hwndOwner = owner;
	ofn.lpstrFile = file;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrFilter = L"Gõ tắt EVKey / UniKey (evkmacro.txt, ukmacro.txt)\0evkmacro.txt;ukmacro.txt;*.txt\0Tất cả (*.*)\0*.*\0";
	ofn.lpstrTitle = L"Chọn file gõ tắt của EVKey hoặc UniKey";
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
	if (!GetOpenFileNameW(&ofn)) return false;
	source.path = file;
	//detect format by content
	std::ifstream f(file, std::ios::binary);
	string head(512, '\0');
	f.read(&head[0], 512);
	head.resize((size_t)f.gcount());
	source.program = (head.find("||") != string::npos) ? L"EVKey" : L"UniKey";
	return true;
}

//safe UTF-16 -> UTF-8 (invalid characters are replaced instead of throwing)
static string toUtf8(const wstring& s) {
	if (s.empty()) return string();
	int size = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), NULL, 0, NULL, NULL);
	string out(size, '\0');
	WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], size, NULL, NULL);
	return out;
}

static void saveMacros() {
	vector<Byte> data;
	getMacroSaveData(data);
	OpenKeyHelper::setRegBinary(_T("macroData"), data.data(), (int)data.size());
}

#define ID_CHOOSE_FILE 500

//disable sources without macros
static HRESULT CALLBACK sourceDialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, LONG_PTR data) {
	if (msg == TDN_CREATED) {
		vector<int>* disabled = (vector<int>*)data;
		for (int id : *disabled)
			SendMessage(hwnd, TDM_ENABLE_RADIO_BUTTON, id, FALSE);
	}
	return S_OK;
}

/**
 * Let the user choose which program to import from (EVKey and UniKey may both be installed)
 * Return false if the user cancelled.
 */
static bool chooseSource(HWND owner, MacroSource& source, vector<MacroEntry>& entries) {
	vector<MacroSource> sources = findMacroSources();
	vector<vector<MacroEntry>> allEntries;
	vector<wstring> labels;
	vector<TASKDIALOG_BUTTON> radios;
	vector<int> disabled;
	int defaultId = ID_CHOOSE_FILE;

	for (size_t i = 0; i < sources.size(); i++) {
		allEntries.push_back(readMacroFile(sources[i]));
		wchar_t label[MAX_PATH + 128];
		if (allEntries[i].empty())
			wsprintfW(label, L"%s  (trống)\n%s", sources[i].program.c_str(), sources[i].path.c_str());
		else
			wsprintfW(label, L"%s  -  %d từ gõ tắt\n%s", sources[i].program.c_str(), (int)allEntries[i].size(), sources[i].path.c_str());
		labels.push_back(label);
	}
	labels.push_back(L"Chọn file khác...\nTự chọn file evkmacro.txt (EVKey) hoặc ukmacro.txt (UniKey)");
	for (size_t i = 0; i < sources.size(); i++) {
		radios.push_back({ (int)(100 + i), labels[i].c_str() });
		if (allEntries[i].empty()) disabled.push_back((int)(100 + i));
		else if (defaultId == ID_CHOOSE_FILE) defaultId = (int)(100 + i);
	}
	radios.push_back({ ID_CHOOSE_FILE, labels.back().c_str() });

	TASKDIALOG_BUTTON buttons[] = { { IDOK, L"Tiếp tục" } };
	TASKDIALOGCONFIG config = { sizeof(config) };
	config.hwndParent = owner;
	config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
	config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
	config.pszWindowTitle = L"Nhập gõ tắt";
	config.pszMainIcon = TD_INFORMATION_ICON;
	config.pszMainInstruction = L"Nhập gõ tắt từ bộ gõ khác";
	config.pszContent = sources.empty()
		? L"Không tự tìm thấy EVKey hoặc UniKey trên máy. Bạn có thể tự chọn file gõ tắt."
		: L"Chọn nơi muốn lấy bảng gõ tắt:";
	config.cButtons = 1;
	config.pButtons = buttons;
	config.nDefaultButton = IDOK;
	config.cRadioButtons = (UINT)radios.size();
	config.pRadioButtons = radios.data();
	config.nDefaultRadioButton = defaultId;
	config.pfCallback = sourceDialogProc;
	config.lpCallbackData = (LONG_PTR)&disabled;

	int button = 0, radio = 0;
	if (FAILED(TaskDialogIndirect(&config, &button, &radio, NULL)) || button != IDOK)
		return false;

	if (radio >= 100 && radio < 100 + (int)sources.size()) {
		source = sources[radio - 100];
		entries = allEntries[radio - 100];
		return true;
	}
	//choose a file
	if (!chooseFile(owner, source)) return false;
	entries = readMacroFile(source);
	if (entries.empty()) {
		MessageBoxW(owner, L"File này không có từ gõ tắt nào OpenKey đọc được.", L"Nhập gõ tắt", MB_ICONWARNING);
		return false;
	}
	return true;
}

bool importMacrosFromOtherIME(HWND owner) {
	MacroSource source;
	vector<MacroEntry> entries;
	if (!chooseSource(owner, source, entries)) return false;
	wchar_t msg[1024];

	//all names start with "." ?
	bool allDot = true;
	for (MacroEntry& e : entries)
		if (e.name.size() < 2 || e.name[0] != L'.') { allDot = false; break; }
	bool removeDot = false;
	if (allDot) {
		wsprintfW(msg,
			L"Tất cả từ gõ tắt đều bắt đầu bằng dấu chấm, ví dụ \"%s\".\n\n"
			L"• Chọn Yes: giữ dấu chấm (bạn gõ \"%s\" rồi nhấn dấu cách)\n"
			L"• Chọn No: bỏ dấu chấm (bạn gõ \"%s\" rồi nhấn dấu cách)",
			entries[0].name.c_str(), entries[0].name.c_str(), entries[0].name.substr(1).c_str());
		int r = MessageBoxW(owner, msg, L"Nhập gõ tắt", MB_ICONQUESTION | MB_YESNOCANCEL);
		if (r == IDCANCEL) return false;
		removeDot = (r == IDNO);
	}

	//conflicts with existing OpenKey macros
	int conflicts = 0;
	for (MacroEntry& e : entries) {
		wstring name = removeDot ? e.name.substr(1) : e.name;
		if (hasMacro(toUtf8(name))) conflicts++;
	}
	bool overwrite = false;
	if (conflicts > 0) {
		wsprintfW(msg,
			L"Có %d từ gõ tắt trùng tên với từ đã có trong OpenKey.\n\n"
			L"• Chọn Yes: thay bằng nội dung từ %s\n"
			L"• Chọn No: giữ nội dung đang có trong OpenKey",
			conflicts, source.program.c_str());
		int r = MessageBoxW(owner, msg, L"Nhập gõ tắt", MB_ICONQUESTION | MB_YESNOCANCEL);
		if (r == IDCANCEL) return false;
		overwrite = (r == IDYES);
	}

	int added = 0, updated = 0, skipped = 0;
	for (MacroEntry& e : entries) {
		string name = toUtf8(removeDot ? e.name.substr(1) : e.name);
		string content = toUtf8(e.content);
		if (hasMacro(name)) {
			if (!overwrite) { skipped++; continue; }
			addMacro(name, content);
			updated++;
		} else {
			addMacro(name, content);
			added++;
		}
	}
	saveMacros();

	wsprintfW(msg, L"Đã nhập gõ tắt từ %s:\n\n• %d từ mới\n• %d từ được cập nhật\n• %d từ giữ nguyên",
		source.program.c_str(), added, updated, skipped);
	MessageBoxW(owner, msg, L"Nhập gõ tắt", MB_ICONINFORMATION);
	return added + updated > 0;
}
