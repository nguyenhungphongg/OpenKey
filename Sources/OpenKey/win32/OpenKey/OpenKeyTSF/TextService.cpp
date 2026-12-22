//
// TextService.cpp
// OpenKey TSF text service.
//
// Each key for the engine is handled in a synchronous edit session:
//   1. read the text before the cursor; if it is not the text expected after the previous key
//      (click, paste, another field...), start the engine again from the word before the cursor
//   2. run the engine (same engine as the keyboard hook)
//   3. replace the last characters with the new ones in one ITfRange::SetText: the application sees one change,
//      so there is no "jumping" text like with Backspace + new characters
// Keys the engine doesn't change go to the application as usual.
//
// Fields that can't give their text (TS_SS_TRANSITORY: applications without TSF support, through IMM32) are
// not handled: activeThread is not set and the keyboard hook of OpenKey works as before.
//

#include "TextService.h"
#include "Settings.h"
#include "TsfShared.h"
#include "../../../engine/Engine.h"
#include <cstdio>
#include <vector>

using namespace std;

#define TSF_DEBUG_LOG 1
#define TEXT_BEFORE_LENGTH 32	//characters read before the cursor
#define COMPARE_LENGTH 16		//characters compared with the expected text
#define MAX_WORD_LENGTH 10

#if TSF_DEBUG_LOG
//only when %TEMP%\OpenKeyTSF.log exists (created by hand to debug): the log contains the typed text
static void tsfLog(const wchar_t* format, ...) {
	wchar_t path[MAX_PATH];
	DWORD n = GetTempPathW(MAX_PATH, path);
	if (n == 0 || n > MAX_PATH - 20) return;
	wcscat_s(path, L"OpenKeyTSF.log");
	if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) return;
	FILE* f = NULL;
	if (_wfopen_s(&f, path, L"a, ccs=UTF-8") != 0 || f == NULL) return;
	fwprintf(f, L"[%lu:%lu] ", GetCurrentProcessId(), GetCurrentThreadId());
	va_list args;
	va_start(args, format);
	vfwprintf(f, format, args);
	va_end(args);
	fwprintf(f, L"\n");
	fclose(f);
}
#define TSFLOG(...) tsfLog(__VA_ARGS__)
#else
#define TSFLOG(...)
#endif

/*---------------- shared data and engine (one per process) ----------------*/
static HANDLE _sharedMapping = NULL;
static OpenKeyTsfShared* _shared = NULL;
static vKeyHookState* _engine = NULL;
static LONG _loadedGeneration = -1;
static LONG _tempOffSpelling = 0, _tempOffEngine = 0;

static OpenKeyTsfShared* shared() {
	if (_shared == NULL)
		_shared = openKeyTsfOpenShared(_sharedMapping);
	return _shared;
}

//reload settings saved by OpenKey, use its current language / input type / code table
//the text service does nothing: "Hook" mechanism chosen in OpenKey, or OpenKey is not running (turned off)
static bool serviceDisabled() {
	OpenKeyTsfShared* s = shared();
	return s != NULL && (s->mainAppProcess == 0 || s->hookOnly != 0);
}

static void refreshSettings() {
	OpenKeyTsfShared* s = shared();
	LONG generation = s ? s->settingsGeneration : 0;
	if (_engine == NULL || generation != _loadedGeneration) {
		tsfLoadSettings();
		_loadedGeneration = generation;
		if (_engine == NULL) {
			_engine = (vKeyHookState*)vKeyInit();
			if (s) { //Ctrl / Alt pressed before this application loaded the text service
				_tempOffSpelling = s->tempOffSpelling;
				_tempOffEngine = s->tempOffEngine;
			}
		}
		vResetTyping();
	}
	//Ctrl / Alt pressed alone in OpenKey
	if (s && s->tempOffSpelling != _tempOffSpelling) {
		_tempOffSpelling = s->tempOffSpelling;
		vTempOffSpellChecking();
	}
	if (s && s->tempOffEngine != _tempOffEngine) {
		_tempOffEngine = s->tempOffEngine;
		vTempOffEngine();
	}
	if (s && s->mainAppProcess != 0) {
		vLanguage = s->language;
		vInputType = s->inputType;
		vCodeTable = s->codeTable;
	}
}

