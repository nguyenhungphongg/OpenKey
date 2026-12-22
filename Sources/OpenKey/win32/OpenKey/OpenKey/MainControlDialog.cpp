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
#include "MainControlDialog.h"
#include "AppDelegate.h"
#include <Shlobj.h>
#include <windowsx.h>
#include "MacroImport.h"
#include "AppRules.h"
#include "AppRuleDialog.h"
#include "GameMode.h"
#include "CaretWord.h"
#include "TsfBridge.h"
#include "MessageDialog.h"
#include "CustomInputDialog.h"

using namespace ui;
using namespace Gdiplus;

extern void OnAutoSwitchByIMEChanged();
extern void OnGameModeChanged();
extern int vThemeMode;

#define SIDEBAR_W	248
#define HEADER_H	84
#define NAV_H		40

//getter / setter helpers for simple on/off settings
#define GET_BOOL_OPT(VAR) []() { return VAR ? 1 : 0; }
#define SET_BOOL_OPT(VAR, ...) [](int v) { APP_SET_DATA(VAR, v ? 1 : 0); __VA_ARGS__; SystemTrayHelper::updateData(); }

static LPCWSTR PAGE_TITLES[MAIN_PAGE_COUNT] = { L"Bộ gõ", L"Phím tắt", L"Gõ tắt & công cụ", L"Đa ngôn ngữ", L"Cài đặt theo ứng dụng", L"Hệ thống", L"Giới thiệu" };
static LPCWSTR NAV_TITLES[MAIN_PAGE_COUNT] = { L"Bộ gõ", L"Phím tắt", L"Gõ tắt & công cụ", L"Đa ngôn ngữ", L"Ứng dụng", L"Hệ thống", L"Giới thiệu" };
static LPCWSTR NAV_ICONS[MAIN_PAGE_COUNT] = { ICON_KEYBOARD, ICON_COMMAND, ICON_LIGHTNING, ICON_LANGUAGES, ICON_APPS, ICON_SETTINGS, ICON_INFO };

//install / uninstall the TSF text service (asks for administrator rights)
static void saveSmartSwitchStatus() {
	if (vUseSmartSwitchKey) {
		setAppInputMethodStatus(OpenKeyHelper::getFrontMostAppExecuteName(), vLanguage | (vCodeTable << 1));
		saveSmartSwitchKeyData();
	}
}

MainControlDialog::MainControlDialog(const HINSTANCE& hInstance, const int& resourceId)
	: ModernWindow(hInstance, L"", 900, 640, true) {
	TCHAR title[256], titleBuffer[256];
	LoadString(hInstance, IDS_MAIN_DIALOG_TITLE, title, 256);
	wsprintfW(titleBuffer, title, OpenKeyHelper::getVersionString().c_str());
	wcscat_s(titleBuffer, 256, L" - Bản của Nguyễn Hùng Phong");
	if (ui::isElevated())
		wcscat_s(titleBuffer, 256, L" (Admin)");
	windowTitle = titleBuffer;
	minW = 720;
	minH = 480;
	memset(navRects, 0, sizeof(navRects));
}

MainControlDialog::~MainControlDialog() {
}

void MainControlDialog::onCreate() {
	buildPages();
	selectPage(0);
}

