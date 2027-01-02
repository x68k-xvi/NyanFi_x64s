//----------------------------------------------------------------------//
// NyanFi																//
//  ツールバーの設定													//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "CmdListDlg.h"
#include "MainFrm.h"
#include "BtnDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TToolBtnDlg *ToolBtnDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TToolBtnDlg::TToolBtnDlg(TComponent* Owner)
	: TForm(Owner),
	ButtonList(nullptr),
	  IniIndex(-1)
{
}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	//ドロップターゲットを設定
	usr_SH->AddTargetList(this, BtnCmdsComboBox);

}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ComboBox_AutoComp(this);

	auto cmd_lst = std::make_unique<TStringList>();
	if (ScrMode==SCMD_FLIST) {
		cmd_lst->Text = L"ExeMenuFile\nFileEdit\nFileRun\nLoadWorkList\nOpenByApp\nOpenByWin\nTextViewer\n"
						L"ChangeDir\nOpenByExp\nPlayList\nSubDirList\n";
	}

	//エイリアス
	for (int i=0; i<ExtMenuList->Count; i++) {
		UnicodeString itm = get_csv_item(ExtMenuList->Strings[i], 3);
	 	if (!itm.IsEmpty()) cmd_lst->Add(L"$" + itm);
	}
	for (int i=0; i<ExtToolList->Count; i++) {
		UnicodeString itm = get_csv_item(ExtToolList->Strings[i], 4);
	 	if (!itm.IsEmpty()) cmd_lst->Add(L"$" + itm);
	}

	BtnCmdsComboBox->Items->BeginUpdate();
	try {
		BtnCmdsComboBox->Items->Assign(cmd_lst.get());
	}
	__finally {
		BtnCmdsComboBox->Items->EndUpdate();
	}
	BtnCmdsComboBox->Text = EmptyStr;

	ButtonList = GetCurBtnList();

	set_ListBoxItemHi(BtnListBox, NULL, true);
	UserModule->InitializeListBox(BtnListBox);

	if (ButtonList)
		BtnListBox->Items->Assign(ButtonList);
	else
		BtnListBox->Clear();
	BtnListBox->ItemIndex = -1;
	CmdLabel->Caption = L"実行するコマンド (ExeCommands のパラメータ)";
	CaptionEdit->Text = EmptyStr;
	IconEdit->Text	  = EmptyStr;

	//初期項目位置を設定
	if (IniIndex>=0 && IniIndex<BtnListBox->Items->Count) {
		BtnListBox->ItemIndex = IniIndex;
		BtnListBoxClick(BtnListBox);
		if (CaptionEdit->CanFocus()) CaptionEdit->SetFocus();
	}
}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	UserModule->UninitializeListBox();

	IniIndex = -1;
}

//---------------------------------------------------------------------------
//ロップ受け入れ
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::WmDropped(TMessage &msg)
{
	if (!DroppedList || DroppedList->Count==0) return;

	TWinControl *cp = reinterpret_cast<TWinControl *>(msg.WParam);
	if (cp==BtnCmdsComboBox) {
		UnicodeString s;
		if (DroppedMode==DROPEFFECT_LINK) {
			if (ContainsStr(DroppedList->Strings[0], L"\t"))
				BtnCmdsComboBox->Text = s.sprintf(L"OpenByWin_\"%s\"", get_post_tab(DroppedList->Strings[0]).c_str());
		}
		else {
			UnicodeString fnam = DroppedList->Strings[0];
			BtnCmdsComboBox->Text = s.sprintf(L"OpenByWin_\"%s\"", fnam.c_str());
			if (test_LnkExt(get_extension(fnam))) fnam = usr_SH->get_LnkName(fnam);
			if (test_ExeExt(get_extension(fnam))) IconEdit->Text = exclude_env_path(fnam);
		}
	}
}

//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::FormResize(TObject *Sender)
{
	BtnListBox->Invalidate();
}