static inline bool isLetterKey(WPARAM vk) {
	return vk >= 'A' && vk <= 'Z';
}

//0: normal, 1: shift, 2: caps lock (same as the keyboard hook)
static Uint8 capsStatusOf(WPARAM vk) {
	bool shift = GetKeyState(VK_SHIFT) < 0;
	bool caps = (GetKeyState(VK_CAPITAL) & 1) != 0;
	if (!isLetterKey(vk))
		return shift ? 1 : 0;
	if (shift && caps) return 0;
	return shift ? 1 : (caps ? 2 : 0);
}

//character the application types for this key (0: none)
static wchar_t charOfKey(WPARAM vk, LPARAM lParam) {
	BYTE state[256];
	if (!GetKeyboardState(state))
		return 0;
	state[VK_CONTROL] = state[VK_LCONTROL] = state[VK_RCONTROL] = 0;
	state[VK_MENU] = state[VK_LMENU] = state[VK_RMENU] = 0;
	wchar_t buffer[4] = { 0 };
	int count = ToUnicodeEx((UINT)vk, (UINT)((lParam >> 16) & 0xFF), state, buffer, 4, 0x4 /*keep the keyboard state*/, GetKeyboardLayout(0));
	return count == 1 && buffer[0] >= 0x20 ? buffer[0] : 0;
}

static wchar_t charOfEngineData(Uint32 data) {
	if (data & PURE_CHARACTER_MASK) return (wchar_t)(data & CHAR_MASK);
	if (data & CHAR_CODE_MASK) return (wchar_t)(Uint16)data;
	return (wchar_t)keyCodeToCharacter(data & (CHAR_MASK | CAPS_MASK));
}

static bool sameTail(const wstring& a, const wstring& b) {
	size_t n = COMPARE_LENGTH;
	if (a.size() < n || b.size() < n)
		return a == b;
	return a.compare(a.size() - n, n, b, b.size() - n, n) == 0;
}

//a field that didn't give the text before the cursor: the keyboard hook handles it
static ITfContext* _unreadableContext = NULL;

//Chromium (Chrome, Edge, Opera, Electron applications...) says its fields are transitory, but it gives
//the text around the cursor and accepts changes of it
static bool isChromiumFocus() {
	HWND focus = GetFocus();
	wchar_t name[64] = { 0 };
	if (focus == NULL || GetClassNameW(focus, name, 64) == 0)
		return false;
	return wcsncmp(name, L"Chrome_", 7) == 0;
}

/*---------------- macros of several lines in Chromium ----------------*/
//VS Code (Chromium's EditContext) put a macro of several lines in twice when it came as one change of the text: the
//whole macro after a first copy without its last line. Pasted, it comes in once and at once, so such a macro is pasted.
//The clipboard is put back as it was once the application has read it, and the macro stays out of the clipboard history.

struct ClipboardFormat {
	UINT format;
	std::string data;
};

static bool isHandleFormat(UINT f) {
	//handles that are not memory blocks: Windows makes them again from the memory formats (CF_DIB...)
	return f == CF_BITMAP || f == CF_DSPBITMAP || f == CF_ENHMETAFILE || f == CF_DSPENHMETAFILE || f == CF_METAFILEPICT ||
		f == CF_DSPMETAFILEPICT || f == CF_PALETTE || f == CF_OWNERDISPLAY || (f >= CF_GDIOBJFIRST && f <= CF_GDIOBJLAST);
}

static bool openClipboard() {
	for (int i = 0; i < 10; i++) {
		if (OpenClipboard(NULL)) return true;
		Sleep(20);
	}
	return false;
}