void MainControlDialog::buildPages() {
	HWND* owner = &hDlg;

	/*------------------- page 1: input -------------------*/
	vector<wstring> inputTypes, tableCodes;
	for (LPCTSTR s : OpenKeyManager::getInputType()) inputTypes.push_back(s);
	for (LPCTSTR s : OpenKeyManager::getTableCode()) tableCodes.push_back(s);

	vector<ItemPtr>& p1 = pages[0];
	p1.push_back(segment(ICON_LANGUAGES, L"Chế độ gõ",
		L"Bấm vào biểu tượng V/E dưới khay hệ thống hoặc dùng phím chuyển bên dưới để đổi nhanh",
		{ L"Tiếng Việt", L"Tiếng Anh" },
		[]() { return vLanguage ? 0 : 1; },
		[](int i) {
			APP_SET_DATA(vLanguage, i == 0 ? 1 : 0);
			saveSmartSwitchStatus();
			SystemTrayHelper::updateData();
		}));
	p1.push_back(dropdown(ICON_KEYBOARD, L"Kiểu gõ", L"Cách gõ dấu quen thuộc của bạn", inputTypes,
		[]() { return vInputType; },
		[this](int i) { APP_SET_DATA(vInputType, i); SystemTrayHelper::updateData(); relayout(); }));
	{
		//keys of the custom input type: own window
		ItemPtr customKeys = button(ICON_SLIDERS, L"Bảng phím tự định nghĩa", L"Chọn phím cho từng dấu của kiểu gõ Tự định nghĩa",
			L"Chỉnh phím", []() { CustomInputDialog::open(); });
		customKeys->visible = []() { return vInputType == vCustomInput; };
		p1.push_back(customKeys);
	}
	p1.push_back(dropdown(ICON_FONT, L"Bảng mã", L"Bảng mã ký tự khi gõ, thông thường hãy dùng Unicode", tableCodes,
		[]() { return vCodeTable; },
		[](int i) {
			APP_SET_DATA(vCodeTable, i);
			if (vRememberCode) {
				setAppInputMethodStatus(OpenKeyHelper::getFrontMostAppExecuteName(), vLanguage | (vCodeTable << 1));
				saveSmartSwitchKeyData();
			}
			SystemTrayHelper::updateData();
		}));
	ItemPtr mechanism = segment(ICON_MECHANISM, L"Cơ chế gõ",
		L"Hook: cách gõ cũ, chạy ở mọi nơi. TSF: OpenKey là một bàn phím của Windows, thay chữ trực tiếp nên không nhảy chữ trên trình duyệt.",
		{ L"Hook", L"TSF" },
		[]() { return vTypingMechanism == 1 && tsfIsInstalled() ? 1 : 0; },
		[owner](int i) { AppDelegate::getInstance()->setTypingMechanism(i, *owner); });
	mechanism->help =
		L"Khác biệt khi dùng TSF so với Hook:\n"
		L"•  Không còn nhảy chữ, đúp chữ gợi ý trên trình duyệt và Excel. Không cần \"Sửa lỗi gợi ý\" hay \"Dùng Clipboard để gửi phím\".\n"
		L"•  Chỉ dùng với bảng mã Unicode khi đang gõ tiếng Việt. Bảng mã khác, game, ứng dụng cũ hoặc không hỗ trợ TSF vẫn tự gõ bằng Hook.\n"
		L"•  Sửa chữ tại con trỏ đọc chữ trực tiếp trong ô nhập nên thường chính xác hơn (đang thử nghiệm). "
		L"Ô nhập không cho đọc chữ (thanh địa chỉ trình duyệt, ô tìm kiếm của Windows) vẫn gõ bằng Hook.\n"
		L"•  Ứng dụng đang mở cần khởi động lại mới dùng được TSF. Đổi bàn phím bằng Win + Space sẽ quay về Hook.\n"
		L"•  OpenKey vẫn phải đang chạy để chuyển Việt / Anh, phím tắt, gõ tắt và cài đặt theo ứng dụng hoạt động.\n\n"
		L"Lần đầu chuyển sang TSF cần quyền Admin. Đổi nhanh bằng menu khay hệ thống hoặc phím tắt.";
	p1.push_back(mechanism);
	ItemPtr layoutHotkey = toggle(ICON_KEYBOARD_OFF, L"Tắt phím Ctrl + Shift đổi bàn phím của Windows",
		L"Windows dùng Ctrl + Shift để đổi qua lại giữa bàn phím US và OpenKey (TSF), làm OpenKey bị đổi cơ chế ngoài ý muốn. "
		L"Vẫn đổi bàn phím được bằng Win + Space.",
		[]() { return windowsLayoutHotkeyIsCtrlShift() ? 0 : 1; },
		[](int v) { setWindowsLayoutHotkeyOff(v != 0); });
	layoutHotkey->enabled = []() { return tsfIsInstalled() && !usLayoutHidden(); };
	p1.push_back(layoutHotkey);
	ItemPtr hideUs = toggle(ICON_EYE_OFF, L"Ẩn bàn phím US",
		L"Chỉ giữ bàn phím OpenKey trong mục ENG (cả cơ chế Hook cũng dùng được với nó), không còn phải đổi qua lại. "
		L"Khi tắt OpenKey, bàn phím này gõ như bàn phím US bình thường. Gỡ TSF sẽ tự thêm lại bàn phím US.",
		[]() { return usLayoutHidden() ? 1 : 0; },
		[owner](int v) {
			if (!setUsLayoutHidden(v != 0))
				ui::messageBox(*owner, v ? L"Windows chưa cho ẩn bàn phím US." : L"Windows chưa cho thêm lại bàn phím US.", L"OpenKey", MB_OK | MB_ICONWARNING);
		});
	hideUs->enabled = []() { return tsfIsInstalled(); };
	p1.push_back(hideUs);

	p1.push_back(section(L"Chính tả"));
	p1.push_back(toggle(ICON_SPELL, L"Kiểm tra chính tả",
		L"Hạn chế gõ sai từ, giúp gõ tiếng Anh dễ hơn khi đang bật tiếng Việt",
		GET_BOOL_OPT(vCheckSpelling), SET_BOOL_OPT(vCheckSpelling, vSetCheckSpelling())));
	p1.push_back(toggle(ICON_UNDO, L"Tự khôi phục phím với từ sai",
		L"Từ nào sai tiếng Việt thì trả lại đúng các phím đã gõ",
		GET_BOOL_OPT(vRestoreIfWrongSpelling), SET_BOOL_OPT(vRestoreIfWrongSpelling), []() { return vCheckSpelling != 0; }));
	p1.push_back(toggle(ICON_LETTERS, L"Cho phép \"z w j f\" làm phụ âm đầu",
		L"Vẫn dùng được các chữ z, w, j, f làm phụ âm khi bật kiểm tra chính tả",
		GET_BOOL_OPT(vAllowConsonantZFWJ), SET_BOOL_OPT(vAllowConsonantZFWJ), []() { return vCheckSpelling != 0; }));
	p1.push_back(toggle(ICON_MAP_PIN, L"Gõ tên riêng tiếng dân tộc thiểu số",
		L"Gõ được địa danh, tên người như Krông Pắk, Chư Prông, Kon Plông, M'Đrắk, Krông Búk, Chư Păh, Đạ Tẻh, Ea Tul: phụ âm ghép kr, pr, pl, đr, kd..., âm cuối k, h, l, r. Khi bật, vài từ tiếng Anh gõ bằng Telex (brow, grow...) có thể không được tự khôi phục",
		GET_BOOL_OPT(vMinorityNames), SET_BOOL_OPT(vMinorityNames)));
	p1.push_back(toggle(ICON_PAUSE, L"Tạm tắt chính tả bằng phím Ctrl",
		L"Bấm Ctrl để gõ các từ như Đắk Lắk, Krông... Chính tả tự bật lại ở từ tiếp theo",
		GET_BOOL_OPT(vTempOffSpelling), SET_BOOL_OPT(vTempOffSpelling), []() { return vCheckSpelling != 0; }));

	p1.push_back(section(L"Gõ dấu & viết hoa"));
	p1.push_back(toggle(ICON_MOVE, L"Gõ dấu tự do",
		L"Bật: gõ dấu ở đâu trong từ cũng được (tooi hay toio đều ra tôi). Tắt: phải gõ dấu ngay sau nguyên âm (tooi, toasn)",
		GET_BOOL_OPT(vFreeMarkPosition), SET_BOOL_OPT(vFreeMarkPosition)));
	p1.push_back(toggle(ICON_CURSOR, L"Sửa chữ tại con trỏ",
		L"Di chuyển con trỏ ra sau một chữ đã gõ (phím mũi tên hoặc bấm chuột) rồi gõ dấu để sửa chữ đó: văn + 4 → vẵn. Chỉ dùng với bảng mã Unicode, ở các ứng dụng cho đọc nội dung (Notepad, Word, trình duyệt...)",
		GET_BOOL_OPT(vEditAtCursor), SET_BOOL_OPT(vEditAtCursor, if (!vEditAtCursor) caretWordCancel())));
	p1.push_back(toggle(ICON_EDIT, L"Đặt dấu kiểu mới: oà, uý",
		L"Tắt để đặt dấu kiểu cũ: òa, úy",
		GET_BOOL_OPT(vUseModernOrthography), SET_BOOL_OPT(vUseModernOrthography)));
	p1.push_back(toggle(ICON_CASE_UPPER, L"Viết hoa chữ cái đầu câu",
		L"Tự viết hoa sau dấu chấm câu và khi xuống dòng",
		GET_BOOL_OPT(vUpperCaseFirstChar), SET_BOOL_OPT(vUpperCaseFirstChar)));
	p1.push_back(toggle(ICON_GAUGE, L"Gõ nhanh",
		L"cc → ch, gg → gi, kk → kh, nn → ng, qq → qu, pp → ph, tt → th",
		GET_BOOL_OPT(vQuickTelex), SET_BOOL_OPT(vQuickTelex)));
	p1.push_back(toggle(ICON_START_LINE, L"Gõ tắt phụ âm đầu",
		L"f → ph, j → gi, w → qu. Ví dụ: fải → phải, jảng → giảng, wên → quên",
		GET_BOOL_OPT(vQuickStartConsonant), SET_BOOL_OPT(vQuickStartConsonant)));
	p1.push_back(toggle(ICON_END_LINE, L"Gõ tắt phụ âm cuối",
		L"g → ng, h → nh, k → ch. Ví dụ: trươg → trương, nhah → nhanh, bák → bách",
		GET_BOOL_OPT(vQuickEndConsonant), SET_BOOL_OPT(vQuickEndConsonant)));

	p1.push_back(section(L"Tự động thông minh"));
	p1.push_back(toggle(ICON_SPARKLES, L"Loại trừ ứng dụng thông minh",
		L"Ghi nhớ chế độ Việt/Anh cho từng ứng dụng và tự chuyển khi bạn quay lại ứng dụng đó",
		GET_BOOL_OPT(vUseSmartSwitchKey), SET_BOOL_OPT(vUseSmartSwitchKey)));
	p1.push_back(toggle(ICON_BOOKMARK, L"Tự ghi nhớ bảng mã theo ứng dụng",
		L"Thích hợp cho các ứng dụng kỹ thuật như Photoshop, CAD... dùng bảng mã riêng",
		GET_BOOL_OPT(vRememberCode), SET_BOOL_OPT(vRememberCode)));
	p1.push_back(toggle(ICON_TOGGLE, L"Tạm tắt OpenKey bằng phím Alt",
		L"Bấm Alt để OpenKey tạm ngừng cho tới khi bạn gõ từ mới",
		GET_BOOL_OPT(vTempOffOpenKey), SET_BOOL_OPT(vTempOffOpenKey)));
	p1.push_back(toggle(ICON_GLOBE, L"Cho phép gõ trong các ngôn ngữ khác",
		L"Cho phép gõ tiếng Việt khi dùng bàn phím ngôn ngữ khác ngoài tiếng Anh",
		GET_BOOL_OPT(vOtherLanguage), SET_BOOL_OPT(vOtherLanguage)));

	/*------------------- page 2: macro & tools -------------------*/
	/*------------------- page: hot keys -------------------*/
	pages[PAGE_HOTKEYS] = buildHotkeyPage(tableCodes);

	vector<ItemPtr>& p2 = pages[2];
	p2.push_back(section(L"Gõ tắt"));
	p2.push_back(toggle(ICON_LIGHTNING, L"Cho phép gõ tắt",
		L"Gõ từ viết tắt rồi nhấn dấu cách để thay bằng nội dung đầy đủ",
		GET_BOOL_OPT(vUseMacro), SET_BOOL_OPT(vUseMacro)));
	p2.push_back(toggle(ICON_GLOBE, L"Gõ tắt cả khi đang ở chế độ tiếng Anh",
		L"Vẫn thay thế từ gõ tắt khi đã tắt tiếng Việt",
		GET_BOOL_OPT(vUseMacroInEnglishMode), SET_BOOL_OPT(vUseMacroInEnglishMode)));
	p2.push_back(toggle(ICON_CASE_UPPER, L"Tự động viết hoa theo từ gõ tắt",
		L"Ví dụ \"ko\" = \"không\": gõ \"KO\" thành \"KHÔNG\", gõ \"Ko\" thành \"Không\"",
		GET_BOOL_OPT(vAutoCapsMacro), SET_BOOL_OPT(vAutoCapsMacro)));
	p2.push_back(button(ICON_BOOK, L"Bảng gõ tắt",
		L"Thêm, sửa, xoá và nhập/xuất danh sách từ gõ tắt",
		L"Mở bảng gõ tắt", []() { AppDelegate::getInstance()->onMacroTable(); }, true));
	p2.push_back(button(ICON_IMPORT, L"Nhập từ EVKey / UniKey",
		L"Tự tìm bảng gõ tắt của EVKey hoặc UniKey trên máy và nhập vào OpenKey",
		L"Nhập gõ tắt", [owner]() {
			if (importMacrosFromOtherIME(*owner))
				AppDelegate::getInstance()->onMacroDataChanged();
		}));

	p2.push_back(section(L"Công cụ"));
	p2.push_back(button(ICON_REPLACE, L"Công cụ chuyển mã",
		L"Chuyển văn bản giữa các bảng mã, đổi chữ hoa/thường hoặc bỏ dấu",
		L"Mở công cụ", []() { AppDelegate::getInstance()->onConvertTool(); }));

	/*------------------- page: IME shortcuts -------------------*/
	pages[PAGE_IME] = buildImePage();

	/*------------------- page: system -------------------*/
	pages[PAGE_APPS] = buildAppsPage();

	vector<ItemPtr>& p3 = pages[PAGE_SYSTEM];
	p3.push_back(section(L"Giao diện"));
	p3.push_back(segment(ICON_THEME, L"Chế độ màu", L"Giao diện sáng, tối hoặc tự động theo cài đặt của Windows",
		{ L"Theo hệ thống", L"Sáng", L"Tối" },
		[]() { return vThemeMode; },
		[](int i) { APP_SET_DATA(vThemeMode, i); ui::onThemeSettingChanged(); }));
	p3.push_back(toggle(ICON_IMAGE, L"Biểu tượng khay đơn sắc",
		L"Chỉ hiện chữ V/E không nền, tự đổi màu trắng hoặc đen cho dễ nhìn theo thanh tác vụ sáng/tối",
		GET_BOOL_OPT(vUseGrayIcon), SET_BOOL_OPT(vUseGrayIcon)));

	p3.push_back(section(L"Khởi động"));
	p3.push_back(toggle(ICON_ROCKET, L"Khởi động cùng Windows", L"Tự chạy OpenKey khi bạn đăng nhập Windows",
		GET_BOOL_OPT(vRunWithWindows), SET_BOOL_OPT(vRunWithWindows, OpenKeyHelper::registerRunOnStartup(vRunWithWindows))));
	p3.push_back(toggle(ICON_WINDOW, L"Mở bảng điều khiển khi khởi động", L"Hiện cửa sổ này mỗi lần chạy OpenKey",
		GET_BOOL_OPT(vShowOnStartUp), SET_BOOL_OPT(vShowOnStartUp)));
	p3.push_back(toggle(ICON_MONITOR, L"Tạo biểu tượng trên Desktop", L"Để tìm và mở OpenKey nhanh khi cần",
		GET_BOOL_OPT(vCreateDesktopShortcut), SET_BOOL_OPT(vCreateDesktopShortcut, if (v) OpenKeyManager::createDesktopShortcut())));
	p3.push_back(toggle(ICON_SHIELD, L"Chạy với quyền Admin",
		L"Cần để gõ tiếng Việt trong game hoặc ứng dụng đang chạy quyền Admin. OpenKey sẽ cần khởi động lại.",
		GET_BOOL_OPT(vRunAsAdmin),
		[this](int v) { APP_SET_DATA(vRunAsAdmin, v ? 1 : 0); requestRestartAsAdmin(); }));

	p3.push_back(section(L"Tương thích"));
	p3.push_back(toggle(ICON_TOOL, L"Sửa lỗi gợi ý (trình duyệt, Excel)",
		L"Sửa lỗi bị đúp chữ trên thanh địa chỉ trình duyệt, Microsoft Excel...",
		GET_BOOL_OPT(vFixRecommendBrowser), SET_BOOL_OPT(vFixRecommendBrowser)));
	p3.push_back(toggle(ICON_COMPASS, L"Sửa lỗi trên Chromium (thử nghiệm)",
		L"Sửa lỗi đúp chữ trên Chrome, Brave, Edge. Cần bật \"Sửa lỗi gợi ý\".",
		GET_BOOL_OPT(vFixChromiumBrowser), SET_BOOL_OPT(vFixChromiumBrowser), []() { return vFixRecommendBrowser != 0; }));
	p3.push_back(toggle(ICON_CLIPBOARD, L"Dùng Clipboard để gửi phím",
		L"Chỉ bật khi có ứng dụng không gõ được tiếng Việt",
		[]() { return vSendKeyStepByStep ? 0 : 1; },
		[](int v) { APP_SET_DATA(vSendKeyStepByStep, v ? 0 : 1); SystemTrayHelper::updateData(); }));
	p3.push_back(toggle(ICON_BELL, L"Cảnh báo bộ gõ khác đang chạy",
		L"Báo khi EVKey, UniKey, GoTiengViet... chạy cùng lúc với OpenKey (gõ sai, lặp dấu), có nút tắt ngay",
		GET_BOOL_OPT(vWarnOtherIME),
		[](int v) {
			APP_SET_DATA(vWarnOtherIME, v ? 1 : 0);
			if (v) PostMessage(SystemTrayHelper::getWindow(), WM_OPENKEY_ACTION, OPENKEY_ACTION_CHECK_OTHER_IME, 0);
		}));
	ItemPtr uninstallTsf = button(ICON_DELETE, L"Gỡ bộ gõ TSF",
		L"Gỡ bàn phím \"OpenKey\" khỏi Windows (cần quyền Admin). Có thể cài lại bằng cách chọn TSF ở mục Cơ chế gõ.",
		L"Gỡ TSF", [owner]() { AppDelegate::getInstance()->uninstallTsf(*owner); });
	uninstallTsf->enabled = []() { return tsfIsInstalled(); };
	p3.push_back(uninstallTsf);
	p3.push_back(toggle(ICON_STORE, L"Hỗ trợ ứng dụng Metro",
		L"Hỗ trợ các ứng dụng Microsoft Store như Messenger, Instagram...",
		GET_BOOL_OPT(vSupportMetroApp), SET_BOOL_OPT(vSupportMetroApp)));

	p3.push_back(section(L"Khác"));
	p3.push_back(button(ICON_RESET, L"Khôi phục cài đặt gốc", L"Đưa toàn bộ thiết lập về mặc định", L"Khôi phục",
		[owner]() {
			if (ui::messageBox(*owner, _T("Bạn có chắc chắn muốn thiết lập lại cài đặt gốc?"), _T("OpenKey"),
				MB_ICONEXCLAMATION | MB_YESNO) == IDYES) {
				AppDelegate::getInstance()->onDefaultConfig();
				ui::onThemeSettingChanged();
			}
		}));
	p3.push_back(button(ICON_POWER, L"Tắt OpenKey", L"Thoát hoàn toàn bộ gõ, biểu tượng dưới khay cũng sẽ đóng", L"Tắt OpenKey",
		[]() { AppDelegate::getInstance()->onOpenKeyExit(); }));

	/*------------------- page: about -------------------*/
	pages[PAGE_ABOUT] = buildAboutItems(owner);
}

