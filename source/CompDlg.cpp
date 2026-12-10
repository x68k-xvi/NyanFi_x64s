//----------------------------------------------------------------------//
// NyanFi																//
//  同名ファイルの比較ダイアログ										//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "CompDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFileCompDlg *FileCompDlg = nullptr;

namespace
{
int ValidItemIndex(TStrings *items, int index)
{
	return (index>=0 && index<items->Count)? index : 0;
}
}

//---------------------------------------------------------------------------
__fastcall TFileCompDlg::TFileCompDlg(TComponent* Owner)
	: TForm(Owner), AllDirHasSize(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TFileCompDlg::FormCreate(TObject *Sender)
{
	set_ComboBoxText(AlgComboBox, HASH_ALG_LIST);
}
//---------------------------------------------------------------------------
void __fastcall TFileCompDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	TimeRadioGroup->ItemIndex = ValidItemIndex(TimeRadioGroup->Items, IniFile->ReadIntGen(L"CompModeT"));
	SizeRadioGroup->ItemIndex = ValidItemIndex(SizeRadioGroup->Items, IniFile->ReadIntGen(L"CompModeS"));
	HashRadioGroup->ItemIndex = ValidItemIndex(HashRadioGroup->Items, IniFile->ReadIntGen(L"CompModeH"));
	AlgComboBox->ItemIndex = ValidItemIndex(AlgComboBox->Items, IniFile->ReadIntGen(L"CompAlg"));
	IdRadioGroup->ItemIndex = ValidItemIndex(IdRadioGroup->Items, IniFile->ReadIntGen(L"CompID"));
	if (IdRadioGroup->ItemIndex>0) HashRadioGroup->ItemIndex = 0;

	CmpDirCheckBox->Checked   = IniFile->ReadBoolGen(L"CompDir");
	CmpArcCheckBox->Checked   = IniFile->ReadBoolGen(L"CompArc");
	SelOppCheckBox->Checked   = IniFile->ReadBoolGen(L"CompSelOpp");
	ReverseCheckBox->Checked  = IniFile->ReadBoolGen(L"CompReverse");
	SelMaskCheckBox->Checked  = IniFile->ReadBoolGen(L"CompSelMask");
}
//---------------------------------------------------------------------------
void __fastcall TFileCompDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	IniFile->WriteIntGen(L"CompModeT",	 	TimeRadioGroup);
	IniFile->WriteIntGen(L"CompModeS",	 	SizeRadioGroup);
	IniFile->WriteIntGen(L"CompModeH",	 	HashRadioGroup);
	IniFile->WriteIntGen(L"CompAlg",		AlgComboBox);
	IniFile->WriteIntGen(L"CompID",		 	IdRadioGroup);
	IniFile->WriteBoolGen(L"CompDir",	 	CmpDirCheckBox);
	IniFile->WriteBoolGen(L"CompArc",	 	CmpArcCheckBox);
	IniFile->WriteBoolGen(L"CompSelOpp",	SelOppCheckBox);
	IniFile->WriteBoolGen(L"CompReverse", 	ReverseCheckBox);
	IniFile->WriteBoolGen(L"CompSelMask", 	SelMaskCheckBox);
}
//---------------------------------------------------------------------------
void __fastcall TFileCompDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#CompareDlg");
}
//---------------------------------------------------------------------------
void __fastcall TFileCompDlg::OptRadioGroupClick(TObject *Sender)
{
	TRadioGroup *rp = dynamic_cast<TRadioGroup *>(Sender);
	if (!rp) return;

	if (rp==HashRadioGroup && rp->ItemIndex>0) IdRadioGroup->ItemIndex = 0;
	if (rp==IdRadioGroup && rp->ItemIndex>0) HashRadioGroup->ItemIndex = 0;
}

//---------------------------------------------------------------------------
void __fastcall TFileCompDlg::OkActionUpdate(TObject *Sender)
{
	SizeRadioGroup->Enabled = !CmpDirCheckBox->Checked || AllDirHasSize;

	HashRadioGroup->Enabled = !CmpDirCheckBox->Checked && SizeRadioGroup->ItemIndex==2 && !CurStt->is_FTP && !OppStt->is_FTP;
	AlgComboBox->Enabled	= HashRadioGroup->Enabled;

	IdRadioGroup->Enabled	= !CmpDirCheckBox->Checked && (SizeRadioGroup->ItemIndex==0 || SizeRadioGroup->ItemIndex==2)
								&& !CurStt->is_Arc && !OppStt->is_Arc && !CurStt->is_FTP && !OppStt->is_FTP;

	CmpArcCheckBox->Enabled	= CmpDirCheckBox->Checked;

	TimePanel->Color = get_PanelColor(TimeRadioGroup->ItemIndex==0);
	SizePanel->Color = get_PanelColor(!SizeRadioGroup->Enabled || SizeRadioGroup->ItemIndex==0);
	HashPanel->Color = get_PanelColor(!HashRadioGroup->Enabled || HashRadioGroup->ItemIndex==0);
	IdPanel->Color	 = get_PanelColor(!IdRadioGroup->Enabled   || IdRadioGroup->ItemIndex==0);

	((TAction*)Sender)->Enabled = true;
}
//---------------------------------------------------------------------------