static void putGlobal(UINT format, const void* data, size_t size) {
	HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, size == 0 ? 1 : size);
	if (g == NULL) return;
	void* p = GlobalLock(g);
	if (p != NULL && size > 0) memcpy(p, data, size);
	GlobalUnlock(g);
	if (SetClipboardData(format, g) == NULL) GlobalFree(g);
}

static void putNotInHistory() {
	DWORD zero = 0;
	putGlobal(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"), &zero, sizeof(zero));
	putGlobal(RegisterClipboardFormatW(L"CanIncludeInClipboardHistory"), &zero, sizeof(zero));
	putGlobal(RegisterClipboardFormatW(L"CanUploadToCloudClipboard"), &zero, sizeof(zero));
}

struct ClipboardRestore {
	std::vector<ClipboardFormat> saved;
	DWORD sequence;
	DWORD waitMs;
};

static DWORD WINAPI restoreClipboardLater(LPVOID param) {
	ClipboardRestore* r = (ClipboardRestore*)param;
	Sleep(r->waitMs);
	//(the user copied something meanwhile: that stays)
	if (GetClipboardSequenceNumber() == r->sequence && openClipboard()) {
		EmptyClipboard();
		for (const ClipboardFormat& f : r->saved)
			putGlobal(f.format, f.data.data(), f.data.size());
		putNotInHistory();
		CloseClipboard();
	}
	delete r;
	HMODULE self = NULL;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&restoreClipboardLater, &self);
	FreeLibraryAndExitThread(self, 0); //the reference taken in pasteText
	return 0;
}

static void addKey(std::vector<INPUT>& keys, WORD vk, bool up) {
	INPUT input = {};
	input.type = INPUT_KEYBOARD;
	input.ki.wVk = vk;
	input.ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
	input.ki.dwExtraInfo = OPENKEY_TSF_EXTRA_INFO; //the keyboard hook and the text service let them go
	keys.push_back(input);
}

//puts text on the clipboard, sends backspaces (VS Code did not take the trigger's removal through the text service),
//Ctrl + V, then keyAfter (0: none), and puts the clipboard back later
static bool pasteText(const wstring& text, int backspaces, WORD keyAfter) {
	ClipboardRestore* r = new ClipboardRestore();
	if (!openClipboard()) {
		delete r;
		return false;
	}
	for (UINT f = EnumClipboardFormats(0); f != 0; f = EnumClipboardFormats(f)) {
		if (isHandleFormat(f)) continue;
		HANDLE h = GetClipboardData(f);
		if (h == NULL) continue;
		void* p = GlobalLock(h);
		if (p == NULL) continue;
		r->saved.push_back({ f, std::string((const char*)p, GlobalSize(h)) });
		GlobalUnlock(h);
	}
	EmptyClipboard();
	putGlobal(CF_UNICODETEXT, text.c_str(), (text.size() + 1) * sizeof(wchar_t));
	putNotInHistory();
	CloseClipboard();
	r->sequence = GetClipboardSequenceNumber();
	r->waitMs = 600;
	std::vector<INPUT> keys;
	for (int i = 0; i < backspaces; i++) {
		addKey(keys, VK_BACK, false);
		addKey(keys, VK_BACK, true);
	}
	addKey(keys, VK_CONTROL, false);
	addKey(keys, 'V', false);
	addKey(keys, 'V', true);
	addKey(keys, VK_CONTROL, true);
	if (keyAfter) {
		addKey(keys, keyAfter, false);
		addKey(keys, keyAfter, true);
	}
	SendInput((UINT)keys.size(), keys.data(), sizeof(INPUT));
	HMODULE self = NULL;
	GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&restoreClipboardLater, &self); //kept loaded until restored
	HANDLE t = CreateThread(NULL, 0, restoreClipboardLater, r, 0, NULL);
	if (t != NULL) CloseHandle(t);
	else { delete r; if (self) FreeLibrary(self); }
	return true;
}