static wstring describeRule(const AppRule& r) {
	vector<LPCTSTR>& tables = OpenKeyManager::getTableCode();
	vector<LPCTSTR>& types = OpenKeyManager::getInputType();
	wstring lang = r.language == APP_RULE_DEFAULT ? L"Mặc định" : (r.language ? L"Bật (V)" : L"Tắt (E)");
	wstring code = (r.codeTable >= 0 && r.codeTable < (int)tables.size()) ? tables[r.codeTable] : L"Mặc định";
	wstring type = (r.inputType >= 0 && r.inputType < (int)types.size()) ? types[r.inputType] : L"Mặc định";
	return L"Tiếng Việt: " + lang + L"  ·  Bảng mã: " + code + L"  ·  Kiểu gõ: " + type;
}

vector<ItemPtr> MainControlDialog::buildAppsPage() {
	vector<ItemPtr> list;
	auto changed = [this]() { PostMessage(hDlg, WM_REBUILD_APPS_PAGE, 0, 0); };
	list.push_back(toggle(ICON_APPS, L"Bật cài đặt theo ứng dụng",
		L"Tự bật/tắt tiếng Việt, đổi bảng mã hoặc kiểu gõ khi bạn chuyển sang ứng dụng hay cửa sổ đã chọn",
		GET_BOOL_OPT(vUseAppRules), SET_BOOL_OPT(vUseAppRules, appRulesRefresh())));
	list.push_back(toggle(ICON_GAME, L"Chế độ game",
		L"Tự nhận ra game toàn màn hình: tắt tiếng Việt khi đang chơi (W A S D không bị thành ư ă...), gửi phím kiểu game khi bạn bật lại để chat",
		GET_BOOL_OPT(vGameMode), SET_BOOL_OPT(vGameMode, OnGameModeChanged())));
	list.push_back(button(ICON_ADD, L"Thêm ứng dụng", L"Chọn một ứng dụng đang mở hoặc file .exe, rồi đặt cách OpenKey hoạt động trong đó",
		L"Thêm", [changed]() { AppRuleDialog::open(-1, changed); }, true));

	wchar_t header[64];
	wsprintfW(header, L"Danh sách (%d)", (int)vAppRules.size());
	list.push_back(section(header));
	if (vAppRules.empty()) {
		list.push_back(paragraph(L"Chưa có ứng dụng nào. Ví dụ: tắt tiếng Việt trong Windows Terminal, Visual Studio Code hoặc khi chơi game."));
	}
	for (size_t i = 0; i < vAppRules.size(); i++) {
		const AppRule& r = vAppRules[i];
		wstring title = r.exe;
		if (!r.title.empty()) title += L"   ·   cửa sổ: " + r.title;
		int index = (int)i;
		ItemPtr it = link(ICON_WINDOW, title, describeRule(r), [index, changed]() { AppRuleDialog::open(index, changed); });
		it->buttonIcon = ICON_CHEVRON_RIGHT;
		it->enabled = []() { return vUseAppRules != 0; };
		list.push_back(it);
	}
	list.push_back(paragraph(
		L"Cài đặt theo ứng dụng được ưu tiên hơn \"Loại trừ ứng dụng thông minh\" và Chế độ game. Cài đặt có tiêu đề cửa sổ được ưu tiên hơn cài đặt cho cả ứng dụng. "
		L"Khi rời cửa sổ đó, OpenKey trả lại chế độ gõ trước đó."));
	return list;
}

