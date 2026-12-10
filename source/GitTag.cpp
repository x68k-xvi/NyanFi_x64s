//----------------------------------------------------------------------//
// NyanFi																//
//  Gitタグ設定															//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "GitTag.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TSetGitTagDlg *SetGitTagDlg = nullptr;

namespace {

bool valid_git_tag_name(const UnicodeString &name)
{
	int len = name.Length();
	if (len==0 || name==L"@" || name[1]==L'-' || name[1]==L'/' ||
		name[len]==L'/' || name[len]==L'.' || name[1]==L'.' ||
		ContainsStr(name, L"..") || ContainsStr(name, L"@{") ||
		ContainsStr(name, L"//") || ContainsStr(name, L"/.") ||
		EndsStr(L".lock", name) || ContainsStr(name, L".lock/"))
			return false;

	for (int i=1; i<=len; i++) {
		wchar_t ch = name[i];
		if (ch<=L' ' || ch==0x7f) return false;
		switch (ch) {
		case L'~':
		case L'^':
		case L':':
		case L'?':
		case L'*':
		case L'[':
		case L'\\':
		case L'"':
			return false;
		}
	}
	return true;
}

}

//---------------------------------------------------------------------------
__fastcall TSetGitTagDlg::TSetGitTagDlg(TComponent* Owner)
	: TForm(Owner),
	  IsCommit(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TSetGitTagDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	NameEdit->Text = EmptyStr;
	AnnotateMemo->Lines->Clear();
	OkBtn->ModalResult = mrOk;

	if (IsCommit) {
		Caption = L"コミット";
		TagPanel->Visible	 = false;
		CommitPanel->Visible = true;
		if (AnnotateMemo->CanFocus()) AnnotateMemo->SetFocus();
	}
	else {
		Caption = L"コミットにタグを付ける";
		CommitPanel->Visible = false;
		TagPanel->Visible	 = true;
		AnnotateCheckBox->Checked = IniFile->ReadBoolGen(L"GitTagAnnotate");
		if (NameEdit->CanFocus()) NameEdit->SetFocus();
	}

	GitParam = EmptyStr;

	AnnotateMemo->Color 	  = get_WinColor();
	AnnotateMemo->Font->Color = get_TextColor();
}
//---------------------------------------------------------------------------
void __fastcall TSetGitTagDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	if (!IsCommit) IniFile->WriteBoolGen(L"GitTagAnnotate", AnnotateCheckBox->Checked);

	IsCommit = false;
}

//---------------------------------------------------------------------------
//確定
//---------------------------------------------------------------------------
void __fastcall TSetGitTagDlg::OkActionExecute(TObject *Sender)
{
	OkBtn->ModalResult = mrNone;
	GitParam = EmptyStr;

	if (!IsCommit && !valid_git_tag_name(NameEdit->Text)) return;

	if (IsCommit || AnnotateCheckBox->Checked) {
		auto fbuf = std::make_unique<TStringList>();
		fbuf->Assign(AnnotateMemo->Lines);
		fbuf->LineBreak = L"\n";
		fbuf->WriteBOM	= false;
		if (!saveto_TextUTF8(EditMsgFile, fbuf.get())) {
			msgbox_ERR(LoadUsrMsg(USTR_FaildSave, L"Git メッセージ"));
			return;
		}
	}

	//コミット
	if (IsCommit) {
		GitParam.sprintf(L"commit -F \"%s\"", yen_to_slash(EditMsgFile).c_str());
	}
	//タグ
	else {
		GitParam = L"tag";
		if (AnnotateCheckBox->Checked) {
			GitParam.cat_sprintf(L" -a -F \"%s\"", yen_to_slash(EditMsgFile).c_str());
		}
		GitParam.cat_sprintf(L" -- %s", NameEdit->Text.c_str());
		if (!CommitID.IsEmpty()) GitParam.cat_sprintf(L" %s", CommitID.c_str());
	}

	OkBtn->ModalResult = mrOk;
}
//---------------------------------------------------------------------------
void __fastcall TSetGitTagDlg::OkActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;

	if (IsCommit) {
		ErrMarkList->SetErrFrame(this, NameEdit, false);
		ap->Enabled = !AnnotateMemo->Lines->Text.IsEmpty();
	}
	else {
		bool name_ng = !valid_git_tag_name(NameEdit->Text);
		ErrMarkList->SetErrFrame(this, NameEdit, name_ng);
		ap->Enabled = !name_ng
			&& (!AnnotateCheckBox->Checked || !AnnotateMemo->Lines->Text.IsEmpty());
		AnnotateMemo->Color = get_WinColor(!AnnotateCheckBox->Checked);
	}
}

//---------------------------------------------------------------------------
void __fastcall TSetGitTagDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if (equal_ESC(KeyStr)) {
		Key = 0;
		ModalResult = mrCancel;
	}
	else if (SameText(KeyStr, L"Ctrl+ENTER")) {
		Key = 0;
		OkActionUpdate(OkAction);
		if (OkAction->Enabled) {
			OkAction->Execute();
			if (!GitParam.IsEmpty()) ModalResult = mrOk;
		}
	}
}
//---------------------------------------------------------------------------