static bool contextUsable(ITfContext* context) {
	if (context == NULL || context == _unreadableContext)
		return false;
	TF_STATUS status;
	if (FAILED(context->GetStatus(&status)))
		return false;
	if (status.dwDynamicFlags & TF_SD_READONLY)
		return false;
	return !(status.dwStaticFlags & TF_SS_TRANSITORY) || isChromiumFocus();
}

static void setUnreadable(ITfContext* context) {
	if (_unreadableContext != NULL)
		_unreadableContext->Release();
	_unreadableContext = context;
	if (context != NULL)
		context->AddRef();
}

//fields that don't keep the text typed in them: Google Docs types into a hidden field and empties it after each
//key, so the text before the cursor never has the word being typed: no mark could be added ("vie6t" -> "vie6t").
//The field lost the text typed at the previous key this many times in a row: the keyboard hook handles it.
#define LOST_TEXT_TIMES 2
static ITfContext* _lostContext = NULL;	//compared only, not used
static int _lostTimes = 0;
static bool _otherKeySeen = false;		//a key not for the engine (arrows, Home, Ctrl + key...) may have moved the cursor

template <class T> static inline void safeRelease(T*& p) {
	if (p) {
		p->Release();
		p = NULL;
	}
}

/*---------------- edit session ----------------*/
class KeyEditSession : public ITfEditSession {
public:
	KeyEditSession(TextService* service, ITfContext* context, WPARAM vk, LPARAM lParam) :
		_ref(1), _service(service), _context(context), _vk(vk), _lParam(lParam), handled(false) {
		_service->AddRef();
		_context->AddRef();
	}
	STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
		if (ppv == NULL) return E_INVALIDARG;
		if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
			*ppv = (ITfEditSession*)this;
			AddRef();
			return S_OK;
		}
		*ppv = NULL;
		return E_NOINTERFACE;
	}
	STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&_ref); }
	STDMETHODIMP_(ULONG) Release() {
		LONG r = InterlockedDecrement(&_ref);
		if (r == 0) delete this;
		return r;
	}
	STDMETHODIMP DoEditSession(TfEditCookie ec) {
		handled = _service->handleKey(ec, _context, _vk, _lParam);
		return S_OK;
	}
	bool handled;
private:
	~KeyEditSession() {
		_context->Release();
		_service->Release();
	}
	LONG _ref;
	TextService* _service;
	ITfContext* _context;
	WPARAM _vk;
	LPARAM _lParam;
};

/*---------------- text service ----------------*/
TextService::TextService() :
	_ref(1), _threadMgr(NULL), _clientId(TF_CLIENTID_NULL),
	_threadMgrEventCookie(TF_INVALID_COOKIE), _threadFocusCookie(TF_INVALID_COOKIE),
	_threadFocus(false), _expectedValid(false) {
	InterlockedIncrement(&g_dllRefCount);
}

TextService::~TextService() {
	InterlockedDecrement(&g_dllRefCount);
}

STDMETHODIMP TextService::QueryInterface(REFIID riid, void** ppv) {
	if (ppv == NULL) return E_INVALIDARG;
	*ppv = NULL;
	if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfTextInputProcessor) || IsEqualIID(riid, IID_ITfTextInputProcessorEx))
		*ppv = (ITfTextInputProcessorEx*)this;
	else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink))
		*ppv = (ITfThreadMgrEventSink*)this;
	else if (IsEqualIID(riid, IID_ITfThreadFocusSink))
		*ppv = (ITfThreadFocusSink*)this;
	else if (IsEqualIID(riid, IID_ITfKeyEventSink))
		*ppv = (ITfKeyEventSink*)this;
	if (*ppv == NULL)
		return E_NOINTERFACE;
	AddRef();
	return S_OK;
}

STDMETHODIMP_(ULONG) TextService::AddRef() {
	return InterlockedIncrement(&_ref);
}

STDMETHODIMP_(ULONG) TextService::Release() {
	LONG r = InterlockedDecrement(&_ref);
	if (r == 0) delete this;
	return r;
}

STDMETHODIMP TextService::Activate(ITfThreadMgr* threadMgr, TfClientId clientId) {
	return ActivateEx(threadMgr, clientId, 0);
}

