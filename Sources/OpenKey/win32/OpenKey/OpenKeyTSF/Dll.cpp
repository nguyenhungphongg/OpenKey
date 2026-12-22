//
// Dll.cpp
// COM server of the OpenKey TSF text service: class factory and registration.
// regsvr32 OpenKeyTSF64.dll (and OpenKeyTSF32.dll for 32-bit applications) needs administrator rights.
//

#include "TextService.h"
#include "TsfShared.h"
#include <olectl.h>
#include <string>

HINSTANCE g_hInstance = NULL;
LONG g_dllRefCount = 0;
static LONG _lockCount = 0;

static const wchar_t* TEXT_SERVICE_NAME = L"OpenKey";

class ClassFactory : public IClassFactory {
public:
	STDMETHODIMP QueryInterface(REFIID riid, void** ppv) {
		if (ppv == NULL) return E_INVALIDARG;
		if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
			*ppv = (IClassFactory*)this;
			AddRef();
			return S_OK;
		}
		*ppv = NULL;
		return E_NOINTERFACE;
	}
	STDMETHODIMP_(ULONG) AddRef() {
		InterlockedIncrement(&g_dllRefCount);
		return 2;
	}
	STDMETHODIMP_(ULONG) Release() {
		InterlockedDecrement(&g_dllRefCount);
		return 1;
	}
	STDMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) {
		if (ppv == NULL) return E_INVALIDARG;
		*ppv = NULL;
		if (outer != NULL) return CLASS_E_NOAGGREGATION;
		TextService* service = new (std::nothrow) TextService();
		if (service == NULL) return E_OUTOFMEMORY;
		HRESULT hr = service->QueryInterface(riid, ppv);
		service->Release();
		return hr;
	}
	STDMETHODIMP LockServer(BOOL lock) {
		if (lock) InterlockedIncrement(&_lockCount);
		else InterlockedDecrement(&_lockCount);
		return S_OK;
	}
};

static ClassFactory _classFactory;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved) {
	if (reason == DLL_PROCESS_ATTACH) {
		g_hInstance = instance;
		DisableThreadLibraryCalls(instance);
	}
	return TRUE;
}

STDAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void** ppv) {
	if (ppv == NULL) return E_INVALIDARG;
	*ppv = NULL;
	if (!IsEqualCLSID(clsid, CLSID_OpenKeyTextService))
		return CLASS_E_CLASSNOTAVAILABLE;
	return _classFactory.QueryInterface(riid, ppv);
}

STDAPI DllCanUnloadNow() {
	return g_dllRefCount <= 0 && _lockCount <= 0 ? S_OK : S_FALSE;
}

/*---------------- registration ----------------*/
static std::wstring clsidKeyPath() {
	wchar_t clsid[64];
	StringFromGUID2(CLSID_OpenKeyTextService, clsid, 64);
	return std::wstring(L"Software\\Classes\\CLSID\\") + clsid;
}

static std::wstring modulePath() {
	wchar_t path[MAX_PATH];
	DWORD n = GetModuleFileNameW(g_hInstance, path, MAX_PATH);
	return std::wstring(path, n);
}

static bool setString(HKEY key, const wchar_t* name, const std::wstring& value) {
	return RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)value.c_str(), (DWORD)((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

static HRESULT registerServer() {
	HKEY key = NULL, inproc = NULL;
	std::wstring path = clsidKeyPath();
	if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, path.c_str(), 0, NULL, 0, KEY_WRITE, NULL, &key, NULL) != ERROR_SUCCESS)
		return SELFREG_E_CLASS;
	bool ok = setString(key, NULL, TEXT_SERVICE_NAME);
	if (RegCreateKeyExW(key, L"InprocServer32", 0, NULL, 0, KEY_WRITE, NULL, &inproc, NULL) == ERROR_SUCCESS) {
		ok = setString(inproc, NULL, modulePath()) && setString(inproc, L"ThreadingModel", L"Apartment") && ok;
		RegCloseKey(inproc);
	} else {
		ok = false;
	}
	RegCloseKey(key);
	return ok ? S_OK : SELFREG_E_CLASS;
}

