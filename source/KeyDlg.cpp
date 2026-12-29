//----------------------------------------------------------------------//
// NyanFi																//
//  キー割り当て一覧													//
//----------------------------------------------------------------------//
#include "UserMdl.h"
#include "Global.h"
#include "KeyDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TKeyListDlg *KeyListDlg;

//---------------------------------------------------------------------------
__fastcall TKeyListDlg::TKeyListDlg(TComponent* Owner)
	: TForm(Owner),
	  CurList(std::make_unique<TStringList>()),
	  KeySymbolMatches(std::make_unique<TStringList>()),
	  KeySortMode(0),
	  KeyHandled(false),
	  ToFilter(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::FormCreate(TObject *Sender)
{
	GridScrPanel = std::make_unique<UsrScrollPanel>(
		GridPanel, KeyListGrid, USCRPNL_FLAG_P_WP | USCRPNL_FLAG_G_WP | USCRPNL_FLAG_HS);

	ToFilter   = false;
	KeyHandled = false;
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	Color = get_PanelColor();

	TStringGrid *gp = KeyListGrid;
	InitializeListGrid(gp);
	InitializeListHeader(KeyListHeader, L"キー|コマンド|説明");
	IniFile->LoadGridColWidth(gp, 3, 100,120,220);
	set_HeaderFromGrid(gp, KeyListHeader);
	set_UsrScrPanel(GridScrPanel.get());

	KeySortMode 				= IniFile->ReadIntGen(L"KeyListSortMode");
	if (KeySortMode<0 || KeySortMode>3) KeySortMode = 0;
	ShowAllCmdCheckBox->Checked = IniFile->ReadBoolGen(L"KeyListShowAll");
	CnfExeCheckBox->Checked 	= IniFile->ReadBoolGen(L"KeyListCnfExe");

	set_MigemoCheckBox(MigemoCheckBox, L"KeyListMigemo");

	if (!UnInitializing) KeyTabControlChange(nullptr);

	set_EditColor(FilterEdit, !ToFilter);
	FilterEdit->Text  = EmptyStr;
	TWinControl *focus_control = ToFilter
		? static_cast<TWinControl*>(FilterEdit) : static_cast<TWinControl*>(gp);
	focus_control->SetFocus();

	CommandStr = EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);
	IniFile->SaveGridColWidth(KeyListGrid);

	IniFile->WriteIntGen(L"KeyListSortMode",	KeySortMode);
	IniFile->WriteBoolGen(L"KeyListShowAll",	ShowAllCmdCheckBox);
	IniFile->WriteBoolGen(L"KeyListMigemo",	MigemoCheckBox);
	IniFile->WriteBoolGen(L"KeyListCnfExe",	CnfExeCheckBox);
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if (SameText(KeyStr, L"Alt+M"))
		MigemoAction->Execute();
	else
		SpecialKeyProc(this, Key, Shift);
}