STDMETHODIMP TextService::ActivateEx(ITfThreadMgr* threadMgr, TfClientId clientId, DWORD flags) {
	_threadMgr = threadMgr;
	_threadMgr->AddRef();
	_clientId = clientId;
	TSFLOG(L"activate");

	ITfSource* source = NULL;
	if (SUCCEEDED(_threadMgr->QueryInterface(IID_ITfSource, (void**)&source))) {
		source->AdviseSink(IID_ITfThreadMgrEventSink, (ITfThreadMgrEventSink*)this, &_threadMgrEventCookie);
		source->AdviseSink(IID_ITfThreadFocusSink, (ITfThreadFocusSink*)this, &_threadFocusCookie);
		source->Release();
	}
	ITfKeystrokeMgr* keystrokeMgr = NULL;
	if (SUCCEEDED(_threadMgr->QueryInterface(IID_ITfKeystrokeMgr, (void**)&keystrokeMgr))) {
		keystrokeMgr->AdviseKeyEventSink(_clientId, (ITfKeyEventSink*)this, TRUE);
		keystrokeMgr->Release();
	}
	refreshSettings();
	_expectedValid = false;
	_threadFocus = GetFocus() != NULL;
	updateActive();
	return S_OK;
}

STDMETHODIMP TextService::Deactivate() {
	TSFLOG(L"deactivate");
	_threadFocus = false;
	updateActive();
	if (_threadMgr != NULL) {
		ITfKeystrokeMgr* keystrokeMgr = NULL;
		if (SUCCEEDED(_threadMgr->QueryInterface(IID_ITfKeystrokeMgr, (void**)&keystrokeMgr))) {
			keystrokeMgr->UnadviseKeyEventSink(_clientId);
			keystrokeMgr->Release();
		}
		ITfSource* source = NULL;
		if (SUCCEEDED(_threadMgr->QueryInterface(IID_ITfSource, (void**)&source))) {
			if (_threadMgrEventCookie != TF_INVALID_COOKIE) source->UnadviseSink(_threadMgrEventCookie);
			if (_threadFocusCookie != TF_INVALID_COOKIE) source->UnadviseSink(_threadFocusCookie);
			source->Release();
		}
		_threadMgrEventCookie = _threadFocusCookie = TF_INVALID_COOKIE;
		safeRelease(_threadMgr);
	}
	_clientId = TF_CLIENTID_NULL;
	return S_OK;
}

//tell OpenKey whether the text service handles the focused field of this thread
void TextService::updateActive() {
	OpenKeyTsfShared* s = shared();
	if (s == NULL)
		return;
	bool active = false;
	if (_threadFocus && _threadMgr != NULL && !serviceDisabled()) {
		ITfDocumentMgr* docMgr = NULL;
		if (SUCCEEDED(_threadMgr->GetFocus(&docMgr)) && docMgr != NULL) {
			ITfContext* context = NULL;
			if (SUCCEEDED(docMgr->GetTop(&context)) && context != NULL) {
				active = contextUsable(context);
#if TSF_DEBUG_LOG
				TF_STATUS status = {};
				context->GetStatus(&status);
				wchar_t name[64] = { 0 };
				if (GetFocus()) GetClassNameW(GetFocus(), name, 64);
				TSFLOG(L"focus context: static=0x%lx dynamic=0x%lx window=%s", status.dwStaticFlags, status.dwDynamicFlags, name);
#endif
				context->Release();
			}
			docMgr->Release();
		}
	}
	DWORD thread = GetCurrentThreadId();
	if (active) {
		s->activeProcess = GetCurrentProcessId();
		s->activeThread = thread;
	} else {
		InterlockedCompareExchange((volatile LONG*)&s->activeThread, 0, (LONG)thread);
	}
	TSFLOG(L"active=%d", (int)active);
}

