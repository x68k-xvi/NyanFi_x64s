//----------------------------------------------------------------------//
// NyanFi																//
//  新規ファイルの作成ダイアログ										//
//----------------------------------------------------------------------//
#include "Global.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "NewDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TNewFileDlg *NewFileDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TNewFileDlg::TNewFileDlg(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TNewFileDlg::FormCreate(TObject *Sender)
{
	NewNameEdit->Tag = EDTAG_REF_CDIR;
	UserModule->SetUsrPopupMenu(this);

	TplComboBox->Tag = CBTAG_HISTORY;
}
//---------------------------------------------------------------------------
void __fastcall TNewFileDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ComboBox_AutoComp(this);

	IniFile->LoadPosInfo(this, DialogCenter);

	//ファイルリストの中央に表示
	TPoint p((Application->MainForm->Left + Application->MainForm->Width - Width) / 2,
			 (Application->MainForm->Top  + Application->MainForm->Height - Height) / 2);
	if (CurListTag>=0 && CurListTag<MAX_FILELIST && FileListBox[CurListTag]) {
		TControl *cp = static_cast<TControl*>(FileListBox[CurListTag]);
		p = cp->ClientToScreen(cp->ClientRect.CenteredRect(BoundsRect).Location);
	}
	TRect main_rc = Application->MainForm->BoundsRect;
	const long margin = SCALED_THIS(8);
	const long min_x = main_rc.Left + margin;
	const long max_x = main_rc.Right - Width - margin;
	const long min_y = main_rc.Top + margin;
	const long max_y = main_rc.Bottom - Height - margin;
	p.x = (max_x>=min_x)? std::clamp(p.x, min_x, max_x) : main_rc.Left;
	p.y = (max_y>=min_y)? std::clamp(p.y, min_y, max_y) : main_rc.Top;
	Left = p.x;
	Top  = p.y;

	IniFile->LoadComboBoxItems(TplComboBox,	L"NewTplHistory");

	TplRefDir = IniFile->ReadStrGen(L"NewFileTplDir", ExePath);
	NewExeCmdEdit->Text = IniFile->ReadStrGen(L"NewFileExeCmd",
							!IniFile->KeyExists(L"General", L"NewFileExeCmd")? L"OpenByWin" : L"");

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}
//---------------------------------------------------------------------------
void __fastcall TNewFileDlg::WmFormShowed(TMessage &msg)
{
	if (TplComboBox->Items->Count>0) {
		TplComboBox->ItemIndex = 0;
		TplComboBoxClick(nullptr);
	}
	else {
		NewNameEdit->Clear();
	}
}
//---------------------------------------------------------------------------
void __fastcall TNewFileDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);
	IniFile->SaveComboBoxItems(TplComboBox,	L"NewTplHistory");
	IniFile->WriteStrGen(L"NewFileTplDir", TplRefDir);
	IniFile->WriteStrGen(L"NewFileExeCmd", NewExeCmdEdit);
}

//---------------------------------------------------------------------------
void __fastcall TNewFileDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#NewFile");
}

//---------------------------------------------------------------------------
void __fastcall TNewFileDlg::TplComboBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TComboBox *combo_box = dynamic_cast<TComboBox*>(Control);
	if (!combo_box) return;

	TCanvas *cv = combo_box->Canvas;
	cv->FillRect(Rect);

	int xp = Rect.Left + SCALED_THIS(2);
	int yp = Rect.Top  + get_TopMargin(cv);
	UnicodeString tnam = (Index>=0 && Index<combo_box->Items->Count)?
		combo_box->Items->Strings[Index] : combo_box->Text;
	if (tnam.IsEmpty()) return;

	//アイコン
	draw_SmallIcon2(tnam, cv, xp, std::max(yp + (cv->TextHeight(L"Q") - SCALED_THIS(16))/2, 0), this);
	xp += SCALED_THIS(20);
	//ファイル名
	cv->TextOut(xp, yp, ExtractFileName(tnam));
}

//---------------------------------------------------------------------------
//テンプレートの選択
//---------------------------------------------------------------------------
void __fastcall TNewFileDlg::RefTplBtnClick(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"テンプレートの選択", F_FILTER_ALL, nullptr, TplRefDir);
	UnicodeString fnam;
	if (UserModule->OpenDlgToStr(fnam, true)) {
		add_ComboBox_history(TplComboBox, fnam);
		TplRefDir = ExtractFilePath(to_absolute_name(fnam));
		TplComboBox->ItemIndex = 0;
		TplComboBoxClick(nullptr);
	}
}
//---------------------------------------------------------------------------
void __fastcall TNewFileDlg::TplComboBoxClick(TObject *Sender)
{
	const UnicodeString new_name = ExtractFileName(TplComboBox->Text);
	NewNameEdit->Text = new_name;
	if (NewNameEdit->CanFocus()) NewNameEdit->SetFocus();

	int p = pos_r(L".", new_name) - 1;
	if (p<0) p = new_name.Length();
	NewNameEdit->SelStart  = 0;
	NewNameEdit->SelLength = p;
}
//---------------------------------------------------------------------------
void __fastcall TNewFileDlg::OkActionUpdate(TObject *Sender)
{
	TAction *ap = static_cast<TAction*>(Sender);
	ap->Enabled = !TplComboBox->Text.IsEmpty();
	NewNameEdit->Enabled = ap->Enabled;
}
//---------------------------------------------------------------------------