//---------------------------------------------------------------------------
//下部タブの描画
//※テーマ利用時に下部タブが正しく描画されない不具合の対策
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::KeyTabControlDrawTab(TCustomTabControl *Control, int TabIndex,
	const TRect &Rect, bool Active)
{
	draw_OwnerTab(Control, TabIndex, Rect, Active);
}
//---------------------------------------------------------------------------
//一覧の切り替え
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::KeyTabControlChange(TObject *Sender)
{
	//該当する設定を抽出
	auto cmd_lst = std::make_unique<TStringList>(System::Classes::dupAccept, true, false);
	UnicodeString id_str = ScrModeIdStr.SubString(KeyTabControl->TabIndex + 1, 1) + L":";
	for (int i=0; i<CmdSetList->Count; i++) {
		UnicodeString lbuf = CmdSetList->Strings[i];
		if (StartsText(id_str, lbuf)) cmd_lst->Add(lbuf);
	}

	//追加メニュー/外部ツールのエイリアス
	if (KeyTabControl->TabIndex==0) {
		UnicodeString itm;
		for (int i=0; i<ExtMenuList->Count; i++) {
			itm = get_csv_item(ExtMenuList->Strings[i], 3);
			if (!itm.IsEmpty()) cmd_lst->Add(L"F:$" + itm);
		}
		for (int i=0; i<ExtToolList->Count; i++) {
			itm = get_csv_item(ExtToolList->Strings[i], 4);
			if (!itm.IsEmpty()) cmd_lst->Add(L"F:$" + itm);
		}
	}

	CurList->Clear();
	for (int i=0; i<KeyFuncList->Count; i++) {
		UnicodeString lbuf = KeyFuncList->Strings[i];
		if (StartsText(id_str, lbuf)) CurList->Add(lbuf);
	}

	if (KeyTabControl->TabIndex==0) {
		CurList->Add(IniSeaShift + L"A～Z,＼=InitialSearch");
		if (IniSeaByNum || IniSeaBySign) CurList->Add(IniSeaShift + L"0～9=InitialSearch");
	}

	//未登録コマンドを追加
	if (ShowAllCmdCheckBox->Checked) {
		for (int i=0; i<CurList->Count; i++) {
			int idx = cmd_lst->IndexOf(id_str + get_CmdStr(CurList->ValueFromIndex[i]));
			if (idx!=-1) cmd_lst->Delete(idx);
		}
		cmd_lst->Sorted = false;
		for (int i=0; i<cmd_lst->Count; i++) cmd_lst->Strings[i] = ReplaceStr(cmd_lst->Strings[i], L":", L":=");
		CurList->AddStrings(cmd_lst.get());
	}

	//フィルタ
	if (!FilterEdit->Text.IsEmpty()) {
		UnicodeString ptn = usr_Migemo->GetRegExPtn(MigemoCheckBox->Checked, FilterEdit->Text);
		if (!ptn.IsEmpty()) {
			TRegExOptions opt; opt << roIgnoreCase;
			int i=0;
			while (i<CurList->Count) {
				UnicodeString lbuf = get_tkn_r(CurList->Strings[i], L':');
				UnicodeString desc = get_CmdDesc(
					get_CmdStr(get_tkn_r(lbuf, L'=')), true, nullptr, nullptr, SameText(id_str, L"V:"));
				lbuf.cat_sprintf(L" %s", desc.c_str());
				if (!TRegEx::IsMatch(lbuf, ptn, opt)) CurList->Delete(i); else i++;
			}
		}
		else if (!MigemoCheckBox->Checked) beep_Warn();
	}

	//ソート
	switch (KeySortMode) {
	case  1:	//コマンド
		CurList->CustomSort(KeyComp_Cmd);	break;
	case  2:	//説明
		cursor_HourGlass();
		try {
			CurList->CustomSort(KeyComp_Dsc);
		}
		__finally {
			cursor_Default();
		}
		break;
	case  3:	//ファンクションキー
		CurList->CustomSort(KeyComp_Function);
		break;
	default:	//キー
		CurList->CustomSort(KeyComp_Key);
	}
	KeyListHeader->Invalidate();

	//一覧に表示
	TStringGrid *gp = KeyListGrid;
	gp->Perform(WM_SETREDRAW, 0, (NativeInt)0);
	try {
		if (CurList->Count>0) {
			gp->RowCount = CurList->Count;
			for (int i=0; i<CurList->Count; i++) {
				UnicodeString kbuf = get_tkn_r(CurList->Names[i], L':');
				int cp = 1;
				while (cp<=kbuf.Length()) {
					if (kbuf[cp]==L'+' || kbuf[cp]==L'~') {
						if (cp>1 && kbuf[cp - 1]!=L'_') {
							kbuf.Insert(L" ", cp); cp += 2;
							if (cp<=kbuf.Length()) kbuf.Insert(L" ", cp++);
						}
						else cp++;
					}
					else cp++;
				}
				gp->Cells[0][i] = kbuf;
				UnicodeString cmd = CurList->ValueFromIndex[i];
				gp->Cells[2][i] = get_CmdDesc(cmd, true, nullptr, nullptr, SameText(id_str, L"V:"));
				gp->Cells[1][i] = del_CmdDesc(cmd);
			}
		}
		else {
			gp->RowCount = 1;
			clear_GridRow(gp, 0);
		}

		gp->Row = 0;
	}
	__finally {
		gp->Perform(WM_SETREDRAW, 1, (NativeInt)0);
	}

	gp->Invalidate();
	GridScrPanel->UpdateKnob();
}

