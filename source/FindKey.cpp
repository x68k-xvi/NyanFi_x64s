//----------------------------------------------------------------------//
// NyanFi																//
//  キー検索															//
//----------------------------------------------------------------------//
#include "usr_key.h"
#include "Global.h"
#include "FindKey.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFindKeyDlg *FindKeyDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TFindKeyDlg::TFindKeyDlg(TComponent* Owner)
	: TForm(Owner),
	  KeyList(std::make_unique<TStringList>())
{
}
//---------------------------------------------------------------------------
void __fastcall TFindKeyDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	CanInPanel->Color = get_PanelColor();
	set_BtnTextStyle(CancelBtn, L"キャンセル");

	KeyStr = EmptyStr;
	KeyLabel->Caption = EmptyStr;
	if (DummyBtn->CanFocus()) DummyBtn->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TFindKeyDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	if (ModalResult!=mrOk) KeyStr = EmptyStr;
	KeyList->Clear();
}
//---------------------------------------------------------------------------
void __fastcall TFindKeyDlg::FormDestroy(TObject *Sender)
{
	if (FindKeyDlg==this) FindKeyDlg = NULL;
}

//---------------------------------------------------------------------------
void __fastcall TFindKeyDlg::ApplicationEvents1Message(TMsg &Msg, bool &Handled)
{
	if (Active && Msg.message==WM_KEYDOWN) {
		if ((Msg.lParam & (1L << 30))!=0) {
			Handled = true;
			return;
		}

		WORD Key = static_cast<WORD>(Msg.wParam);
		FormKeyDown(NULL, Key, get_Shift());
		Handled = true;
	}	
}
//---------------------------------------------------------------------------
//2ストローク開始キーか?
//---------------------------------------------------------------------------
bool __fastcall TFindKeyDlg::IsFirstCmdKey(UnicodeString keystr)
{
	bool res = false;
	for (int i=0; i<KeyList->Count; i++) {
		UnicodeString fkey = KeyList->Names[i];
		if (ContainsStr(fkey, L"~")) {
			fkey = get_tkn_m(fkey, L':', L'~');
			if (SameText(keystr, fkey)) { res = true; break; }
		}
	}

	if (res) KeyLabel->Caption = L"2ストロークキー: " + KeyStr + L"~";
	return res;
}
//---------------------------------------------------------------------------
//ENTER以外のキー処理
//---------------------------------------------------------------------------
void __fastcall TFindKeyDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString key_str = get_KeyStr(Key);
	if (!key_str.IsEmpty()) {
		if (KeyStr.IsEmpty()) {
			KeyStr = get_ShiftStr(Shift) + key_str;
			if (!IsFirstCmdKey(KeyStr)) ModalResult = mrOk;
		}
		else {
			KeyStr.cat_sprintf(L"~%s", key_str.c_str());
			ModalResult = mrOk;
		}
	}

	Key = 0;
}

//---------------------------------------------------------------------------
//ENTERキーの処理 (DummyBtn で受け取る)
//---------------------------------------------------------------------------
void __fastcall TFindKeyDlg::DummyBtnClick(TObject *Sender)
{
	UnicodeString key_str = L"ENTER";
	UnicodeString sft_str;
	if (is_KeyDown(VK_SHIFT))	sft_str += KeyStr_Shift;
	if (is_KeyDown(VK_CONTROL))	sft_str += KeyStr_Ctrl;
	if (is_KeyDown(VK_MENU))	sft_str += KeyStr_Alt;

	if (KeyStr.IsEmpty()) {
		KeyStr = sft_str + key_str;
		if (!IsFirstCmdKey(KeyStr)) ModalResult = mrOk;
	}
	else {
		KeyStr.cat_sprintf(L"~%s", key_str.c_str());
		ModalResult = mrOk;
	}
}

//---------------------------------------------------------------------------
void __fastcall TFindKeyDlg::CancelBtnClick(TObject *Sender)
{
	ModalResult = mrCancel;
}
//---------------------------------------------------------------------------
