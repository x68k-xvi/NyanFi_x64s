//----------------------------------------------------------------------//
// NyanFi																//
//  ディレクトリの比較ダイアログ										//
//----------------------------------------------------------------------//
#include "Global.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "DiffDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TDiffDirDlg *DiffDirDlg = nullptr;

namespace
{
bool HasEffectiveMask(const UnicodeString &masks)
{
	TStringDynArray mask_list = SplitString(masks, L";");
	for (int i=0; i<mask_list.Length; i++) {
		if (!mask_list[i].Trim().IsEmpty()) return true;
	}
	return false;
}
}

//---------------------------------------------------------------------------
__fastcall TDiffDirDlg::TDiffDirDlg(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TDiffDirDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	IncMaskComboBox->Tag	= CBTAG_HISTORY;
	ExcMaskComboBox->Tag	= CBTAG_HISTORY;
	DiffExcDirComboBox->Tag = CBTAG_HISTORY;

	UnicodeString hntstr = LoadUsrMsg(USTR_HintMltSepSC);
	DiffExcDirComboBox->Hint = hntstr;
	IncMaskComboBox->Hint	 = hntstr;
	ExcMaskComboBox->Hint	 = hntstr;
}
//---------------------------------------------------------------------------
void __fastcall TDiffDirDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ComboBox_AutoComp(this);

	IniFile->LoadPosInfo(this, DialogCenter);

	IniFile->LoadComboBoxItems(IncMaskComboBox,		L"DiffIncMaskHistory");
	IniFile->LoadComboBoxItems(ExcMaskComboBox,		L"DiffExcMaskHistory");
	IniFile->LoadComboBoxItems(DiffExcDirComboBox,	L"DiffExcDirHistory");

	IncMaskComboBox->Text	 = IniFile->ReadStrGen(L"DiffIncMask", L"*.*");
	ExcMaskComboBox->Text	 = IniFile->ReadStrGen(L"DiffExcMask");
	DiffExcDirComboBox->Text = IniFile->ReadStrGen(L"DiffExcDir");
	SubDirCheckBox->Checked  = IniFile->ReadBoolGen(L"DiffSubDir");

	if (IncMaskComboBox->CanFocus()) {
		IncMaskComboBox->SetFocus();
		IncMaskComboBox->SelStart = IncMaskComboBox->Text.Length();
	}

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}
//---------------------------------------------------------------------------
void __fastcall TDiffDirDlg::WmFormShowed(TMessage &msg)
{
	if (!Visible) return;

	DiffExcDirComboBox->SelStart = 0;
}
//---------------------------------------------------------------------------
void __fastcall TDiffDirDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	if (ModalResult==mrOk) {
		if (!HasEffectiveMask(IncMaskComboBox->Text)) IncMaskComboBox->Text = L"*.*";
		add_ComboBox_history(IncMaskComboBox);
		add_ComboBox_history(ExcMaskComboBox);
		add_ComboBox_history(DiffExcDirComboBox);
	}

	IniFile->SaveComboBoxItems(IncMaskComboBox,		L"DiffIncMaskHistory");
	IniFile->SaveComboBoxItems(ExcMaskComboBox,		L"DiffExcMaskHistory");
	IniFile->SaveComboBoxItems(DiffExcDirComboBox,	L"DiffExcDirHistory");

	IniFile->WriteStrGen(L"DiffIncMask",	IncMaskComboBox->Text);
	IniFile->WriteStrGen(L"DiffExcMask",	ExcMaskComboBox->Text);
	IniFile->WriteStrGen(L"DiffExcDir",		DiffExcDirComboBox->Text);
	IniFile->WriteBoolGen(L"DiffSubDir",	SubDirCheckBox);
}

//---------------------------------------------------------------------------
void __fastcall TDiffDirDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#DiffDir");
}

//---------------------------------------------------------------------------
void __fastcall TDiffDirDlg::StartActionUpdate(TObject *Sender)
{
	TAction *ap = static_cast<TAction *>(Sender);
	ap->Enabled = !SrcDirEdit->Text.IsEmpty() && !DstDirEdit->Text.IsEmpty();

	DiffExcDirComboBox->Color = get_WinColor(!SubDirCheckBox->Checked);
}
//---------------------------------------------------------------------------
