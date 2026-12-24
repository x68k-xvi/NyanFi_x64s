//----------------------------------------------------------------------//
// NyanFi																//
//  汎用一覧ダイアログ													//
//----------------------------------------------------------------------//
#include "usr_id3.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "FindTxtDlg.h"
#include "FileInfDlg.h"
#include "GenInfDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TGeneralInfoDlg *GeneralInfoDlg = nullptr;

namespace {
class HourGlassCursor
{
public:
	HourGlassCursor()
	{
		cursor_HourGlass();
	}

	~HourGlassCursor()
	{
		cursor_Default();
	}
};
}

//---------------------------------------------------------------------------
__fastcall TGeneralInfoDlg::TGeneralInfoDlg(TComponent* Owner)
	: TForm(Owner),
	  MaxNameWidth(0),
	  TabWidth(0),
	  isFiltered(false),
	  LastIndex(0),
	  LastTopIndex(0),
	  ListWidth(0),
	  Wait2ndKey(false),
	  KeyHandled(false),
	  FileSize(-1),
	  FileTime(0),
	  SortMode(0),
	  Found(false),
	ListScrPanel(nullptr),
	  isVarList(false),
	  isLog(false),
	  isGit(false),
	  isFileList(false),
	  isPlayList(false),
	  isDirs(false),
	  isTree(false),
	  isCmdHistory(false),
	  isFTP(false),
	  isTail(false),
	  isReverse(false),
	  fromGitView(false),
	  isNonFile(false),
	  fromPopWnd(false),
	  ErrOnly(false),
	  ToEnd(false),
	  ToFilter(false),
	  LineIndex(-1),
	  TailLine(100),
	  CodePage(0),
	  HasBOM(false),
	GenInfoList(nullptr),
	GenInfoBuff(nullptr),
	GenSelList(nullptr)
{
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FormCreate(TObject *Sender)
{
	ListScrPanelOwner = std::make_unique<UsrScrollPanel>(ListPanel, GenListBox,
		USCRPNL_FLAG_GL|USCRPNL_FLAG_P_WP|USCRPNL_FLAG_L_WP|USCRPNL_FLAG_HS);
	ListScrPanel = ListScrPanelOwner.get();

	org_GenListWndProc	   = GenListBox->WindowProc;
	GenListBox->WindowProc = GenListWndProc;

	GenInfoListOwner = std::make_unique<TStringList>();
	GenInfoBuffOwner = std::make_unique<TStringList>();
	GenSelListOwner  = std::make_unique<TStringList>();
	GenInfoList = GenInfoListOwner.get();
	GenInfoBuff = GenInfoBuffOwner.get();
	GenSelList  = GenSelListOwner.get();

	isVarList	 = isLog = isGit = isDirs = isTree = isCmdHistory = isFileList = isPlayList = false;
	isTail		 = isReverse = isFTP = false;
	fromGitView	 = false;
	isNonFile	 = false;
	fromPopWnd	 = false;
	ToFilter	 = ToEnd = false;
	ErrOnly 	 = false;
	isFiltered	 = false;
	KeyHandled	 = false;

	CodePage     = 0;
	HasBOM       = false;
	MaxNameWidth = 0;
	LastIndex    = 0;
	LastTopIndex = 0;
	TailLine     = 100;
	LineIndex    = -1;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	setup_ToolBar(OpeToolBar, true);

	FilterEdit->Width = IniFile->ReadScaledIntGen(L"GenInfoFilterWidth", 200, this);

	RetStr = EmptyStr;
	GenSelList->Clear();

	CancelKeySeq();

	FindWord  = RegExPtn = EmptyStr;
	Found	  = false;
	SortMode  = 0;
	ListWidth = 0;

	//見出しパターンの設定
	if (UserHighlight->Recycle()) AddErr_Highlight();
	if (HdrLnStr.IsEmpty()) {
		HdrLnStr = UserHighlight->GetHeadlinePtn(FileName, HeadlineList);
		if (!HdrLnStr.IsEmpty()) HdrLnStr = L"/" + HdrLnStr + L"/";
	}

	if (isCmdHistory)
		GenInfoList->Assign(CommandHistory);
	else if (isPlayList)
		GenInfoList->Assign(PlayList);

	if (Caption.IsEmpty()) {
		UnicodeString cap_str = def_if_empty(yen_to_delimiter(FileName), LoadUsrMsg(USTR_List));
		if (isTail) {
			cap_str.cat_sprintf(L" (末尾 %u行", GenInfoList->Count);
			if (isReverse) cap_str += L":逆順";
			cap_str += L")";
		}
		else if (isTree) {
			cap_str += L" (ツリー表示)";
		}
		Caption = cap_str;
	}

	isDirs = SameText(Caption, L"ディレクトリ名一覧");

	IniFile->LoadPosInfo(this, DialogCenter);

	ShowLineNoAction->Checked  = IniFile->ReadBoolGen(L"GenInfoShowLnNo");
	KeepIndexAction->Checked   = IniFile->ReadBoolGen(L"GenInfoKeepIndex");
	FileName1stAction->Checked = IniFile->ReadBoolGen(L"GenInfoFileName1st");
	OmitComPathAction->Checked = IniFile->ReadBoolGen(L"GenInfoOmitComPath");

	set_MigemoAction(MigemoAction, L"GenInfoMigemo");

	AndOrAction->Checked     = IniFile->ReadBoolGen(L"GenInfoFltAndOr");
	HighlightAction->Checked = IniFile->ReadBoolGen(L"GenInfoHighlight");

	if (isTail) {
		WatchAction->Checked  = IniFile->ReadBoolGen(L"GenInfoTailWatch",	false);
		NotifyAction->Checked = IniFile->ReadBoolGen(L"GenInfoTailNotify",	false);
	}

	//ログファイルか?
	if (!FileName.IsEmpty()) isLog = str_match(ExePath + L"tasklog*.txt", cv_VirToOrgName(FileName));

	//Git?
	isGit = (GenInfoList->Count>0 && StartsStr(L"$ git ", GenInfoList->Strings[0]));

	//「名前=値」形式か?
	if (!isVarList && !isLog) {
		bool all_n_v = (GenInfoList->Count>0);
		for (int i=0; i<GenInfoList->Count && all_n_v; i++) {
			if (i==0 && isGit) continue;
			if (!GenInfoList->Strings[i].IsEmpty()) {
				UnicodeString nbuf = GenInfoList->Names[i];
				all_n_v = !nbuf.IsEmpty() && !ContainsStr(nbuf, L" ") && !ContainsStr(nbuf, L"\t");
			}
		}
		isVarList = all_n_v;
	}

	//リストボックスの初期化(仮想)
	TListBox *lp = GenListBox;
	lp->Tag = LBTAG_GEN_LIST | LBTAG_OPT_ZOOM
				| (ShowLineNoAction->Checked? LBTAG_OPT_LNNO : 0)
				| ((isFileList || isTree)? LBTAG_TAB_FNAM : 0)	//タブ以降に実ファイル名がある
				| (isVarList? LBTAG_VAR_LIST : 0)
				| (isTree? LBTAG_OPT_TREE : 0);

	set_ListBoxItemHi(lp, GenListFont);
	lp->Color = isLog? get_LogBgCol() : get_ListBgCol();
	ListPanel->Color = lp->Color;
	lp->TabWidth = get_ViewTabWidth(get_extension(FileName));	//タブ幅(描画のために流用)
	set_UsrScrPanel(ListScrPanel);

	//ファイル名/変数名の最大幅を取得
	MaxNameWidth = 0;
	TCanvas *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);

	if (isPlayList && FileName1stAction->Checked) {
		for (int i=0; i<GenInfoList->Count; i++) {
			MaxNameWidth = std::max(cv->TextWidth(ExtractFileName(GenInfoList->Strings[i])), MaxNameWidth);
		}
		MaxNameWidth += cv->TextWidth(L" ");
	}
	else if (isVarList) {
		for (int i=0; i<GenInfoList->Count; i++) {
			MaxNameWidth = std::max(cv->TextWidth(GenInfoList->Names[i]), MaxNameWidth);
		}
		MaxNameWidth += cv->TextWidth(L" = ");
	}

	//パスの共通部分を取得
	ComPathName = EmptyStr;
	if (isPlayList && GenInfoList->Count>1) {
		ComPathName = ExtractFilePath(GenInfoList->Strings[0]);
		for (int i=1; i<GenInfoList->Count && !ComPathName.IsEmpty(); i++) {
			UnicodeString pnam = ExtractFilePath(GenInfoList->Strings[i]);
			if (!SameText(pnam, ComPathName)) {
				TStringDynArray plst0 = split_path(ComPathName);
				TStringDynArray plst1 = split_path(pnam);
				ComPathName = EmptyStr;
				for (int j=0; (j<plst0.Length && j<plst1.Length); j++) {
					if (!SameText(plst0[j], plst1[j])) break;
					ComPathName.cat_sprintf(L"%s\\", plst0[j].c_str());
				}
			}
		}
	}

	FileSize = -1;
	UpdateList();

	//カーソル位置を設定
	int idx = -1;
	int top = -1;
	if (lp->Count>0) {
		if (LineIndex!=-1) {
			idx = LineIndex;
			top = std::max(idx - 3, 0);
		}
		else if (isLog || isCmdHistory || ToEnd) {
			idx = lp->Count - 1;
		}
		else if (isPlayList) {
			idx = GenInfoBuff->IndexOf(PlayFile);
		}
		else if (KeepIndexAction->Checked) {
			idx = LastIndex;
			top = LastTopIndex;
		}

		if		(idx==-1)		 idx = 0;
		else if (idx>=lp->Count) idx = lp->Count - 1;
	}

	if (top!=-1) lp->TopIndex = top;
	lp->ItemIndex = idx;
	ListScrPanel->UpdateKnob();

	(ToFilter? (TWinControl*)FilterEdit : (TWinControl*)lp)->SetFocus();

	//ステータスバー
	AssignScaledFont(StatusBar1, SttBarFont);
	set_SttBarPanelWidth(StatusBar1, 0, 21 + IntToStr(GenInfoList->Count).Length() * 3);
												//"項目: nnn  -  nnn    選択: nnn"
	set_SttBarPanelWidth(StatusBar1, 1, "UTF-16(BE) BOM付");
	set_SttBarPanelWidth(StatusBar1, 2, "CR/LF");
	SetStatusBar();

	set_EditColor(FilterEdit, !ToFilter);

	if (!ErrMsg.IsEmpty()) {
		msgbox_ERR(ErrMsg);
	}
	else {
		Timer1->Interval = 1000;	//***
		Timer1->Enabled  = isTail && WatchAction->Checked;
	}

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}

