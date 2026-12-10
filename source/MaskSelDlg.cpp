//----------------------------------------------------------------------//
// NyanFi																//
//  マスク/マッチ選択ダイアログ											//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "MaskSelDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TMaskSelectDlg *MaskSelectDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TMaskSelectDlg::TMaskSelectDlg(TComponent* Owner)
	: TForm(Owner), IsMask(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TMaskSelectDlg::FormCreate(TObject *Sender)
{
	IsMask = false;
}
//---------------------------------------------------------------------------
void __fastcall TMaskSelectDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	set_ComboBox_AutoComp(this);

	int cmd_idx = 1;
	if (SameText(CmdName, L"InputPathMask")) {
		cmd_idx = 0;
	}
	else if (SameText(CmdName, L"MatchSelect")) {
		cmd_idx = 2;
	}
	else if (!SameText(CmdName, L"MaskSelect")) {
		CmdName = L"MaskSelect";
	}
	Caption = get_word_i_idx(L"パスマスク|マスク選択|マッチ選択", cmd_idx);

	IsMask = (cmd_idx!=2);
	const _TCHAR *history_key = IsMask? L"MaskSelHistory" : L"MatchSelHistory";
	IniFile->LoadComboBoxItems(MaskSelComboBox, history_key);
	MaskSelComboBox->Tag  = CBTAG_HISTORY | (!IsMask? (CBTAG_RGEX_V | CBTAG_RGEX_E) : 0);
	MaskSelComboBox->Hint = IsMask? L"; で区切って複数指定可能" : L"; で区切って複数指定可能、/～/ は正規表現";
	if (MaskSelComboBox->CanFocus()) MaskSelComboBox->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TMaskSelectDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	if (ModalResult==mrOk) add_ComboBox_history(MaskSelComboBox);
	const _TCHAR *history_key = IsMask? L"MaskSelHistory" : L"MatchSelHistory";
	IniFile->SaveComboBoxItems(MaskSelComboBox, history_key);
}

//---------------------------------------------------------------------------
void __fastcall TMaskSelectDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString topic = HELPTOPIC_FL;
	if (!CmdName.IsEmpty()) topic.cat_sprintf(L"#%s", CmdName.c_str());
	SpecialKeyProc(this, Key, Shift, topic.c_str());
}
//---------------------------------------------------------------------------
