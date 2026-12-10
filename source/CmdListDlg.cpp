//----------------------------------------------------------------------//
// NyanFi																//
//  コマンドファイル一覧												//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "InpExDlg.h"
#include "CmdListDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TCmdFileListDlg *CmdFileListDlg;

namespace {
struct FileRecDeleter
{
	void operator()(file_rec *fp) const
	{
		if (fp) del_file_rec(fp);
	}
};

using FileRecPtr = std::unique_ptr<file_rec, FileRecDeleter>;

struct CursorRestorer
{
	~CursorRestorer()
	{
		cursor_Default();
	}
};
}

//---------------------------------------------------------------------------
__fastcall TCmdFileListDlg::TCmdFileListDlg(TComponent* Owner)
	: TForm(Owner),
	  GridItemList(std::make_unique<TStringList>()),
	  cmdfile_List(std::make_unique<TStringList>()),
	  CmdExeCountList(std::make_unique<TStringList>(System::Classes::dupIgnore, true, false)),
	  CmdFileAliasReadList(std::make_unique<TStringList>(System::Classes::dupIgnore, true, false))
{
}
//---------------------------------------------------------------------------
__fastcall TCmdFileListDlg::~TCmdFileListDlg()
{
	ClearFileLists();
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FormCreate(TObject *Sender)
{
	GridScrPanel  = std::make_unique<UsrScrollPanel>(GridPanel,  CmdFileGrid,	   USCRPNL_FLAG_P_WP | USCRPNL_FLAG_G_WP | USCRPNL_FLAG_HS);
	PrevScrPanel  = std::make_unique<UsrScrollPanel>(PrevPanel,  PreviewListBox, USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);
	ReferScrPanel = std::make_unique<UsrScrollPanel>(ReferPanel, ReferListBox,   USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);

	ToFilter   = false;
	ToSelect   = false;
	KeyHandled = false;

	ReferListBox->Tag = LBTAG_OPT_FIF2;
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	KeyHandled = false;
	IniFile->LoadPosInfo(this, DialogCenter);

	setup_ToolBar(OpeToolBar);
	OpePanel->ClientHeight = std::max(OpeToolBar->Height, SCALED_THIS(22));
	FilterEdit->Width = IniFile->ReadScaledIntGen(L"CmdFileListFilterWidth", 200, this);

	set_MigemoAction(MigemoAction, L"CmdFileListMigemo");

	CnfExeAction->Checked = IniFile->ReadBoolGen(L"CmdFileListCnfExe");
	CnfExeAction->Visible = !ToSelect;
	OkBtn->Visible		  = ToSelect;

	TStringGrid *gp = CmdFileGrid;
	InitializeListGrid(gp);
	InitializeListHeader(CmdFileHeader, L"ファイル名|説明|サイズ|タイムスタンプ|ディレクトリ|参照元|実行回数");
	IniFile->LoadGridColWidth(gp, 7, 200,200,70,120,100,70,70);
	set_HeaderFromGrid(gp, CmdFileHeader);
	set_UsrScrPanel(GridScrPanel.get());

	set_FormTitle(this, ToSelect? L"コマンドファイルの選択" : L"コマンドファイル一覧");

	//プレビューの初期化
	PreviewPanel->Visible	 = false;
	PreviewSplitter->Visible = false;
	PreviewSplitter->Color	 = get_SplitterCol();
	ReferSplitter->Color	 = get_SplitterCol();

	set_ListBoxItemHi(PreviewListBox, TxtPrvFont);
	set_UsrScrPanel(PrevScrPanel.get());
	PreviewListBox->Color		= get_ViewBgCol();
	PreviewListBox->Font->Color = get_ViewFgCol();

	set_ListBoxItemHi(ReferListBox, FileInfFont);
	set_UsrScrPanel(ReferScrPanel.get());
	ReferListBox->Color		  = get_InfBgCol();
	ReferListBox->Font->Color = get_InfFgCol();

	PreviewPanel->Height = IniFile->ReadScaledIntGen(L"CmdFileListPrevHeight", 200, this);
	ReferPanel->Width	 = IniFile->ReadScaledIntGen(L"CmdFileListReferWidth", 200, this);

	PreviewAction->Checked = IniFile->ReadBoolGen(L"CmdFileListPreview");
	if (PreviewAction->Checked) {
		PreviewSplitter->Align = alTop;
		PreviewPanel->Align    = alBottom;
		PreviewSplitter->Align = alBottom;
	}
	PreviewPanel->Visible	 = PreviewAction->Checked;
	PreviewSplitter->Visible = PreviewAction->Checked;

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}

//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::WmFormShowed(TMessage &msg)
{
	CmdFileHeader->Repaint();

	if (!UnInitializing) UpdateList();

	//指定ファイル位置に移動
	TStringGrid *gp = CmdFileGrid;
	gp->TopRow = 0;
	gp->Row    = 0;
	if (!CmdFileName.IsEmpty()) {
		for (int i=0; i<GridItemList->Count; i++) {
			file_rec *fp = (file_rec*)GridItemList->Objects[i];
			if (SameText(CmdFileName, fp->f_name)) {
				gp->Row = i;  break;
			}
		}
	}

	if (gp->Row >= gp->TopRow + gp->VisibleRowCount - 2)
		gp->TopRow = std::max(gp->Row - gp->VisibleRowCount + 2, 0);

	GridScrPanel->UpdateKnob();

	(ToFilter? (TWinControl*)FilterEdit : (TWinControl*)gp)->SetFocus();
	FilterEdit->Text  = EmptyStr;
}

//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	WaitTimer->Enabled = false;

	IniFile->SavePosInfo(this);
	IniFile->SaveGridColWidth(CmdFileGrid);
	IniFile->WriteScaledIntGen(L"CmdFileListPrevHeight", PreviewPanel->Height, this);
	IniFile->WriteScaledIntGen(L"CmdFileListReferWidth", ReferPanel->Width, this);
	IniFile->WriteScaledIntGen(L"CmdFileListFilterWidth",FilterEdit->Width, this);

	IniFile->WriteBoolGen(L"CmdFileListMigemo",	MigemoAction);
	IniFile->WriteBoolGen(L"CmdFileListCnfExe",	CnfExeAction);
	IniFile->WriteBoolGen(L"CmdFileListPreview",	PreviewAction);

	ClearFileLists();
	ToSelect  = false;
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::ClearFileLists()
{
	GridItemList->Clear();
	clear_FileList(cmdfile_List.get());
	CmdExeCountList->Clear();
	CmdFileAliasReadList->Clear();
}

//---------------------------------------------------------------------------
//コマンドファイルの説明を必要になった時点で取得
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::LoadCmdFileAlias(file_rec *fp)
{
	if (!fp || CmdFileAliasReadList->IndexOf(fp->f_name)!=-1) return;

	UnicodeString lbuf = Trim(get_top_line(fp->f_name));
	if (remove_top_s(lbuf, L';')) fp->alias = lbuf;
	CmdFileAliasReadList->Add(fp->f_name);
}

//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if (SameText(KeyStr, L"Alt+E"))
		ReqEditAction->Execute();
	else
		SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::CmdFileHeaderResize(TObject *Sender)
{
	set_HeaderFromGrid(CmdFileGrid, CmdFileHeader);
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::CmdFileHeaderSectionResize(THeaderControl *HeaderControl,
	THeaderSection *Section)
{
	set_GridFromHeader(CmdFileHeader, CmdFileGrid);
	GridScrPanel->UpdateKnob();
}

//---------------------------------------------------------------------------
//ヘッダの描画
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::CmdFileHeaderDrawSection(THeaderControl *HeaderControl,
	THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	draw_SortHeader(HeaderControl, Section, Rect);
}
//---------------------------------------------------------------------------
//選択用に表示
//---------------------------------------------------------------------------
int __fastcall TCmdFileListDlg::ShowToSelect(UnicodeString fnam)
{
	ToSelect	= true;
	ToFilter	= false;
	CmdFileName = fnam;
	return ShowModal();
}

//---------------------------------------------------------------------------
//一覧の更新
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::UpdateList()
{
	cursor_HourGlass();
	CursorRestorer cursor_restorer;

	//コマンドファイルの一覧を取得
	ClearFileLists();
	CmdExeCountList->CaseSensitive = CmdFileList->CaseSensitive;
	for (int i=0; i<CmdFileList->Count; i++)
		CmdExeCountList->AddObject(CmdFileList->Strings[i], CmdFileList->Objects[i]);
	auto f_lst = std::make_unique<TStringList>();
	get_files(ExePath, L"*.nbt", f_lst.get(), true);

	for (int i=0; i<f_lst->Count; i++) {
		UnicodeString fnam = f_lst->Strings[i];
		FileRecPtr fp(cre_new_file_rec(fnam));	if (!fp) continue;
		cmdfile_List->AddObject(fnam, reinterpret_cast<TObject *>(fp.get()));
		fp.release();
	}

	NaturalOrder = true;
	DscPathOrder = false;
	cmdfile_List->CustomSort(SortComp_PathName);

	//グリッドの更新
	UpdateGrid();
}
//---------------------------------------------------------------------------
//表示グリッドの更新
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::UpdateGrid()
{
	TStringGrid *gp = CmdFileGrid;

	//フィルタによって抽出
	UnicodeString ptn = usr_Migemo->GetRegExPtn(MigemoAction->Checked, FilterEdit->Text);
	if (!ptn.IsEmpty()) {
		GridItemList->Clear();
		TRegExOptions opt; opt << roIgnoreCase;
		UnicodeString lbuf;
		for (int i=0; i<cmdfile_List->Count; i++) {
			file_rec *fp = (file_rec*)cmdfile_List->Objects[i];
			LoadCmdFileAlias(fp);
			lbuf.sprintf(L"%s %s", fp->n_name.c_str(), fp->alias.c_str());
			if (TRegEx::IsMatch(lbuf, ptn, opt)) GridItemList->AddObject(fp->f_name, (TObject*)fp);
		}
	}
	else {
		GridItemList->Assign(cmdfile_List.get());
	}

	if (GridItemList->Count>0) {
		gp->RowCount = GridItemList->Count;
	}
	else {
		gp->RowCount = 1;
		clear_GridRow(gp, 0);
	}

	CmdFileGridClick(NULL);
	gp->Repaint();
	GridScrPanel->UpdateKnob();
}
//---------------------------------------------------------------------------
int __fastcall TCmdFileListDlg::GetGridIndex()
{
	int idx = CmdFileGrid->Row;
	if (idx<0 || idx>=GridItemList->Count) idx = -1;
	return idx;
}

//---------------------------------------------------------------------------
//一覧の描画
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::CmdFileGridDrawCell(TObject *Sender, System::LongInt ACol, System::LongInt ARow,
	TRect &Rect, TGridDrawState State)
{
	TStringGrid *gp = (TStringGrid*)Sender;
	TCanvas *cv = gp->Canvas;
	cv->Font->Assign(gp->Font);

	UnicodeString cellstr;
	bool row_break = false;

	cv->Brush->Color = get_AltBgCol(ARow);
	cv->FillRect(Rect);

	if (ARow>=0 && ARow<GridItemList->Count) {
		file_rec *fp0 = (ARow>0)? (file_rec*)GridItemList->Objects[ARow - 1] : nullptr;
		file_rec *fp  = (file_rec*)GridItemList->Objects[ARow];
		row_break	  = fp0 && !SameText(fp0->p_name, fp->p_name);

		UnicodeString pnam = fp->p_name;
		TColor col_f = get_ExtColor(L".nbt");

		switch (ACol) {
		case 0:	//ファイル名
			cellstr.sprintf(L"%s%s%s", fp->b_name.c_str(), (NoSpaceFExt? null_TCHAR : L"\t"), fp->f_ext.c_str());
			cv->Font->Color = col_f;
			break;
		case 1:	//説明
			LoadCmdFileAlias(fp);
			cellstr = fp->alias;
			cv->Font->Color = get_ListFgCol();
			break;
		case 2:	//サイズ
			cellstr = Trim(get_size_str_G(fp->f_size, 8, SizeDecDigits));
			cv->Font->Color = get_SizeColor(fp->f_size, col_f);
			break;
		case 3:	//タイムスタンプ
			cellstr = get_TimeStampStr(fp->f_time);
			cv->Font->Color = get_TimeColor(fp->f_time, col_f);
			break;
		case 4:	//ディレクトリ
			if (remove_top_text(pnam, ExePath) && pnam.IsEmpty()) pnam = L".";
			cellstr = get_MiniPathName(pnam, gp->ColWidths[4] - SCALED_THIS(8), cv->Font);
			cv->Font->Color = col_Folder;
			break;
		case 5:	//参照元
			if (fp->l_name.IsEmpty()) {
				fp->l_name = get_ref_CmdFile(fp->f_name);
				if (fp->l_name.IsEmpty()) fp->l_name = L" ";
			}
			cellstr = fp->l_name;
			cv->Font->Color = get_ListFgCol();
			break;
		case 6:	//実行回数
			{
				int idx = CmdExeCountList->IndexOf(fp->f_name);
				if (idx!=-1) {
					cmdf_rec *cp = (cmdf_rec*)CmdExeCountList->Objects[idx];
					cellstr.sprintf(L"%u", cp->exe_count);
					cv->Font->Color = get_ListFgCol();
				}
			}
			break;
		}
	}

	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + get_TopMargin2(cv);
	int r_mgn = get_CharWidth(cv, 1);

	//ファイル名
	if (ACol==0) {
		UnicodeString fnam = split_pre_tab(cellstr);
		cv->TextRect(Rect, xp, yp, fnam);
		//拡張子を分離表示
		if (!cellstr.IsEmpty()) {
			xp += cv->TextWidth(fnam);
			xp = std::max<int>(xp, (Rect.Right - cv->TextWidth(cellstr) - r_mgn));
			cv->TextOut(xp, yp, cellstr);
		}
	}
	//ディレクトリ
	else if (ACol==4) {
		PathNameOut(cellstr, cv, xp, yp);
	}
	//その他
	else {
		if (ACol==2 || ACol==6) xp = Rect.Right - cv->TextWidth(cellstr) - r_mgn;
		cv->TextRect(Rect, xp, yp, cellstr);
	}

	//カーソル
	draw_GridCursor(gp, Rect, ARow, State);

	//別ディレクトリ間のセパレータ
	if (row_break) draw_separateLine(cv, Rect);

	//候補確定
	if (gp->RowCount==1 && ARow==0 && ACol==0 && !cellstr.IsEmpty()) {
		cv->Brush->Color = col_Cursor;
		cv->FrameRect(Rect);
	}
}

//---------------------------------------------------------------------------
//フィルタ
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FilterBtnClick(TObject *Sender)
{
	FilterEdit->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FilterEditEnter(TObject *Sender)
{
	FilterEdit->Color = get_WinColor();
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FilterEditExit(TObject *Sender)
{
	CloseIME(Handle);
	InvColIfEmpty(FilterEdit);
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FilterEditChange(TObject *Sender)
{
	UpdateGrid();

	//確定即実行
	int idx = GetGridIndex();
	if (idx!=-1) {
		TStringGrid *gp = CmdFileGrid;
		if (!ToSelect && CnfExeAction->Checked && FilterEdit->Focused() && !FilterEdit->Text.IsEmpty()
			&& gp->RowCount==1)
		{
			UnicodeString matched_name = ((file_rec*)GridItemList->Objects[idx])->f_name;
			Application->ProcessMessages();  Sleep(500);

			// ProcessMessages() 中に一覧の更新やダイアログの終了が起こり得るため再検証する
			idx = GetGridIndex();
			if (ModalResult==mrNone && idx!=-1 && !ToSelect && CnfExeAction->Checked
				&& FilterEdit->Focused() && !FilterEdit->Text.IsEmpty() && gp->RowCount==1)
			{
				file_rec *fp = (file_rec*)GridItemList->Objects[idx];
				if (SameText(matched_name, fp->f_name)) {
					CmdFileName = fp->f_name;
					CmdRequestList->Add(UnicodeString().sprintf(L"ExeCommands_\"@%s\"", CmdFileName.c_str()));
					ModalResult = mrOk;
				}
			}
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FilterEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);

	if (contained_wd_i(KeysStr_ToList, KeyStr)) {
		CmdFileGrid->SetFocus();
	}
	else if (MovGridFromFilter(CmdFileGrid, KeyStr)) {
		;
	}
	else if (SameText(KeyStr, KeyStr_Migemo)) {
		MigemoAction->Checked = !MigemoAction->Checked;
	}
	else return;

	CmdFileGrid->Invalidate();
	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::FilterEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled) {
		KeyHandled = false;
		Key = 0;
	}
	else if (Key==VK_RETURN && !ToSelect) {
		int idx = GetGridIndex();
		if (idx!=-1) {
			CmdFileName = ((file_rec*)GridItemList->Objects[idx])->f_name;
			CmdRequestList->Add(UnicodeString().sprintf(L"ExeCommands_\"@%s\"", CmdFileName.c_str()));
			ModalResult = mrOk;
		}
		Key = 0;
	}
}

//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::MigemoActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::CnfExeActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;
}

//---------------------------------------------------------------------------
//一覧でのキー操作
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::CmdFileGridKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TStringGrid *gp = (TStringGrid*)Sender;
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString CmdStr = get_CmdStr(Key_to_CmdF(KeyStr));
	int cmd_id = idx_of_word_i(L"ReturnList|IncSearch|RenameDlg|Delete|FileEdit|TextViewer", CmdStr);

	int idx = GetGridIndex();
	file_rec *cfp = (idx!=-1)? (file_rec*)GridItemList->Objects[idx] : nullptr;

	try {
		//閉じる
		if (cmd_id==0) {
			ModalResult = mrCancel;
		}
		//フィルタへ
		else if (cmd_id==1) {
			FilterEdit->SetFocus();
		}
		//カーソル移動
		else if (GridCursorMove(CmdStr, gp)) {
			;
		}
		//頭文字サーチ
		else if (is_IniSeaKey(KeyStr)) {	//KeyStr に正規表現パターンが返る
			TRegExOptions opt; opt << roIgnoreCase;
			int idx0=-1, idx1=-1;
			for (int i=0; i<GridItemList->Count && idx1==-1; i++) {
				if (i<=idx && idx0!=-1) continue;
				file_rec *fp = (file_rec*)GridItemList->Objects[i];
				if (TRegEx::IsMatch(fp->b_name, KeyStr, opt)) ((i<=idx)? idx0 : idx1) = i;
			}
			int rn = (idx1!=-1)? idx1 : idx0;
			if (rn!=-1) gp->Row = rn;
		}
		else {
			if (!cfp) Abort();
			CmdFileName = cfp->f_name;
			UnicodeString tmp;
			//確定
			if (equal_ENTER(KeyStr)) {
				if (!ToSelect) CmdRequestList->Add(tmp.sprintf(L"ExeCommands_\"@%s\"", CmdFileName.c_str()));
				ModalResult = mrOk;
			}
			//改名
			else if (cmd_id==2) {
				UnicodeString org_name = cfp->b_name;
				UnicodeString new_name = inputbox_ex(LoadUsrMsg(USTR_Rename).c_str(), L"ファイル名主部", org_name);
				if (!new_name.IsEmpty() && !SameStr(org_name, new_name)) {
					new_name = cfp->p_name + new_name + cfp->f_ext;
					if (move_FileT(cfp->f_name, new_name)) {
						RenCmdFileList->Add(tmp.sprintf(L"%s\t%s", cfp->f_name.c_str(), new_name.c_str()));
						cfp->f_name = new_name;
						RenameOptCmdFile();
						UpdateList();
					}
					else {
						throw EAbort(tmp.sprintf(L"改名に失敗しました\r\n%s", get_LogErrMsg(EmptyStr, false).c_str()));
					}
				}
			}
			//削除
			else if (cmd_id==3) {
				UnicodeString msg;
				if (msgbox_Sure(LoadUsrMsg(USTR_DeleteQ, cfp->n_name), SureDelete)) {
					StartLog(LoadUsrMsg(USTR_BeginDelete, cfp->p_name));
					msg = make_LogHdr(L"DELETE", cfp);
					UnicodeString del_nam = cfp->f_name;
					try {
						if (ForceDel && !set_FileWritable(del_nam))	Abort();
						if (!delete_File(del_nam, DelUseTrash))		Abort();
						AddLog(msg);
						EndLog(L"削除");
						UpdateList();
					}
					catch (EAbort &e) {
						set_LogErrMsg(msg);
						AddLog(msg);
						UserAbort(USTR_FaildDelete);
					}
				}
			}
			else if (!ToSelect) {
				//編集・閲覧
				if (cmd_id==4 || cmd_id==5) {
					CmdRequestList->Add(tmp.sprintf(L"%s_\"%s\"", CmdStr.c_str(), cfp->f_name.c_str()));
					ModalResult = mrOk;
				}
			}
		}
	}
	catch (EAbort &e) {
		UnicodeString msg = e.Message;
		if (StartsText(L"Abort", msg)) msg = EmptyStr;
		if (!msg.IsEmpty()) msgbox_ERR(msg); else beep_Warn();
	}

	if (!is_DialogKey(Key)) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::CmdFileGridDblClick(TObject *Sender)
{
	perform_Key_RETURN((TControl*)Sender);
}

//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::WaitTimerTimer(TObject *Sender)
{
	WaitTimer->Enabled = false;
	PreviewListBox->Items->Clear();
	ReferListBox->Items->Clear();
	PrevScrPanel->UpdateKnob();
	ReferScrPanel->UpdateKnob();

	int idx = GetGridIndex();
	if (idx!=-1) {
		file_rec *fp = (file_rec*)GridItemList->Objects[idx];
		//プレビュー
		try {
			if (fp->prv_text.IsEmpty()) {
				auto fbuf = std::make_unique<TStringList>();
				load_text_ex(fp->f_name, fbuf.get());
				fp->prv_text = fbuf->Text;
			}
			PreviewListBox->Items->Text = fp->prv_text;
			PrevScrPanel->UpdateKnob();
		}
		catch (...) {
			;
		}
		//ファイル情報
		auto inf_lst = std::make_unique<TStringList>();
		get_FileInfList(fp, inf_lst.get());
		assign_InfListBox(ReferListBox, inf_lst.get(), ReferScrPanel.get());
	}
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::CmdFileGridClick(TObject *Sender)
{
	if (!PreviewPanel->Visible) return;

	WaitTimer->Enabled  = false;
	WaitTimer->Interval = REPEAT_WAIT;
	WaitTimer->Enabled  = true;
}

//---------------------------------------------------------------------------
//プレビューの描画
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::PreviewListBoxDrawItem(TWinControl *Control, int Index,
		TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	TCanvas  *cv = lp->Canvas;
	cv->Brush->Color = State.Contains(odSelected)? col_selItem : get_ViewBgCol();
	cv->FillRect(Rect);

	PrvTextOut(lp, Index, cv, Rect,
		is_SelFgCol(State)? col_fgSelItem : get_ViewFgCol(),
		4, NULL, false, L"*.nbt");
}
//---------------------------------------------------------------------------
//プレビュー/参照情報でのキー操作
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::PreviewListBoxKeyDown(TObject *Sender, WORD &Key,
	TShiftState Shift)
{
	TListBox *lp = (TListBox*)Sender;
	UnicodeString KeyStr = get_KeyStr(Key, Shift);

	if (ExeCmdListBox(lp, Key_to_CmdF(KeyStr))) {
		;
	}
	else if (SameText(KeyStr, KeyStr_Copy)) {
		EditCopyAction->Execute();
	}
	else if (contained_wd_i(KeysStr_ToList, KeyStr)) {
		CmdFileGrid->SetFocus();
	}
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::PreviewActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;
	if (ap->Checked) {
		PreviewSplitter->Align = alTop;
		PreviewPanel->Align    = alBottom;
		PreviewSplitter->Align = alBottom;
	}
	PreviewPanel->Visible	 = ap->Checked;
	PreviewSplitter->Visible = ap->Checked;
}

//---------------------------------------------------------------------------
//参照情報の描画
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::ReferListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	draw_InfListBox((TListBox*)Control, Rect, Index, State);
}

//---------------------------------------------------------------------------
//選択の確定
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::OkBtnClick(TObject *Sender)
{
	int idx = GetGridIndex();
	if (idx!=-1) {
		CmdFileName = ((file_rec*)GridItemList->Objects[idx])->f_name;
		ModalResult = mrOk;
	}
}

//---------------------------------------------------------------------------
//コピー
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::EditCopyActionExecute(TObject *Sender)
{
	TListBox *lp = PreviewListBox->Focused() ? PreviewListBox :
					 ReferListBox->Focused() ? ReferListBox : nullptr;
	ExeCmdListBox(lp, L"ClipCopy");
}
//---------------------------------------------------------------------------
//すべて選択
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::EditSelectAllActionExecute(TObject *Sender)
{
	ListBoxSelectAll(PreviewListBox->Focused() ? PreviewListBox :
					   ReferListBox->Focused() ? ReferListBox : nullptr);
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::EditCopyActionUpdate(TObject *Sender)
{
	TListBox *lp = PreviewListBox->Focused() ? PreviewListBox :
					 ReferListBox->Focused() ? ReferListBox : nullptr;
	((TAction*)Sender)->Enabled = lp && lp->SelCount>0;
}

//---------------------------------------------------------------------------
//編集
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::ReqEditActionExecute(TObject *Sender)
{
	int idx = GetGridIndex();
	if (idx!=-1) {
		file_rec *cfp = (file_rec*)GridItemList->Objects[idx];
		if (cfp) {
			CmdRequestList->Add(UnicodeString().sprintf(L"FileEdit_\"%s\"", cfp->f_name.c_str()));
			ModalResult = mrOk;
		}
	}
	if (ModalResult!=mrOk) beep_Warn();
}
//---------------------------------------------------------------------------
void __fastcall TCmdFileListDlg::ReqEditActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !ToSelect;
}
//---------------------------------------------------------------------------