STDMETHODIMP TextService::OnInitDocumentMgr(ITfDocumentMgr* docMgr) { return S_OK; }
STDMETHODIMP TextService::OnUninitDocumentMgr(ITfDocumentMgr* docMgr) { return S_OK; }

STDMETHODIMP TextService::OnSetFocus(ITfDocumentMgr* focus, ITfDocumentMgr* previous) {
	_expectedValid = false;
	updateActive();
	return S_OK;
}

STDMETHODIMP TextService::OnPushContext(ITfContext* context) {
	updateActive();
	return S_OK;
}

STDMETHODIMP TextService::OnPopContext(ITfContext* context) {
	updateActive();
	return S_OK;
}

STDMETHODIMP TextService::OnSetThreadFocus() {
	_threadFocus = true;
	_expectedValid = false;
	updateActive();
	return S_OK;
}

STDMETHODIMP TextService::OnKillThreadFocus() {
	_threadFocus = false;
	updateActive();
	return S_OK;
}

STDMETHODIMP TextService::OnSetFocus(BOOL foreground) {
	if (foreground) {
		_threadFocus = true;
		_expectedValid = false;
		updateActive();
	}
	return S_OK;
}

bool TextService::isKeyForEngine(ITfContext* context, WPARAM vk) {
	if (serviceDisabled())
		return false;
	if (vk == VK_F24 && GetMessageExtraInfo() == OPENKEY_TSF_COMMAND_INFO) {
		OpenKeyTsfShared* s = shared();
		return s != NULL && s->command == OPENKEY_TSF_COMMAND_RESTORE_WORD && contextUsable(context); //hot key in OpenKey
	}
	if (GetMessageExtraInfo() == OPENKEY_TSF_EXTRA_INFO)
		return false; //key sent by OpenKey (keyboard hook mode)
	if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0 || GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0)
		return false; //shortcuts: the text changes are found at the next key
	bool engineKey = (vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9') ||
		(vk >= VK_OEM_1 && vk <= VK_OEM_3) || (vk >= VK_OEM_4 && vk <= VK_OEM_7) ||
		vk == VK_SPACE || vk == VK_BACK || vk == VK_RETURN || vk == VK_TAB;
	if (!engineKey)
		return false;
	refreshSettings();
	if (vLanguage == 0 || vCodeTable != 0)
		return false;
	return contextUsable(context);
}

STDMETHODIMP TextService::OnTestKeyDown(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) {
	if (eaten == NULL) return E_INVALIDARG;
	*eaten = isKeyForEngine(context, wParam) ? TRUE : FALSE;
	if (!*eaten && wParam != VK_SHIFT && wParam != VK_LSHIFT && wParam != VK_RSHIFT && wParam != VK_CAPITAL)
		_otherKeySeen = true;
	TSFLOG(L"test key 0x%02X: %d (language=%d codeTable=%d usable=%d)", (int)wParam, (int)*eaten, vLanguage, vCodeTable, (int)contextUsable(context));
	return S_OK;
}

STDMETHODIMP TextService::OnKeyDown(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) {
	if (eaten == NULL) return E_INVALIDARG;
	*eaten = FALSE;
	if (!isKeyForEngine(context, wParam))
		return S_OK;
	KeyEditSession* session = new KeyEditSession(this, context, wParam, lParam);
	HRESULT sessionResult = E_FAIL;
	HRESULT hr = context->RequestEditSession(_clientId, session, TF_ES_SYNC | TF_ES_READWRITE, &sessionResult);
	if (SUCCEEDED(hr) && SUCCEEDED(sessionResult))
		*eaten = session->handled ? TRUE : FALSE;
	else
		_expectedValid = false;
	session->Release();
	if (!_pasteText.empty()) {
		wstring text;
		text.swap(_pasteText);
		pasteText(text, _pasteBackspaces, (WORD)_pasteKey);
		_pasteKey = 0;
		_pasteBackspaces = 0;
	}
	return S_OK;
}

STDMETHODIMP TextService::OnTestKeyUp(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) {
	if (eaten) *eaten = FALSE;
	return S_OK;
}

