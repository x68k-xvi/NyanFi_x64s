//----------------------------------------------------------------------//
// NyanFi																//
//  設定項目の編集ダイアログ											//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "OptDlg.h"
#include "EditItem.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"

TEditItemDlg *EditItemDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TEditItemDlg::TEditItemDlg(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
__fastcall TEditItemDlg::~TEditItemDlg()
{
	if (EditItemDlg==this) EditItemDlg = nullptr;
}
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);
}
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ListBoxItemHi(ItemListBox);
	UserModule->InitializeListBox(ItemListBox);

	ItemEdit->Text = EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	UserModule->UninitializeListBox();

	RetStr = EmptyStr;
	if (ModalResult==mrOk) {
		UnicodeString tit = ItemEdit->EditLabel->Caption;
		if (remove_top_s(tit, L"パスマスク")) {
			UnicodeString dsc = get_tkn(get_tkn_r(tit, L':'), L':');
			if (!dsc.IsEmpty()) RetStr.cat_sprintf(L":%s:", dsc.c_str());
		}

		for (int i=0; i<ItemListBox->Count; i++) {
			if (i>0) RetStr += ItemDelimiter;
			RetStr += ItemListBox->Items->Strings[i];
		}
		if (SameStr(ItemDelimiter, L".")) RetStr.Insert(L".", 1);
	}

	if (OptionDlg && OptionDlg->Visible) ::PostMessage(OptionDlg->Handle, WM_NYANFI_CLSEDITM, 0, 0);
}

//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::ItemListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Items->Count) return;
	TCanvas *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);
	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);
	cv->TextOut(Rect.Left + SCALED_THIS(2), Rect.Top + get_TopMargin(cv), lp->Items->Strings[Index]);
}

//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::MakeList(UnicodeString s, UnicodeString delimiter, TStringList *lst)
{
	if (!lst || s.IsEmpty()) return;
	if (delimiter.IsEmpty()) {
		lst->Add(s);
		return;
	}

	TStringDynArray i_lst = SplitString(s, delimiter);
	for (int i=0; i<i_lst.Length; i++) if (!i_lst[i].IsEmpty()) lst->Add(i_lst[i]);
}

//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::AssignItems(TControl *cp)
{
	if (!cp) {
		ItemEdit->EditLabel->Caption = EmptyStr;
		ItemDelimiter = L";";
		ItemListBox->Clear();
		return;
	}

	UnicodeString tit, lbuf;
	if (class_is_CustomEdit(cp)) {
		if (class_is_LabeledEdit(cp)) tit = ((TLabeledEdit *)cp)->EditLabel->Caption;
		lbuf = ((TCustomEdit *)cp)->Text;
	}
	else if (class_is_ComboBox(cp)) {
		//一番近いラベルを見つける
		TWinControl *wp = cp->Parent;
		if (wp) {
			double min_distance_sq = 9999.0 * 9999.0;
			for (int i=0; i<wp->ControlCount; i++) {
				if (!wp->Controls[i]->ClassNameIs("TLabel")) continue;
				TLabel *lp = (TLabel *)wp->Controls[i];
				if (!lp->Visible) continue;
				double dx = lp->Top - cp->Top;
				double dy = lp->Left - cp->Left;
				double distance_sq = dx*dx + dy*dy;
				if (distance_sq<min_distance_sq) {
					tit = lp->Caption;
					min_distance_sq = distance_sq;
				}
			}
		}
		lbuf = ((TComboBox *)cp)->Text;
	}

	if (tit.IsEmpty() && Screen->ActiveForm)
		tit = (Screen->ActiveForm!=Application->MainForm)? Screen->ActiveForm->Caption : EmptyStr;

	UnicodeString dsc = split_dsc(lbuf);
	if (StartsStr(L"パスマスク", tit) && !dsc.IsEmpty()) tit.cat_sprintf(L" :%s:", dsc.c_str());
	ItemEdit->EditLabel->Caption = tit;

	ItemDelimiter = StartsStr(L'.', cp->Hint)? L"." : L";";
	auto lst = std::make_unique<TStringList>();
	MakeList(lbuf, ItemDelimiter, lst.get());
	ItemListBox->Items->Assign(lst.get());
}

//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::AssignText(
	UnicodeString tit,				//プロンプト
	UnicodeString s,				//設定文字列
	UnicodeString delimiter)		//区切り	(default = ";")
{
	ItemEdit->EditLabel->Caption = tit;
	ItemDelimiter = delimiter;
	auto lst = std::make_unique<TStringList>();
	MakeList(s, ItemDelimiter, lst.get());
	ItemListBox->Items->Assign(lst.get());
}

//---------------------------------------------------------------------------
//追加
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::AddItemActionExecute(TObject *Sender)
{
	auto lst = std::make_unique<TStringList>();
	MakeList(ItemEdit->Text, ItemDelimiter, lst.get());

	TStrings *items = ItemListBox->Items;
	items->BeginUpdate();
	try {
		for (int i=0; i<lst->Count; i++) {
			UnicodeString lbuf = lst->Strings[i];
			if (items->IndexOf(lbuf)!=-1) {
				msgbox_WARN(LoadUsrMsg(USTR_Registered));
				continue;
			}
			items->Add(lbuf);
		}
	}
	__finally {
		items->EndUpdate();
	}
}
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::AddItemActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = !ItemEdit->Text.IsEmpty();
}
//---------------------------------------------------------------------------
//変更
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::ChgItemActionExecute(TObject *Sender)
{
	int idx = ItemListBox->ItemIndex;
	if (idx==-1) return;

	auto lst = std::make_unique<TStringList>();
	MakeList(ItemEdit->Text, ItemDelimiter, lst.get());
	if (lst->Count>0) {
		int dup_idx = ItemListBox->Items->IndexOf(lst->Strings[0]);
		if (dup_idx!=-1 && dup_idx!=idx) {
			msgbox_WARN(LoadUsrMsg(USTR_Registered));
			return;
		}
		ItemListBox->Items->Strings[idx] = lst->Strings[0];
	}
}
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::ChgItemActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = (ItemListBox->ItemIndex!=-1) && !ItemEdit->Text.IsEmpty();
}
//---------------------------------------------------------------------------
//ソート
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::SortItemActionExecute(TObject *Sender)
{
	ItemListBox->Sorted = true;
	ItemListBox->Sorted = false;
}
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::SortItemActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = (ItemListBox->Count>0);
}

//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::ItemListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (UserModule->ListBoxOpeItem(get_KeyStr(Key, Shift))) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TEditItemDlg::ItemListBoxClick(TObject *Sender)
{
	ItemEdit->Text = ListBoxGetStr(ItemListBox);
}
//---------------------------------------------------------------------------