//---------------------------------------------------------------------------
bool __fastcall TToolBtnDlg::FormHelp(WORD Command, THelpEventData Data, bool &CallHelp)
{
	if (Command==HELP_CONTEXT || Command==HELP_CONTEXTPOPUP) {
		bool handled = false;
		if (BtnCmdsComboBox->Focused() && !is_separator(CaptionEdit->Text)) {
			UnicodeString kwd = get_tkn(get_CmdStr(BtnCmdsComboBox->Text), L':');
			UnicodeString topic;
			if (!kwd.IsEmpty() && !starts_AT(kwd) && !starts_Dollar(kwd)) {
				if		(ScrMode==SCMD_TVIEW)	topic += HELPTOPIC_TV;
				else if (ScrMode==SCMD_IVIEW)	topic += HELPTOPIC_IV;
				else							topic += HELPTOPIC_FL;
				topic.cat_sprintf(L"#%s", kwd.c_str());
				HtmlHelpTopic(topic.c_str());
				handled = true;
			}
		}

		if (!handled) HtmlHelpContext(Data);
		CallHelp = false;
	}
	return true;
}

//---------------------------------------------------------------------------
//確定
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::OkButtonClick(TObject *Sender)
{
	if (ButtonList) ButtonList->Assign(BtnListBox->Items);
}

//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::BtnCmdsComboBoxChange(TObject *Sender)
{
	UnicodeString s = BtnCmdsComboBox->Text;
	if (remove_top_Dollar(s)) {
		//アイコン取得
		UnicodeString inam;
		//外部ツール
		TStringDynArray itm_buf = record_of_csv_list(ExtToolList, s, 4, EXTTOOL_CSVITMCNT);
		if (itm_buf.Length==EXTTOOL_CSVITMCNT) {
			inam = itm_buf[1];
		}
		//追加メニュー
		else {
			itm_buf = record_of_csv_list(ExtMenuList, s, 3, EXTMENU_CSVITMCNT);
			if (itm_buf.Length==EXTMENU_CSVITMCNT) inam = itm_buf[5];
		}

		if (!inam.IsEmpty()) IconEdit->Text = inam;
	}
	else if (remove_top_text(s, L"PopupMainMenu_") && s.Length()==1 && CaptionEdit->Text.IsEmpty()) {
		int idx = pos_i(s[1], L"FESVLTOH") - 1;
		if (NyanFiForm && NyanFiForm->MainMenu1 &&
			idx>=0 && idx<NyanFiForm->MainMenu1->Items->Count) {
			CaptionEdit->Text = NyanFiForm->MainMenu1->Items->Items[idx]->Caption;
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::BtnCmdsComboBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (SameText(get_KeyStr(Key, Shift), L"F2")) {
		TComboBox *combo = dynamic_cast<TComboBox *>(Sender);
		if (combo) {
			ChangeSelCmdComboBox(combo);
			Key = 0;
		}
	}
}

//---------------------------------------------------------------------------
//ファイル/ディレクトリの参照
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::RefCmdsBtnClick(TObject *Sender)
{
	UnicodeString cmd = get_CmdStr(BtnCmdsComboBox->Text);

	//ディレクトリ
	if (contained_wd_i(L"ChangeDir|ChangeOppDir|CopyTo|MoveTo|OpenByExp|PlayList|SubDirList", cmd)) {
		UnicodeString dnam;
		if (UserModule->SelectDirEx(L"コマンドパラメータの指定", dnam)) {
			BtnCmdsComboBox->Text = UnicodeString().sprintf(L"%s_\"%s\"", cmd.c_str(), dnam.c_str());
		}
	}
	//ファイル
	else if (contained_wd_i(L"ExeMenuFile|FileEdit|FileRun|LoadTabGroup|LoadWorkList|OpenByApp|OpenByWin|TextViewer", cmd)) {
		UserModule->PrepareOpenDlg(L"コマンドパラメータの指定", F_FILTER_ALL, NULL, RefParamPath);

		UnicodeString fnam;
		if (UserModule->OpenDlgToStr(fnam)) {
			RefParamPath = ExtractFilePath(fnam);
			if (contained_wd_i(L"FileRun|OpenByWin", cmd)) {
				UnicodeString fext = get_extension(fnam);
				if (SameText(cmd, L"FileRun") && test_LnkExt(fext)) fnam = usr_SH->get_LnkName(fnam);
				fext = get_extension(fnam);
				if (test_ExeExt(fext)) {
					fnam = exclude_env_path(fnam);
					IconEdit->Text = fnam;
				}
			}
			else if (contained_wd_i(L"ExeMenuFile|LoadTabGroup|LoadWorkList", cmd)) {
				fnam = to_relative_name(fnam);
			}

			BtnCmdsComboBox->Text = UnicodeString().sprintf(L"%s_\"%s\"", cmd.c_str(), fnam.c_str());
		}
	}
	else if (CmdFileListDlg->ShowToSelect(get_cmdfile(cmd))==mrOk) {
		BtnCmdsComboBox->Text = L"@" + to_relative_name(CmdFileListDlg->CmdFileName);
	}
}
//---------------------------------------------------------------------------
//アイコン参照
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::RefIconBtnClick(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"アイコンの指定", F_FILTER_ICO);
	UserModule->OpenDlgToEdit(IconEdit, true);
}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::IconEditChange(TObject *Sender)
{
	usr_SH->draw_SmallIcon(to_absolute_name(get_actual_name(IconEdit->Text)),
		IcoImage,
		(col_bgTlBar1==col_None || col_bgTlBar2==col_None)?
			TStyleManager::ActiveStyle->GetSystemColor(clBtnFace) : Mix2Colors(col_bgTlBar1, col_bgTlBar2),
		this);
}

//---------------------------------------------------------------------------
//ファイル編集
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::EditFileActionExecute(TObject *Sender)
{
	UnicodeString fnam = get_cmds_prm_file(BtnCmdsComboBox->Text);
	if (!fnam.IsEmpty()) open_by_TextEditor(fnam);
}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::EditFileActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !get_cmds_prm_file(BtnCmdsComboBox->Text).IsEmpty();
}