//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	Timer1->Enabled = false;

	IniFile->SavePosInfo(this);
	IniFile->WriteScaledIntGen(L"GenInfoFilterWidth", FilterEdit->Width, this);
	IniFile->WriteBoolGen(L"GenInfoShowLnNo",		ShowLineNoAction);
	IniFile->WriteBoolGen(L"GenInfoKeepIndex",		KeepIndexAction);
	IniFile->WriteBoolGen(L"GenInfoFileName1st",	FileName1stAction);
	IniFile->WriteBoolGen(L"GenInfoOmitComPath",	OmitComPathAction);
	IniFile->WriteBoolGen(L"GenInfoMigemo",			MigemoAction);
	IniFile->WriteBoolGen(L"GenInfoFltAndOr",		AndOrAction);
	IniFile->WriteBoolGen(L"GenInfoHighlight",		HighlightAction);
	if (isTail) {
		IniFile->WriteBoolGen(L"GenInfoTailWatch",	WatchAction);
		IniFile->WriteBoolGen(L"GenInfoTailNotify",	NotifyAction);
	}

	LastIndex	 = (ModalResult==mrRetry)? GenListBox->ItemIndex : 0;
	LastTopIndex = (ModalResult==mrRetry)? GenListBox->TopIndex : 0;

	GenInfoList->Clear();
	GenInfoBuff->Clear();

	isVarList	 = isLog = isGit = isDirs = isTree = isCmdHistory = isFileList = isPlayList = false;
	isTail		 = isReverse = isFTP = false;
	fromGitView	 = false;
	isNonFile	 = false;
	fromPopWnd	 = false;
	ToFilter	 = ToEnd = false;
	ErrOnly 	 = false;
	isFiltered	 = false;

	FileName	 = EmptyStr;
	Caption 	 = EmptyStr;
	ErrMsg		 = EmptyStr;

	CodePage     = 0;
	HasBOM       = false;
	LineBreakStr = EmptyStr;
	HdrLnStr     = EmptyStr;
	LineIndex    = -1;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, HelpContext);
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::GenListWndProc(TMessage &msg)
{
	if (msg.Msg==WM_VSCROLL || msg.Msg==WM_NYANFI_USCROLL) {
		if (TvCursorVisible && ListBoxCsrToVisible(GenListBox)) {
			GenListBox->Invalidate();
			SetStatusBar();
		}
	}

	org_GenListWndProc(msg);
}

//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::WmFormShowed(TMessage &msg)
{
	GenListBox->Repaint();
}

//---------------------------------------------------------------------------
//プレイリストの更新
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::WmNyanFiPlayList(TMessage &msg)
{
	if (isPlayList) {
		if (msg.WParam==1) {
			GenInfoList->Assign(PlayList);
			UpdateList();
		}
		else {
			GenListBox->Repaint();
		}
	}
}

