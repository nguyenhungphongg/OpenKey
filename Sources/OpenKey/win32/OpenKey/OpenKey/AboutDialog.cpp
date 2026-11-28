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
#include "stdafx.h"
#include "AboutDialog.h"
#include "AppDelegate.h"

using namespace ui;

vector<ItemPtr> buildAboutItems(HWND* owner) {
	vector<ItemPtr> list;
	list.push_back(about());
	list.push_back(paragraph(
		L"OpenKey cho Windows là phần mềm mã nguồn mở, phát hành miễn phí theo giấy phép GPL. "
		L"Bản này được tùy chỉnh bởi Nguyễn Hùng Phong: giao diện mới, chế độ Sáng/Tối, "
		L"tự động tắt/bật tiếng Việt theo bộ gõ tiếng Nhật, phím tắt tiếng Nhật tùy chỉnh và sửa lỗi phím tắt."));

	list.push_back(section(L"Liên kết"));
	list.push_back(link(ICON_HOME, L"Trang chủ OpenKey", L"open-key.org",
		[]() { openUrl(L"https://open-key.org"); }));
	list.push_back(link(ICON_CODE, L"Mã nguồn gốc", L"github.com/tuyenvm/OpenKey",
		[]() { openUrl(L"https://github.com/tuyenvm/OpenKey"); }));
	list.push_back(link(ICON_CODE, L"Bản tùy chỉnh này", L"github.com/nguyenhungphongg/OpenKey",
		[]() { openUrl(L"https://github.com/nguyenhungphongg/OpenKey"); }));
	list.push_back(link(ICON_PEOPLE, L"Fanpage", L"facebook.com/OpenKeyVN",
		[]() { openUrl(L"https://www.facebook.com/OpenKeyVN"); }));
	list.push_back(link(ICON_MAIL, L"Liên hệ tác giả gốc", L"maivutuyen.91@gmail.com",
		[]() { openUrl(L"mailto:maivutuyen.91@gmail.com"); }));

	list.push_back(section(L"Cập nhật"));
	wstring versionDesc = L"Phiên bản hiện tại: " + OpenKeyHelper::getVersionString();
	list.push_back(button(ICON_REFRESH, L"Kiểm tra bản mới", versionDesc, L"Kiểm tra ngay",
		[owner]() { checkForUpdate(*owner); }));

	list.push_back(paragraph(L"Tác giả gốc: Mai Vũ Tuyên © 2019. Tùy chỉnh: Nguyễn Hùng Phong."));
	return list;
}

void checkForUpdate(HWND owner) {
	string newVersion;
	if (OpenKeyManager::checkUpdate(newVersion)) {
		WCHAR msg[256];
		wsprintf(msg,
			TEXT("OpenKey Có phiên bản mới (%s), bạn có muốn cập nhật không?"),
			utf8ToWideString(newVersion).c_str());
		int msgboxID = MessageBox(owner, msg, _T("OpenKey Update"), MB_ICONEXCLAMATION | MB_YESNO);
		if (msgboxID == IDYES) {
			//Call OpenKeyUpdate
			WCHAR path[MAX_PATH];
			GetCurrentDirectory(MAX_PATH, path);
			wsprintf(path, TEXT("%s\\OpenKeyUpdate.exe"), path);
			ShellExecute(0, L"", path, 0, 0, SW_SHOWNORMAL);
			AppDelegate::getInstance()->onOpenKeyExit();
		}
	} else {
		MessageBox(owner, _T("Bạn đang dùng phiên bản mới nhất!"), _T("OpenKey Update"), MB_OK);
	}
}

AboutDialog::AboutDialog(const HINSTANCE& hInstance, const int& resourceId)
	: ModernWindow(hInstance, L"Giới thiệu OpenKey", 560, 640, false) {
}

AboutDialog::~AboutDialog() {
}

void AboutDialog::onCreate() {
	setItems(buildAboutItems(&hDlg));
}
