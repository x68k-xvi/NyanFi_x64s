//----------------------------------------------------------------------//
// NyanFi																//
//  同期コピーの設定													//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "SyncDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TRegSyncDlg *RegSyncDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TRegSyncDlg::TRegSyncDlg(TComponent* Owner)
	: TForm(Owner),
	  RegNameWidth(0)
{
}
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ListBoxItemHi(RegListBox);
	set_ListBoxItemHi(DirListBox);

	TCheckListBox *lp = RegListBox;
	lp->Items->Assign(SyncDirList);
	for (int i=0; i<lp->Count; i++) lp->Checked[i] = !equal_0(get_csv_item(lp->Items->Strings[i], 1));
	UpdateRegNameWidth();
	lp->ItemIndex = -1;
	RegListBoxClick(lp);
	UserModule->InitializeListBox(lp);

	InitDir = CurPathName;
}
//---------------------------------------------------------------------------
//一覧の表示
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::UpdateRegNameWidth()
{
	TCheckListBox *lp = RegListBox;
	TCanvas *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);

	RegNameWidth = SCALED_THIS(50);
	for (int i=0; i<lp->Count; i++)
		RegNameWidth = std::max(cv->TextWidth(get_csv_item(lp->Items->Strings[i], 0)), RegNameWidth);
}
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::RegListBoxDrawItem(TWinControl *Control, int Index, TRect &Rect,
	TOwnerDrawState State)
{
	TCheckListBox *lp = (TCheckListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;

	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);
	int xp = Rect.Left + SCALED_THIS(2);
	int yp = Rect.Top  + get_TopMargin(cv);

	TStringDynArray syn_lst = get_csv_array(lp->Items->Strings[Index], 50, true);

	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);
	UnicodeString name = (syn_lst.Length>0)? syn_lst[0] : EmptyStr;
	UnicodeString opt = (syn_lst.Length>2)? syn_lst[2] : EmptyStr;
	cv->TextOut(xp, yp, name);
	xp += RegNameWidth + SCALED_THIS(16);

	if (ContainsText(opt, L"O")) out_Text(cv, xp, yp, L"O");
	xp += SCALED_THIS(18);
	if (ContainsText(opt, L"D")) out_Text(cv, xp, yp, L"D");
	xp += SCALED_THIS(24);

	UnicodeString lbuf;
	for (int i=3; i<syn_lst.Length && !syn_lst[i].IsEmpty(); i++) ins_sep_cat(lbuf, L", ", syn_lst[i]);
	cv->TextOut(xp, yp, lbuf);
}
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::DirListBoxDrawItem(TWinControl *Control, int Index, TRect &Rect,
	TOwnerDrawState State)
{
	TCheckListBox *lp = (TCheckListBox*)Control;
	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);
	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);
	cv->TextOut(Rect.Left + SCALED_THIS(2), Rect.Top + get_TopMargin(cv),
				get_MiniPathName(lp->Items->Strings[Index], lp->ClientWidth, lp->Font));
}

