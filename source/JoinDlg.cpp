//----------------------------------------------------------------------//
// NyanFi																//
//  テキストファイルの結合ダイアログ									//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "JoinDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TJoinTextDlg *JoinTextDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TJoinTextDlg::TJoinTextDlg(TComponent* Owner)
	: TForm(Owner)
{
}

//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	set_ComboBoxText(OutCodeComboBox,
		L"自動(先頭のコードに統一)\n"
		L"Shift_JIS\n"
		L"ISO-2022-JP\n"
		L"EUC-JP\n"
		L"UTF-8\n"
		L"UTF-16\n");

	OutCodeComboBox->ItemIndex = 0;

	set_ComboBoxText(OutLnBrkComboBox, L"CR/LF\nLF\nCR\n");
	OutLnBrkComboBox->ItemIndex = 0;
}
//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	int idx = IniFile->ReadIntGen(L"JoinTextOutCode");
	OutCodeComboBox->ItemIndex =
		(idx>=0 && idx<OutCodeComboBox->Items->Count)? idx : 0;
	idx = IniFile->ReadIntGen(L"JoinTextOutLnBrk");
	OutLnBrkComboBox->ItemIndex =
		(idx>=0 && idx<OutLnBrkComboBox->Items->Count)? idx : 0;
	TemplateEdit->Text		   = IniFile->ReadStrGen(L"JoinTextTemplate");
	BomCheckBox->Checked 	   = IniFile->ReadBoolGen(L"JoinTextBOM");

	set_ListBoxItemHi(SrcFileListBox, Font);
	UserModule->InitializeListBox(SrcFileListBox);
	if (OutNameEdit->CanFocus()) OutNameEdit->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	UserModule->UninitializeListBox();

	IniFile->SavePosInfo(this);
	IniFile->WriteIntGen(L"JoinTextOutCode",	OutCodeComboBox);
	IniFile->WriteIntGen(L"JoinTextOutLnBrk", OutLnBrkComboBox);
	IniFile->WriteStrGen(L"JoinTextTemplate",	TemplateEdit);
	IniFile->WriteBoolGen(L"JoinTextBOM",		BomCheckBox);
}

//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::SrcFileListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	TCanvas  *cv = lp->Canvas;
	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);
	cv->Font->Color = get_TextColor(State.Contains(odSelected));
	if (Index>=0 && Index<lp->Items->Count)
		cv->TextOut(Rect.Left + SCALED_THIS(4), Rect.Top + get_TopMargin(cv), lp->Items->Strings[Index]);
}

//---------------------------------------------------------------------------
//一覧でのキー操作
//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::SrcFileListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (UserModule->ListBoxOpeItem(get_KeyStr(Key, Shift))) Key = 0;
}

//---------------------------------------------------------------------------
//テンプレートの参照
//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::RefTpltBtnClick(TObject *Sender)
{
	UnicodeString inidir = def_if_empty(ExtractFileDir(to_absolute_name(TemplateEdit->Text)), ExePath);
	UserModule->PrepareOpenDlg(L"出力テンプレートの選択", F_FILTER_TXT, NULL, inidir);
	UserModule->OpenDlgToEdit(TemplateEdit, true);
}
//---------------------------------------------------------------------------
//テンプレートの編集
//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::EditTmpltActionExecute(TObject *Sender)
{
	open_by_TextEditor(to_absolute_name(TemplateEdit->Text));
}
//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::EditTmpltActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !Trim(TemplateEdit->Text).IsEmpty();
}

//---------------------------------------------------------------------------
//開始
//---------------------------------------------------------------------------
void __fastcall TJoinTextDlg::JoinActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = SrcFileListBox->Count>0 && !Trim(OutNameEdit->Text).IsEmpty();

	InvColIfEmpty(TemplateEdit);
	BomCheckBox->Enabled =
		OutCodeComboBox->ItemIndex>=0 && StartsStr(L"UTF-", OutCodeComboBox->Text);
}
//---------------------------------------------------------------------------

