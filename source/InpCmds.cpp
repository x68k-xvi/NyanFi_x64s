//----------------------------------------------------------------------//
// NyanFi																//
//  コマンドの入力														//
//----------------------------------------------------------------------//
#include "usr_excmd.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "InpCmds.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TInpCmdsDlg *InpCmdsDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TInpCmdsDlg::TInpCmdsDlg(TComponent* Owner)
	: TForm(Owner),
	  ItemList(std::make_unique<TStringList>()),
	  SubCmdList(std::make_unique<TStringList>()),
	  HistoryList(nullptr),
	  InhFilter(false),
	  IsRef(false),
	  toCopy(false),
	  toRefer(false),
	  isFuzzy(false)
{
	FilterTimer = new TTimer(this);
	FilterTimer->Enabled = false;
	FilterTimer->Interval = 250;
	FilterTimer->OnTimer = FilterTimerTick;
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::FormCreate(TObject *Sender)
{
	SubCmdList->Text = XCMD_SubCmds;
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	Constraints->MinHeight = 0;
	Constraints->MaxHeight = 0;

	if (toCopy || toRefer) {
		set_FormTitle(this, toCopy? L"コマンド名のコピー" : L"コマンド名の参照");
		ModePanel->Visible = true;
		ClientHeight = MainPanel->Height + ModePanel->Height;
		CmdsComboBox->Tag = 0;
	}
	else {
		set_FormTitle(this, L"コマンドの入力");
		ModePanel->Visible = false;
		ClientHeight = MainPanel->Height;
		CmdsComboBox->Tag = CBTAG_HISTORY;
	}
	Constraints->MinHeight = Height;
	Constraints->MaxHeight = Height;

	IniFile->LoadPosInfo(this, DialogCenter);

	set_MigemoCheckBox(MigemoCheckBox, L"InpCmdsMigemo");

	HistoryList = nullptr;
	InhFilter   = false;
	IsRef		= toCopy || toRefer;
	SetList();

	CmdsComboBox->AutoComplete = false;
	SubComboBox->AutoComplete  = false;
	SubComboBox->Enabled	   = false;
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	FilterTimer->Enabled = false;
	CmdsComboBox->DroppedDown = false;
	SubComboBox->DroppedDown  = false;

	IniFile->SavePosInfo(this);
	IniFile->WriteBoolGen(L"InpCmdsMigemo",	MigemoCheckBox);

	if (HistoryList) HistoryList->Assign(CmdsComboBox->Items);
	HistoryList = nullptr;

	toCopy = toRefer = false;
	cursor_Default();
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::FormDestroy(TObject *Sender)
{
	ItemList.reset();
	SubCmdList.reset();
}

//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (SpecialKeyProc(this, Key, Shift)) {
		CmdsComboBox->DroppedDown = false;
		SubComboBox->DroppedDown  = false;
	}
}

//---------------------------------------------------------------------------
//候補リストを設定
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::SetList()
{
	FilterTimer->Enabled = false;
	if (HistoryList) HistoryList->Assign(CmdsComboBox->Items);
	HistoryList = NULL;

	bool is_TV = false;
	if ((IsRef && ModeTabControl->TabIndex==1) || (!IsRef && ScrMode==SCMD_TVIEW)) {
		if (!IsRef) HistoryList = InputCmdsHistory;
		IdChar = L"V";
		is_TV  = true;
	}
	else if ((IsRef && ModeTabControl->TabIndex==2) || (!IsRef && ScrMode==SCMD_IVIEW)) {
		if (!IsRef) HistoryList = InputCmdsHistoryV;
		IdChar = L"I";
	}
	else if (IsRef && ModeTabControl->TabIndex==3) {
		IdChar = L"L";
	}
	else {
		if (!IsRef) HistoryList = InputCmdsHistoryI;
		IdChar = L"F";
	}
	if (HistoryList) CmdsComboBox->Items->Assign(HistoryList); else CmdsComboBox->Clear();

	//候補リストの設定
	ItemList->Clear();
	for (int i=0; i<CmdSetList->Count; i++) {
		UnicodeString lbuf = CmdSetList->Strings[i];
		if (StartsStr(IdChar, lbuf)) {
			UnicodeString cmd = get_tkn_r(lbuf, L':');
			UnicodeString key;
			for (int i=0; i<KeyFuncList->Count; i++) {
				UnicodeString knam = KeyFuncList->Names[i];
				if (StartsStr(IdChar, knam)) {
					if (SameText(KeyFuncList->ValueFromIndex[i], cmd)) {
						key = get_tkn_r(knam, L':');
						break;
					}
				}
			}
			UnicodeString s = get_CmdDesc(cmd, false,NULL,NULL, is_TV);
			if (!key.IsEmpty()) s.cat_sprintf(L"\t%s", key.c_str());
			ItemList->Add(s);
		}
	}

	if (!IsRef) {
		//コマンドファイル
		auto f_lst = std::make_unique<TStringList>();
		get_files(ExePath, L"*.nbt", f_lst.get(), true);
		for (int i=0; i<f_lst->Count; i++) ItemList->Add(L"@" + to_relative_name(f_lst->Strings[i]));

		//エイリアス
		if (ScrMode==SCMD_FLIST) {
			UnicodeString tmp;
			//追加メニュー
			for (int i=0; i<ExtMenuList->Count; i++) {
				TStringDynArray itm_buf = get_csv_array(ExtMenuList->Strings[i], EXTMENU_CSVITMCNT, true);
				if (itm_buf.Length>3 && !itm_buf[3].IsEmpty())
					ItemList->Add(tmp.sprintf(L"$%s %s", itm_buf[3].c_str(), itm_buf[0].c_str()));
			}
			//外部ツール
			for (int i=0; i<ExtToolList->Count; i++) {
				TStringDynArray itm_buf = get_csv_array(ExtToolList->Strings[i], EXTTOOL_CSVITMCNT, true);
				if (itm_buf.Length>4 && !itm_buf[4].IsEmpty())
					ItemList->Add(tmp.sprintf(L"$%s %s", itm_buf[4].c_str(), itm_buf[0].c_str()));
			}
		}

		//補助コマンド
		ItemList->AddStrings(SubCmdList.get());
	}

	CmdsComboBox->Text = EmptyStr;
	CmdsComboBox->SetFocus();
}

