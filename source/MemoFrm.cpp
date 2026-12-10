//----------------------------------------------------------------------//
// NyanFi																//
//  Edit コマンド用メモボックス											//
//----------------------------------------------------------------------//
#include "UserMdl.h"
#include "Global.h"
#include "MemoFrm.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TMemoForm *MemoForm = nullptr;

//---------------------------------------------------------------------------
__fastcall TMemoForm::TMemoForm(TComponent* Owner)
	: TForm(Owner), LinesBuff(std::make_unique<TStringList>())
{
}
//---------------------------------------------------------------------------
void __fastcall TMemoForm::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_BtnMarkStyle(HideOptBtn, UBMK_BDOWN);
	set_BtnMarkStyle(ShowOptBtn, UBMK_BUP);

	IniFile->LoadPosInfo(this, DialogCenter);

	HideOptBtn->Hint = LoadUsrMsg(USTR_HideOptPanel);
	ShowOptBtn->Hint = LoadUsrMsg(USTR_ShowOptPanel);

	AssignScaledFont(MemoBox, ViewerFont);
	//※入力の際にフォントが変わってしまうのを抑制
	DWORD lParam = ::SendMessage(MemoBox->Handle, EM_GETLANGOPTIONS, 0, 0);
	lParam &= ~IMF_DUALFONT;
	::SendMessage(MemoBox->Handle, EM_SETLANGOPTIONS, 0, lParam);

	//タブストップ幅をリセット(8)
	int tab_size = 8 * 4;
	MemoBox->Perform(EM_SETTABSTOPS, 1, (LPARAM)&tab_size);
	//左余白設定
	MemoBox->Perform(EM_SETMARGINS, EC_LEFTMARGIN, (NativeInt)8);

	//テキスト内容を設定
	MemoBox->Lines->Assign(LinesBuff.get());

	//行間設定
	MemoBox->SelectAll();
	int f_hi = std::max(abs(MemoBox->Font->Height), 1);
	TParaFormat2 pf2 = {sizeof(TParaFormat2)};
	pf2.dwMask = PFM_LINESPACING;
	pf2.bLineSpacingRule = 5;	//dyLineSpacing/20 行単位
	pf2.dyLineSpacing	 = 20 * ViewTxtInterLn / f_hi;
	MemoBox->Perform(EM_SETPARAFORMAT, 0, (LPARAM)&pf2);
	MemoBox->Font->Color = (col_fgEdBox!=col_None)? col_fgEdBox : get_ViewFgCol();
	MemoBox->Color		 = (col_bgEdBox!=col_None)? col_bgEdBox : get_ViewBgCol();

	//下部パネル
	OptPanel->Visible = IniFile->ReadBoolGen(L"MemoFormShowOpt", true);
	BlankPanel->Visible = !OptPanel->Visible;
	set_ControlRBCorner(MemoBox, BlankPanel);

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}
//---------------------------------------------------------------------------
void __fastcall TMemoForm::WmFormShowed(TMessage &msg)
{
	if (MemoBox->CanFocus()) MemoBox->SetFocus();
	MemoBox->SelStart = 0;
	MemoBox->ClearUndo();
}

//---------------------------------------------------------------------------
void __fastcall TMemoForm::FormClose(TObject *Sender, TCloseAction &Action)
{
	LinesBuff->Assign(MemoBox->Lines);
	MemoBox->Lines->Clear();

	IniFile->SavePosInfo(this);

	IniFile->WriteBoolGen(L"MemoFormShowOpt",	OptPanel->Visible);
}
//---------------------------------------------------------------------------
void __fastcall TMemoForm::FormResize(TObject *Sender)
{
	set_ControlRBCorner(MemoBox, BlankPanel);
}
//---------------------------------------------------------------------------
void __fastcall TMemoForm::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if (equal_ESC(KeyStr)) {
		Key = 0;
		ModalResult = mrCancel;
	}
	else if (SameText(KeyStr, L"Ctrl+ENTER")) {
		Key = 0;
		ModalResult = mrOk;
	}
	else if (SameText(KeyStr, L"Alt+O")) {
		ChgOptBtnClick(NULL);
	}
	else {
		SpecialKeyProc(this, Key, Shift);
	}
}
//---------------------------------------------------------------------------
void __fastcall TMemoForm::MemoBoxChange(TObject *Sender)
{
	if (!MemoBox->Visible || !BlankPanel->Visible) return;

	const int left = MemoBox->Left + MemoBox->ClientWidth - BlankPanel->Width;
	const int top  = MemoBox->Top  + MemoBox->ClientHeight - BlankPanel->Height;
	if (BlankPanel->Left!=left || BlankPanel->Top!=top) set_ControlRBCorner(MemoBox, BlankPanel);
}

