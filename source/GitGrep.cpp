//----------------------------------------------------------------------//
// NyanFi																//
//  GitGrep																//
//----------------------------------------------------------------------//
#include "UserMdl.h"
#include "UserFunc.h"
#include "Global.h"
#include "GenInfDlg.h"
#include "GitGrep.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TGitGrepForm *GitGrepForm = nullptr;

namespace {
TRegEx& ResultLineRegex()
{
	static TRegEx regex = [] {
		TRegExOptions options;
		options << roIgnoreCase << roCompiled;
		return TRegEx(RESLINE_MATCH_PTN, options);
	}();
	return regex;
}
}

//---------------------------------------------------------------------------
__fastcall TGitGrepForm::TGitGrepForm(TComponent* Owner)
	: TForm(Owner),
	  DlgInitialized(false),
	  MsgHint(nullptr),
	  KeyHandled(false),
	  MaxFileWd(0),
	  StickyPanel(nullptr),
	  StickyBox(nullptr),
	  LastTopIndex(-1),
	  FGitBusy(false)
{
	ResultScrPanel = std::make_unique<UsrScrollPanel>(
		ResultPanel, ResultListBox, USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);

	MsgHint = new UsrHintWindow(this);
	AssignScaledFont(MsgHint->Font, HintFont, this);

	ResultBuff = std::make_unique<TStringList>();
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::FormCreate(TObject *Sender)
{
	DlgInitialized = false;

	PathComboBox->Tag = CBTAG_HISTORY;
	UserModule->SetUsrPopupMenu(this);

	KeyHandled = false;

	//スティッキー
	StickyPanel = new TPanel(this);
	StickyPanel->Parent     = ResultListBox->Parent;
	StickyPanel->Visible    = false;
	StickyPanel->Caption    = EmptyStr;
	StickyPanel->BevelOuter = bvNone;
	StickyPanel->ParentBackground = false;

	StickyBox = new TPaintBox(this);
	StickyBox->Parent  = StickyPanel;
	StickyBox->Align   = alClient;
	StickyBox->Cursor  = crHandPoint;
	StickyBox->OnPaint = onStickyPaint;
	StickyBox->OnClick = onStickyClick;

	LastTopIndex = -1;
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	Caption = yen_to_delimiter(WorkDir) + (!CommitID.IsEmpty()? L":" + CommitID.SubString(1, 7) : EmptyStr ) + L" - Git GREP";

	IniFile->LoadPosInfo(this, DialogCenter);
	RegExCheckBox->Checked = IniFile->ReadBoolGen(L"GitGrepRegEx",	false);
	CaseCheckBox->Checked  = IniFile->ReadBoolGen(L"GitGrepCase",	false);
	WordCheckBox->Checked  = IniFile->ReadBoolGen(L"GitGrepWord",	false);

	IniFile->LoadComboBoxItems(FindComboBox, RegExCheckBox->Checked? L"GitGrepPtnHistory" : L"GitGrepFindHistory");
	IniFile->LoadComboBoxItems(PathComboBox, L"GitGrepPathHistory");
	PathComboBox->Text = IniFile->ReadStrGen(L"GitGrepLastPath");

	set_ListBoxItemHi(ResultListBox, GrepResFont);
	set_UsrScrPanel(ResultScrPanel.get());

	FindComboBox->SetFocus();
	CloseIME(Handle);
	GitGrepAborted = false;
	DlgInitialized = true;
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);
	IniFile->WriteBoolGen(L"GitGrepRegEx",	RegExCheckBox);
	IniFile->WriteBoolGen(L"GitGrepCase",	CaseCheckBox);
	IniFile->WriteBoolGen(L"GitGrepWord",	WordCheckBox);

	IniFile->SaveComboBoxItems(FindComboBox, RegExCheckBox->Checked? L"GitGrepPtnHistory" : L"GitGrepFindHistory");
	IniFile->SaveComboBoxItems(PathComboBox, L"GitGrepPathHistory");
	IniFile->WriteStrGen(L"GitGrepLastPath", PathComboBox->Text);
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::FormDestroy(TObject *Sender)
{
	// ResultScrPanel/ResultBuff は unique_ptr、その他は TForm が破棄する
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::FormResize(TObject *Sender)
{
	TopLeftPanel->Width = ClientWidth/2;
	OptLeftPanel->Width = ClientWidth/2;
}

//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::RegExCheckBoxClick(TObject *Sender)
{
	if (DlgInitialized) {
		change_ComboBoxHistory(FindComboBox, L"GitGrepFindHistory", L"GitGrepPtnHistory", RegExCheckBox->Checked);
	}
}
//---------------------------------------------------------------------------
//GREP開始
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::GrepStartActionExecute(TObject *Sender)
{
	if (GitBusy) {
		GitGrepAborted = true;
		UpdateActions();
		return;
	}

	Keyword = Trim(FindComboBox->Text);
	UnicodeString prm = L"grep -n";
	UnicodeString kwd = Keyword;
	if (!CaseCheckBox->Checked) prm += L" -i";
	if (WordCheckBox->Checked)  prm += L" -w";

	if (RegExCheckBox->Checked) {
		prm += L" -E";
		kwd = TRegEx::Replace(kwd, L"([^\\\\])?(\\\\d)", L"\\1[0-9]");
	}

	if (StartsStr(L"-e ", kwd)) {
		prm += (L" " + kwd);
	}
	else {
		auto wlst = std::make_unique<TStringList>();
		get_find_wd_list(kwd, wlst.get());
		if (wlst->Count==1) {
			prm.cat_sprintf(L" \"%s\"", wlst->Strings[0].c_str());
		}
		else {
			for (int i=0; i<wlst->Count; i++) {
				prm.cat_sprintf(L" -e %s", wlst->Strings[i].c_str());
			}
		}
	}

	if (!CommitID.IsEmpty()) prm += (L" " + CommitID);

	if (!PathComboBox->Text.IsEmpty()) {
		UnicodeString mask = PathComboBox->Text;
		prm += L" -- \"" + mask +  L"\"";
	}

	ResultListBox->Count = 0;
	ResultBuff->Clear();
	LastTopIndex = -1;
	UpdateSticky();
	ResultScrPanel->UpdateKnob();
	StatusBar1->Panels->Items[0]->Text = L"検索中... ESCで中断";
	StatusBar1->Panels->Items[1]->Text = L"git " + prm;
	unsigned int start_cnt = GetTickCount();

	bool ok = false;
	GitBusy = true;
	FindComboBox->Enabled = false;
	UpdateActions();
	try {
		ok = GitShellExe(prm, WorkDir, ResultBuff.get(), NULL, NULL, &GitGrepAborted);
	}
	__finally {
		FindComboBox->Enabled = true;
		GitBusy = false;
	}

	if (ok) {
		if (ResultBuff->Count) {
			add_ComboBox_history(FindComboBox, Keyword);
			IniFile->SaveComboBoxItems(FindComboBox, RegExCheckBox->Checked? L"GitGrepPtnHistory" : L"GitGrepFindHistory");
			add_ComboBox_history(PathComboBox);

			//ファイル数をカウント/最大表示幅を取得
			TCanvas *cv = ResultListBox->Canvas;
			MaxFileWd = cv->TextWidth(StringOfChar(L'W', 16));
			int f_cnt = 0;
			UnicodeString fnam;
			for (int i=0; i<ResultBuff->Count; i++) {
				TMatch mt = ResultLineRegex().Match(ResultBuff->Strings[i]);
				if (mt.Success) {
					UnicodeString hash = mt.Groups.Item[1].Value;
					UnicodeString pnam = mt.Groups.Item[2].Value + mt.Groups.Item[3].Value;
					if (!SameText(fnam, hash + pnam)) {
						fnam = hash + pnam;
						if (!hash.IsEmpty()) hash = hash.SubString(1, 7) + L":";
						MaxFileWd = std::max(cv->TextWidth(hash + pnam), MaxFileWd);
						f_cnt++;
					}
				}
			}

			ResultListBox->Count = ResultBuff->Count;
			ResultScrPanel->UpdateKnob();
			ResultListBox->ItemIndex = 0;
			ResultListBox->SetFocus();

			StatusBar1->Panels->Items[0]->Text =
				UnicodeString().sprintf(L"%dファイルで %d行発見 (%.1f秒)",
					f_cnt, ResultListBox->Count, (GetTickCount() - start_cnt)/1000.0);
		}
		else {
			StatusBar1->Panels->Items[0]->Text = L"見つかりません";
			beep_Warn();
		}
	}
	else {
		if (GitGrepAborted) StatusBar1->Panels->Items[0]->Text = L"中断しました。";
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::GrepStartActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;

	FindComboBox->Tag = CBTAG_HISTORY | (FindComboBox->Focused()? CBTAG_RGEX_V : 0) | (RegExCheckBox->Checked? CBTAG_RGEX_E : 0);
	bool reg_ng = RegExCheckBox->Checked && !FindComboBox->Text.IsEmpty() && !chk_RegExPtn(FindComboBox->Text);
	ErrMarkList->SetErrFrame(this, FindComboBox, reg_ng);

	ap->Enabled = (!FindComboBox->Text.IsEmpty() && !reg_ng && !GitBusy);
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::ResultListBoxData(TWinControl *Control, int Index, UnicodeString &Data)
{
	Data = (Index>=0 && Index<ResultBuff->Count)? ResultBuff->Strings[Index] : EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::ResultListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;

	if (lp->TopIndex!=LastTopIndex) {
		LastTopIndex = lp->TopIndex;
		UpdateSticky();
	}

	TCanvas  *cv = lp->Canvas;
	cv->Brush->Color = lp->Color;
	cv->FillRect(Rect);

	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + SCALED_THIS(2);
	TRect rc = Rect;

	UnicodeString pnam_prv, pnam_nxt;
	if (Index>0) {
		TMatch mt = ResultLineRegex().Match(lp->Items->Strings[Index - 1]);
		if (mt.Success && mt.Groups.Count>=4) {
			pnam_prv = mt.Groups.Item[1].Value + mt.Groups.Item[2].Value + mt.Groups.Item[3].Value;
		}
	}
	if (Index<lp->Count-1) {
		TMatch mt = ResultLineRegex().Match(lp->Items->Strings[Index + 1]);
		if (mt.Success && mt.Groups.Count>=4) {
			pnam_nxt = mt.Groups.Item[1].Value + mt.Groups.Item[2].Value + mt.Groups.Item[3].Value;
		}
	}

	TMatch mt = ResultLineRegex().Match(lp->Items->Strings[Index]);
	if (mt.Success && mt.Groups.Count==6) {
		UnicodeString hash = mt.Groups.Item[1].Value;
		UnicodeString pnam = hash + mt.Groups.Item[2].Value + mt.Groups.Item[3].Value;
		if (!hash.IsEmpty()) hash = hash.SubString(1, 7) + L":";
		if (!SameText(pnam, pnam_prv)) {
			if (!hash.IsEmpty()) out_TextEx(cv, xp, yp, hash, col_GitHash);
			out_TextEx(cv, xp, yp, mt.Groups.Item[2].Value, col_Folder);
			out_TextEx(cv, xp, yp, mt.Groups.Item[3].Value, get_ListFgCol());
		}
		xp = MaxFileWd + SCALED_THIS(16);

		//行番号
		rc.Left = xp;
		LineNoOut(cv, rc, mt.Groups.Item[4].Value);
		cv->Brush->Color = get_ListBgCol();
		xp += cv->TextWidth(L"000000 ") + SCALED_THIS(4);

		//ファイル境界
		if (!SameText(pnam, pnam_nxt)) {
			cv->Pen->Style = psSolid;
			cv->Pen->Width = ScaledInt(1);
			cv->Pen->Color = col_bgLineNo;
			cv->MoveTo(Rect.Left, Rect.Bottom - 1);
			cv->LineTo(rc.Left, Rect.Bottom - 1);
		}
		//マッチ語のリストを作成
		UnicodeString lbuf = mt.Groups.Item[5].Value;
		auto wlist = std::make_unique<TStringList>();
		SearchOption opt;
		opt << soGitGrep;
		if (RegExCheckBox->Checked) opt << soRegEx;
		if (CaseCheckBox->Checked)	opt << soCaseSens;
		get_MatchWordListEx(lbuf, Keyword, opt, wlist.get());
		//マッチ語の強調表示
		cv->Font->Color = get_ListFgCol();
		TxtOutOption t_opt;  t_opt << toNormal;
		EmphasisTextOutEx(lbuf, wlist.get(), cv, xp, yp, t_opt);
	}

	cv->Brush->Color = lp->Color;
	draw_ListCursor2(lp, Rect, Index, State);
}

//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::ResultListBoxEnter(TObject *Sender)
{
	CloseIME(Handle);
}

//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::ResultListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TListBox *lp = (TListBox*)Sender;
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);

	if (ExeCmdListBox(lp, cmd_F) || ExeCmdListBox(lp, Key_to_CmdV(KeyStr)))
		;
	else if	(SameText(cmd_F, L"FileEdit"))		EditFileAction->Execute();
	else if (SameText(cmd_F, L"TextViewer"))	ViewFileAction->Execute();
	else if (contained_wd_i(KeysStr_Popup, KeyStr)) {
		show_PopupMenu(PopupMenu1, lp);
	}
	else return;

	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::ResultListBoxKeyPress(TObject *Sender, System::WideChar &Key)
{
	Key = 0;
}

//---------------------------------------------------------------------------
//スティッキーを更新
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::UpdateSticky()
{
	TListBox *lp = ResultListBox;
	int idx = lp->TopIndex;
	if (lp->Count<=0 || idx<0 || idx>=lp->Count) {
		StickyPanel->Visible = false;
		return;
	}

	StickyPanel->Top    = lp->Top;
	StickyPanel->Left   = lp->Left;
	StickyPanel->Height = lp->ItemHeight - CursorWidth;

	int wd = 0;
	if (idx>0) {
		TMatch mt1 = ResultLineRegex().Match(lp->Items->Strings[idx]);
		TMatch mt2 = ResultLineRegex().Match(lp->Items->Strings[idx - 1]);
		if (mt1.Success && mt1.Groups.Count>=4 && mt2.Success && mt2.Groups.Count>=4
			&& SameStr(mt1.Groups.Item[1].Value, mt2.Groups.Item[1].Value)
			&& SameStr(mt1.Groups.Item[2].Value, mt2.Groups.Item[2].Value)
			&& SameStr(mt1.Groups.Item[3].Value, mt2.Groups.Item[3].Value))
		{
			wd = MaxFileWd + SCALED_THIS(16);
		}
	}

	if (wd>0) {
		StickyPanel->Width   = wd;
		StickyPanel->Visible = true;
		StickyBox->Repaint();
	}
	else {
		StickyPanel->Visible = false;
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::onStickyPaint(TObject *Sender)
{
	TCanvas *cv = StickyBox->Canvas;
	TRect rc = StickyBox->ClientRect;

	TListBox *lp = ResultListBox;
	TColor bg_col = AdjustColor(get_ListBgCol(), ADJCOL_BGLTL);
	cv->Brush->Color = bg_col;
	cv->FillRect(rc);

	cv->Font->Assign(lp->Font);
	int idx = lp->TopIndex;
	if (idx<0 || idx>=lp->Count) return;

	TMatch mt = ResultLineRegex().Match(lp->Items->Strings[idx]);
	if (mt.Success && mt.Groups.Count>=4) {
		int xp = rc.Left + SCALED_THIS(4);
		int yp = rc.Top  + SCALED_THIS(2);
		UnicodeString hash = mt.Groups.Item[1].Value;
		if (!hash.IsEmpty()) out_TextEx(cv, xp, yp, hash.SubString(1, 7) + L":", col_GitHash);
		out_TextEx(cv, xp, yp, mt.Groups.Item[2].Value, col_Folder);
		out_TextEx(cv, xp, yp, mt.Groups.Item[3].Value, get_ListFgCol());
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::onStickyClick(TObject *Sender)
{
	auto get_pnam = [](TListBox *lp, int idx) {
		if (idx<0 || idx>=lp->Count) return EmptyStr;
		TMatch mt = ResultLineRegex().Match(lp->Items->Strings[idx]);
		return (mt.Success && mt.Groups.Count>=4)?
				mt.Groups.Item[1].Value + mt.Groups.Item[2].Value + mt.Groups.Item[3].Value : EmptyStr;
	};

	TListBox *lp = ResultListBox;
	int top_idx = lp->TopIndex;
	UnicodeString pnam0 = get_pnam(lp, top_idx);
	for (int i=top_idx; i>=0; i--) {
		if (!SameText(get_pnam(lp, i - 1), pnam0)) {
			lp->TopIndex  = i;
			lp->ItemIndex = i;
			UpdateSticky();
			break;
		}
	}
}
//---------------------------------------------------------------------------
//検索結果をクリップボードにコピー
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::ClipCopyActionExecute(TObject *Sender)
{
	copy_to_Clipboard(ResultBuff->Text);
}
//---------------------------------------------------------------------------
//カーソル行をクリップボードにコピー
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::LineCopyActionExecute(TObject *Sender)
{
	int idx = ResultListBox->ItemIndex;
	if (idx>=0 && idx<ResultListBox->Count) copy_to_Clipboard(ResultListBox->Items->Strings[idx]);
}
//---------------------------------------------------------------------------
//検索結果に名前を付けて保存
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::SaveAsActionExecute(TObject *Sender)
{
	UserModule->SaveTxtDlg->Title		  = LoadUsrMsg(USTR_SaveAs, L"検索結果");
	UserModule->SaveTxtDlg->InitialDir    = ExcludeTrailingPathDelimiter(SaveTxtPath);
	UserModule->SaveTxtDlg->EncodingIndex = SaveEncIndex;
	if (UserModule->SaveTxtDlg->Execute()) {
		SaveTxtPath  = ExtractFilePath(UserModule->SaveTxtDlg->FileName);
		SaveEncIndex = UserModule->SaveTxtDlg->EncodingIndex;
		if (!saveto_TextFile(UserModule->SaveTxtDlg->FileName, ResultBuff.get(), SaveEncIndex)) msgbox_ERR(USTR_FaildSave);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::ResultActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !GitBusy && ResultListBox->Count>0;
}

//---------------------------------------------------------------------------
//テキストエディタで開く
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::EditFileActionExecute(TObject *Sender)
{
	int idx = ResultListBox->ItemIndex;
	if (idx>=0 && idx<ResultListBox->Count) {
		TMatch mt = ResultLineRegex().Match(ResultListBox->Items->Strings[idx]);
		if (mt.Success && mt.Groups.Count==6) {
			UnicodeString hash = get_tkn(mt.Groups.Item[1].Value, L":");
			UnicodeString fnam = mt.Groups.Item[2].Value + mt.Groups.Item[3].Value;
			int lno = mt.Groups.Item[4].Value.ToIntDef(1);
			if (hash.IsEmpty()) {
				fnam = IncludeTrailingPathDelimiter(WorkDir) + slash_to_yen(fnam);
			}
			else {
				MsgHint->ShowMsgHint(L"ファイル抽出中...", this, col_bgHint);
				GitBusy = true;
				try {
					fnam = save_GitRevAsTemp(hash, fnam, WorkDir);
				}
				__finally {
					GitBusy = false;
					MsgHint->ReleaseHandle();
				}
			}
			if (!fnam.IsEmpty() && !open_by_TextEditor(fnam, lno)) msgbox_ERR(GlobalErrMsg);
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::EditFileActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	UnicodeString s = L"テキストエディタで開く";
	s += (CommitID.IsEmpty()? L"(&E)" : L" - Temp (&E)");
	ap->Caption = s;
	ap->Enabled = !GitBusy && ResultListBox->ItemIndex>=0
		&& ResultListBox->ItemIndex<ResultListBox->Count;
}

//---------------------------------------------------------------------------
//このファイルの内容を表示
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::ViewFileActionExecute(TObject *Sender)
{
	int item_idx = ResultListBox->ItemIndex;
	if (item_idx>=0 && item_idx<ResultListBox->Count) {
		TMatch mt = ResultLineRegex().Match(ResultListBox->Items->Strings[item_idx]);
		if (mt.Success && mt.Groups.Count==6) {
			UnicodeString hash = get_tkn(mt.Groups.Item[1].Value, L":");
			UnicodeString fnam = mt.Groups.Item[2].Value + mt.Groups.Item[3].Value;
			int idx = mt.Groups.Item[4].Value.ToIntDef(1) - 1;

			auto o_lst = std::make_unique<TStringList>();
			bool ok = false;
			if (hash.IsEmpty()) {
				fnam = IncludeTrailingPathDelimiter(WorkDir) + slash_to_yen(fnam);
				ok = load_text_ex(fnam, o_lst.get())!=0;
			}
			else {
				MsgHint->ShowMsgHint(L"ファイル抽出中...", this, col_bgHint);
				GitBusy = true;
				try {
					UnicodeString prm;
					prm.sprintf(L"cat-file -p %s:%s", hash.c_str(), fnam.c_str());
					DWORD exit_code = 0;
					ok = (GitShellExe(prm, WorkDir, o_lst.get(), &exit_code) && exit_code==0);
				}
				__finally {
					GitBusy = false;
					MsgHint->ReleaseHandle();
				}
			}

			if (ok) {
				GeneralInfoDlg->Caption     = UnicodeString().sprintf(L"ファイル内容 - %s", fnam.c_str());
				GeneralInfoDlg->FileName    = fnam;
				GeneralInfoDlg->isNonFile   = !hash.IsEmpty();
				GeneralInfoDlg->fromPopWnd  = true;
				GeneralInfoDlg->GenInfoList->Assign(o_lst.get());
				GeneralInfoDlg->LineIndex   = idx;
				GeneralInfoDlg->ShowModal();
			}
		}
		else {
			beep_Warn();
		}
	}
 }
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::ViewFileActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Enabled = !GitBusy && ResultListBox->ItemIndex>=0
		&& ResultListBox->ItemIndex<ResultListBox->Count;
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::HiddenCanBtnClick(TObject *Sender)
{
	if (GitBusy) GitGrepAborted = true; else ModalResult = mrCancel;
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	KeyHandled = true;
	do {
		if (!FindComboBox->Focused() && contained_wd_i(KeysStr_ToKeywd, KeyStr)) {
			FindComboBox->SetFocus();	break;
		}
		if (!PathComboBox->Focused() && contained_wd_i(KeysStr_ToMask, KeyStr)) {
			PathComboBox->SetFocus();	break;
		}
		if (!ResultListBox->Focused()) {
			if (contained_wd_i(KeysStr_ToList, KeyStr) && ResultListBox->Count>0) {
				ResultListBox->SetFocus();	break;
			}
			if (SameText(KeyStr, KeyStr_RegEx)) {
				RegExCheckBox->Checked = !RegExCheckBox->Checked;	break;
			}
			else if (SameText(KeyStr, KeyStr_Case)) {
				CaseCheckBox->Checked = !CaseCheckBox->Checked;		break;
			}
			else if (SameText(KeyStr, KeyStr_Word)) {
				WordCheckBox->Checked = !WordCheckBox->Checked;		break;
			}
		}
		KeyHandled = false;
	} while (false);

	if (!KeyHandled) KeyHandled = SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_GIT) L"#GitGrep");
}
//---------------------------------------------------------------------------
void __fastcall TGitGrepForm::FormKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled) {
		KeyHandled = false;
		Key = 0;
	}
}
//---------------------------------------------------------------------------