//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::ModeTabControlChange(TObject *Sender)
{
	SetList();
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::ModeTabControlDrawTab(TCustomTabControl *Control, int TabIndex,
	const TRect &Rect, bool Active)
{
	draw_OwnerTab(Control, TabIndex, Rect, Active);
}

//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::MigemoCheckBoxClick(TObject *Sender)
{
	FilterTimer->Enabled = false;
	Filter();
}

//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::CmdsComboBoxChange(TObject *Sender)
{
	if (CmdsComboBox->SelStart==CmdsComboBox->Text.Length()) {
		if (InhFilter) {
			FilterTimer->Enabled = false;
			Filter();
		}
		else {
			FilterTimer->Enabled = false;
			SubComboBox->DroppedDown = false;
			SubComboBox->Enabled = false;
			FilterTimer->Enabled = true;
		}
	}
	else {
		FilterTimer->Enabled = false;
		CmdsComboBox->DroppedDown = false;
		SubComboBox->DroppedDown  = false;
	}
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::FilterTimerTick(TObject *Sender)
{
	FilterTimer->Enabled = false;
	Filter();
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::CmdsComboBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if (FilterTimer->Enabled && (equal_DOWN(KeyStr) || contained_wd_i(KeysStr_CsrUp, KeyStr))) {
		FilterTimer->Enabled = false;
		Filter();
	}
	else if (equal_ESC(KeyStr) || equal_ENTER(KeyStr)) {
		FilterTimer->Enabled = false;
	}
	TComboBox *cp_inp  = CmdsComboBox;
	TComboBox *cp_down = SubComboBox->DroppedDown? SubComboBox :
						CmdsComboBox->DroppedDown? CmdsComboBox : nullptr;

	bool handled = true;
	if (equal_ENTER(KeyStr)) {
		if (SubComboBox->DroppedDown) {
			UnicodeString wd = get_tkn(SubComboBox->Text, L' ');
			SubComboBox->DroppedDown = false;
			UnicodeString lbuf = cp_inp->Text;
			//コマンド
			if (SubComboBox->Tag==0) {
				int p = pos_r_q_colon(lbuf);
				lbuf = (p>0)? (lbuf.SubString(1, p) + L" ") : EmptyStr;
			}
			//パラメータ
			else {
				int p= pos_r_q(L"_", lbuf);
				lbuf = (p>0)? lbuf.SubString(1, p) : EmptyStr;
			}
			lbuf += wd;
			cp_inp->SetFocus();
			cp_inp->Text	  = lbuf;
			cp_inp->SelLength = 0;
			cp_inp->SelStart  = lbuf.Length();
		}
		else {
			if (!cp_inp->Text.IsEmpty()) {
				add_ComboBox_history(cp_inp);
				ModalResult = mrOk;
			}
			else {
				ModalResult = mrCancel;
			}
		}
	}
	else if (equal_ESC(KeyStr)) {
		if (cp_down)
			cp_down->DroppedDown = false;
		else
			ModalResult = mrCancel;
	}
	else if (equal_DEL(KeyStr)) {
		UnicodeString kwd = cp_inp->Text;
		int p = pos_r_q_colon(kwd);
		UnicodeString wd = (p>0)? kwd.SubString(p + 1, kwd.Length() - p) : kwd;
		//パラメータなしならコマンドごと削除
		if (!ContainsStr(wd, L"_")) {
			cp_inp->Text	  = (p>1)? kwd.SubString(1, p - 1) : EmptyStr;
			cp_inp->SelLength = 0;
			cp_inp->SelStart  = cp_inp->Text.Length();
		}
		//パラメータ入力中は通常の文字削除
		else {
			InhFilter = true;
			handled   = false;
		}
	}
	else if (equal_DOWN(KeyStr)) {
		if (!cp_down)
			 cp_inp->DroppedDown = (cp_inp->Items->Count>0);
		else if (cp_down->ItemIndex<cp_down->Items->Count - 1)
			cp_down->ItemIndex = cp_down->ItemIndex + 1;
	}
	else if (contained_wd_i(KeysStr_CsrUp, KeyStr)) {
		if (!cp_down) {
			if (cp_inp->Items->Count>0) {
				cp_inp->DroppedDown = true;
				cp_inp->ItemIndex	= 0;
			}
		}
		else if (cp_down->ItemIndex>0)
			cp_down->ItemIndex = cp_down->ItemIndex - 1;
	}
	else if (SameText(KeyStr, L"F2")) {
		if (!cp_down) ChangeSelCmdComboBox(cp_inp);
	}
	//状況依存ヘルプ
	else if (equal_F1(KeyStr)) {
		UnicodeString kwd;
		if (SubComboBox->Tag==0) {
			if (SubComboBox->DroppedDown &&
				SubComboBox->ItemIndex>=0 && SubComboBox->ItemIndex<SubComboBox->Items->Count)
				kwd = get_tkn(SubComboBox->Items->Strings[SubComboBox->ItemIndex], L' ');
		}
		else {
			kwd = CmdsComboBox->Text;
			int p = pos_r_q_colon(kwd);
			kwd = (p>0)? get_CmdStr(kwd.SubString(p + 1, kwd.Length() - p)) : EmptyStr;
		}

		if (kwd.IsEmpty()) kwd = get_CmdStr(get_tkn(CmdsComboBox->Text, L':'));

		UnicodeString topic;
		if (kwd.IsEmpty() || starts_AT(kwd) || starts_Dollar(kwd)) {
			topic = HELPTOPIC_FL;
			topic.cat_sprintf(L"#%s", IsRef? L"CopyCmdName" : L"InputCommands");
		}
		else {
			topic = (SubCmdList->IndexOf(kwd)!=-1)?
						HELPTOPIC_XC :		//補助コマンド
					((IsRef && ModeTabControl->TabIndex==1) || (!IsRef && ScrMode==SCMD_TVIEW))?
						HELPTOPIC_TV :		//テキストビューア
					((IsRef && ModeTabControl->TabIndex==2) || (!IsRef && ScrMode==SCMD_IVIEW))?
						HELPTOPIC_IV :		//イメージビューア
					(IsRef && ModeTabControl->TabIndex==3)?
						HELPTOPIC_CILW :	//ログ
						HELPTOPIC_FL;		//ファイラー

			if (topic.Pos(L'#')==0 && !kwd.IsEmpty()) topic.cat_sprintf(L"#%s", kwd.c_str());
		}

		CmdsComboBox->DroppedDown = false;
		SubComboBox->DroppedDown  = false;
		HtmlHelpTopic(topic.c_str());
	}
	else handled = false;

	if		(handled) Key = 0;
	else if (CmdsComboBox->DroppedDown) CmdsComboBox->DroppedDown = false;
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::CmdsComboBoxKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (Key==VK_RETURN || Key==VK_ESCAPE ||
		(is_KeyDown(VK_CONTROL) && Key!=0x03 && Key!=0x04 && Key!=0x16))
			Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::CmdsComboBoxSelect(TObject *Sender)
{
	SubComboBox->Enabled = false;
}

//---------------------------------------------------------------------------
//候補の描画
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::SubComboBoxDrawItem(TWinControl *Control, int Index,
		TRect &Rect, TOwnerDrawState State)
{
	TComboBox *cp = (TComboBox*)Control;
	if (Index<0 || Index>=cp->Items->Count) return;

	TCanvas *cv = cp->Canvas;
	cv->FillRect(Rect);

	int x = Rect.Left + SCALED_THIS(4);
	int y = Rect.Top  + get_TopMargin(cv);
	UnicodeString lbuf = cp->Items->Strings[Index];
	cv->TextOut(x, y, split_tkn(lbuf, L' '));
	if (!lbuf.IsEmpty()) {
		x += abs(cv->Font->Height) * ((cp->Tag==1)? 6 : 16);
		UnicodeString s = Trim(split_pre_tab(lbuf));
		cv->TextOut(x, y, s);
		if (!lbuf.IsEmpty()) {
			x += cv->TextWidth(s);
			int x1 = Rect.Right - cv->TextWidth(lbuf + L" ");
			if (x1>x) cv->TextOut(x1, y, lbuf);
		}
	}
}

//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::SubComboBoxClick(TObject *Sender)
{
	UnicodeString wd = get_tkn(SubComboBox->Text, L' ');
	UnicodeString lbuf = CmdsComboBox->Text;
	if (SubComboBox->Tag==0) {
		//コマンド候補は Enter 選択時と同様に、直前の連結コマンドを残す
		int p = pos_r_q_colon(lbuf);
		lbuf = (p>0)? (lbuf.SubString(1, p) + L" ") : EmptyStr;
	}
	else {
		int p = pos_r_q(L"_", lbuf);
		lbuf = (p>0)? lbuf.SubString(1, p) : EmptyStr;
	}
	lbuf += wd;

	CmdsComboBox->SetFocus();
	CmdsComboBox->Text		= lbuf;
	CmdsComboBox->SelLength = 0;
	CmdsComboBox->SelStart	= lbuf.Length();
}
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::SubComboBoxCloseUp(TObject *Sender)
{
	SubComboBox->Enabled = false;
}

//---------------------------------------------------------------------------
//フィルタ
//---------------------------------------------------------------------------
void __fastcall TInpCmdsDlg::Filter()
{
	UnicodeString kwd = CmdsComboBox->Text;

	if (InhFilter) {
		InhFilter = false;
		if (kwd.IsEmpty()) {
			CmdsComboBox->DroppedDown = false;
			SubComboBox->DroppedDown  = false;
		}
		return;
	}

	int p = pos_r_q_colon(kwd);
	if (p>0) kwd = Trim(kwd.Delete(1, p));

	auto lst = std::make_unique<TStringList>();
	//パラメータ
	if (ContainsStr(kwd, L"_")) {
		int mode_idx = ScrModeIdStr.Pos(IdChar) - 1;
		if (mode_idx>=0) get_PrmList(get_CmdStr(kwd), mode_idx, lst.get());
		kwd = get_tkn_r(kwd, L'_');
		SubComboBox->Tag = 1;
	}
	//コマンド
	else {
		SubComboBox->Tag = 0;
		if (!kwd.IsEmpty()) lst->Assign(ItemList.get());
	}

	//絞り込み
	if (lst->Count>0 && ((SubComboBox->Tag==0 && !contained_wd_i(L"*|?| ", kwd)) || SubComboBox->Tag==1)) {
		UnicodeString ptn = (isFuzzy && !MigemoCheckBox->Checked)?
			get_fuzzy_ptn(kwd, true) :
			usr_Migemo->GetRegExPtn(MigemoCheckBox->Checked, kwd, (SubComboBox->Tag==1)? 1 : 0);
		if (!ptn.IsEmpty()) {
			TRegExOptions opt; opt << roIgnoreCase << roCompiled;
			TRegEx regex(ptn, opt);
			int i = 0;
			while (i<lst->Count) {
				if (!regex.IsMatch(get_pre_tab(lst->Strings[i])))
					lst->Delete(i);
				else
					i++;
			}
		}
	}

	if (lst->Count>0) {
		bool changed = (SubComboBox->Items->Count!=lst->Count);
		if (!changed) {
			for (int i=0; i<lst->Count && !changed; i++)
				changed = !SameStr(SubComboBox->Items->Strings[i], lst->Strings[i]);
		}
		if (changed) {
			//裏コンボボックスに割り当て
			cursor_Default();
			SubComboBox->LockDrawing();
			try {
				SubComboBox->DroppedDown = false;
				SubComboBox->Items->Assign(lst.get());
				SubComboBox->DroppedDown = true;
				SubComboBox->ItemIndex	 = 0;
				SubComboBox->Enabled	 = true;
			}
			catch (...) {
				SubComboBox->UnlockDrawing();
				throw;
			}
			SubComboBox->UnlockDrawing();
			Screen->Cursor = crArrow;	//※ドロップダウン時にカーソルが消える現象への対策
		}
		else if (!SubComboBox->Enabled || !SubComboBox->DroppedDown) {
			//候補内容が同じでも、履歴選択などで閉じられた後の入力では再表示する
			SubComboBox->Enabled = true;
			SubComboBox->DroppedDown = true;
			if (SubComboBox->ItemIndex<0) SubComboBox->ItemIndex = 0;
		}
	}
	else {
		SubComboBox->DroppedDown = false;
		SubComboBox->Enabled = false;
		SubComboBox->Clear();
	}

	CmdsComboBox->SetFocus();
	if (!kwd.IsEmpty()) {
		CmdsComboBox->SelLength = 0;
		CmdsComboBox->SelStart  = CmdsComboBox->Text.Length();
	}
}
//---------------------------------------------------------------------------