//---------------------------------------------------------------------------
//キャプション欄だけを描画先にし、アイコンや右側のコマンド欄に文字が重ならないようにする。
static void draw_ToolBtnCaption(TCanvas *cv, const TRect &rc, int y, const UnicodeString &text)
{
	if (text.IsEmpty() || rc.Width()<=0 || rc.Height()<=0) return;

	try {
		if (TDirect2DCanvas::Supported()) {
			auto dcv = std::make_unique<TDirect2DCanvas>(cv, rc);
			dcv->BeginDraw();
			try {
				dcv->TextOut(0, y-rc.Top, text);
			}
			catch (...) {
				dcv->EndDraw();
				throw;
			}
			dcv->EndDraw();
			return;
		}
	}
	catch (Exception &) {
		//Direct2D の初期化・描画に失敗した場合も通常の文字描画に戻す。
	}
	cv->TextRect(rc, rc.Left, y, text);
}
//---------------------------------------------------------------------------
//一覧の描画
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::BtnListBoxDrawItem(TWinControl *Control, int Index, TRect &Rect,
	TOwnerDrawState State)
{
	TListBox *lp = dynamic_cast<TListBox *>(Control);
	if (!lp || Index<0 || Index>=lp->Items->Count) return;

	TCanvas *cv  = lp->Canvas;
	cv->Font->Assign(lp->Font);
	SetHighlight(cv, State.Contains(odSelected));
	TColor org_fg = cv->Font->Color;
	cv->FillRect(Rect);

	int x = Rect.Left + SCALED_THIS(6);
	int y = Rect.Top + get_TopMargin(cv) + SCALED_THIS(1);

	TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[Index], 3, true);
	//セパレータ
	if (is_separator(itm_buf[0])) {
		draw_Separator(cv, Rect);
		int w = extract_int_def(itm_buf[1], -1);
		if (w>=0) cv->TextOut(BtnCmdsComboBox->Left, y, UnicodeString().sprintf(L"< %d >", w));
	}
	//ボタン
	else {
		TRect rc = Rect;
		rc.Left  = x;
		rc.Right = BtnCmdsComboBox->Left - SCALED_THIS(6);
		cv->Brush->Color = (col_bgTlBar1==col_None || col_bgTlBar2==col_None)?
								TStyleManager::ActiveStyle->GetSystemColor(clBtnFace) : Mix2Colors(col_bgTlBar1, col_bgTlBar2);
		cv->FillRect(rc);
		if (State.Contains(odSelected))
			alpha_blend_Rect(cv, rc, TStyleManager::ActiveStyle->GetSystemColor(clHighlight), 48);

		x += SCALED_THIS(4);
		if (draw_SmallIconF(to_absolute_name(get_actual_name(itm_buf[2])),
			cv, x, Rect.Top + (Rect.Height() - SCALED_THIS(16))/2), this)
				x += SCALED_THIS(20);

		cv->Brush->Style = bsClear;
		cv->Font->Color  = (col_fgTlBar==col_None)? TStyleManager::ActiveStyle->GetSystemColor(clBtnText) : col_fgTlBar;
		rc.Left = x;
		draw_ToolBtnCaption(cv, rc, y, itm_buf[0]);

		cv->Font->Color  = org_fg;
		x = BtnCmdsComboBox->Left;
		cv->TextOut(x, y, itm_buf[1]);
	}
}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::BtnListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (UserModule->ListBoxOpeItem(get_KeyStr(Key, Shift))) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::BtnListBoxClick(TObject *Sender)
{
	TListBox *lp = dynamic_cast<TListBox *>(Sender);
	if (!lp || lp->Count==0) return;

	if (lp->ItemIndex==-1) lp->ItemIndex = 0;
	int idx = lp->ItemIndex;
	if (idx<0 || idx>=lp->Items->Count) return;

	TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[idx], 3, true);
	CaptionEdit->Text	  = itm_buf[0];
	BtnCmdsComboBox->Text = itm_buf[1];
	IconEdit->Text		  = itm_buf[2];

	CmdLabel->Caption = is_separator(itm_buf[0])? L"セパレータの幅 (省略時は4)" : L"実行するコマンド (ExeCommands のパラメータ)";
}