void MainControlDialog::rebuildAppsPage() {
	int oldScroll = scrollPos;
	pages[PAGE_APPS] = buildAppsPage();
	if (currentPage == PAGE_APPS) {
		setItems(pages[PAGE_APPS]);
		scrollTo(oldScroll);
	}
}

vector<ItemPtr> MainControlDialog::buildHotkeyPage(const vector<wstring>& tableCodes) {
	vector<ItemPtr> page;
	page.push_back(section(L"Phím tắt chính"));
	page.push_back(hotkey(ICON_LANGUAGES, L"Phím chuyển Việt / Anh",
		L"Chọn các phím bổ trợ và một phím bất kỳ. Bấm vào ô phím rồi nhấn phím muốn dùng, Backspace để xoá.",
		&vSwitchKeyStatus, true,
		[]() { APP_SET_DATA(vSwitchKeyStatus, vSwitchKeyStatus); }));
	page.back()->hotkeySwitchable = true;
	ItemPtr h = hotkey(ICON_UNDO, L"Phím khôi phục từ",
		L"Trả từ vừa gõ về đúng các phím đã nhấn, ví dụ \"việt\" thành \"vieejt\" (khi lỡ gõ tiếng Anh thành tiếng Việt). "
		L"Các phím gõ tiếp của từ đó giữ nguyên, không thêm dấu.",
		&vRestoreWordHotKey, false,
		[]() { APP_SET_DATA(vRestoreWordHotKey, vRestoreWordHotKey); });
	h->anyKey = true;
	h->hotkeySwitchable = true;
	page.push_back(h);
	h = hotkey(ICON_MECHANISM, L"Phím chuyển cơ chế Hook / TSF",
		L"Đổi nhanh cơ chế gõ. Lần đầu chuyển sang TSF cần quyền Admin để cài bàn phím OpenKey.",
		&vSwitchMechanismHotKey, false,
		[]() { APP_SET_DATA(vSwitchMechanismHotKey, vSwitchMechanismHotKey); });
	h->anyKey = true;
	h->hotkeySwitchable = true;
	page.push_back(h);

	page.push_back(section(L"Phím chức năng"));
	h = hotkey(ICON_COMMAND, L"Phím bổ trợ cho phím chức năng",
		L"Các phím chức năng bên dưới dùng cùng các phím bổ trợ này, ví dụ Ctrl + Shift + F1. Chọn ít nhất một phím.",
		&vFunctionKeyModifiers, false,
		[]() { APP_SET_DATA(vFunctionKeyModifiers, vFunctionKeyModifiers); });
	h->modifiersOnly = true;
	page.push_back(h);

	struct FunctionKey { LPCWSTR title; LPCWSTR desc; LPCWSTR icon; };
	static const FunctionKey FUNCTION_KEYS[12] = {
		{ L"F1  ·  Bật tiếng Việt", L"", ICON_LANGUAGES },
		{ L"F2  ·  Tắt tiếng Việt", L"", ICON_BAN },
		{ L"F3  ·  Bảng mã Unicode", L"", ICON_FONT },
		{ L"F4  ·  Bảng mã khác", L"Chuyển sang bảng mã chọn bên dưới", ICON_LAYERS },
		{ L"F5  ·  Mở cài đặt", L"", ICON_SETTINGS },
		{ L"F6  ·  Công cụ chuyển mã", L"", ICON_REPLACE },
		{ L"F7  ·  Chuyển mã Clipboard", L"Chuyển mã nhanh nội dung đang copy (theo thiết lập của công cụ chuyển mã)", ICON_CLIPBOARD },
		{ L"F8  ·  Bảng gõ tắt", L"", ICON_BOOK },
		{ L"F9  ·  Bật / tắt gõ tắt", L"", ICON_LIGHTNING },
		{ L"F10  ·  Bật / tắt kiểm tra chính tả", L"", ICON_SPELL },
		{ L"F11  ·  Bật / tắt loại trừ ứng dụng thông minh", L"", ICON_SPARKLES },
		{ L"F12  ·  Khởi động lại bộ gõ", L"Cài lại hook bàn phím, xoá trạng thái phím bị kẹt. Dùng khi OpenKey bỗng không gõ được.", ICON_REFRESH },
	};
	auto modifiersSet = []() { return (vFunctionKeyModifiers & 0xF00) != 0; };
	for (int i = 0; i < 12; i++) {
		int bit = 1 << i;
		page.push_back(toggle(FUNCTION_KEYS[i].icon, FUNCTION_KEYS[i].title, FUNCTION_KEYS[i].desc,
			[bit]() { return (vFunctionKeys & bit) ? 1 : 0; },
			[bit](int v) { APP_SET_DATA(vFunctionKeys, v ? (vFunctionKeys | bit) : (vFunctionKeys & ~bit)); },
			modifiersSet));
		if (i == 3) {
			ItemPtr d = dropdown(ICON_LAYERS, L"Bảng mã cho F4", L"", tableCodes,
				[]() { return vFunctionKeyCodeTable; },
				[](int v) { APP_SET_DATA(vFunctionKeyCodeTable, v); });
			d->enabled = []() { return (vFunctionKeys & 8) != 0 && (vFunctionKeyModifiers & 0xF00) != 0; };
			page.push_back(d);
		}
	}
	page.push_back(paragraph(L"Phím chuyển mã nhanh đặt trong Công cụ chuyển mã. Phím tắt chỉ hoạt động khi OpenKey đang chạy; "
		L"nếu trùng với phím tắt của ứng dụng khác, OpenKey sẽ dùng trước."));
	return page;
}