//---------------------------------------------------------------------------
//ListTail の監視処理
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::Timer1Timer(TObject *Sender)
{
	if (!FileName.IsEmpty()) {
		__int64   fsz = get_file_size(FileName);
		TDateTime fdt = get_file_age(FileName);
		if (FileSize!=fsz || FileTime!=fdt) {
			if (FileSize>=0) {
				if (UpdateList(true) && NotifyAction->Checked) {
					play_sound(SoundWatch);
					NotifyPrimNyan(L"監視中のファイルが変化しました");
				}
			}
			FileSize = fsz;
			FileTime = fdt;
		}
	}
}
//---------------------------------------------------------------------------
//一覧の更新
// GenInfoBuff->Objects を行インデックス付けに利用
//---------------------------------------------------------------------------
bool __fastcall TGeneralInfoDlg::UpdateList(bool reload)
{
	UnicodeString last_text;
	if (reload) last_text = GenInfoBuff->Text;
	Found	  = false;
	SortMode  = 0;
	ListWidth = 0;

	ListScrPanel->ClearHitLine();

	TListBox *lp = GenListBox;
	int idx = lp->ItemIndex;
	if (idx>=0 && idx<GenInfoBuff->Count && isFiltered) idx = (int)(NativeInt)GenInfoBuff->Objects[idx];

	if (reload) {
		auto f_buf = std::make_unique<TStringList>();
		if (load_text_tail(FileName, f_buf.get(), CodePage, TailLine, isReverse)!=0) {
			GenInfoList->Assign(f_buf.get());
		}
		else msgbox_ERR(USTR_FileNotOpen);
	}

	HourGlassCursor hourglass;
	GenInfoBuff->Clear();
	//ログのエラー箇所のみ絞り込み
	if (isLog && ErrOnly) {
		bool er_flag = false;
		for (int i=0; i<GenInfoList->Count; i++) {
			UnicodeString lbuf = GenInfoList->Strings[i];
			if (lbuf.Length()<4) continue;
			if (lbuf[2]==L'>' && lbuf[3]==L'E' && lbuf[4]==L' ') {
				er_flag = true;
				GenInfoBuff->AddObject(lbuf, (TObject*)(NativeInt)i);
			}
			else if (er_flag) {
				if (StartsStr(L"    ", lbuf)) {
					GenInfoBuff->AddObject(lbuf, (TObject*)(NativeInt)i);
				}
				er_flag = false;
			}
		}
		idx = 0;
		isFiltered = true;
	}
	//フィルタ
	else if (!FilterEdit->Text.IsEmpty()
		&& (!MigemoAction->Checked || (MigemoAction->Checked && FilterEdit->Text.Length()>=IncSeaMigemoMin)))
	{
		UnicodeString pnam = (isTree && GenInfoList->Count>0)? get_post_tab(GenInfoList->Strings[0]) : EmptyStr;

		SearchOption opt;
		if (MigemoAction->Checked) opt << soMigemo;
		if (AndOrAction->Checked)  opt << soAndOr;
		if (isFileList)			   opt << soTSV;
		if (isTree)				   opt << soTree;
		if (contains_upper(FilterEdit->Text)) opt << soCaseSens;
		filter_List(GenInfoList, GenInfoBuff, FilterEdit->Text, opt);

		if (isTree) {
			MakeTreeList(GenInfoBuff, pnam, true);
			idx = -1;
		}

		if (idx!=-1) idx = GenInfoBuff->IndexOfObject((TObject*)(NativeInt)idx);
		isFiltered = true;
	}
	//Git(ファイル差分)
	else if (isGit && (!FileName.IsEmpty() || fromGitView)) {
		int lno = 0;
		for (int i=0; i<GenInfoList->Count; i++) {
			UnicodeString lbuf = GenInfoList->Strings[i];
			if (StartsStr(L"@@ ", lbuf)) {
				UnicodeString s = get_tkn(get_tkn_r(lbuf, L"@@ "), L" @@ ");
				s = get_tkn(get_tkn_r(s, L' '), L',');
				s.Delete(1, 1);
				lno = s.ToIntDef(1);
			}
			GenInfoBuff->AddObject(lbuf, (TObject*)(NativeInt)lno);
		}
		isFiltered = false;
	}
	//通常表示
	else {
		for (int i=0; i<GenInfoList->Count; i++) GenInfoBuff->AddObject(GenInfoList->Strings[i], (TObject*)(NativeInt)i);
		isFiltered = false;
	}
	//リストボックスに割り当て(仮想)
	assign_FileListBox(lp, GenInfoBuff, 0);
	if (lp->Count>0)
		lp->ItemIndex = std::min(std::max(idx, 0), lp->Count - 1);
	else
		lp->ItemIndex = -1;
	ListScrPanel->UpdateKnob();

	SetStatusBar();

	return (reload && !SameStr(last_text, GenInfoBuff->Text));
}

//---------------------------------------------------------------------------
UnicodeString __fastcall TGeneralInfoDlg::GetBuffText()
{
	if (isTree || isFileList) {
		auto fbuf = std::make_unique<TStringList>();
		fbuf->Assign(GenInfoBuff);
		for (int i=0; i<fbuf->Count; i++) fbuf->Strings[i] = get_pre_tab(fbuf->Strings[i]);
		return fbuf->Text;
	}
	else {
		return GenInfoBuff->Text;
	}
}

//---------------------------------------------------------------------------
//文字列検索
//---------------------------------------------------------------------------
bool __fastcall TGeneralInfoDlg::FindText(
	bool down)		//true = 下方向/ false = 上方向
{
	if (FindWord.IsEmpty() && RegExPtn.IsEmpty()) {
		ListScrPanel->ClearHitLine();
		return false;
	}

	HourGlassCursor hourglass;

	TListBox *lp = GenListBox;
	int idx0 = lp->ItemIndex;
	int start_idx = (idx0>=0)? idx0 + (down? 1 : -1) : (down? 0 : lp->Count - 1);
	int idx1 = -1;
	bool case_sw = FindTextDlg->CaseCheckBox->Checked;
	bool word_sw = FindTextDlg->WordCheckBox->Checked;

	//正規表現
	if ((FindTextDlg->MigemoCheckBox->Enabled && FindTextDlg->MigemoCheckBox->Checked)
		|| FindTextDlg->RegExCheckBox->Checked)
	{
		if (chk_RegExPtn(RegExPtn)) {
			TRegExOptions opt;
			if (!case_sw) opt << roIgnoreCase;
			for (int i=start_idx; i>=0 && i<lp->Count; i += (down? 1 : -1)) {
				UnicodeString lbuf = lp->Items->Strings[i];
				TMatch mt = TRegEx::Match(lbuf, RegExPtn, opt);
				if (mt.Success) {
					if (word_sw && !is_word(lbuf, mt.Index, mt.Length)) continue;
					idx1 = i;
					break;
				}
			}

			if (ListScrPanel->KeyWordChanged(RegExPtn, lp->Count, case_sw, word_sw)) {
				for (int i=0; i<lp->Count; i++) {
					UnicodeString lbuf = lp->Items->Strings[i];
					TMatch mt = TRegEx::Match(lbuf, RegExPtn, opt);
					if (mt.Success && (!word_sw || is_word(lbuf, mt.Index, mt.Length))) ListScrPanel->AddHitLine(i);
				}
				ListScrPanel->Repaint();
			}
		}
		else {
			ListScrPanel->KeyWordChanged(EmptyStr, 0);
		}
	}
	//通常
	else if (!FindWord.IsEmpty()) {
		for (int i=start_idx; i>=0 && i<lp->Count; i += (down? 1 : -1)) {
			UnicodeString lbuf = lp->Items->Strings[i];
			int p = case_sw? lbuf.Pos(FindWord) : pos_i(FindWord, lbuf);
			if (p>0 && (!word_sw || is_word(lbuf, p, FindWord.Length()))) {
				 idx1 = i; break;
			}
		}

		if (ListScrPanel->KeyWordChanged(FindWord, lp->Count, case_sw, word_sw)) {
			for (int i=0; i<lp->Count; i++) {
				UnicodeString lbuf = lp->Items->Strings[i];
				int p = case_sw? lbuf.Pos(FindWord) : pos_i(FindWord, lbuf);
				if (p>0 && (!word_sw || is_word(lbuf, p, FindWord.Length()))) ListScrPanel->AddHitLine(i);
			}
			ListScrPanel->Repaint();
		}
	}
	else {
		ListScrPanel->KeyWordChanged(EmptyStr, 0);
	}

	Found = (idx1!=-1);

	//結果表示
	UnicodeString msg; msg.sprintf(L"[%s] ", FindWord.c_str());
	if (Found) {
		lp->ItemIndex = idx1;
		lp->Repaint();
		msg += L"発見";
	}
	else {
		beep_Warn();
		msg += L"見つかりません";
	}
	SetStatusBar(msg);
	return (Found);
}

