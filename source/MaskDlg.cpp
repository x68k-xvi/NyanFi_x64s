//----------------------------------------------------------------------//
// NyanFi																//
//  パスマスク															//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "MainFrm.h"
#include "MaskDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TPathMaskDlg *PathMaskDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TPathMaskDlg::TPathMaskDlg(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::FormCreate(TObject *Sender)
{
	ListScrPanel = std::make_unique<UsrScrollPanel>(
		ListPanel, PathMaskListBox, USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	Caption = L"パスマスク - " + get_LRUD_str();
	set_BtnMarkStyle(HideOptBtn, UBMK_BDOWN);
	set_BtnMarkStyle(ShowOptBtn, UBMK_BUP);
	HideOptBtn->Hint = LoadUsrMsg(USTR_HideOptPanel);
	ShowOptBtn->Hint = LoadUsrMsg(USTR_ShowOptPanel);

	OptPanel->Visible	= IniFile->ReadBoolGen(L"PathMaskDlgShowOpt",  true);
	BlankPanel->Visible = !OptPanel->Visible;

	InitializeListHeader(PathMaskHeader, L"キー|名前|マスク");
	PathMaskHeader->Sections->Items[0]->Width = IniFile->ReadScaledInteger(L"PathMaskGrid", L"ColWidth0",	 40, this);
	PathMaskHeader->Sections->Items[1]->Width = IniFile->ReadScaledInteger(L"PathMaskGrid", L"ColWidth1",	200, this);
	adjust_HeaderSecWidth(PathMaskHeader, 2);

	TListBox *lp = PathMaskListBox;
	set_StdListBox(lp, LBTAG_OPT_FOCS);
	set_UsrScrPanel(ListScrPanel.get());

	lp->Items->Assign(PathMaskList);
	lp->SetFocus();
	UserModule->InitializeListBox(lp, ListScrPanel.get());

	ListScrPanel->UpdateKnob();

	SetOptBtn();
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	UserModule->UninitializeListBox();

	PathMaskList->Assign(PathMaskListBox->Items);

	IniFile->SavePosInfo(this);
	IniFile->WriteBoolGen(L"PathMaskDlgShowOpt",	OptPanel->Visible);

	IniFile->WriteScaledInteger(L"PathMaskGrid", L"ColWidth0",	PathMaskHeader->Sections->Items[0]->Width, this);
	IniFile->WriteScaledInteger(L"PathMaskGrid", L"ColWidth1",	PathMaskHeader->Sections->Items[1]->Width, this);
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::FormDestroy(TObject *Sender)
{
	if (PathMaskDlg==this) PathMaskDlg = nullptr;
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::FormResize(TObject *Sender)
{
	SetOptBtn();
	PathMaskListBox->Invalidate();
}

//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (SameText(get_KeyStr(Key, Shift), L"Alt+O"))
		ChgOptBtnClick(nullptr);
	else
		SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#PathMaskDlg");
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::PathMaskHeaderResize(TObject *Sender)
{
	adjust_HeaderSecWidth(static_cast<THeaderControl*>(Sender), 2);
}
//---------------------------------------------------------------------------
//ヘッダの描画
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::PathMaskHeaderDrawSection(THeaderControl *HeaderControl,
	THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	draw_SortHeader(HeaderControl, Section, Rect);
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::PathMaskHeaderSectionResize(THeaderControl *HeaderControl,
	THeaderSection *Section)
{
	PathMaskHeaderResize(HeaderControl);
	PathMaskListBox->Repaint();
}

//---------------------------------------------------------------------------
//項目の描画
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::PathMaskListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = dynamic_cast<TListBox*>(Control);
	if (!lp || Index<0 || Index>=lp->Items->Count) return;

	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(ListFont);
	cv->Brush->Color = get_ListBgCol();
	cv->FillRect(Rect);

	if (Index<lp->Count) {
		TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[Index], 3, true);
		THeaderSections *sp = PathMaskHeader->Sections;
		cv->Font->Color  = get_ListFgCol();
		cv->Font->Style  = cv->Font->Style << fsBold;
		int s_wd = cv->TextWidth(itm_buf[0]);
		int c_wd = sp->Items[0]->Width - SCALED_THIS(4);
		int xp = Rect.Left + SCALED_THIS(2);
		int yp = Rect.Top  + get_TopMargin2(cv);
		if (s_wd<c_wd) xp += (c_wd - s_wd)/2;	//センタリング
		cv->TextOut(xp, yp, itm_buf[0]);
		xp = sp->Items[0]->Width + 1;
		cv->Font->Style  = cv->Font->Style >> fsBold;
		cv->TextOut(xp, yp, itm_buf[1]);
		xp += sp->Items[1]->Width + 1;
		cv->TextOut(xp, yp, itm_buf[2]);
	}

	//カーソル
	draw_ListCursor2(lp, Rect, Index, State);
}
//---------------------------------------------------------------------------
//キー操作
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::PathMaskListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);

	TListBox *lp = dynamic_cast<TListBox*>(Sender);
	if (!lp) return;

	int idx = -1;
	if (KeyStr.Length()==1) {
		for (int i=0; i<lp->Count && idx==-1; i++) {
			if (SameText(get_csv_item(lp->Items->Strings[i], 0), KeyStr)) idx = i;
		}
	}
	if (idx==-1 && equal_ENTER(KeyStr)) idx = lp->ItemIndex;
	if (idx>=0 && idx<lp->Items->Count) {
		UnicodeString kstr = get_csv_item(lp->Items->Strings[idx], 0);
		if (!kstr.IsEmpty()) {
			NyanFiForm->SetCurPathMask(kstr);
			Close();
			Key = 0;
		}
		else beep_Warn();
	}
}
//---------------------------------------------------------------------------
//マウス操作
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::PathMaskListBoxClick(TObject *Sender)
{
	TListBox *lp = dynamic_cast<TListBox*>(Sender);
	if (!lp) return;
	int idx = lp->ItemIndex;
	if (idx<0 || idx>=lp->Items->Count) return;
	TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[idx], 3, true);
	KeyEdit->Text  = itm_buf[0];
	DescEdit->Text = itm_buf[1];
	MaskEdit->Text = itm_buf[2];
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::PathMaskListBoxDblClick(TObject *Sender)
{
	perform_Key_RETURN(static_cast<TControl*>(Sender));
}
//---------------------------------------------------------------------------
int __fastcall TPathMaskDlg::FindKeyIndex(UnicodeString key, int skip_idx) const
{
	key = key.SubString(1, 1);
	for (int i=0; i<PathMaskListBox->Count; i++) {
		if (i!=skip_idx && SameText(get_csv_item(PathMaskListBox->Items->Strings[i], 0), key)) return i;
	}
	return -1;
}
//---------------------------------------------------------------------------
//項目を変更
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::EditItemActionExecute(TObject *Sender)
{
	TListBox *lp = PathMaskListBox;
	int idx = lp->ItemIndex;
	if (idx>=0 && idx<lp->Items->Count) {
		UnicodeString key = KeyEdit->Text.SubString(1, 1).UpperCase();
		if (FindKeyIndex(key, idx)!=-1) {
			msgbox_WARN(L"呼び出しキーが重複しています。");
			return;
		}
		lp->Items->Strings[idx] =
			UnicodeString().sprintf(L"%s,%s,%s",
				key.c_str(),
				make_csv_str(DescEdit->Text).c_str(), make_csv_str(MaskEdit->Text).c_str());
		lp->Repaint();
		lp->SetFocus();
	}
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::EditItemActionUpdate(TObject *Sender)
{
	int idx = PathMaskListBox->ItemIndex;
	static_cast<TAction*>(Sender)->Enabled = (idx>=0 && idx<PathMaskListBox->Items->Count)
		&& !KeyEdit->Text.IsEmpty() && !DescEdit->Text.IsEmpty() && !MaskEdit->Text.IsEmpty();
}
//---------------------------------------------------------------------------
//項目を追加
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::AddItemActionExecute(TObject *Sender)
{
	TListBox *lp = PathMaskListBox;
	UnicodeString key = KeyEdit->Text.SubString(1, 1).UpperCase();
	if (FindKeyIndex(key)!=-1) {
		msgbox_WARN(L"呼び出しキーが重複しています。");
		return;
	}
	lp->Items->Add(UnicodeString().sprintf(L"%s,%s,%s",
		key.c_str(),
		make_csv_str(DescEdit->Text).c_str(), make_csv_str(MaskEdit->Text).c_str()));
	lp->ItemIndex = lp->Count - 1;
	lp->SetFocus();
	ListScrPanel->UpdateKnob();
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::AddItemActionUpdate(TObject *Sender)
{
	static_cast<TAction*>(Sender)->Enabled =
		!KeyEdit->Text.IsEmpty() && !DescEdit->Text.IsEmpty() && !MaskEdit->Text.IsEmpty();
}

//---------------------------------------------------------------------------
//オプションの開閉
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::SetOptBtn()
{
	if (ScrBarStyle==0)
		set_ControlRBCorner(PathMaskListBox, BlankPanel);
	else if (ListScrPanel)
		ListScrPanel->SetRBCornerPanel(BlankPanel);
}
//---------------------------------------------------------------------------
void __fastcall TPathMaskDlg::ChgOptBtnClick(TObject *Sender)
{
	OptPanel->Visible	= !OptPanel->Visible;
	BlankPanel->Visible = !OptPanel->Visible;
	ListScrPanel->UpdateKnob();
	SetOptBtn();
	if (!OptPanel->Visible) PathMaskListBox->SetFocus();
}
//---------------------------------------------------------------------------

