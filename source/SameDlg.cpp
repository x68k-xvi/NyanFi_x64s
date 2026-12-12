//----------------------------------------------------------------------//
// NyanFi																//
//  同名ファイルの処理ダイアログ										//
//----------------------------------------------------------------------//
#include "Global.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "SameDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TSameNameDlg *SameNameDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TSameNameDlg::TSameNameDlg(TComponent* Owner)
	: TForm(Owner),
	  InhAllChk(false),
	  KeyHandled(false),
	  CopyAll(false),
	  CopyMode(0),
	  IsSamePath(false),
	  TaskNo(-1),
	  CurSrcSize(0),
	  CurDstSize(0),
	  CurSrcTime(0.0),
	  CurDstTime(0.0)
{
}
//---------------------------------------------------------------------------
void __fastcall TSameNameDlg::FormCreate(TObject *Sender)
{
}
//---------------------------------------------------------------------------
void __fastcall TSameNameDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	set_ListBoxItemHi(InfoListBox);
	InfoListBox->Color = get_ListBgCol();

	UnicodeString tmp;
	InhAllChk = true;
	if (CopyMode!=CPYMD_MAN_REN) {
		tmp.sprintf(L"SameDlgCopyAll%u", TaskNo + 1);
		AllCheckBox->Checked = CopyAll = IniFile->ReadBoolGen(tmp.c_str(), true);
	}
	else {
		AllCheckBox->Checked = CopyAll = false;
	}
	InhAllChk = false;

	Mode0Btn->Enabled = !IsSamePath;
	Mode1Btn->Enabled = !IsSamePath;
	Mode2Btn->Enabled = !IsSamePath;

	if (IsSamePath && CopyMode<CPYMD_AUT_REN) CopyMode = CPYMD_MAN_REN;

	switch (CopyMode) {
	case CPYMD_OW:		Mode0Btn->Checked = true; break;
	case CPYMD_NEW:		Mode1Btn->Checked = true; break;
	case CPYMD_SKIP:	Mode2Btn->Checked = true; break;
	case CPYMD_AUT_REN:	Mode3Btn->Checked = true; break;
	case CPYMD_MAN_REN:	Mode4Btn->Checked = true; break;
	}

	ModeBtnClick(nullptr);

	InfoListBox->Clear();
	//サーバー上のパス ('/' で始まる) は '/' で分ける
	auto dir_of = [](const UnicodeString &s) -> UnicodeString {
		if (s.Pos(L"/")!=1) return ExtractFileDir(s);
		const int p = s.LastDelimiter(L"/");
		return (p>1)? s.SubString(1, p - 1) : UnicodeString(L"/");
	};
	auto name_of = [](const UnicodeString &s) -> UnicodeString {
		if (s.Pos(L"/")!=1) return ExtractFileName(s);
		return s.SubString(s.LastDelimiter(L"/") + 1, s.Length());
	};

	InfoListBox->Items->Add(name_of(CurSrcName));

	InfoListBox->Items->Add(L"元: " + dir_of(CurSrcName));
	InfoListBox->Items->Add(EmptyStr);

	InfoListBox->Items->Add(L"先: " + dir_of(CurDstName));
	InfoListBox->Items->Add(EmptyStr);

	tmp = L"サイズ: ";
	if (CurSrcSize == CurDstSize)
		tmp += L"同じ";
	else
		tmp.cat_sprintf(L"転送先の方が%s", (CurSrcSize<CurDstSize)? L"大きい" : L"小さい");
	InfoListBox->Items->Add(tmp);

	tmp = L"タイム: ";
	if (WithinPastMilliSeconds(CurSrcTime, CurDstTime, TimeTolerance)) {
		tmp += L"同じ";
		if (CurSrcTime!=CurDstTime) tmp += L" (許容誤差内)";
	}
	else {
		tmp.cat_sprintf(L"転送先の方が%s", (CurSrcTime<CurDstTime)? L"新しい" : L"古い");
	}
	InfoListBox->Items->Add(tmp);
}
//---------------------------------------------------------------------------
void __fastcall TSameNameDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	if (CopyMode!=CPYMD_MAN_REN) {
		UnicodeString key;
		key.sprintf(L"SameDlgCopyAll%u", TaskNo + 1);
		IniFile->WriteBoolGen(key.c_str(), CopyAll);
	}
}

