//----------------------------------------------------------------------//
// NyanFi																//
//  コマンドラインの実行												//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "ExeDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TExeCmdDlg *ExeCmdDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TExeCmdDlg::TExeCmdDlg(TComponent* Owner)
	: TForm(Owner), FileRec(nullptr), inp_CurName(false), inp_LastCmd(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TExeCmdDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	ExeComboBox->Tag = CBTAG_HISTORY;
}
//---------------------------------------------------------------------------
void __fastcall TExeCmdDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ComboBox_AutoComp(this);

	Constraints->MinHeight = SCALED_THIS(220);
	Constraints->MaxHeight = SCALED_THIS(220);
	Constraints->MinWidth  = SCALED_THIS(500);

	IniFile->LoadPosInfo(this, DialogCenter);
	IniFile->LoadComboBoxItems(ExeComboBox,	L"CmdLnHistory");

	LogStdOutCheckBox->Checked	= IniFile->ReadBoolGen(L"ExeDlgLogStdOut");
	CopyStdOutCheckBox->Checked = IniFile->ReadBoolGen(L"ExeDlgCopyStdOut");
	SaveStdOutCheckBox->Checked = IniFile->ReadBoolGen(L"ExeDlgSaveStdOut");
	ListStdOutCheckBox->Checked = IniFile->ReadBoolGen(L"ExeDlgListStdOut");
	SaveNameEdit->Text			= IniFile->ReadStrGen(L"ExeDlgSaveName");
	RunAsCheckBox->Checked		= IniFile->ReadBoolGen(L"ExeDlgRunAs");
	UacDlgCheckBox->Checked		= IniFile->ReadBoolGen(L"ExeDlgUacDlg");

	ExeComboBox->SetFocus();
	//カーソル位置のファイル名を入力
	if (inp_CurName && FileRec) {
		UnicodeString fnam = add_quot_if_spc(FileRec->n_name);
		int p;
		//実行可能ファイル
		if (test_FileExt(FileRec->f_ext, FExtExeFile)) {
			ExeComboBox->Text = fnam + L" ";
			p = ExeComboBox->Text.Length();
		}
		//その他のファイル
		else {
			ExeComboBox->Text = L" " + fnam;
			p = 0;
		}
		ExeComboBox->SelStart = p;
	}
	//前回用いたコマンドを表示
	else if (inp_LastCmd) {
		ExeComboBox->Text = EmptyStr;
		if (ExeComboBox->Items->Count>0) ExeComboBox->ItemIndex = 0;
	}
}
//---------------------------------------------------------------------------
void __fastcall TExeCmdDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);
	IniFile->SaveComboBoxItems(ExeComboBox,	L"CmdLnHistory");

	IniFile->WriteBoolGen(L"ExeDlgLogStdOut",	LogStdOutCheckBox);
	IniFile->WriteBoolGen(L"ExeDlgCopyStdOut",	CopyStdOutCheckBox);
	IniFile->WriteBoolGen(L"ExeDlgSaveStdOut",	SaveStdOutCheckBox);
	IniFile->WriteBoolGen(L"ExeDlgListStdOut",	ListStdOutCheckBox);
	IniFile->WriteStrGen(L"ExeDlgSaveName",		SaveNameEdit);
	IniFile->WriteBoolGen(L"ExeDlgRunAs",		RunAsCheckBox);
	IniFile->WriteBoolGen(L"ExeDlgUacDlg",		UacDlgCheckBox);

	inp_CurName = inp_LastCmd = false;
	FileRec = nullptr;
}

//---------------------------------------------------------------------------
void __fastcall TExeCmdDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}

//---------------------------------------------------------------------------
//項目の削除
//---------------------------------------------------------------------------
void __fastcall TExeCmdDlg::DelItemActionExecute(TObject *Sender)
{
	del_ComboBox_history(ExeComboBox);
}
//---------------------------------------------------------------------------
void __fastcall TExeCmdDlg::DelItemActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !ExeComboBox->Text.IsEmpty();
}
//---------------------------------------------------------------------------
//履歴のクリア
//---------------------------------------------------------------------------
void __fastcall TExeCmdDlg::ClrHistoryItemClick(TObject *Sender)
{
	ExeComboBox->Clear();
}

//---------------------------------------------------------------------------
//確定
//---------------------------------------------------------------------------
void __fastcall TExeCmdDlg::OkActionExecute(TObject *Sender)
{
	add_ComboBox_history(ExeComboBox);
}
//---------------------------------------------------------------------------
void __fastcall TExeCmdDlg::OkActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	if (!Trim(ExeComboBox->Text).IsEmpty())
		ap->Enabled = SaveStdOutCheckBox->Checked? !Trim(SaveNameEdit->Text).IsEmpty() : true;
	else
		ap->Enabled = false;

	const bool options_enabled = !RunAsCheckBox->Checked && !UacDlgCheckBox->Checked;
	for (int i=0; i<OptGroupBox->ControlCount; i++) {
		TControl *control = OptGroupBox->Controls[i];
		if (control->Enabled!=options_enabled) control->Enabled = options_enabled;
	}
}
//---------------------------------------------------------------------------

