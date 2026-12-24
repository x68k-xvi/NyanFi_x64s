//----------------------------------------------------------------------//
// NyanFi																//
//  ディレクトリ一括作成ダイアログ										//
//----------------------------------------------------------------------//
#include "Global.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "InpExDlg.h"
#include "CreDirsDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TCreateDirsDlg *CreateDirsDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TCreateDirsDlg::TCreateDirsDlg(TComponent* Owner)
	: TForm(Owner),
	  UndoAvailable(false),
	  HasCreatableItem(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::FormCreate(TObject *Sender)
{
	StrEdit->Tag = EDTAG_REF_CDIR;
	ListMemo->OnChange = ListMemoChange;
	UserModule->SetUsrPopupMenu(this);
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	StartEdit->Text = IniFile->ReadStrGen(L"CreDirsDlgStart");
	IncEdit->Text	= IniFile->ReadStrGen(L"CreDirsDlgInc");

	if (IniFile->ReadIntGen(L"CreDirsDlgSerMod", 1)>0)
		PstSerRadioBtn->Checked = true;
	else
		PreSerRadioBtn->Checked = true;

	StrEdit->Text	= IniFile->ReadStrGen(L"CreDirsDlgStr");
	if (IniFile->ReadIntGen(L"CreDirsDlgStrMod", 1)>0)
		PstStrRadioBtn->Checked = true;
	else
		PreStrRadioBtn->Checked = true;

	DtFmtEdit->Text    = IniFile->ReadStrGen(L"CreDirsDlgDtFmt");
	DateMaskEdit->Text = IniFile->ReadStrGen(L"CreDirsDlgDate", FormatDateTime("yyyy'/'01'/'01", Now()));

	if (IniFile->ReadIntGen(L"CreDirsDlgDateMod", 1)>0)
		PstDateRadioBtn->Checked = true;
	else
		PreDateRadioBtn->Checked = true;

	RefDir = IniFile->ReadStrGen(L"CreDirsDlgRefDir");

	ListMemo->Lines->Clear();
	UndoBuf = EmptyStr;
	UndoAvailable = false;
	UpdateCreateState();
	ListMemo->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	IniFile->WriteStrGen(L"CreDirsDlgStart",	StartEdit);
	IniFile->WriteStrGen(L"CreDirsDlgInc",		IncEdit);
	IniFile->WriteIntGen(L"CreDirsDlgSerMod",	PstSerRadioBtn->Checked? 1 : 0);
	IniFile->WriteStrGen(L"CreDirsDlgStr",		StrEdit);
	IniFile->WriteIntGen(L"CreDirsDlgStrMod",	PstStrRadioBtn->Checked? 1 : 0);
	IniFile->WriteStrGen(L"CreDirsDlgDtFmt",	DtFmtEdit);
	IniFile->WriteStrGen(L"CreDirsDlgDate",		DateMaskEdit->Text);
	IniFile->WriteIntGen(L"CreDirsDlgDateMod",	PstDateRadioBtn->Checked? 1 : 0);
	IniFile->WriteStrGen(L"CreDirsDlgRefDir",	RefDir);
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::SaveUndoState()
{
	UndoBuf = ListMemo->Lines->Text;
	UndoAvailable = true;
}

//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::UpdateCreateState()
{
	HasCreatableItem = false;
	for (int i=0; i<ListMemo->Lines->Count && !HasCreatableItem; i++)
		HasCreatableItem = !ExtractFileName(ListMemo->Lines->Strings[i]).IsEmpty();
}

//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::ListMemoChange(TObject *Sender)
{
	UpdateCreateState();
}
//---------------------------------------------------------------------------
//連番を付加
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::AddSerActionExecute(TObject *Sender)
{
	int start, increment;
	if (!TryStrToInt(StartEdit->Text, start) ||
		!TryStrToInt(IncEdit->Text, increment) || start<0 || increment<=0) return;

	__int64 sn = start;
	int n_wd = StartEdit->Text.Length();

	cursor_HourGlass();
	try {
		SaveUndoState();
		auto lst = std::make_unique<TStringList>();
		lst->Assign(ListMemo->Lines);
		for (int i=0; i<lst->Count; i++) {
			UnicodeString lbuf = lst->Strings[i];
			UnicodeString sno;
			sno.cat_sprintf(L"%0*lld", n_wd, sn);
			if (PreSerRadioBtn->Checked) lbuf = sno + lbuf; else lbuf += sno;
			lst->Strings[i] = lbuf;
			sn += increment;
		}
		ListMemo->Lines->Assign(lst.get());
	}
	__finally {
		cursor_Default();
	}
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::AddSerActionUpdate(TObject *Sender)
{
	int start, increment;
	((TAction*)Sender)->Enabled =
		TryStrToInt(StartEdit->Text, start) && TryStrToInt(IncEdit->Text, increment) &&
		start>=0 && increment>0;
}
//---------------------------------------------------------------------------
//文字列を付加
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::AddStrActionExecute(TObject *Sender)
{
	if (StrEdit->Text.IsEmpty()) return;

	cursor_HourGlass();
	try {
		SaveUndoState();
		auto lst = std::make_unique<TStringList>();
		lst->Assign(ListMemo->Lines);
		for (int i=0; i<lst->Count; i++) {
			UnicodeString lbuf = lst->Strings[i];
			if (PreStrRadioBtn->Checked) lbuf = StrEdit->Text + lbuf; else lbuf += StrEdit->Text;
			lst->Strings[i] = lbuf;
		}
		ListMemo->Lines->Assign(lst.get());
	}
	__finally {
		cursor_Default();
	}
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::AddStrActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !StrEdit->Text.IsEmpty();
}
//---------------------------------------------------------------------------
//日付を付加
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::AddDateActionExecute(TObject *Sender)
{
	if (DtFmtEdit->Text.IsEmpty()) return;

	try {
		TDateTime dt = str_to_DateTime(DateMaskEdit->Text);
		cursor_HourGlass();
		struct TCursorRestore {
			~TCursorRestore() { cursor_Default(); }
		} cursorRestore;
		{
			SaveUndoState();
			auto lst = std::make_unique<TStringList>();
			lst->Assign(ListMemo->Lines);
			UnicodeString fmt = DtFmtEdit->Text;
			int inc_mod = ContainsText(fmt, L"d")? 0 : ContainsText(fmt, L"m")? 1 : 2;
			for (int i=0; i<lst->Count; i++) {
				UnicodeString lbuf = lst->Strings[i];
				UnicodeString dbuf = FormatDateTime(fmt, dt);
				if (PreDateRadioBtn->Checked) lbuf = dbuf + lbuf; else lbuf += dbuf;
				lst->Strings[i] = lbuf;
				dt = (inc_mod==0)? IncDay(dt, 1) : (inc_mod==1)? IncMonth(dt, 1) : IncYear(dt, 1);
			}
			ListMemo->Lines->Assign(lst.get());
		}
	}
	catch (...) {
		msgbox_ERR(USTR_IllegalDate);
	}
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::AddDateActionUpdate(TObject *Sender)
{
	bool date_ng = false;
	bool fmt_ng = DtFmtEdit->Text.IsEmpty();
	TDateTime dt;

	try {
		dt = str_to_DateTime(DateMaskEdit->Text);
	}
	catch (...) {
		date_ng = true;
	}

	if (!date_ng && !fmt_ng) {
		try {
			FormatDateTime(DtFmtEdit->Text, dt);
		}
		catch (...) {
			fmt_ng = true;
		}
	}

	ErrMarkList->SetErrFrame(this, DateMaskEdit, date_ng);
	ErrMarkList->SetErrFrame(this, DtFmtEdit, fmt_ng);
	((TAction*)Sender)->Enabled = !date_ng && !fmt_ng;
}

//---------------------------------------------------------------------------
//空項目を追加
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::AddEmptyItemClick(TObject *Sender)
{
	int n = inputbox_ex_n(L"空項目を追加", L"項目数");
	if (n>0) {
		SaveUndoState();
		ListMemo->Lines->BeginUpdate();
		try {
			for (int i=0; i<n; i++) ListMemo->Lines->Add(EmptyStr);
		}
		__finally {
			ListMemo->Lines->EndUpdate();
		}
	}
}

//---------------------------------------------------------------------------
//ディレクトリ構造を参照
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::GetSubDirItemClick(TObject *Sender)
{
	UnicodeString dnam = RefDir;
	if (UserModule->SelectDirEx(L"サブディレクトリを取得", dnam)) {
		cursor_HourGlass();
		try {
			StatusBar1->Panels->Items[0]->Text = L"取得中...";
			RefDir = dnam;
			auto lst = std::make_unique<TStringList>();
			get_SubDirs(dnam, lst.get(), StatusBar1, 1);
			dnam = IncludeTrailingPathDelimiter(dnam);
			for (int i=0; i<lst->Count; i++) {
				UnicodeString lbuf = lst->Strings[i];
				remove_top_text(lbuf, dnam);
				lst->Strings[i] = lbuf;
			}
			lst->Sort();
			SaveUndoState();
			ListMemo->Lines->BeginUpdate();
			try {
				ListMemo->Lines->AddStrings(lst.get());
			}
			__finally {
				ListMemo->Lines->EndUpdate();
			}
		}
		__finally {
			cursor_Default();
		}
	}
}

//---------------------------------------------------------------------------
//禁止文字の置換
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::RepCharItemClick(TObject *Sender)
{
	cursor_HourGlass();
	try {
		SaveUndoState();
		auto lst = std::make_unique<TStringList>();
		lst->Assign(ListMemo->Lines);
		for (int i=0; i<lst->Count; i++) {
			lst->Strings[i] = ApplyCnvCharList(lst->Strings[i]);
		}
		ListMemo->Lines->Assign(lst.get());
	}
	__finally {
		cursor_Default();
	}
}

//---------------------------------------------------------------------------
//元に戻す
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::UndoActionExecute(TObject *Sender)
{
	if (!UndoAvailable) return;

	ListMemo->Lines->Text = UndoBuf;
	UndoBuf = EmptyStr;
	UndoAvailable = false;
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::UndoActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = UndoAvailable;
}

//---------------------------------------------------------------------------
//リストに名前を付けて保存
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::SaveListActionExecute(TObject *Sender)
{
	UserModule->PrepareSaveDlg(L"リストの保存", F_FILTER_TXT);
	UnicodeString fnam = UserModule->SaveDlgExecute();
	if (!fnam.IsEmpty() && !saveto_TextUTF8(fnam, ListMemo->Lines)) msgbox_ERR(USTR_FaildSave);
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::SaveListActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = ListMemo->Lines->Count>0;
}
//---------------------------------------------------------------------------
//リストをファイルから読み込む
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::LoadListActionExecute(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"リストの読み込み", F_FILTER_TXT, NULL);
	UnicodeString fnam = UserModule->OpenDlgExecute();
	if (!fnam.IsEmpty()) {
		auto lst = std::make_unique<TStringList>();
		if (load_text_ex(fnam, lst.get())!=0) {
			SaveUndoState();
			ListMemo->Lines->Assign(lst.get());
		}
		else msgbox_ERR(USTR_FileNotOpen);
	}
}
//---------------------------------------------------------------------------
//リストをクリア
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::ClearListItemClick(TObject *Sender)
{
	SaveUndoState();
	ListMemo->Lines->Clear();
}

//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::ListMemoKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);

	if (contained_wd_i(KeysStr_Popup, KeyStr))
		show_PopupMenu(PopupMenu1, ListMemo);
	else if (equal_ESC(KeyStr))
		ModalResult = mrCancel;
}

//---------------------------------------------------------------------------
//作成
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::CreateActionExecute(TObject *Sender)
{
	int ok_cnt	= 0;
	for (int i=0; i<ListMemo->Lines->Count; i++) {
		if (!ExtractFileName(ListMemo->Lines->Strings[i]).IsEmpty()) ok_cnt++;
	}
	if (ok_cnt==0) {
		msgbox_ERR(USTR_NoObject);
		ModalResult = mrNone;
	}
}
//---------------------------------------------------------------------------
void __fastcall TCreateDirsDlg::CreateActionUpdate(TObject *Sender)
{
	int itm_cnt = ListMemo->Lines->Count;
	((TAction*)Sender)->Enabled = HasCreatableItem;

	if (itm_cnt>0) {
		UnicodeString tmp;
		StatusBar1->Panels->Items[0]->Text = tmp.cat_sprintf(L"項目数: %d", itm_cnt);
		StatusBar1->Panels->Items[1]->Text = EmptyStr;
	}
	else {
		StatusBar1->Panels->Items[0]->Text = EmptyStr;
		StatusBar1->Panels->Items[1]->Text = L"作成する項目を入力してください。";
	}
}
//---------------------------------------------------------------------------