vector<ItemPtr> MainControlDialog::buildImePage() {
	vector<ItemPtr> list;
	list.push_back(paragraph(
		L"Dùng OpenKey cùng bộ gõ của các ngôn ngữ khác: OpenKey tự tắt tiếng Việt khi bạn gõ ngôn ngữ đó, rồi bật lại khi bạn quay về."));
	list.push_back(section(L"Tiếng Nhật"));
	list.push_back(toggle(ICON_LANGUAGES, L"Tự tắt tiếng Việt khi gõ tiếng Nhật",
		L"Chuyển sang E ngay khi bạn bật bộ gõ tiếng Nhật (Hiragana, Katakana) để không bị lẫn dấu tiếng Việt",
		GET_BOOL_OPT(vAutoSwitchByIME), SET_BOOL_OPT(vAutoSwitchByIME, OnAutoSwitchByIMEChanged())));
	list.push_back(toggle(ICON_REFRESH, L"Tự bật lại tiếng Việt khi về ENG",
		L"Trở lại V khi bạn chuyển về bàn phím ENG, tiếng Việt hoặc chế độ chữ Latinh (A). Tắt nếu bạn muốn tự bật lại tiếng Việt.",
		GET_BOOL_OPT(vAutoRestoreVietnamese), SET_BOOL_OPT(vAutoRestoreVietnamese),
		[]() { return vAutoSwitchByIME != 0; }));
	list.push_back(paragraph(
		L"OpenKey chỉ tự bật lại tiếng Việt nếu chính nó đã tự tắt trước đó. Nếu bạn tự chuyển Việt/Anh bằng phím tắt "
		L"hoặc biểu tượng dưới khay, OpenKey sẽ giữ nguyên lựa chọn của bạn."));
	return list;
}