//---------------------------------------------------------------------------
//ヘッダの描画
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::KeyListHeaderDrawSection(THeaderControl *HeaderControl,
		THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	draw_SortHeader(HeaderControl, Section, Rect, (KeySortMode<3 && Section->Index==KeySortMode)? 1 : 0);
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::KeyListHeaderResize(TObject *Sender)
{
	set_HeaderFromGrid(KeyListGrid, KeyListHeader);
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::KeyListHeaderSectionResize(THeaderControl *HeaderControl,
		THeaderSection *Section)
{
	set_GridFromHeader(KeyListHeader, KeyListGrid);
	GridScrPanel->UpdateKnob();
}

//---------------------------------------------------------------------------
//ソート変更
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::KeyListHeaderSectionClick(THeaderControl *HeaderControl,
		THeaderSection *Section)
{
	if (Section->Index<0 || Section->Index>2) return;
	KeySortMode = Section->Index;
	IniFile->WriteIntGen(L"OptKeySortMode", KeySortMode);
	KeyTabControlChange(nullptr);
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::SortKeyActionExecute(TObject *Sender)
{
	TComponent *component = dynamic_cast<TComponent*>(Sender);
	if (!component || component->Tag<0 || component->Tag>3) return;
	KeySortMode = component->Tag;
	IniFile->WriteIntGen(L"OptKeySortMode", (KeySortMode==3)? 4 : KeySortMode);
	KeyTabControlChange(nullptr);
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::SortKeyActionUpdate(TObject *Sender)
{
	TAction *ap = static_cast<TAction*>(Sender);
	ap->Checked = (ap->Tag==KeySortMode);
	SortDscItem->Checked = (KeySortMode==2);
	SortFunctionItem->Checked = (KeySortMode==3);
}

//---------------------------------------------------------------------------
//セルの描画
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::KeyListGridDrawCell(TObject *Sender, System::LongInt ACol, System::LongInt ARow,
		TRect &Rect, TGridDrawState State)
{
	TStringGrid *gp = static_cast<TStringGrid*>(Sender);
	TCanvas *cv = gp->Canvas;
	cv->Font->Assign(gp->Font);
	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + get_TopMargin2(cv);
	UnicodeString cellstr = gp->Cells[ACol][ARow];
	bool use_fgsel = is_SelFgCol(State);

	cv->Brush->Color = State.Contains(gdSelected)? (gp->Focused()? col_selItem : col_oppItem) : get_ListBgCol();
	cv->FillRect(Rect);
	cv->Font->Color = use_fgsel? col_fgSelItem : get_ListFgCol();

	//キー
	if (ACol==0) {
		// + と ~ をシンボル色で強調表示
		SearchOption opt; opt << soRegEx;
		KeySymbolMatches->Clear();
		get_MatchWordListEx(cellstr, L"[+~]", opt, KeySymbolMatches.get());
		TxtOutOption t_opt;  t_opt << toNormal;
		EmphasisTextOutEx(cellstr, KeySymbolMatches.get(), cv, xp, yp, t_opt,
			use_fgsel? col_fgSelItem : col_Symbol, cv->Brush->Color);
	}
	//コマンド
	else if (ACol==1) {
		cellstr = minimize_str(cellstr, gp->Canvas, gp->ColWidths[1] - 8, true);
		if (starts_Dollar(cellstr)) {
			cv->Font->Color = use_fgsel? col_fgSelItem : col_Headline;
			cv->TextRect(Rect, xp, yp, cellstr);
		}
		else {
			cv->Font->Color = use_fgsel? col_fgSelItem : col_Strings;
			TxtOutOption t_opt;  t_opt << toOnlyTop;
			EmphasisTextOutEx(cellstr, get_CmdStr(cellstr), cv, xp, yp, t_opt,
				use_fgsel? col_fgSelItem : col_Reserved, cv->Brush->Color);
		}
	}
	//説明
	else {
		cv->TextRect(Rect, xp, yp, cellstr);
	}

	// ファンクションキー順では、その他のキーとの境界を示す。
	if (KeySortMode==3 && ARow>0 && ARow<CurList->Count) {
		int modifiers;
		if (!function_key_number(CurList->Names[ARow], modifiers) &&
			function_key_number(CurList->Names[ARow - 1], modifiers)) {
			draw_Line(cv, Rect.Left, Rect.Top, Rect.Right, Rect.Top, 1,
				SelectWorB(get_ListBgCol(), 0.33));
		}
	}

	//カーソル
	draw_GridCursor(gp, Rect, ARow, State);

	//候補確定
	if (gp->RowCount==1 && ARow==0 && ACol==1 && !cellstr.IsEmpty()) {
		cv->Brush->Color = col_Cursor;
		cv->FrameRect(Rect);
	}
}

//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::MigemoActionExecute(TObject *Sender)
{
	TAction *ap = static_cast<TAction*>(Sender);
	ap->Checked = !ap->Checked;
	KeyTabControlChange(nullptr);
}

//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::FilterEditEnter(TObject *Sender)
{
	FilterEdit->Color = get_WinColor();
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::FilterEditExit(TObject *Sender)
{
	CloseIME(Handle);
	InvColIfEmpty(FilterEdit);
}

//---------------------------------------------------------------------------
//フィルタによる一覧の更新
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::FilterEditChange(TObject *Sender)
{
	KeyTabControlChange(nullptr);

	//確定即実行
	TStringGrid *gp = KeyListGrid;
	if (CnfExeCheckBox->Checked && FilterEdit->Focused() && !FilterEdit->Text.IsEmpty()
		&& gp->RowCount==1 && !gp->Cells[1][0].IsEmpty())
	{
		UnicodeString command = gp->Cells[1][0];
		Application->ProcessMessages();  Sleep(500);
		if (ModalResult==mrNone && FilterEdit->Focused() && gp->RowCount==1
			&& SameStr(command, gp->Cells[1][0]))
		{
			CommandStr	= command;
			ModalResult = mrOk;
		}
	}
}
//---------------------------------------------------------------------------
//フィルタ欄でのキー操作
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::FilterEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);

	if		(contained_wd_i(KeysStr_ToList, KeyStr))	KeyListGrid->SetFocus();
	else if (MovGridFromFilter(KeyListGrid, KeyStr))	;
	else if (SameText(KeyStr, KeyStr_Migemo))			MigemoCheckBox->Checked = !MigemoCheckBox->Checked;
	else return;

	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
//フィルタからEnterキーで選択項目を実行
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::FilterEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled) {
		KeyHandled = false;
		Key = 0;
	}
	else if (Key==VK_RETURN) {
		int row = KeyListGrid->Row;
		if (row>=0 && row<KeyListGrid->RowCount && !KeyListGrid->Cells[1][row].IsEmpty()) {
			CommandStr	= KeyListGrid->Cells[1][row];
			ModalResult = mrOk;
		}
		Key = 0;
	}
}

//---------------------------------------------------------------------------
//未登録コマンドも表示
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::ShowAllCmdActionExecute(TObject *Sender)
{
	TAction *ap = static_cast<TAction*>(Sender);
	ap->Checked = !ap->Checked;

	KeyTabControlChange(nullptr);
	KeyListGrid->SetFocus();
}

//---------------------------------------------------------------------------
//一覧でのキー操作
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::KeyListGridKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TStringGrid *gp = static_cast<TStringGrid*>(Sender);
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);
	UnicodeString cmd_V  = Key_to_CmdV(KeyStr);

	//確定
	if (equal_ENTER(KeyStr)) {
		if (gp->Row>=0 && gp->Row<gp->RowCount && !gp->Cells[1][gp->Row].IsEmpty()) {
			CommandStr	= gp->Cells[1][gp->Row];
			ModalResult = mrOk;
		}
	}
	//カーソル移動
	else if (GridCursorMove(cmd_F, gp) || GridCursorMove(cmd_V, gp)) {
		;
	}
	else if (StartsText(L"IncSearch", cmd_F)) {
		FilterEdit->SetFocus();
	}
	//閉じる
	else if (SameText(cmd_F, L"ReturnList")) {
		ModalResult = mrCancel;
	}
	//タブ切り換え
	else if (is_ToRightOpe(KeyStr, cmd_F) && KeyTabControl->Tabs->Count>0) {
		KeyTabControl->TabIndex = (KeyTabControl->TabIndex + 1) % KeyTabControl->Tabs->Count;
		KeyTabControlChange(nullptr);
	}
	else if (is_ToLeftOpe(KeyStr, cmd_F) && KeyTabControl->Tabs->Count>0) {
		KeyTabControl->TabIndex = (KeyTabControl->TabIndex>0) ? KeyTabControl->TabIndex - 1
															  : KeyTabControl->Tabs->Count - 1;
		KeyTabControlChange(nullptr);
	}
	//行コピー
	else if (SameText(cmd_V, L"ClipCopy")) {
		int row = gp->Row;
		if (row>=0 && row<CurList->Count) {
			UnicodeString ibuf = get_tkn_r(CurList->Names[row], L':');
			UnicodeString cmd  = CurList->ValueFromIndex[row];
			UnicodeString dsc  = get_CmdDesc(cmd, true);
			cmd = del_CmdDesc(cmd);
			copy_to_Clipboard(ibuf.cat_sprintf(L"\t%s\t%s", cmd.c_str(), dsc.c_str()));
		}
	}
	//頭文字サーチ
	else if (is_IniSeaKey(KeyStr)) {	//KeyStr に正規表現パターンが返る
		TRegExOptions opt; opt << roIgnoreCase;
		int prev_idx = -1;
		int next_idx = -1;
		for (int i=0; i<gp->RowCount && next_idx<0; i++) {
			if (!TRegEx::IsMatch(gp->Cells[0][i], KeyStr, opt)) continue;
			if (i<=gp->Row) {
				if (prev_idx<0) prev_idx = i;
			}
			else {
				next_idx = i;
			}
		}
		int row = (next_idx>=0)? next_idx : prev_idx;
		if (row>=0) gp->Row = row;
	}
	//右クリックメニュー
	else if (StartsText(L"ContextMenu", cmd_F)) {
		show_PopupMenu(gp);
	}

	if (!is_DialogKey(Key)) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::KeyListGridDblClick(TObject *Sender)
{
	perform_Key_RETURN(static_cast<TControl*>(Sender));
}

//---------------------------------------------------------------------------
//現在の一覧内容を取得(TAB区切り)
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::GetStrList(TStringList *lst)
{
	lst->Add(L"キー\tコマンド\t説明");
	for (int i=0; i<CurList->Count; i++) {
		UnicodeString ibuf = get_tkn_r(CurList->Names[i], L':');
		UnicodeString cmd  = CurList->ValueFromIndex[i];
		UnicodeString dsc  = get_CmdDesc(cmd, true);
		cmd = del_CmdDesc(cmd);
		lst->Add(ibuf.cat_sprintf(L"\t%s\t%s", cmd.c_str(), dsc.c_str()));
	}
}

//---------------------------------------------------------------------------
//一覧をコピー
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::CopyListItemClick(TObject *Sender)
{
	auto cbuf = std::make_unique<TStringList>();
	GetStrList(cbuf.get());
	copy_to_Clipboard(cbuf->Text);
}
//---------------------------------------------------------------------------
//一覧をファイルに保存
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::SaveAsListItemClick(TObject *Sender)
{
	UserModule->SaveTxtDlg->Title		  = LoadUsrMsg(USTR_SaveAs, L"キー割り当て一覧");
	UserModule->SaveTxtDlg->InitialDir	  = ExcludeTrailingPathDelimiter(SaveTxtPath);
	UserModule->SaveTxtDlg->EncodingIndex = SaveEncIndex;
	if (UserModule->SaveTxtDlg->Execute()) {
		SaveTxtPath  = ExtractFilePath(UserModule->SaveTxtDlg->FileName);
		SaveEncIndex = UserModule->SaveTxtDlg->EncodingIndex;

		auto fbuf = std::make_unique<TStringList>();
		GetStrList(fbuf.get());
		if (!saveto_TextFile(UserModule->SaveTxtDlg->FileName, fbuf.get(), SaveEncIndex))
			msgbox_ERR(LoadUsrMsg(USTR_FaildSave, L"キー割り当て一覧"));
	}

	KeyListGrid->SetFocus();
}
//---------------------------------------------------------------------------
//コマンドをコピー
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::CopyCmdItemClick(TObject *Sender)
{
	int idx = KeyListGrid->Row;
	if (idx>=0 && idx<CurList->Count)
		copy_to_Clipboard(del_CmdDesc(CurList->ValueFromIndex[idx]));
}
//---------------------------------------------------------------------------
//コマンドのヘルプ
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::HelpCmdActionExecute(TObject *Sender)
{
	int idx = KeyListGrid->Row;
	if (idx>=0 && idx<CurList->Count) {
		UnicodeString kwd = get_CmdStr(CurList->ValueFromIndex[idx]);
		UnicodeString topic;
		switch (KeyTabControl->TabIndex) {
		case  1: topic = HELPTOPIC_IS;		break;	//インクリメンタルサーチ
		case  2: topic = HELPTOPIC_TV;		break;	//テキストビューア
		case  3: topic = HELPTOPIC_IV;		break;	//イメージビューア
		case  4: topic = HELPTOPIC_CILW;	break;	//ログ
		default: topic = HELPTOPIC_FL;		break;	//ファイラー
		}

		if (topic.Pos(L'#')==0 && !kwd.IsEmpty()) topic.cat_sprintf(L"#%s", kwd.c_str());
		HtmlHelpTopic(topic.c_str());
	}
}
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::HelpCmdActionUpdate(TObject *Sender)
{
	TAction *ap = static_cast<TAction*>(Sender);
	int idx = KeyListGrid->Row;
	if (idx>=0 && idx<CurList->Count) {
		UnicodeString kwd = CurList->ValueFromIndex[idx];
		ap->Enabled = (!kwd.IsEmpty() && !starts_AT(kwd) && !starts_Dollar(kwd));
	}
	else {
		ap->Enabled = false;
	}
}

//---------------------------------------------------------------------------
//キー設定へ
//---------------------------------------------------------------------------
void __fastcall TKeyListDlg::OptionItemClick(TObject *Sender)
{
	//Pass the category and internal key name, independent of display order.
	UnicodeString mode = ScrModeIdStr.SubString(KeyTabControl->TabIndex + 1, 1) + L":";
	UnicodeString key_name = mode;
	int row = KeyListGrid->Row;
	if (row>=0 && row<CurList->Count && StartsText(mode, CurList->Names[row]))
		key_name = CurList->Names[row];

	CommandStr	= L"OptionDlg_KYO," + key_name;
	ModalResult = mrOk;
}
//---------------------------------------------------------------------------