//---------------------------------------------------------------------------
//モード変更
//---------------------------------------------------------------------------
void __fastcall TSameNameDlg::ModeBtnClick(TObject *Sender)
{
	RenameEdit->Enabled = false;

	if (Mode0Btn->Checked) {
		CopyMode = CPYMD_OW;
		if (Mode0Btn->CanFocus()) Mode0Btn->SetFocus();
	}
	else if (Mode1Btn->Checked) {
		CopyMode = CPYMD_NEW;
		if (Mode1Btn->CanFocus()) Mode1Btn->SetFocus();
	}
	else if (Mode2Btn->Checked) {
		CopyMode = CPYMD_SKIP;
		if (Mode2Btn->CanFocus()) Mode2Btn->SetFocus();
	}
	else if (Mode3Btn->Checked) {
		CopyMode = CPYMD_AUT_REN;
		if (Mode3Btn->CanFocus()) Mode3Btn->SetFocus();
	}
	else if (Mode4Btn->Checked) {
		CopyMode = CPYMD_MAN_REN;
		AllCheckBox->Checked = CopyAll = false;
		RenameEdit->Enabled = true;
		if (RenameEdit->CanFocus()) RenameEdit->SetFocus();
		int p = pos_r(L".", RenameEdit->Text) - 1;
		if (p<0) p = RenameEdit->Text.Length();
		RenameEdit->SelStart = p;
	}
}
//---------------------------------------------------------------------------
void __fastcall TSameNameDlg::AllCheckBoxClick(TObject *Sender)
{
	if (InhAllChk) return;

	CopyAll = AllCheckBox->Checked;
	Mode4Btn->Enabled = !CopyAll;

	if (CopyAll && Mode4Btn->Checked) Mode3Btn->Checked = true;
	RenameEdit->Enabled = Mode4Btn->Checked;
}

//---------------------------------------------------------------------------
//情報欄の描画
//---------------------------------------------------------------------------
void __fastcall TSameNameDlg::InfoListBoxDrawItem(TWinControl *Control, int Index,
		TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = static_cast<TListBox*>(Control);
	if (!lp || Index<0 || Index>=lp->Items->Count) return;
	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);
	cv->Brush->Color = get_ListBgCol();
	cv->FillRect(Rect);
	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + get_TopMargin(cv);

	if (Index==2 || Index==4) {
		//サイズ
		UnicodeString lbuf = L"    " + get_FileSizeStr((Index==2)? CurSrcSize : CurDstSize) + L" ";
		cv->Font->Color = get_ListFgCol();
		cv->TextOut(xp, yp, lbuf);
		xp += cv->TextWidth(lbuf);
		//タイム
		TDateTime dt = (Index==2)? CurSrcTime : CurDstTime;
		cv->Font->Color = get_TimeColor(dt, get_ListFgCol());
		cv->TextOut(xp, yp, format_DateTime(dt));
	}
	else {
		UnicodeString lbuf = lp->Items->Strings[Index];

		cv->Font->Color = (Index==0)? get_ExtColor(ExtractFileExt(lbuf)) :
			  (Index==1 || Index==3)? col_Folder : get_ListFgCol();

		if (Index==0 || Index==1 || Index==3)
			lbuf = minimize_str(lbuf, cv, Rect.Width() - 8, OmitEndOfName);

		if (Index==1 || Index==3)
			PathNameOut(lbuf, cv, xp, yp);
		else
			cv->TextOut(xp, yp, lbuf);
	}
}

//---------------------------------------------------------------------------
//名前欄でのキー操作
//---------------------------------------------------------------------------
void __fastcall TSameNameDlg::RenameEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if (equal_UP(KeyStr))	 {
		Mode3Btn->SetFocus();
		Key = 0;
	}
	else if (equal_DOWN(KeyStr)) {
		AllCheckBox->SetFocus();
		Key = 0;
	}
	else {
		KeyHandled = SpecialEditProc(Sender, Key, Shift);
	}
}
//---------------------------------------------------------------------------
void __fastcall TSameNameDlg::RenameEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled) {
		KeyHandled = false;
		Key = 0;
	}
}
//---------------------------------------------------------------------------

