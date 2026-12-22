//
// TextService.h
// OpenKey TSF text service: the Vietnamese engine of OpenKey changes the text before the cursor
// directly (ITfRange::SetText in one edit session), instead of sending Backspace + new characters.
//

#pragma once
#include <windows.h>
#include <msctf.h>
#include <string>

extern HINSTANCE g_hInstance;
extern LONG g_dllRefCount;

class TextService :
	public ITfTextInputProcessorEx,
	public ITfThreadMgrEventSink,
	public ITfThreadFocusSink,
	public ITfKeyEventSink {
public:
	TextService();

	// IUnknown
	STDMETHODIMP QueryInterface(REFIID riid, void** ppv);
	STDMETHODIMP_(ULONG) AddRef();
	STDMETHODIMP_(ULONG) Release();

	// ITfTextInputProcessor(Ex)
	STDMETHODIMP Activate(ITfThreadMgr* threadMgr, TfClientId clientId);
	STDMETHODIMP ActivateEx(ITfThreadMgr* threadMgr, TfClientId clientId, DWORD flags);
	STDMETHODIMP Deactivate();

	// ITfThreadMgrEventSink
	STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr* docMgr);
	STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr* docMgr);
	STDMETHODIMP OnSetFocus(ITfDocumentMgr* focus, ITfDocumentMgr* previous);
	STDMETHODIMP OnPushContext(ITfContext* context);
	STDMETHODIMP OnPopContext(ITfContext* context);

	// ITfThreadFocusSink
	STDMETHODIMP OnSetThreadFocus();
	STDMETHODIMP OnKillThreadFocus();

	// ITfKeyEventSink
	STDMETHODIMP OnSetFocus(BOOL foreground);
	STDMETHODIMP OnTestKeyDown(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten);
	STDMETHODIMP OnTestKeyUp(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten);
	STDMETHODIMP OnKeyDown(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten);
	STDMETHODIMP OnKeyUp(ITfContext* context, WPARAM wParam, LPARAM lParam, BOOL* eaten);
	STDMETHODIMP OnPreservedKey(ITfContext* context, REFGUID guid, BOOL* eaten);

	// called by the edit session: returns true if the key was handled (not sent to the application)
	bool handleKey(TfEditCookie ec, ITfContext* context, WPARAM vk, LPARAM lParam);

private:
	~TextService();
	bool isKeyForEngine(ITfContext* context, WPARAM vk);
	void updateActive();
	void resyncEngine(TfEditCookie ec, ITfRange* selection, const std::wstring& textBefore);

	LONG _ref;
	ITfThreadMgr* _threadMgr;
	TfClientId _clientId;
	DWORD _threadMgrEventCookie;
	DWORD _threadFocusCookie;
	bool _threadFocus;

	//text expected before the cursor at the next key: when it is different (click, paste, other field...),
	//the engine starts again from the word before the cursor
	std::wstring _expected;
	bool _expectedValid;

	//a macro of several lines in a Chromium field: pasted after the key (see handleKey)
	std::wstring _pasteText;
	WPARAM _pasteKey = 0;
	int _pasteBackspaces = 0;
};
