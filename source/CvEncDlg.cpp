//----------------------------------------------------------------------//
// NyanFi																//
//  文字コードの変換													//
//----------------------------------------------------------------------//
#include "Global.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "CvEncDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TCvTxtEncDlg *CvTxtEncDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TCvTxtEncDlg::TCvTxtEncDlg(TComponent* Owner)
	: TForm(Owner), OppPathAvailable(true)
{
}
//---------------------------------------------------------------------------
void __fastcall TCvTxtEncDlg::FormCreate(TObject *Sender)
{
	TStrings *code_items = OutCodeComboBox->Items;
	code_items->BeginUpdate();
	try {
		code_items->Clear();
		for (int i=0; i<MAX_SAVE_CODEPAGES; i++) {
			if (!SameText(SaveCodePages[i].name, L"UTF-8N")) code_items->Add(SaveCodePages[i].name);
		}
	}
	__finally {
		code_items->EndUpdate();
	}

	set_ComboBoxText(OutLnBrkComboBox, L"CR/LF\nLF\nCR\n");
}
//---------------------------------------------------------------------------
void __fastcall TCvTxtEncDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	Caption = L"文字コードの変換" + TitleInf;

	IniFile->LoadPosInfo(this, DialogCenter);
	int idx = IniFile->ReadIntGen(L"CvTextEncCode");
	OutCodeComboBox->ItemIndex = (idx>=0 && idx<OutCodeComboBox->Items->Count)? idx : 0;
	idx = IniFile->ReadIntGen(L"CvTextEncLnBrk");
	OutLnBrkComboBox->ItemIndex = (idx>=0 && idx<OutLnBrkComboBox->Items->Count)? idx : 0;
	BomCheckBox->Checked		= IniFile->ReadBoolGen(L"CvTextEncBOM", true);
	OutCodeComboBoxClick(NULL);
	CurrentCheckBox->Checked = IniFile->ReadBoolGen(L"CvTextEncCurrent", false);
	CurrentCheckBoxClick(NULL);
}
//---------------------------------------------------------------------------
void __fastcall TCvTxtEncDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);
	IniFile->WriteIntGen(L"CvTextEncCode",	OutCodeComboBox);
	IniFile->WriteIntGen(L"CvTextEncLnBrk",	OutLnBrkComboBox);
	IniFile->WriteBoolGen(L"CvTextEncBOM",	BomCheckBox);
	//開始で確定した場合だけ、次回の出力先として記憶する
	if (ModalResult==mrOk)
		IniFile->WriteBoolGen(L"CvTextEncCurrent", CurrentCheckBox);

	TitleInf = EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TCvTxtEncDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#ConvertTextEnc");
}
//---------------------------------------------------------------------------
void __fastcall TCvTxtEncDlg::OutCodeComboBoxClick(TObject *Sender)
{
	BomCheckBox->Enabled = OutCodeComboBox->ItemIndex>=0 && StartsText(L"UTF-", OutCodeComboBox->Text);
}
//---------------------------------------------------------------------------

void __fastcall TCvTxtEncDlg::CurrentCheckBoxClick(TObject *Sender)
{
	bool to_cur = CurrentCheckBox->Checked;
	DestLabel->Caption = to_cur? UnicodeString(L"出力先：元ファイルと同じ場所（上書き）") : L"出力先：反対パス " + OppPath;
	if (!to_cur && !OppPathAvailable)
		DestLabel->Caption = L"出力先：反対パス（出力不可） " + OppPath;
	DestLabel->Hint = DestLabel->Caption;
	if (!to_cur && !OppPathAvailable)
		DestLabel->Hint += L"（反対パスへ出力できません。カレントでの変換を選択してください）";
	OkButton->Caption = to_cur? L"上書き変換" : L"開始";
	OkButton->Enabled = to_cur || OppPathAvailable;
}
//---------------------------------------------------------------------------