//---------------------------------------------------------------------------
//ステータスバーの設定
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::SetStatusBar(UnicodeString msg)
{
	UnicodeString stt_str;
	TListBox *lp = GenListBox;
	stt_str.sprintf(L"%s: %u", (ErrOnly? L"ERR" : L"項目"), lp->Count);

	if (isFiltered) 		stt_str.cat_sprintf(L"/%u",	GenInfoList->Count);
	if (lp->ItemIndex!=-1)	stt_str.cat_sprintf(L"  -  %u",	lp->ItemIndex + 1);
	if (lp->SelCount>0)		stt_str.cat_sprintf(L"    選択: %u", lp->SelCount);
	StatusBar1->Panels->Items[0]->Text = stt_str;

	if (isPlayList) {
		stt_str.sprintf(L"%s - %s",
			(PlayRepeat? L"RPT" : L"___"), (PlayShuffle? L"SHF" : L"___"));
	}
	else {
		stt_str = get_NameOfCodePage(CodePage, false, HasBOM);
	}
	StatusBar1->Panels->Items[1]->Text = stt_str;

	StatusBar1->Panels->Items[2]->Text = LineBreakStr;

	UnicodeString lbuf = ListBoxGetStr(lp);
	UnicodeString fnam = (isTree || isFileList)? get_post_tab(lbuf) : EmptyStr;

	UnicodeString id3_str;
	if (isPlayList && test_Mp3Ext(get_extension(lbuf))) {
		auto lst = std::make_unique<TStringList>();
		if (ID3_GetInf(lbuf, lst.get(), true)) {
			id3_str.cat_sprintf(L"%s - %s / %s",
				lst->Values[L"TP1"].c_str(), lst->Values[L"TT2"].c_str(), lst->Values[L"TAL"].c_str());
		}
	}

	int w3 = StatusBar1->ClientWidth - 16;
	for (int i=0; i<(StatusBar1->Panels->Count - 1); i++) w3 -= StatusBar1->Panels->Items[i]->Width;

	StatusBar1->Panels->Items[3]->Text =
			 !msg.IsEmpty()? msg :
		!FirstKey.IsEmpty()? L"2ストロークキー: " + FirstKey :
			!fnam.IsEmpty()? get_MiniPathName(fnam, w3, StatusBar1->Font) :
		 !id3_str.IsEmpty()? id3_str :
		!FileName.IsEmpty()? get_FileInfStr(FileName, false) : EmptyStr;

	StatusBar1->Repaint();
}
//---------------------------------------------------------------------------
//ステータスバーの描画
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::StatusBar1DrawPanel(TStatusBar *StatusBar, TStatusPanel *Panel,
	const TRect &Rect)
{
	TCanvas *cv = StatusBar->Canvas;
	cv->Font->Assign(StatusBar->Font);
	cv->Brush->Color = TStyleManager::ActiveStyle->GetSystemColor(clBtnFace);
	cv->FillRect(Rect);

	UnicodeString lbuf = Panel->Text;
	int yp = Rect.Top + (Rect.Height() - abs(cv->Font->Height)) / 2;
	cv->Font->Color = TStyleManager::ActiveStyle->GetSystemColor(clBtnText);
	cv->TextOut(Rect.Left + SCALED_THIS(2), yp, split_pre_tab(lbuf));
	if (!lbuf.IsEmpty()) cv->TextOut(Rect.Right - cv->TextWidth(lbuf) - SCALED_THIS(4), yp, lbuf);
}

