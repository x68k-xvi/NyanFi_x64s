//----------------------------------------------------------------------//
// TEdit/TMaskEdit/TLabeledEdit のスタイル・フック						//
// 背景色に Color を使用(システム色の場合はスタイル用に変換)			//
//----------------------------------------------------------------------//
#include "style_hook.h"

#include <Vcl.ExtCtrls.hpp>
#include <Vcl.Mask.hpp>
#include <Vcl.Styles.hpp>
#include <Vcl.SysStyles.hpp>
#include <Vcl.Forms.hpp>
#include <Vcl.Menus.hpp>

namespace {

thread_local HMENU ShellPopupRoot = nullptr;

bool IsShellPopupMenu(HMENU root, HMENU menu)
{
	if (!root || !menu) return false;
	if (root == menu) return true;

	//シェル拡張が表示時に追加したサブメニューも、その都度たどる。
	int count = ::GetMenuItemCount(root);
	for (int i=0; i<count; ++i) {
		HMENU child = ::GetSubMenu(root, i);
		if (child && IsShellPopupMenu(child, menu)) return true;
	}
	return false;
}

bool IsVclPopupMenu(HMENU menu)
{
	if (!menu) return false;

	if (PopupList) {
		for (int i=0; i<PopupList->Count; ++i) {
			auto *popup = static_cast<TPopupMenu *>(PopupList->Items[i]);
			if (popup && (popup->Items->MenuHandle == menu ||
				popup->FindItem(reinterpret_cast<NativeUInt>(menu), fkHandle)))
				return true;
		}
	}
	if (Screen) {
		for (int i=0; i<Screen->FormCount; ++i) {
			auto *mainMenu = Screen->Forms[i]->Menu;
			if (mainMenu && (mainMenu->Items->MenuHandle == menu ||
				mainMenu->FindItem(reinterpret_cast<NativeUInt>(menu), fkHandle)))
				return true;
		}
	}
	return false;
}

class TNyanFiPopupStyleHook : public TSysPopupStyleHook
{
protected:
	void __fastcall WndProc(TMessage &Message) override
	{
		//元のウィンドウ手続きから取得し、MN_GETHMENUの再帰呼び出しを避ける。
		TMessage query = {};
		query.Msg = MN_GETHMENU;
		auto menu = reinterpret_cast<HMENU>(CallDefaultProc(query));
		if (IsVclPopupMenu(menu) || IsShellPopupMenu(ShellPopupRoot, menu)) {
			TSysPopupStyleHook::WndProc(Message);
		}
		else {
			//ATOKなどNyanFiが開いたもの以外は、入力処理も含めて標準処理に任せる。
			Message.Result = CallDefaultProc(Message);
		}
	}

public:
	__fastcall TNyanFiPopupStyleHook(THandle AHandle) override
		: TSysPopupStyleHook(AHandle) {}
};

} // namespace

int TrackStyledShellPopupMenu(HMENU menu, UINT flags, int x, int y, HWND owner)
{
	struct RootRestore {
		HMENU Previous;
		~RootRestore() { ShellPopupRoot = Previous; }
	} restore{ShellPopupRoot};

	ShellPopupRoot = menu;
	return ::TrackPopupMenu(menu, flags, x, y, 0, owner, nullptr);
}

void InstallVclPopupMenuStyleHook()
{
	TCustomStyleEngine::UnRegisterSysStyleHook(L"#32768", __classid(TSysPopupStyleHook));
	TCustomStyleEngine::RegisterSysStyleHook(L"#32768", __classid(TNyanFiPopupStyleHook));
	TStyleManager::SystemHooks =
		TStyleManager::SystemHooks << TStyleManager::TSystemHook::shMenus;
}


//---------------------------------------------------------------------------
__fastcall TEditStyleHookColor::TEditStyleHookColor(TWinControl *AControl)
	: TEditStyleHook(AControl)
{
	UpdateColors();
}
//---------------------------------------------------------------------------
void __fastcall TEditStyleHookColor::UpdateColors()
{
	if (!Control || !Brush) return;

	auto *style = StyleServices();
	if (!style) return;

	if (!Control->Enabled) {
		Brush->Color = style->GetStyleColor(scEditDisabled);
		FontColor = style->GetSystemColor(clGrayText);
		return;
	}

	TColor bg;

	if (Control->InheritsFrom(__classid(TEdit))) {
		bg = static_cast<TEdit *>(Control)->Color;
	}
	else if (Control->InheritsFrom(__classid(TMaskEdit))) {
		bg = static_cast<TMaskEdit *>(Control)->Color;
	}
	else if (Control->InheritsFrom(__classid(TLabeledEdit))) {
		bg = static_cast<TLabeledEdit *>(Control)->Color;
	}
	else {
		return;
	}

	if (static_cast<int>(bg)<0) bg = style->GetSystemColor(bg);
	Brush->Color = bg;
	FontColor = style->GetSystemColor(clWindowText);
}
//---------------------------------------------------------------------------
void __fastcall TEditStyleHookColor::WndProc(TMessage &Message)
{
	switch (Message.Msg) {
	case CN_CTLCOLOREDIT:
		if (!Message.WParam || !Brush) {
			Handled = false;
			break;
		}
		inherited::WndProc(Message);
		UpdateColors();
		SetTextColor(reinterpret_cast<HDC>(Message.WParam), ColorToRGB(FontColor));
		SetBkColor(reinterpret_cast<HDC>(Message.WParam), ColorToRGB(Brush->Color));
		Message.Result = reinterpret_cast<LRESULT>(Brush->Handle);
		Handled = true;
		break;
	case CM_ENABLEDCHANGED:
	case CM_COLORCHANGED:
		inherited::WndProc(Message);
		UpdateColors();
		break;
	default:
		inherited::WndProc(Message);
		break;
	}
}
//---------------------------------------------------------------------------