STDMETHODIMP TextService::OnKeyUp(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten) {
	if (eaten) *eaten = FALSE;
	return S_OK;
}

STDMETHODIMP TextService::OnPreservedKey(ITfContext* context, REFGUID guid, BOOL* eaten) {
	if (eaten) *eaten = FALSE;
	return S_OK;
}

//the text before the cursor is not what OpenKey typed: start again, from the word before the cursor
void TextService::resyncEngine(TfEditCookie ec, ITfRange* selection, const wstring& textBefore) {
	vResetTyping();
	if (!tsfEditAtCursor)
		return;
	size_t start = textBefore.size();
	while (start > 0 && IsCharAlphaW(textBefore[start - 1]))
		start--;
	size_t count = textBefore.size() - start;
	if (count == 0 || count > MAX_WORD_LENGTH)
		return;
	//"vă|n": the cursor is inside a word
	ITfRange* after = NULL;
	if (SUCCEEDED(selection->Clone(&after))) {
		after->Collapse(ec, TF_ANCHOR_END);
		LONG moved = 0;
		after->ShiftEnd(ec, 1, &moved, NULL);
		WCHAR next[2] = { 0 };
		ULONG got = 0;
		after->GetText(ec, 0, next, 1, &got);
		after->Release();
		if (got == 1 && IsCharAlphaW(next[0]))
			return;
	}
	wstring word = textBefore.substr(start);
	bool loaded = vLoadWordBeforeCursor(word.c_str(), (int)word.size());
	TSFLOG(L"load word \"%s\": %d", word.c_str(), (int)loaded);
}