//---------------------------------------------------------------------------
//フィルタ
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FilterEditChange(TObject *Sender)
{
	UpdateList();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FilterEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);	if (KeyStr.IsEmpty()) return;
	TListBox *lp = GenListBox;

	if		(contained_wd_i(KeysStr_ToList, KeyStr) || equal_ENTER(KeyStr)) lp->SetFocus();
	else if (MovListBoxFromFilter(lp, KeyStr));
	else if (SameText(KeyStr, KeyStr_Migemo))	MigemoAction->Checked = !MigemoAction->Checked;
	else if	(equal_ESC(KeyStr))					ModalResult = mrCancel;
	else return;

	lp->Invalidate();
	SetStatusBar();
	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FilterEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled || Key==VK_RETURN || Key==VK_ESCAPE) {
		KeyHandled = false;
		Key = 0;
	}
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FilterEditEnter(TObject *Sender)
{
	FilterEdit->Color = get_WinColor();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FilterEditExit(TObject *Sender)
{
	CloseIME(Handle);
	InvColIfEmpty(FilterEdit);
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FilterBtnClick(TObject *Sender)
{
	FilterEdit->SetFocus();
}

//---------------------------------------------------------------------------
//一覧の描画 (仮想)
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::GenListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;

	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);

	TRect rc = Rect;
	int yp = rc.Top + SCALED_THIS(1);
	int tw = FileName.IsEmpty()? 4 : lp->TabWidth;
	int lw = 0;
	UnicodeString lbuf = lp->Items->Strings[Index];

	//文字数制限
	if (lbuf.Length()>1024) lbuf = lbuf.SubString(1, 1024) + L"…";	//***

	//マッチ語
	SearchOption opt;
	std::unique_ptr<TStringList> wlist;
	if (HighlightAction->Checked) {
		//文字列検索
		if (Found && Index==lp->ItemIndex) {
			opt << soRegEx;
			if (FindTextDlg->CaseCheckBox->Checked) opt << soCaseSens;
			wlist = std::make_unique<TStringList>();
			get_MatchWordList(lbuf, RegExPtn, opt, wlist.get());
		}
		//フィルタ
		else if (!FilterEdit->Text.IsEmpty()) {
			if (MigemoAction->Checked) opt << soMigemo;
			if (AndOrAction->Checked)  opt << soAndOr;
			if (contains_upper(FilterEdit->Text)) opt << soCaseSens;
			wlist = std::make_unique<TStringList>();
			get_MatchWordList(lbuf, FilterEdit->Text, opt, wlist.get());
		}
	}

	//行番号
	if (ShowLineNoAction->Checked) {
		if (isGit) {
			int n  = (int)(NativeInt)lp->Items->Objects[Index];
			int n1 = (Index>0)? (int)(NativeInt)lp->Items->Objects[Index - 1] : 0;
			LineNoOut(cv, rc, (n!=n1)? n : 0);
		}
		else {
			LineNoOut(cv, rc, (int)(NativeInt)lp->Items->Objects[Index] + 1);
		}
	}

	//背景色
	cv->Brush->Color = State.Contains(odSelected)? (lp->Focused()? col_selItem : col_oppItem) :
											isLog? get_LogBgCol() :
									   isPlayList? get_AltBgCol(Index) : get_ListBgCol();

	cv->FillRect(rc);

	rc.Left += SCALED_THIS(4);
	int xp = rc.Left;
	int w0 = rc.Left;

	bool use_fgsel = is_SelFgCol(State);
	bool case_sns  = opt.Contains(soCaseSens);

	//ログ
	if (isLog) {
		RuledLnTextOut(yen_to_delimiter(lbuf), cv, rc,
			(use_fgsel? col_fgSelItem : get_LogColor(lbuf)), tw, wlist.get(), case_sns);
	}
	//変数一覧
	else if (isVarList) {
		if (lbuf.Pos(L'=')) {
			UnicodeString namstr = split_tkn(lbuf, L'=') + L" = ";
			rc.Left = xp + MaxNameWidth - cv->TextWidth(namstr);
			RuledLnTextOut(namstr, cv, rc, use_fgsel? col_fgSelItem : col_fgInfNam, tw, wlist.get(), case_sns);
			rc.Left = xp + MaxNameWidth;
			lw = MaxNameWidth + get_TabTextWidth(lbuf, cv, tw);
			RuledLnTextOut(lbuf, cv, rc, use_fgsel? col_fgSelItem : get_ListFgCol(), tw, wlist.get(), case_sns);
		}
		else {
			RuledLnTextOut(lbuf, cv, rc, use_fgsel? col_fgSelItem : col_Headline, tw, wlist.get(), case_sns);
		}
	}
	//コマンド履歴
	else if (isCmdHistory) {
		UnicodeString cmd_inf = split_pre_tab(lbuf);
		int x0  = rc.Left;
		int mgn = cv->TextWidth(L"W");
		//Time
		UnicodeString s = split_tkn(cmd_inf, L' ');
		bool is_brk = false;
		if (Index>0) {
			TDateTime idx_t, lst_t;
			if (ToDateTime(get_tkn(s, L'.'), &idx_t)
				&& ToDateTime(get_tkn(lp->Items->Strings[Index - 1], L'.'), &lst_t))
			{
				is_brk = (MilliSecondsBetween(idx_t, lst_t) > (30*1000));
			}
		}
		TColor fg = use_fgsel? col_fgSelItem : AdjustColor(get_ListFgCol(), ADJCOL_FGLIST);
		out_TextEx(cv, xp, yp, s, fg, col_None, mgn);
		//ID
		UnicodeString id = split_tkn(cmd_inf, L' ');
		fg = use_fgsel? col_fgSelItem : get_ListFgCol();
		out_TextEx(cv, xp, yp, ReplaceStr(id, L"-", L" "), fg, col_None, mgn);
		//L/R
		s = split_tkn(cmd_inf, L' ');
		for (int i=1; i<=s.Length(); i++) {
			fg = use_fgsel? col_fgSelItem : (s[i]==L'_')? AdjustColor(get_ListFgCol(), ADJCOL_FGLIST) : get_ListFgCol();
			out_TextEx(cv, xp, yp, s[i], fg, col_None, 0);
		}
		xp += (mgn * 2);
		//ScrMode 変更
		if ((id==L'-')) {
			fg = use_fgsel? col_fgSelItem : col_Comment;
			out_TextEx(cv, xp, yp, cmd_inf, fg, col_None, mgn);
			rc.Left = xp;
			draw_Separator(cv, rc);
		}
		//コマンド
		else {
			//command
			UnicodeString cmd = get_CmdStr(cmd_inf);
			rc.Left = xp;
			RuledLnTextOut(cmd, cv, rc, use_fgsel? col_fgSelItem : col_Headline, tw, wlist.get(), case_sns);
			xp = rc.Left;
			//param
			UnicodeString prm = get_PrmStr(cmd_inf);
			if (!prm.IsEmpty()) {
				fg = use_fgsel? col_fgSelItem : col_Symbol;
				out_TextEx(cv, xp, yp, "_", fg, col_None, 0);
				rc.Left = xp;
				RuledLnTextOut(prm, cv, rc, use_fgsel? col_fgSelItem : get_ListFgCol(), tw, wlist.get(), case_sns);
				xp = rc.Left + mgn * 2;
			}
			//カレントパス/ファイル名
			if (!lbuf.IsEmpty()) {
				int cmd_w = x0 + get_CharWidth(cv, 40);
				int tab_w = get_CharWidth(cv, 8);
				if (xp<cmd_w) xp = cmd_w; else xp += (tab_w - xp%tab_w);
				if (StartsStr(L'<', lbuf)) {
					out_TextEx(cv, xp, yp, split_tkn(lbuf, L'>') + L">",
						use_fgsel? col_fgSelItem : get_ListFgCol(), col_None, 0);
				}
				if (ends_PathDlmtr(lbuf)) {
					cv->Font->Color = use_fgsel? col_fgSelItem : col_Folder;
					PathNameOut(lbuf, wlist.get(), case_sns, cv, xp, yp);
				}
				else {
					rc.Left = xp;
					FileNameOut(cv, rc, lbuf, use_fgsel, true, wlist.get(), case_sns);
				}
			}
			//30秒以上空いたら分割線
			if (is_brk) draw_separateLine(cv, Rect);
		}
	}
	//ファイルリスト
	else if (isFileList) {
		UnicodeString fnam = get_post_tab(lbuf);
		bool is_dir = ends_PathDlmtr(fnam);
		fnam = ExcludeTrailingPathDelimiter(fnam);
		lbuf = get_pre_tab(lbuf);

		if (StartsText(fnam, lbuf)) {
			lbuf.Delete(1, fnam.Length());
		}
		else {
			fnam = ExtractFileName(fnam);
			if (StartsText(fnam, lbuf)) lbuf.Delete(1, fnam.Length()); else fnam = EmptyStr;
		}

		if (!fnam.IsEmpty()) {
			if (is_dir) {
				cv->Font->Color = use_fgsel? col_fgSelItem : col_Folder;
				PathNameOut(fnam, wlist.get(), case_sns, cv, xp, yp);
			}
			else {
				FileNameOut(cv, rc, fnam, use_fgsel, true, wlist.get(), case_sns);
			}
			RuledLnTextOut(lbuf, cv, rc, use_fgsel? col_fgSelItem : get_ListFgCol(), tw, wlist.get(), case_sns);
		}
		else {
			if (EndsStr(L'\\', lbuf) || get_extension(lbuf).IsEmpty()) {
				cv->Font->Color = use_fgsel? col_fgSelItem : col_Folder;
				PathNameOut(lbuf, wlist.get(), case_sns, cv, xp, yp);
			}
			else {
				FileNameOut(cv, rc, lbuf, use_fgsel, true, wlist.get(), case_sns);
			}
		}
	}
	//ディレクトリ名一覧
	else if (isDirs) {
		cv->Font->Color = use_fgsel? col_fgSelItem : col_Folder;
		PathNameOut(lbuf, wlist.get(), case_sns, cv, xp, yp);
	}
	//ディレクトリツリー表示
	else if (isTree) {
		lbuf = get_pre_tab(lbuf);
		TColor fg = use_fgsel? col_fgSelItem : col_Folder;
		if (Index==0) {
			cv->Font->Color = fg;
			PathNameOut(lbuf, wlist.get(), case_sns, cv, xp, yp);
		}
		else {
			RuledLnTextOut(lbuf, cv, rc, fg, tw, wlist.get(), case_sns);
		}
	}
	//プレイリスト
	else if (isPlayList) {
		//再生中マーク
		if (SameText(PlayFile, lbuf))
			out_Text(cv, rc.Left + SCALED_THIS(2), yp, PLAY_Mark.c_str(), is_ListPlaying()? col_Cursor : col_InvItem);
		rc.Left += cv->TextWidth(PLAY_Mark) + SCALED_THIS(4);

		if (OmitComPathAction->Checked) remove_top_text(lbuf, ComPathName);	//パスの共通部分を省略
		if (FileName1stAction->Checked) {
			xp = rc.Left;
			RuledLnTextOut(ExtractFileName(lbuf),
				cv, rc, use_fgsel? col_fgSelItem : get_ExtColor(get_extension(lbuf)), tw, wlist.get(), case_sns);
			rc.Left = xp + MaxNameWidth;
			FileNameOut(cv, rc, ExtractFilePath(lbuf), use_fgsel, true, wlist.get(), case_sns);
		}
		else {
			FileNameOut(cv, rc, lbuf, use_fgsel, true, wlist.get(), case_sns);
		}
	}
	//NyanFi 情報
	else if (SameStr(Caption, L"NyanFi 情報")) {
		TColor fg =
			use_fgsel? col_fgSelItem :
			TRegEx::IsMatch(lbuf, "^([^ :.]{2,}\\.(exe|dll|spi)|\\.|WIC)")? col_Headline :
			StartsStr(L"         エラー:", lbuf)? col_Error :
			StartsStr(L'[', lbuf)? col_Comment : get_ListFgCol();

		if (EndsStr(L'\\', lbuf) && lbuf.Pos(L':')>1) {
			cv->Font->Color = fg;
			PathNameOut(lbuf, wlist.get(), case_sns, cv, xp, yp);
		}
		else {
			PrvTextOut(lp, Index, cv, rc, fg, tw, wlist.get(), case_sns);
		}
	}
	//Git
	else if (isGit) {
		TColor fg = use_fgsel? col_fgSelItem :
			 		(StartsStr(L"$ git ", lbuf) || StartsStr(L"@@ ", lbuf))? col_Headline :
		 	 		StartsStr(L"-", lbuf)? col_GitDel : StartsStr(L"+", lbuf)? col_GitIns : get_ListFgCol();
		UnicodeString s = split_GitGraphStr(lbuf);
		if (!s.IsEmpty()) {
			UnicodeString s1 = (Index>0)? get_GitGraphStr(lp->Items->Strings[Index - 1]) : EmptyStr;
			UnicodeString s2 = (Index<(lp->Count - 1))? get_GitGraphStr(lp->Items->Strings[Index + 1]) : EmptyStr;
			draw_GitGraph(s, s1, s2, cv, rc, get_in_paren(lbuf).Pos(L"HEAD -> "));
		}
		if (!lbuf.IsEmpty()) RuledLnTextOut(lbuf, cv, rc, fg, tw, wlist.get(), case_sns);
	}
	//見出し行
	else if (!ptn_match_str(HdrLnStr, lbuf).IsEmpty()) {
		TColor fg = use_fgsel? col_fgSelItem : col_Headline;
		PrvTextOut(lp, Index, cv, rc, fg, tw, wlist.get(), case_sns);
	}
	//コメント or 通常行
	else {
		TColor fg = use_fgsel? col_fgSelItem : get_ListFgCol();
		PrvTextOut(lp, Index, cv, rc, fg, tw, wlist.get(), case_sns, FileName, (SortMode==0 && !isFiltered));
	}

	//スクロール幅を設定
	int lst_scr_wd = lp->ScrollWidth;
	ListWidth = std::max(ListWidth, ((lw>0)? lw : get_TabTextWidth(lbuf, cv, tw)) + get_CharWidth(cv, 4));
	lp->ScrollWidth = w0 + ListWidth;
	if (lst_scr_wd!=lp->ScrollWidth) ListScrPanel->UpdateKnob();

	//カーソル
	draw_ListCursor2(lp, Rect, Index, State);
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::GenListBoxData(TWinControl *Control, int Index, UnicodeString &Data)
{
	Data = (Index>=0 && Index<GenInfoBuff->Count)? GenInfoBuff->Strings[Index] : EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::GenListBoxDataObject(TWinControl *Control, int Index, TObject *&DataObject)
{
	DataObject = (Index>=0 && Index<GenInfoBuff->Count)? GenInfoBuff->Objects[Index] : nullptr;
}

//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::GenListBoxClick(TObject *Sender)
{
	CancelKeySeq();
}

//---------------------------------------------------------------------------
//2ストローク操作の処理
//---------------------------------------------------------------------------
UnicodeString __fastcall TGeneralInfoDlg::TwoStrokeSeq(WORD &Key, TShiftState Shift)
{
	UnicodeString key_str = get_KeyStr(Key);	if (key_str.IsEmpty()) return EmptyStr;
	key_str = get_ShiftStr(Shift) + key_str;

	//2ストローク目
	if (Wait2ndKey) {
		Wait2ndKey = false;
		key_str.sprintf(L"%s~%s", FirstKey.c_str(), get_KeyStr(Key).c_str());
		CancelKeySeq();
		if (Key_to_CmdV(key_str).IsEmpty()) Key = 0;
	}
	//1ストローク目
	else if (is_FirstKey(L"V", key_str)) {
		FirstKey   = key_str;
		Wait2ndKey = true;
		SetStatusBar();
		Key = 0;
	}

	return key_str;
}
//---------------------------------------------------------------------------
//2ストローク操作を中断
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::CancelKeySeq()
{
	FirstKey   = EmptyStr;
	Wait2ndKey = false;
	SetStatusBar();
}

//---------------------------------------------------------------------------
//一覧のキー操作
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::GenListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = TwoStrokeSeq(Key, Shift);	if (KeyStr.IsEmpty()) return;
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);
	UnicodeString cmd_V  = Key_to_CmdV(KeyStr);

	TListBox *lp = (TListBox*)Sender;

	//コマンド
	if (ExeCmdListBox(lp, cmd_F) || ExeCmdListBox(lp, cmd_V)) {
		if (StartsText(L"Zoom", cmd_F) || StartsText(L"Zoom", cmd_V)) ResetListWidth();
	}
	//フィルタ欄へ
	else if (StartsText(L"IncSearch", cmd_F)) {
		FilterEdit->SetFocus();
	}
	//ソート
	else if (SameText(cmd_V, L"Sort_AO")) {
		SortAscAction->Execute();
	}
	else if (SameText(cmd_V, L"Sort_DO")) {
		SortDesAction->Execute();
	}
	else if (SameText(cmd_V, L"Sort")) {
		OrgOrderAction->Execute();
	}
	//検索
	else if (SameText(cmd_V, L"FindText")) {
		FindTextDlg->ShowModal();
	}
	else if (contained_wd_i(L"FindDown|FindUp", cmd_V)) {
		FindText(SameText(cmd_V, L"FindDown"));
	}
	//エラー検索
	else if (contained_wd_i(L"NextErr|PrevErr", cmd_V)) {
		if (isLog) {
			bool down = SameText(cmd_V, L"NextErr");
			HourGlassCursor hourglass;
			int idx0 = lp->ItemIndex;
			int start_idx = (idx0>=0)? idx0 + (down? 1 : -1) : (down? 0 : lp->Count - 1);
			int idx1 = -1;
			UnicodeString ptn = L"^.>([ECW]|(     [45]\\d{2})) .*";
			for (int i=start_idx; i>=0 && i<lp->Count; i += (down? 1 : -1))
				if (TRegEx::IsMatch(lp->Items->Strings[i], ptn)) { idx1 = i; break; }
			if (idx1!=-1) {
				lp->ItemIndex = idx1;
				lp->Repaint();
			}
			else beep_Warn();
		}
	}
	//前後のファイルへ切り替え
	else if (!isPlayList && !isFTP && !FileName.IsEmpty()
		&& contained_wd_i("PrevFile|NextFile", cmd_V))
	{
		RetStr = cmd_V;
		this->Perform(WM_SETREDRAW, 0, (NativeInt)0);	//画面を消さずに残す
		ModalResult = mrRetry;
	}
	//閲覧
	else if (SameText(cmd_F, L"TextViewer")) {
		if (ViewFileAction->Enabled) ViewFileAction->Execute(); else ViewListAction->Execute();
	}
	//編集
	else if (SameText(cmd_F, L"FileEdit")) {
		EditFileAction->Execute();
	}
	//ファイル情報
	else if (SameText(cmd_F, L"ListFileInfo") || StartsText(L"ShowFileInfo", cmd_F)) {
		ShowFileInfoAction->Execute();
	}
	//プロパティ
	else if (SameText(cmd_F, L"PropertyDlg")) {
		PropertyAction->Execute();
	}
	//キー
	else if (equal_ENTER(KeyStr) && (isFileList || isDirs || isTree || isPlayList)) {
		UnicodeString fnam = ListBoxGetStr(GenListBox);
		if (!fnam.IsEmpty()) {
			TListBox *lp = GenListBox;
			UnicodeString cmd;
			//カーソル位置に移動
			if (isFileList) {
				if (lp->SelCount>0) {
					for (int i=0; i<lp->Count; i++) {
						if (lp->Selected[i]) GenSelList->Add(get_post_tab(lp->Items->Strings[i]));
					}
				}
				RetStr = get_post_tab(fnam);
				ModalResult = mrOk;
			}
			else if (isDirs) {
				CmdRequestList->Add(cmd.sprintf(L"ChangeDir_\"%s\"", IncludeTrailingPathDelimiter(fnam).c_str()));
				ModalResult = mrOk;
			}
			else if (isTree) {
				fnam = get_post_tab(fnam);
				if (fnam.Pos("/")) {
					if (EndsStr("/", fnam) || EndsStr("\\", fnam)) fnam += "*";
					CmdRequestList->Add(cmd.sprintf(L"JumpTo_\"%s\"", fnam.c_str()));
				}
				else {
					CmdRequestList->Add(cmd.sprintf(L"ChangeDir_\"%s\"", fnam.c_str()));
				}
				ModalResult = mrOk;
			}
			//カーソル位置を再生
			else if (isPlayList) {
				int idx = PlayList->IndexOf(fnam);
				if (idx!=-1) {
					if (SameText(fnam, PlayFile)) {
						if (is_ListPlaying())
							mciSendString(_T("pause PLYLIST"), NULL, 0, NULL);
						else
							mciSendString(_T("resume PLYLIST"), NULL, 0, NULL);
						GenListBox->Invalidate();
					}
					else {
						HourGlassCursor hourglass;
						PlayStbIdx = idx;
						play_PlayList(false, true);	//シャッフル抑止
						lp->Repaint();
					}
				}
			}
		}
	}
	else if (SameText(KeyStr, KeyStr_Copy) || (isFileList && SameText(cmd_F, "CopyFileName"))) {
		CopyAction->Execute();
	}
	else if (contained_wd_i(KeysStr_Popup, KeyStr)) {
		show_PopupMenu(lp);
	}
	//閉じる
	else if (SameText(cmd_V, L"Close") || equal_ESC(KeyStr)) {
		ModalResult = mrCancel;
	}
	else {
		return;
	}

	if (!StartsText(L"Find", cmd_V)) SetStatusBar();
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::GenListBoxKeyPress(TObject *Sender, System::WideChar &Key)
{
	//インクリメンタルサーチを回避
	if (_istalnum(Key) || Key==VK_SPACE || Key==VK_RETURN) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::GenListBoxDblClick(TObject *Sender)
{
	CancelKeySeq();
	perform_Key_RETURN((TControl*)Sender);
}

//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::GenListBoxExit(TObject *Sender)
{
	CancelKeySeq();
	((TListBox*)Sender)->Repaint();
}
//---------------------------------------------------------------------------
//コピー
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::CopyActionExecute(TObject *Sender)
{
	ExeCmdListBox(GenListBox, L"ClipCopy");
	SetStatusBar();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::CopyActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (GenListBox->SelCount>0);
}

//---------------------------------------------------------------------------
//値をコピー
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::CopyValActionExecute(TObject *Sender)
{
	copy_to_Clipboard(get_tkn_r(ListBoxGetStr(GenListBox), L'='));
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::CopyValActionUpdate(TObject *Sender)
{
	TAction *ap  = (TAction*)Sender;
	ap->Visible  = isVarList;
	ap->Enabled = ap->Visible && ListBoxGetStr(GenListBox).Pos(L'=');
}

//---------------------------------------------------------------------------
//コマンド履歴で選択行のコマンド内容を取得
//---------------------------------------------------------------------------
UnicodeString __fastcall TGeneralInfoDlg::GetSelcetedCmd(TStringList *lst)
{
	auto cpy_buf = std::make_unique<TStringList>();
	TListBox *lp = GenListBox;
	for (int i=0; i<lp->Count; i++) {
		if (lp->Selected[i]) {
			UnicodeString lbuf = get_pre_tab(lp->Items->Strings[i]);
			lbuf = get_tkn_r(lbuf, L' ');
			UnicodeString id = split_tkn(lbuf, L' ');
			if (!SameStr(id, L"-")) {
				lbuf = get_tkn_r(lbuf, L' ');
				if (!lbuf.IsEmpty()) cpy_buf->Add(lbuf);
			}
			lp->Selected[i] = false;
		}
	}
	if (lst) lst->Assign(cpy_buf.get());
	return cpy_buf->Text;
}

//---------------------------------------------------------------------------
//コマンドをコピー
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::CopyCmdActionExecute(TObject *Sender)
{
	copy_to_Clipboard(GetSelcetedCmd());
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::CopyCmdActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = isCmdHistory;
	ap->Enabled = ap->Visible && (GenListBox->SelCount>0);
}

//---------------------------------------------------------------------------
//選択行をコマンドファイルとして保存
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::SaveAsNbtActionExecute(TObject *Sender)
{
	auto cb_buf = std::make_unique<TStringList>();
	if (!GetSelcetedCmd(cb_buf.get()).IsEmpty()) {
		UserModule->PrepareSaveDlg(L"コマンドファイルとして保存", F_FILTER_NBT, NULL, CmdFilePath);
		UnicodeString fnam = UserModule->SaveDlgExecute();
		if (!fnam.IsEmpty()) {
			CmdFilePath = ExtractFilePath(fnam);
			if (!saveto_TextUTF8(fnam, cb_buf.get())) msgbox_ERR(USTR_FaildSave);
		}
	}
}

//---------------------------------------------------------------------------
//コマンド履歴をクリア
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ClrCmdHistoryActionExecute(TObject *Sender)
{
	if (msgbox_Sure(LoadUsrMsg(USTR_DelHistoryQ, L"コマンド"))) {
		CommandHistory->Clear();
		GenInfoList->Assign(CommandHistory);
		UpdateList();
	}
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ClrCmdHistoryActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = isCmdHistory;
	ap->Enabled = ap->Visible && (GenListBox->Count>0);
}

//---------------------------------------------------------------------------
//すべて選択
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::SelAllActionExecute(TObject *Sender)
{
	ListBoxSelectAll(GenListBox);
}

//---------------------------------------------------------------------------
//検索
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FindTextItemClick(TObject *Sender)
{
	FindTextDlg->ShowModal();
}

//---------------------------------------------------------------------------
//一覧をファイルに保存
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::SaveAsActionExecute(TObject *Sender)
{
	UserModule->SaveTxtDlg->Title		  = LoadUsrMsg(USTR_SaveAs, USTR_List);
	UserModule->SaveTxtDlg->InitialDir	  = ExcludeTrailingPathDelimiter(SaveTxtPath);
	UserModule->SaveTxtDlg->EncodingIndex = SaveEncIndex;
	if (UserModule->SaveTxtDlg->Execute()) {
		SaveTxtPath  = ExtractFilePath(UserModule->SaveTxtDlg->FileName);
		SaveEncIndex = UserModule->SaveTxtDlg->EncodingIndex;

		auto fbuf = std::make_unique<TStringList>();
		fbuf->Text = GetBuffText();
		if (!saveto_TextFile(UserModule->SaveTxtDlg->FileName, fbuf.get(), SaveEncIndex))
			msgbox_ERR(LoadUsrMsg(USTR_FaildSave, USTR_List));
	}
}
//---------------------------------------------------------------------------
//一覧をテキストビューアで開く
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ViewListActionExecute(TObject *Sender)
{
	Clipboard()->AsText = GetBuffText();
	CmdRequestList->Add(L"TextViewer_CB");
	ModalResult = mrOk;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ViewListActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = FileName.IsEmpty();
	ap->Enabled = (GenListBox->Count>0) && !fromPopWnd;
}
//---------------------------------------------------------------------------
//ファイルをテキストビューアで開く
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ViewFileActionExecute(TObject *Sender)
{
	if (GenInfoBuff->Count<=0) return;

	int idx = GenListBox->ItemIndex;
	if (idx==-1) idx = 0;
	if (idx<0 || idx>=GenInfoBuff->Count) return;
	int lno =  (int)(NativeInt)GenInfoBuff->Objects[idx] + 1;
	UnicodeString cmd;
	CmdRequestList->Add(cmd.sprintf(L"TextViewer_\"%s\"\t%u", FileName.c_str(), lno));
	ModalResult = mrOk;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ViewFileActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = !FileName.IsEmpty() && !isNonFile && !fromPopWnd;
	ap->Enabled = Active && ap->Visible && GenInfoBuff->Count>0;
}
//---------------------------------------------------------------------------
//ファイルをテキストエディタで開く
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::EditFileActionExecute(TObject *Sender)
{
	if (GenInfoBuff->Count<=0) return;

	int idx = GenListBox->ItemIndex;
	if (idx==-1) idx = 0;
	if (idx<0 || idx>=GenInfoBuff->Count) return;
	int lno = (int)(NativeInt)GenInfoBuff->Objects[idx] + 1;
	UnicodeString cmd;
	CmdRequestList->Add(cmd.sprintf(_T("FileEdit_\"%s\"\t%u"), FileName.c_str(), lno));
	ModalResult = mrOk;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::EditFileActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = !FileName.IsEmpty() && !isNonFile;
	ap->Enabled = Active && ap->Visible && GenInfoBuff->Count>0;
}

//---------------------------------------------------------------------------
//ファイル情報を表示
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ShowFileInfoActionExecute(TObject *Sender)
{
	UnicodeString fnam = ListBoxGetStr(GenListBox);
	if (!fnam.IsEmpty()) {
		if (GenListBox->Tag & LBTAG_TAB_FNAM) fnam = get_post_tab(fnam);
		if (isPlayList && PlayList->IndexOf(fnam)==-1) fnam = EmptyStr;
		if (!fnam.IsEmpty()) FileInfoDlg->ShowModalEx(fnam);
	}
}
//---------------------------------------------------------------------------
//プロパティ
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::PropertyActionExecute(TObject *Sender)
{
	UnicodeString fnam = ListBoxGetStr(GenListBox);
	if (!fnam.IsEmpty()) {
		if (GenListBox->Tag & LBTAG_TAB_FNAM) fnam = get_post_tab(fnam);
		if (isPlayList && PlayList->IndexOf(fnam)==-1) fnam = EmptyStr;
		if (!fnam.IsEmpty()) {
			pos_ListBoxItem(GenListBox);
			ShowPropertyDialog(fnam);
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::PropertyActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = isFileList || isPlayList || isTree;
	ap->Enabled = ap->Visible &&
		GenListBox->ItemIndex>=0 && GenListBox->ItemIndex<GenListBox->Count;
}
//---------------------------------------------------------------------------
//URLを開く
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::OpenUrlActionExecute(TObject *Sender)
{
	UnicodeString url = ListBoxGetURL(GenListBox);
	if (!url.IsEmpty()) Execute_ex(url);
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::OpenUrlActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = !ListBoxGetURL(GenListBox).IsEmpty();
	ap->Enabled = ap->Visible;
}
//---------------------------------------------------------------------------
//行番号を表示
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ShowLineNoActionExecute(TObject *Sender)
{
	ShowLineNoAction->Checked = !ShowLineNoAction->Checked;
	GenListBox->Repaint();
}
//---------------------------------------------------------------------------
//ファイル名を先に表示
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FileName1stActionExecute(TObject *Sender)
{
	FileName1stAction->Checked = !FileName1stAction->Checked;
	GenListBox->Repaint();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::FileName1stActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = isPlayList;
}
//---------------------------------------------------------------------------
//パスの共通部分を省略
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::OmitComPathActionExecute(TObject *Sender)
{
	OmitComPathAction->Checked = !OmitComPathAction->Checked;
	GenListBox->Repaint();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::OmitComPathActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = isPlayList;
}

//---------------------------------------------------------------------------
//カーソル位置を維持
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::KeepIndexActionExecute(TObject *Sender)
{
	KeepIndexAction->Checked = !KeepIndexAction->Checked;
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::KeepIndexActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = !FileName.IsEmpty() && !isFTP;	//前後切り替え可能時
}

//---------------------------------------------------------------------------
//エラー箇所を絞り込み表示
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ErrOnlyActionExecute(TObject *Sender)
{
	ErrOnly = !ErrOnly;
	UpdateList();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ErrOnlyActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = isLog;
	ap->Checked = ErrOnly;
}

//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::InfPopupMenuPopup(TObject *Sender)
{
	SortItem->Enabled		  = !isTree;
	DelDuplItem->Enabled	  = !isTree;
	RestoreListItem->Enabled  = !isTree;

	reduction_MenuLine(InfPopupMenu->Items);
}

//---------------------------------------------------------------------------
//一覧のソート
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::SortGenList(int mode)
{
	if (GenInfoBuff->Count<=0) return;

	HourGlassCursor hourglass;

	TListBox *lp = GenListBox;
	int cur_idx = lp->ItemIndex;
	int id = (cur_idx>=0 && cur_idx<GenInfoBuff->Count)?
		(int)(NativeInt)GenInfoBuff->Objects[cur_idx] : -1;

	GenInfoBuff->CustomSort((mode==1)? comp_AscendOrder : (mode==-1)? comp_DescendOrder : comp_ObjectsOrder);

	assign_FileListBox(lp, GenInfoBuff, 0);
	int idx = 0;
	if (id!=-1) {
		int found_idx = GenInfoBuff->IndexOfObject((TObject*)(NativeInt)id);
		if (found_idx!=-1) idx = found_idx;
	}
	lp->ItemIndex = idx;

}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::SortAscActionExecute(TObject *Sender)
{
	SortMode = 1;
	SortGenList(SortMode);
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::SortDesActionExecute(TObject *Sender)
{
	SortMode = -1;
	SortGenList(SortMode);
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::OrgOrderActionExecute(TObject *Sender)
{
	SortMode = 0;
	SortGenList(SortMode);
}
//---------------------------------------------------------------------------
//一覧の重複行を削除
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::DelDuplActionExecute(TObject *Sender)
{
	if (GenInfoBuff->Count<=0) return;

	int cnt = 0;
	{
		HourGlassCursor hourglass;
		//一旦昇順に
		GenInfoBuff->CustomSort(comp_AscendOrder);
		//重複行削除
		UnicodeString laststr = GenInfoBuff->Strings[0];
		int i = 1;
		while (i<GenInfoBuff->Count) {
			UnicodeString lbuf = GenInfoBuff->Strings[i];
			if (SameStr(laststr, lbuf)) {
				GenInfoBuff->Delete(i);
				cnt++;
			}
			else {
				laststr = lbuf;
				i++;
			}
		}
		assign_FileListBox(GenListBox, GenInfoBuff);
	}

	//元の並びに直す
	SortGenList(SortMode);
	GenListBox->ItemIndex = 0;

	//結果表示
	UnicodeString msg;
	if (cnt>0)
		msg.sprintf(L"%u行の重複行を削除", cnt);
	else
		msg += L"重複行はありません";
	SetStatusBar(msg);
}

//---------------------------------------------------------------------------
//一覧を元の内容に戻す
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::RestoreListActionExecute(TObject *Sender)
{
	UpdateList();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ListActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (GenListBox->Count>0 && !isTree);
}

//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::ToggleActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;

	Timer1->Enabled = WatchAction->Checked;
	NotifyAction->Enabled = WatchAction->Checked;

	if (ap==HighlightAction)
		GenListBox->Repaint();
	else
		UpdateList();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::TailActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Visible = isTail;
	ap->Enabled = isTail;
}

//---------------------------------------------------------------------------
//再生/一時停止
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::PlayPauseActionExecute(TObject *Sender)
{
	if (is_ListPlaying())
		mciSendString(L"pause PLYLIST", NULL, 0, NULL);
	else
		mciSendString(L"resume PLYLIST", NULL, 0, NULL);
	GenListBox->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::PlayPauseActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Visible = isPlayList;
	ap->Enabled = isPlayList;

	if (isPlayList) {
		ap->Checked = is_ListPlaying();
		ap->Hint	= is_ListPlaying()? L"一時停止" : L"再生";
	}
}
//---------------------------------------------------------------------------
//次の曲を再生
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::PlayNextActionExecute(TObject *Sender)
{
	play_PlayList(false, true);
	GenListBox->Invalidate();
}
//---------------------------------------------------------------------------
//前の曲を再生
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::PlayPrevActionExecute(TObject *Sender)
{
	play_PlayList(true, true);
	GenListBox->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TGeneralInfoDlg::PlayActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Visible = isPlayList;
	ap->Enabled = isPlayList;
}
//---------------------------------------------------------------------------