void MainControlDialog::selectPage(const int& index) {
	currentPage = index;
	setItems(pages[index]);
}

void MainControlDialog::layout() {
	listRect = { S(SIDEBAR_W), S(HEADER_H), clientW, clientH };
	listPadding = S(28);
	//nav items
	int y = S(112);
	for (int i = 0; i < MAIN_PAGE_COUNT; i++) {
		navRects[i] = { S(8), y, S(SIDEBAR_W) - S(8), y + S(NAV_H) };
		y += S(NAV_H) + S(4);
	}
	navRects[MAIN_PAGE_COUNT] = { S(8), clientH - S(16) - S(NAV_H), S(SIDEBAR_W) - S(8), clientH - S(16) };
}

void MainControlDialog::paintBackground(HDC hdc, Graphics& g) {
	const Palette& p = pal();

	//sidebar header: icon + app name + author
	int iconSize = S(36);
	HICON hIcon = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_APP_ICON), IMAGE_ICON, iconSize, iconSize, LR_DEFAULTCOLOR);
	if (hIcon) {
		DrawIconEx(hdc, S(20), S(28), hIcon, iconSize, iconSize, 0, NULL, DI_NORMAL);
		DestroyIcon(hIcon);
	}
	RECT r1 = { S(20) + iconSize + S(12), S(24), S(SIDEBAR_W) - S(8), S(48) };
	text(hdc, L"OpenKey", r1, FONT_SUBTITLE, p.text, DT_SINGLELINE | DT_LEFT | DT_BOTTOM);
	SIZE nameSize = measure(hdc, L"OpenKey", FONT_SUBTITLE);
	drawAdminBadge(g, hdc, r1.left + nameSize.cx + S(8), r1.bottom - nameSize.cy / 2, S(18));
	RECT r2 = { r1.left, S(48), S(SIDEBAR_W) - S(8), S(68) };
	text(hdc, L"Bản của Nguyễn Hùng Phong", r2, FONT_CAPTION, p.text2, DT_SINGLELINE | DT_LEFT | DT_TOP | DT_END_ELLIPSIS);

	//nav items
	for (int i = 0; i <= MAIN_PAGE_COUNT; i++) {
		RECT nr = navRects[i];
		bool selected = (i == currentPage);
		bool hover = (i == navHover);
		if (selected) fillRound(g, nr, (float)S(4), p.navSelected);
		else if (hover) fillRound(g, nr, (float)S(4), p.navHover);
		if (selected) {
			RECT bar = { nr.left, nr.top + S(12), nr.left + S(3), nr.bottom - S(12) };
			fillRound(g, bar, (float)S(3) / 2.0f, p.accent);
		}
		LPCWSTR icon = (i < MAIN_PAGE_COUNT) ? NAV_ICONS[i] : ICON_POWER;
		LPCWSTR label = (i < MAIN_PAGE_COUNT) ? NAV_TITLES[i] : L"Tắt OpenKey";
		COLORREF color = (i < MAIN_PAGE_COUNT) ? p.text : (hover ? p.danger : p.text2);
		RECT ir = { nr.left + S(14), nr.top, nr.left + S(14) + S(20), nr.bottom };
		text(hdc, icon, ir, FONT_ICON, color, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
		RECT lr = { ir.right + S(14), nr.top, nr.right - S(8), nr.bottom };
		text(hdc, label, lr, selected ? FONT_BODY_STRONG : FONT_BODY, color, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
	}

	//status pill: current mode
	{
		bool viet = vLanguage != 0;
		RECT pr = { S(20), navRects[MAIN_PAGE_COUNT].top - S(56), S(SIDEBAR_W) - S(20), navRects[MAIN_PAGE_COUNT].top - S(12) };
		card(g, pr, p.card, p.cardBorder, (float)S(6));
		RECT badge = { pr.left + S(10), pr.top + S(8), pr.left + S(10) + S(28), pr.bottom - S(8) };
		fillRound(g, badge, (float)S(4), viet ? p.accent : p.toggleOff);
		text(hdc, viet ? L"V" : L"E", badge, FONT_BODY_STRONG, viet ? p.accentText : p.bg, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
		RECT tr = { badge.right + S(10), pr.top, pr.right - S(8), pr.bottom };
		text(hdc, viet ? L"Đang gõ Tiếng Việt" : L"Đang gõ Tiếng Anh", tr, FONT_BODY, p.text, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
	}

	//page title
	RECT tr = { S(SIDEBAR_W) + S(28), S(20), clientW - S(28), S(HEADER_H) - S(12) };
	text(hdc, PAGE_TITLES[currentPage], tr, FONT_TITLE, p.text, DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS);
}

void MainControlDialog::onMouseMoveBackground(const POINT& pt) {
	if (navHitTest(pt) >= 0) SetCursor(LoadCursor(NULL, IDC_HAND));
}

int MainControlDialog::navHitTest(const POINT& pt) {
	for (int i = 0; i <= MAIN_PAGE_COUNT; i++)
		if (PtInRect(&navRects[i], pt)) return i;
	return -1;
}

bool MainControlDialog::onClickBackground(const POINT& pt) {
	int i = navHitTest(pt);
	if (i < 0) return false;
	if (i == MAIN_PAGE_COUNT) {
		AppDelegate::getInstance()->onOpenKeyExit();
		return true;
	}
	if (i != currentPage) {
		selectPage(i);
	}
	return true;
}

LRESULT MainControlDialog::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) {
	if (msg == WM_MOUSEMOVE) {
		POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
		int h = navHitTest(pt);
		if (h != navHover) {
			navHover = h;
			InvalidateRect(hDlg, NULL, FALSE);
		}
	} else if (msg == WM_MOUSELEAVE) {
		navHover = -1;
		InvalidateRect(hDlg, NULL, FALSE);
	} else if (msg == WM_REBUILD_APPS_PAGE) {
		rebuildAppsPage();
		handled = true;
	} else if (msg == WM_KEYDOWN && (GetKeyState(VK_CONTROL) & 0x8000) && wParam == VK_TAB) {
		//Ctrl + Tab: next page
		bool back = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
		selectPage((currentPage + (back ? MAIN_PAGE_COUNT - 1 : 1)) % MAIN_PAGE_COUNT);
		handled = true;
	}
	return 0;
}

void MainControlDialog::requestRestartAsAdmin() {
	OpenKeyHelper::registerRunOnStartup(false);
	if (vRunAsAdmin && !IsUserAnAdmin()) {
		int msgboxID = ui::messageBox(
			hDlg,
			_T("Bạn cần phải khởi động lại OpenKey để kích hoạt chế độ Admin!\nBạn có muốn khởi động lại OpenKey không?"),
			_T("OpenKey"),
			MB_ICONEXCLAMATION | MB_YESNO
		);
		if (msgboxID == IDYES) {
			//--restart: the new process waits until this one is closed
			if ((INT_PTR)ShellExecute(0, L"runas", OpenKeyHelper::getFullPath().c_str(), L"--restart", 0, SW_SHOWNORMAL) > 32)
				AppDelegate::getInstance()->onOpenKeyExit();
		}
	} else {
		OpenKeyHelper::registerRunOnStartup(vRunWithWindows);
	}
}
