//
// TsfShared.h
// Data shared between OpenKey (keyboard hook) and the OpenKey TSF text service (DLL loaded in applications).
//
// The keyboard hook sees every key first. When the TSF text service handles the focused text field
// (activeThread == thread of the focused window), the hook lets the keys go and the text service
// changes the text directly, without Backspace + new characters (no flicker in browsers).
//

#ifndef OPENKEY_TSF_SHARED_H
#define OPENKEY_TSF_SHARED_H

#include <windows.h>

// {4FF6930E-3E01-473C-BB0A-B9D54D8B4417}
static const CLSID CLSID_OpenKeyTextService =
	{ 0x4ff6930e, 0x3e01, 0x473c, { 0xbb, 0x0a, 0xb9, 0xd5, 0x4d, 0x8b, 0x44, 0x17 } };

// {F595569A-2875-4B5F-BC60-3A4389D83EBB}
static const GUID GUID_OpenKeyProfile =
	{ 0xf595569a, 0x2875, 0x4b5f, { 0xbc, 0x60, 0x3a, 0x43, 0x89, 0xd8, 0x3e, 0xbb } };

//registered as an input method of English (United States): no Vietnamese language (and its Windows keyboard) to add
#define OPENKEY_TSF_LANGID			MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US) // 0x0409
#define OPENKEY_TSF_OLD_LANGID		MAKELANGID(LANG_VIETNAMESE, SUBLANG_DEFAULT) // 0x042A, first test version
#define OPENKEY_TSF_PROFILE_STRING	L"0409:{4FF6930E-3E01-473C-BB0A-B9D54D8B4417}{F595569A-2875-4B5F-BC60-3A4389D83EBB}"
#define OPENKEY_TSF_SHARED_NAME		L"Local\\OpenKeyTSFShared"
#define OPENKEY_TSF_SHARED_VERSION	1
#define OPENKEY_TSF_EXTRA_INFO		1 // dwExtraInfo of the keys OpenKey sends itself
#define OPENKEY_TSF_COMMAND_INFO	2 // dwExtraInfo of VK_F24 sent by OpenKey: run OpenKeyTsfShared::command
#define OPENKEY_TSF_COMMAND_RESTORE_WORD	1

struct OpenKeyTsfShared {
	volatile LONG version;				// OPENKEY_TSF_SHARED_VERSION
	volatile LONG settingsGeneration;	// increased by OpenKey when a setting is saved: the text service reloads them
	volatile DWORD mainAppProcess;		// process id of OpenKey, 0: not running
	volatile LONG language;				// current values in OpenKey (per application rules, hot key... change them
	volatile LONG inputType;			// without saving them)
	volatile LONG codeTable;
	volatile DWORD activeThread;		// thread where the text service handles the focused text field, 0: none
	volatile DWORD activeProcess;
	volatile LONG command;				// OPENKEY_TSF_COMMAND_..., with the VK_F24 key
	volatile LONG tempOffSpelling;		// increased when Ctrl is pressed alone (temporarily turn off spell checking)
	volatile LONG tempOffEngine;		// increased when Alt is pressed alone (temporarily turn off OpenKey for the word)
	volatile LONG hookOnly;				// 1: "Hook" typing mechanism chosen, the text service lets the keyboard hook do everything
};

// open (or create) the shared data. Everybody (also low integrity / app container processes) can use it.
static inline OpenKeyTsfShared* openKeyTsfOpenShared(HANDLE& mapping) {
	SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, FALSE };
	BYTE sdBuffer[SECURITY_DESCRIPTOR_MIN_LENGTH];
	PSECURITY_DESCRIPTOR sd = (PSECURITY_DESCRIPTOR)sdBuffer;
	if (InitializeSecurityDescriptor(sd, SECURITY_DESCRIPTOR_REVISION) && SetSecurityDescriptorDacl(sd, TRUE, NULL, FALSE))
		sa.lpSecurityDescriptor = sd;
	mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(OpenKeyTsfShared), OPENKEY_TSF_SHARED_NAME);
	if (mapping == NULL)
		mapping = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, OPENKEY_TSF_SHARED_NAME);
	if (mapping == NULL)
		return NULL;
	OpenKeyTsfShared* shared = (OpenKeyTsfShared*)MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(OpenKeyTsfShared));
	if (shared == NULL) {
		CloseHandle(mapping);
		mapping = NULL;
		return NULL;
	}
	if (shared->version == 0)
		InterlockedCompareExchange(&shared->version, OPENKEY_TSF_SHARED_VERSION, 0);
	return shared;
}

#endif
