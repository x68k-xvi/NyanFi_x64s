//----------------------------------------------------------------------//
// NyanFi																//
//  モーダル表示効果用スクリーン										//
//----------------------------------------------------------------------//
#include "Global.h"
#include "ModalScr.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TModalScrForm *ModalScrForm = nullptr;

//---------------------------------------------------------------------------
__fastcall TModalScrForm::TModalScrForm(TComponent* Owner)
	: TForm(Owner), ModalWnd(NULL), FullScr(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TModalScrForm::FormShow(TObject *Sender)
{
	Color			= col_ModalScr;
	AlphaBlendValue = std::clamp(ModalScrAlpha, 0, 255);

	if (FullScr || !Application->MainForm) {
		set_window_pos_ex(Handle, Screen->DesktopRect);
	}
	else {
		TRect mon_rc = Application->MainForm->Monitor->BoundsRect;	mon_rc.Inflate(-1, -1);
		TRect app_rc = get_window_rect(Application->MainForm->Handle);
		set_window_pos_ex(Handle, app_rc.Contains(mon_rc)? mon_rc : app_rc);
	}
}
//---------------------------------------------------------------------------
void __fastcall TModalScrForm::FormActivate(TObject *Sender)
{
	PlaceBehindModal();
	if (ModalWnd && ::IsWindow(ModalWnd)) ::SetForegroundWindow(ModalWnd);
}
//---------------------------------------------------------------------------
void __fastcall TModalScrForm::FormHide(TObject *Sender)
{
	ModalWnd = NULL;
	FullScr = false;
}

//---------------------------------------------------------------------------
// モーダルダイアログの直下に配置
//---------------------------------------------------------------------------
void __fastcall TModalScrForm::PlaceBehindModal()
{
	if (FullScr || !ModalWnd || ModalWnd==Handle || !::IsWindow(ModalWnd)) return;

	// スクリーンを先に最前面へ置き、対象ダイアログをその直上に置く。
	// SetWindowPos の hWndInsertAfter は「指定ウィンドウの直上」となるため、この順序で配置する。
	UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
	::SetWindowPos(Handle, HWND_TOP, 0, 0, 0, 0, flags);
	::SetWindowPos(ModalWnd, Handle, 0, 0, 0, 0, flags);
}

//---------------------------------------------------------------------------
// モーダルダイアログを対象にスクリーンを表示
//---------------------------------------------------------------------------
void __fastcall TModalScrForm::ShowForModal(HWND hWnd)
{
	if (!hWnd || hWnd==Handle || !::IsWindow(hWnd)) return;

	FullScr = false;
	ModalWnd = hWnd;
	Visible = true;
	PlaceBehindModal();
}

//---------------------------------------------------------------------------
//デスクトップ全体を覆う
//---------------------------------------------------------------------------
void __fastcall TModalScrForm::CoverDesktop()
{
	if (!ModalScreen || ModalScrAlpha<=0) return;

	ModalWnd = NULL;
	FullScr = true;
	if (Visible)
		set_window_pos_ex(Handle, Screen->DesktopRect);
	else
		Visible = true;
}
//---------------------------------------------------------------------------