static void unregisterServer() {
	RegDeleteTreeW(HKEY_LOCAL_MACHINE, clsidKeyPath().c_str());
}

static const GUID* SUPPORTED_CATEGORIES[] = {
	&GUID_TFCAT_TIP_KEYBOARD,
	&GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,	//Windows Store applications, Start menu search...
	&GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT,
	&GUID_TFCAT_TIPCAP_UIELEMENTENABLED,
	&GUID_TFCAT_TIPCAP_SECUREMODE,
};

static HRESULT registerProfile() {
	ITfInputProcessorProfileMgr* profileMgr = NULL;
	HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, NULL, CLSCTX_INPROC_SERVER, IID_ITfInputProcessorProfileMgr, (void**)&profileMgr);
	if (FAILED(hr)) return hr;
	std::wstring path = modulePath();
	hr = profileMgr->RegisterProfile(CLSID_OpenKeyTextService, OPENKEY_TSF_LANGID, GUID_OpenKeyProfile,
		TEXT_SERVICE_NAME, (ULONG)wcslen(TEXT_SERVICE_NAME), path.c_str(), (ULONG)path.size(), 0, NULL, 0, TRUE, 0);
	profileMgr->Release();
	if (FAILED(hr)) return hr;

	ITfCategoryMgr* categoryMgr = NULL;
	hr = CoCreateInstance(CLSID_TF_CategoryMgr, NULL, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr, (void**)&categoryMgr);
	if (FAILED(hr)) return hr;
	for (const GUID* category : SUPPORTED_CATEGORIES) {
		hr = categoryMgr->RegisterCategory(CLSID_OpenKeyTextService, *category, CLSID_OpenKeyTextService);
		if (FAILED(hr)) break;
	}
	categoryMgr->Release();
	return hr;
}

//everything TSF keeps for the text service (UnregisterCategory leaves the "Category" keys)
static void deleteTipKey() {
	wchar_t clsid[64];
	StringFromGUID2(CLSID_OpenKeyTextService, clsid, 64);
	HKEY tips = NULL;
	if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\CTF\\TIP", 0, KEY_ALL_ACCESS | KEY_WOW64_64KEY, &tips) == ERROR_SUCCESS) {
		RegDeleteTreeW(tips, clsid);
		RegCloseKey(tips);
	}
}

static void unregisterProfile() {
	ITfCategoryMgr* categoryMgr = NULL;
	if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, NULL, CLSCTX_INPROC_SERVER, IID_ITfCategoryMgr, (void**)&categoryMgr))) {
		for (const GUID* category : SUPPORTED_CATEGORIES)
			categoryMgr->UnregisterCategory(CLSID_OpenKeyTextService, *category, CLSID_OpenKeyTextService);
		categoryMgr->Release();
	}
	ITfInputProcessorProfileMgr* profileMgr = NULL;
	if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, NULL, CLSCTX_INPROC_SERVER, IID_ITfInputProcessorProfileMgr, (void**)&profileMgr))) {
		profileMgr->UnregisterProfile(CLSID_OpenKeyTextService, OPENKEY_TSF_LANGID, GUID_OpenKeyProfile, 0);
		profileMgr->UnregisterProfile(CLSID_OpenKeyTextService, OPENKEY_TSF_OLD_LANGID, GUID_OpenKeyProfile, 0);
		profileMgr->Release();
	}
	deleteTipKey();
}

STDAPI DllRegisterServer() {
	unregisterProfile(); //profile of an older version (other language)
	HRESULT hr = registerServer();
	if (SUCCEEDED(hr))
		hr = registerProfile();
	if (FAILED(hr)) {
		unregisterProfile();
		unregisterServer();
	}
	return hr;
}

STDAPI DllUnregisterServer() {
	unregisterProfile();
	unregisterServer();
	return S_OK;
}