//---------------------------------------------------------------------------
//CSV項目を作成
//---------------------------------------------------------------------------
UnicodeString __fastcall TToolBtnDlg::MakeCsvItem()
{
	return make_csv_rec_str({CaptionEdit->Text, BtnCmdsComboBox->Text, IconEdit->Text});
}

//---------------------------------------------------------------------------
//追加
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::AddBtnActionExecute(TObject *Sender)
{
	BtnListBox->ItemIndex = BtnListBox->Items->Add(MakeCsvItem());
}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::AddBtnActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !CaptionEdit->Text.IsEmpty() || !IconEdit->Text.IsEmpty();
}
//---------------------------------------------------------------------------
//挿入
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::InsBtnActionExecute(TObject *Sender)
{
	int idx = BtnListBox->ItemIndex;
	if (idx<0 || idx>=BtnListBox->Items->Count) return;

	BtnListBox->Items->Insert(idx, MakeCsvItem());
	BtnListBox->ItemIndex = idx;
}
//---------------------------------------------------------------------------
//変更
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::ChgBtnActionExecute(TObject *Sender)
{
	int idx = BtnListBox->ItemIndex;
	if (idx<0 || idx>=BtnListBox->Items->Count) return;

	BtnListBox->Items->Strings[idx] = MakeCsvItem();
}
//---------------------------------------------------------------------------
void __fastcall TToolBtnDlg::ChgBtnActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled
		= (!CaptionEdit->Text.IsEmpty() || !IconEdit->Text.IsEmpty()) && BtnListBox->ItemIndex!=-1;
}
//---------------------------------------------------------------------------