bool TextService::handleKey(TfEditCookie ec, ITfContext* context, WPARAM vk, LPARAM lParam) {
	TF_SELECTION selection;
	ULONG fetched = 0;
	if (FAILED(context->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &selection, &fetched)) || fetched != 1) {
		_expectedValid = false;
		return false;
	}
	ITfRange* selRange = selection.range;
	BOOL selectionEmpty = TRUE;
	selRange->IsEmpty(ec, &selectionEmpty);

	//text before the cursor (before the selection: browsers select the suggested end of an address)
	wstring textBefore;
	ITfRange* before = NULL;
	if (SUCCEEDED(selRange->Clone(&before))) {
		before->Collapse(ec, TF_ANCHOR_START);
		LONG moved = 0;
		before->ShiftStart(ec, -TEXT_BEFORE_LENGTH, &moved, NULL);
		WCHAR buffer[TEXT_BEFORE_LENGTH + 1];
		ULONG got = 0;
		if (SUCCEEDED(before->GetText(ec, 0, buffer, TEXT_BEFORE_LENGTH, &got)))
			textBefore.assign(buffer, got);
		before->Release();
	}
	bool lost = _expectedValid && !sameTail(textBefore, _expected);
	if (lost && !_otherKeySeen) {
		_lostTimes = (_lostContext == context) ? _lostTimes + 1 : 1;
		_lostContext = context;
		if (_lostTimes >= LOST_TEXT_TIMES) {
			TSFLOG(L"the field doesn't keep the text typed in it: field left to the keyboard hook");
			_lostTimes = 0;
			setUnreadable(context);
			updateActive();
			vResetTyping();
			_expectedValid = false;
			selRange->Release();
			return false;
		}
	} else if (_expectedValid) {
		_lostTimes = 0;
	}
	_otherKeySeen = false;
	if (!_expectedValid || !sameTail(textBefore, _expected))
		resyncEngine(ec, selRange, textBefore);

	//VK_F24 from OpenKey: "restore word" hot key
	bool command = vk == VK_F24;
	if (command) {
		if (!vRestoreWord()) _engine->code = vDoNothing;
		shared()->command = 0;
	} else {
		vKeyHandleEvent(vKeyEvent::Keyboard, vKeyEventState::KeyDown, (Uint16)vk, capsStatusOf(vk), false);
	}

	bool handled = false;
	wstring result = textBefore;
	_expectedValid = true;
	Byte code = _engine->code;
	if (code == vWillProcess || code == vRestore || code == vRestoreAndStartNewSession || code == vReplaceMaro) {
		int backspaceCount = _engine->backspaceCount;
		if (backspaceCount > (int)textBefore.size()) {
			//the field doesn't give the text before the cursor: let the keyboard hook handle it from now on
			TSFLOG(L"text before the cursor not available (%d < %d): field left to the keyboard hook", (int)textBefore.size(), backspaceCount);
			setUnreadable(context);
			updateActive();
			vResetTyping();
			_expectedValid = false;
			selRange->Release();
			return false;
		}
		wstring newText;
		if (code == vReplaceMaro) {
			for (size_t i = 0; i < _engine->macroData.size(); i++) {
				wchar_t c = charOfEngineData(_engine->macroData[i]);
				if (c != 0) newText += c;
			}
		} else if (_engine->newCharCount <= MAX_BUFF) {
			for (int i = _engine->newCharCount - 1; i >= 0; i--) {
				wchar_t c = charOfEngineData(_engine->charData[i]);
				if (c != 0) newText += c;
			}
		}
		//several lines in a Chromium field: the trigger is removed here and the macro pasted after the key (see pasteText)
		bool paste = code == vReplaceMaro && isChromiumFocus() && newText.find_first_of(L"\r\n") != wstring::npos;
		if (paste) {
			wstring withKey;
			for (size_t i = 0; i < newText.size(); i++) { //"\r\n" on the clipboard
				if (newText[i] == L'\n' && (i == 0 || newText[i - 1] != L'\r')) withKey += L'\r';
				withKey += newText[i];
			}
			wchar_t c = charOfKey(vk, lParam);
			if (c != 0) withKey += c;
			_pasteText = withKey;
			_pasteKey = c != 0 ? 0 : vk; //Enter, Tab: the key itself after the text
			_pasteBackspaces = backspaceCount;
		}
		ITfRange* range = NULL;
		bool changed = paste;
		if (!paste && SUCCEEDED(selRange->Clone(&range))) {
			LONG moved = 0;
			if (backspaceCount > 0)
				range->ShiftStart(ec, -backspaceCount, &moved, NULL);
			if (-moved == backspaceCount && SUCCEEDED(range->SetText(ec, 0, newText.c_str(), (LONG)newText.size()))) {
				range->Collapse(ec, TF_ANCHOR_END);
				TF_SELECTION caret;
				caret.range = range;
				caret.style.ase = TF_AE_NONE;
				caret.style.fInterimChar = FALSE;
				context->SetSelection(ec, 1, &caret);
				changed = true;
			}
			range->Release();
		}
		TSFLOG(L"key 0x%02X code=%d bs=%d new=\"%s\" changed=%d", (int)vk, (int)code, backspaceCount, newText.c_str(), (int)changed);
		if (!changed) {
			_expectedValid = false;
			vResetTyping();
		} else {
			result = textBefore.substr(0, textBefore.size() - backspaceCount) + newText;
		}
		//vWillProcess: the key is in the new text. Restore, macro: the key itself goes to the application after the word
		handled = code == vWillProcess && changed;
		if (paste) {
			handled = true; //the key comes after the pasted text
			_expectedValid = false; //the text is known again at the next key
			vResetTyping();
		}
		if (code == vRestoreAndStartNewSession)
			startNewSession();
	}
	if (command) {
		handled = true;
	} else if (!handled && _expectedValid) {
		//the application types the key
		if (vk == VK_BACK) {
			if (selectionEmpty && !result.empty()) result.pop_back();
		} else if (vk == VK_RETURN || vk == VK_TAB) {
			_expectedValid = false; //new line, other field...: the engine started a new word anyway
		} else {
			wchar_t c = charOfKey(vk, lParam);
			if (c != 0) result += c;
			else _expectedValid = false;
		}
	}
	_expected = result;
	selRange->Release();
	return handled;
}