//---------------------------------------------------------------------------
//下部パネルの開閉
//---------------------------------------------------------------------------
void __fastcall TMemoForm::ChgOptBtnClick(TObject *Sender)
{
	BlankPanel->Visible = !BlankPanel->Visible;
	OptPanel->Visible	= !OptPanel->Visible;
	set_ControlRBCorner(MemoBox, BlankPanel);
}

//---------------------------------------------------------------------------
//元に戻す
//---------------------------------------------------------------------------
void __fastcall TMemoForm::UndoActionExecute(TObject *Sender)
{
	MemoBox->Undo();
}
//---------------------------------------------------------------------------
void __fastcall TMemoForm::UndoActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = MemoBox->CanUndo;
}

//---------------------------------------------------------------------------
//貼り付け
//  UserModule.EditPaste1 が機能しないため
//---------------------------------------------------------------------------
void __fastcall TMemoForm::PasteActionExecute(TObject *Sender)
{
	MemoBox->PasteFromClipboard();
}
//---------------------------------------------------------------------------
void __fastcall TMemoForm::PasteActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = Clipboard()->HasFormat(CF_TEXT)
		|| Clipboard()->HasFormat(CF_UNICODETEXT);
}

//---------------------------------------------------------------------------
//カーソル行を削除
//---------------------------------------------------------------------------
void __fastcall TMemoForm::DelLineActionExecute(TObject *Sender)
{
	int lno = MemoBox->Perform(EM_LINEFROMCHAR, -1, (NativeInt)0);
	if (lno>=0 && lno<MemoBox->Lines->Count) MemoBox->Lines->Delete(lno);
}
//---------------------------------------------------------------------------
void __fastcall TMemoForm::DelLineActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = MemoBox->Focused() && MemoBox->Lines->Count>0;
}

//---------------------------------------------------------------------------
//Web で検索
//---------------------------------------------------------------------------
void __fastcall TMemoForm::WebSearchActionExecute(TObject *Sender)
{
	exe_WebSearch(MemoBox->SelText);
}
//---------------------------------------------------------------------------
void __fastcall TMemoForm::WebSearchActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	const UnicodeString selection = MemoBox->SelText;
	ap->Enabled = !WebSeaUrl.IsEmpty() && !selection.IsEmpty();
	ap->Caption = get_WebSeaCaption(selection);
}

//---------------------------------------------------------------------------
//背景色を変更
//---------------------------------------------------------------------------
void __fastcall TMemoForm::ColBgItemClick(TObject *Sender)
{
	UserModule->ColorDlg->Color = (col_bgEdBox!=col_None)? col_bgEdBox : MemoBox->Color;
	if (UserModule->ColorDlg->Execute()) {
		MemoBox->Color = col_bgEdBox = UserModule->ColorDlg->Color;
		ColorList->Values[L"bgEdBox"] = IntToStr((int)col_bgEdBox);
	}
}
//---------------------------------------------------------------------------
//文字色を変更
//---------------------------------------------------------------------------
void __fastcall TMemoForm::ColFgItemClick(TObject *Sender)
{
	UserModule->ColorDlg->Color = (col_fgEdBox!=col_None)? col_fgEdBox : MemoBox->Font->Color;
	if (UserModule->ColorDlg->Execute()) {
		MemoBox->Font->Color = col_fgEdBox = UserModule->ColorDlg->Color;
		ColorList->Values[L"fgEdBox"] = IntToStr((int)col_fgEdBox);
	}
}
//---------------------------------------------------------------------------
//デフォルトに戻す
//---------------------------------------------------------------------------
void __fastcall TMemoForm::ColDefItemClick(TObject *Sender)
{
	MemoBox->Color		 = get_ViewBgCol();
	MemoBox->Font->Color = get_ViewFgCol();

	col_bgEdBox = col_fgEdBox = col_None;
	ColorList->Values[L"bgEdBox"] = IntToStr((int)col_bgEdBox);
	ColorList->Values[L"fgEdBox"] = IntToStr((int)col_fgEdBox);
}
//---------------------------------------------------------------------------
