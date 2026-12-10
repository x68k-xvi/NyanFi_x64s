//----------------------------------------------------------------------//
// NyanFi																//
//  重複ファイルの検索ダイアログ										//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "DuplDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFindDuplDlg *FindDuplDlg = nullptr;

namespace
{
const int DEFAULT_MAX_SIZE_MB = 128;

int ValidItemIndex(TStrings *items, int index)
{
	return (index>=0 && index<items->Count)? index : 0;
}

int ValidMaxSizeMB(const UnicodeString &text)
{
	int value;
	return (TryStrToInt(text, value) && value>0)? value : DEFAULT_MAX_SIZE_MB;
}
}

//---------------------------------------------------------------------------
__fastcall TFindDuplDlg::TFindDuplDlg(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TFindDuplDlg::FormCreate(TObject *Sender)
{
	set_ComboBoxText(AlgComboBox, HASH_ALG_LIST);
	MaxSizeEdit->MaxLength = 10;
}
//---------------------------------------------------------------------------
void __fastcall TFindDuplDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	AlgComboBox->ItemIndex = ValidItemIndex(AlgComboBox->Items, IniFile->ReadIntGen(L"FindDuplAlg"));
	MaxSizeEdit->Text = UnicodeString(ValidMaxSizeMB(
		IniFile->ReadStrGen(L"FindDuplMax", UnicodeString(DEFAULT_MAX_SIZE_MB))));
	OppPathCheckBox->Checked = IniFile->ReadBoolGen(L"FindDuplOppPath");
	SubDirCheckBox->Checked  = IniFile->ReadBoolGen(L"FindDuplSubDir");
	ExcSymCheckBox->Checked	 = IniFile->ReadBoolGen(L"FindDuplExcSym",	true);
	ResLinkCheckBox->Checked = IniFile->ReadBoolGen(L"FindDuplResLink");

	ClientHeight = TopPanel->Height + (OptPanel->Visible? OptPanel->Height : SCALED_THIS(16)) + BottomPanel->Height;

	Caption = OptPanel->Visible? L"重複ファイルの検索" : L"重複ファイルの検索 (左右 - 選択)";
}
//---------------------------------------------------------------------------
void __fastcall TFindDuplDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	AlgComboBox->ItemIndex = ValidItemIndex(AlgComboBox->Items, AlgComboBox->ItemIndex);
	MaxSizeEdit->Text = UnicodeString(ValidMaxSizeMB(MaxSizeEdit->Text));

	IniFile->WriteIntGen(L"FindDuplAlg",		AlgComboBox->ItemIndex);
	IniFile->WriteStrGen(L"FindDuplMax",		MaxSizeEdit->Text);
	IniFile->WriteBoolGen(L"FindDuplOppPath",	OppPathCheckBox->Checked);
	IniFile->WriteBoolGen(L"FindDuplSubDir",	SubDirCheckBox->Checked);
	IniFile->WriteBoolGen(L"FindDuplExcSym",	ExcSymCheckBox->Checked);
	IniFile->WriteBoolGen(L"FindDuplResLink",	ResLinkCheckBox->Checked);
}

//---------------------------------------------------------------------------
void __fastcall TFindDuplDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#FindDuplDlg");
}
//---------------------------------------------------------------------------