//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::RegListBoxClick(TObject *Sender)
{
	NameEdit->Text = EmptyStr;
	DirListBox->Clear();

	TCheckListBox *lp = (TCheckListBox*)Sender;
	int idx = lp->ItemIndex;
	if (idx>=0 && idx<lp->Count) {
		TStringDynArray syn_lst = get_csv_array(lp->Items->Strings[idx], 50);
		if (syn_lst.Length>2) {
			NameEdit->Text = syn_lst[0];
			SyncOwrCheckBox->Checked = ContainsText(syn_lst[2], L"O");
			SyncDelCheckBox->Checked = ContainsText(syn_lst[2], L"D");
			for (int i=3; i<syn_lst.Length; i++) DirListBox->Items->Add(syn_lst[i]);
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::SyncListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (Shift.Empty() && Key==VK_DELETE) {
		TControl *cp = (TControl*)Sender;
		if		(cp==RegListBox) DelRegAction->Execute();
		else if (cp==DirListBox) DelDirAction->Execute();
		Key = 0;
	}
}

//---------------------------------------------------------------------------
//登録項目文字列を作成
//---------------------------------------------------------------------------
UnicodeString __fastcall TRegSyncDlg::MakeRegItem(int idx)
{
	UnicodeString ret_str = NameEdit->Text;
	if (ret_str.IsEmpty()) ret_str.sprintf(L"登録%u", RegListBox->Count + 1);
	ret_str = make_csv_str(ret_str);
	ret_str.cat_sprintf(L"%s", (idx!=-1 && RegListBox->Checked[idx])? L",\"1\"" : L",\"0\"");
	UnicodeString opt;
	if (SyncOwrCheckBox->Checked) opt += L"O";
	if (SyncDelCheckBox->Checked) opt += L"D";
	ret_str.cat_sprintf(L",\"%s\"", opt.c_str());

	for (int i=0; i<DirListBox->Count; i++)
		ret_str.cat_sprintf(L",\"%s\"", DirListBox->Items->Strings[i].c_str());
	return ret_str;
}
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::RegListBoxClickCheck(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	int idx = lp->ItemIndex;
	if (idx!=-1) {
		TStringDynArray syn_lst = get_csv_array(lp->Items->Strings[idx], 50);
		if (syn_lst.Length>=2) {
			syn_lst[1].sprintf(L"%s", lp->Checked[idx]? L"1" : L"0");
			lp->Items->Strings[idx] = make_csv_rec_str(syn_lst);
		}
	}
}

//---------------------------------------------------------------------------
//登録の追加
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::AddRegActionExecute(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	lp->Items->Add(MakeRegItem());
	UpdateRegNameWidth();
	lp->ItemIndex = lp->Count - 1;
	RegListBoxClick(RegListBox);
}
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::AddRegActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (DirListBox->Count>=2);
}

//---------------------------------------------------------------------------
//登録の変更
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::ChgRegActionExecute(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	int idx = lp->ItemIndex;
	if (idx>=0 && idx<lp->Count) {
		lp->Items->Strings[idx] = MakeRegItem(idx);
		UpdateRegNameWidth();
	}
}
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::ChgRegActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (RegListBox->ItemIndex!=-1);
}

//---------------------------------------------------------------------------
//登録の削除
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::DelRegActionExecute(TObject *Sender)
{
	delete_ListItem(RegListBox);
	UpdateRegNameWidth();
	RegListBoxClick(RegListBox);
}

//---------------------------------------------------------------------------
//ディレクトリの追加
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::AddDirActionExecute(TObject *Sender)
{
	if (UserModule->SelectDirEx(L"同期コピー先の追加", InitDir)) {
		InitDir = to_path_name(InitDir);
		if (DirListBox->Items->IndexOf(InitDir)==-1)
			DirListBox->ItemIndex = DirListBox->Items->Add(InitDir);
		else
			msgbox_WARN(LoadUsrMsg(USTR_Registered));
	}
}
//---------------------------------------------------------------------------
//ディレクトリの削除
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::DelDirActionExecute(TObject *Sender)
{
	delete_ListItem(DirListBox);
}
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::DelDirActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (DirListBox->ItemIndex!=-1);
}
//---------------------------------------------------------------------------
//ディレクトリのクリア
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::ClrDirActionExecute(TObject *Sender)
{
	RegListBox->ItemIndex = -1;
	NameEdit->Text = EmptyStr;
	DirListBox->Clear();
}

//---------------------------------------------------------------------------
//確定
//---------------------------------------------------------------------------
void __fastcall TRegSyncDlg::OkButtonClick(TObject *Sender)
{
	SyncDirList->Assign(RegListBox->Items);

	int i = 0;
	while (i<SyncDirList->Count) {
		TStringDynArray syn_lst = get_csv_array(SyncDirList->Strings[i], 50);	//***
		//不正データをはねる
		if (syn_lst.Length<5) {
			SyncDirList->Delete(i);
		}
		//正規化
		else {
			//"タイトル","有効:1/無効:0","オプション","dir1","dir2",...
			UnicodeString lbuf;
			for (int j=0; j<syn_lst.Length; j++) {
				if (j>0)  lbuf += L",";
				if (j>=3) syn_lst[j] = IncludeTrailingPathDelimiter(syn_lst[j]);
				lbuf += make_csv_str(syn_lst[j]);
			}
			SyncDirList->Strings[i] = lbuf;
			i++;
		}
	}
}
//---------------------------------------------------------------------------
