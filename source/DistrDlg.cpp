//----------------------------------------------------------------------//
// NyanFi																//
//  振り分けダイアログ													//
//----------------------------------------------------------------------//
#include "Global.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "DistrDlg.h"
#include <vector>

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TDistributionDlg *DistributionDlg = nullptr;

namespace {
class ProgressScope
{
private:
	SttProgressBar *Bar;
	bool Finished;

public:
	ProgressScope(SttProgressBar *bar, const _TCHAR *message)
		: Bar(bar), Finished(false)
	{
		Bar->Begin(message);
	}

	~ProgressScope()
	{
		if (!Finished) Bar->End(EmptyStr, 0);
	}

	void Finish(const UnicodeString &message)
	{
		Finished = true;
		Bar->End(message);
	}
};
}

//---------------------------------------------------------------------------
//プレビュー一覧ソート用比較関数
//---------------------------------------------------------------------------
//ファイル名
int __fastcall DistrCmp_Name(TStringList *List, int Index1, int Index2)
{
	UnicodeString name1 = get_dir_name(get_pre_tab(List->Strings[Index1]));
	UnicodeString name2 = get_dir_name(get_pre_tab(List->Strings[Index2]));
	return StrCmpLogicalW(name1.c_str(), name2.c_str());
}
//---------------------------------------------------------------------------
//振り分け先
int __fastcall DistrCmp_Dest(TStringList *List, int Index1, int Index2)
{
	UnicodeString dst1 = get_post_tab(List->Strings[Index1]);
	UnicodeString dst2 = get_post_tab(List->Strings[Index2]);
	return SameText(dst1, dst2)?
		DistrCmp_Name(List, Index1, Index2) : StrCmpLogicalW(dst1.c_str(), dst2.c_str());
}

//---------------------------------------------------------------------------
// TDistributionDlg クラス
//---------------------------------------------------------------------------
__fastcall TDistributionDlg::TDistributionDlg(TComponent* Owner)
	: TForm(Owner),
	ItemList(nullptr),
	DistrList(nullptr),
	  RegTitleWidth(0),
	  RegMaskWidth(0)
{
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	DistrDirEdit->Tag = EDTAG_DST_FMT;

	ItemListOwner  = std::make_unique<TStringList>();
	DistrListOwner = std::make_unique<TStringList>();
	ItemList  = ItemListOwner.get();
	DistrList = DistrListOwner.get();

	set_ComboBoxText(SameNameComboBox,
		L"強制上書き\n"
		L"最新なら上書き\n"
		L"スキップ\n"
		L"自動的に名前を変更\n");

	SttPrgBar = std::make_unique<SttProgressBar>(StatusBar1, 2);
	SttPrgBar->MsgIndex = 1;
	ImmediateExe = false;
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	UnicodeString tit = L"振り分け - ";

	//登録ファイルがあればそれを読み込む
	RegEnabled = false;
	DistrFile = to_absolute_name(IniFile->ReadStrGen(L"DistrDlgFileName",	DISTR_FILE));
	if (file_exists(DistrFile)) {
		if (!LoadDistrFile()) DistrDefList->Clear();
		tit += ExtractFileName(DistrFile);
	}
	else {
		//登録ファイルがない場合、二重起動側では現時点のINIファイルから取得
		if (!IsPrimary) {
			auto tmp_ini_file = std::make_unique<UsrIniFile>(IniFile->FileName);
			DistrDefList->Clear();
			tmp_ini_file->LoadListItems(L"DistrDefList", DistrDefList, 200, false);
			RegEnabled = false;
		}
		else {
			RegEnabled = true;
		}
		tit += ExtractFileName(IniFile->FileName);
	}

	Caption = tit;
	ListListBox->Clear();

	MainPanel->Height			 = IniFile->ReadScaledIntGen( L"DistrDlgPanelHeight", 260, this);
	ListListBox->Width			 = IniFile->ReadScaledIntGen( L"DistrDlgPrvLstWidth", 150, this);
	int copy_mode = IniFile->ReadIntGen(L"DistrDlgCopyMode");
	SameNameComboBox->ItemIndex  = std::min(std::max(copy_mode, 0), SameNameComboBox->Items->Count - 1);
	CreDistrDirCheckBox->Checked = IniFile->ReadBoolGen(L"DistrDlgCreDir",	true);
	GroupCheckAction->Checked	 = IniFile->ReadBoolGen(L"DistrDlgGroupChek");
	PrvListAction->Checked		 = IniFile->ReadBoolGen(L"DistrDlgPrvLstFile");

	set_ListBoxItemHi(RegListBox);
	set_ListBoxItemHi(ListListBox);
	set_ListBoxItemHi(PrvListBox);

	PrvSplitter->Color	= get_SplitterCol();
	ListSplitter->Color = get_SplitterCol();

	SttPrgBar->BgColor  = col_bgPrgBar;
	SttPrgBar->BarColor = col_fgPrgBar;

	ListListBox->Visible  = false;
	ListSplitter->Visible = false;
	if (PrvListAction->Checked) {
		ListSplitter->Visible = true;
		ListSplitter->Align   = alLeft;
		ListListBox->Visible  = true;
		ListSplitter->Align   = alRight;
	}

	InitializeListHeader(PrvListHeader, L"ファイル名|振り分け先");
	int header_width = IniFile->ReadScaledIntGen(L"DistrDlgPrvHdrW0", 300, this);
	PrvListHeader->Sections->Items[0]->Width = std::min(std::max(header_width, 0), ClientWidth);
	PrvListHeader->Sections->Items[1]->Width =
		std::max(ClientWidth - PrvListHeader->Sections->Items[0]->Width, 0);
	PrvSortMode = std::min(std::max(IniFile->ReadIntGen(L"DistrDlgSortMode"), 0), 1);
	LastDistDir = IniFile->ReadStrGen(L"DistrDlgLastDir",	CurPathName);

	AssignScaledFont(StatusBar1, SttBarFont);

	UserModule->InitializeListBox(RegListBox);
	AssignRegListBox();

	if (!ImmediateExe) IsMove = false;

	if (TitleEdit->Text.IsEmpty()) TitleEdit->SetFocus();

	SkipCount = 0;

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::WmFormShowed(TMessage &msg)
{
	if (!Visible) return;

	Repaint();
	UpdatePreview();

	//直ちに実行
	if (ImmediateExe) {
		ImmediateExe = false;
		ModalResult  = mrOk;
	}
}

//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	UserModule->UninitializeListBox();

	DistrDefList->Assign(RegListBox->Items);

	DistrMaskEdit->Text = EmptyStr;
	DistrDirEdit->Text	= EmptyStr;

	IniFile->SavePosInfo(this);

	IniFile->WriteScaledIntGen( L"DistrDlgPanelHeight",	MainPanel->Height, this);
	IniFile->WriteScaledIntGen( L"DistrDlgPrvLstWidth",	ListListBox->Width, this);
	IniFile->WriteIntGen( L"DistrDlgCopyMode",		SameNameComboBox);
	IniFile->WriteBoolGen(L"DistrDlgCreDir",		CreDistrDirCheckBox);
	IniFile->WriteBoolGen(L"DistrDlgGroupChek",		GroupCheckAction);
	IniFile->WriteBoolGen(L"DistrDlgPrvLstFile",	PrvListAction);
	IniFile->WriteScaledIntGen(L"DistrDlgPrvHdrW0",	PrvListHeader->Sections->Items[0]->Width, this);
	IniFile->WriteIntGen( L"DistrDlgSortMode",		PrvSortMode);
	IniFile->WriteStrGen( L"DistrDlgLastDir",		LastDistDir);

	//登録ファイルがあればそれを更新
	if (file_exists(DistrFile)) {
		if (RegEnabled) SaveDistrFile();
	}
	//登録ファイルがない場合、メイン側ではINIファイルに保存
	else if (IsPrimary) {
		SaveOptions();
		UpdateIniFile(IniFile);
	}
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FormResize(TObject *Sender)
{
	PrvListHeader->Sections->Items[1]->Width =
		std::max(ClientWidth - PrvListHeader->Sections->Items[0]->Width, 0);
	PrvListBox->Invalidate();
}

//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
//ステータスバーの描画
//---------------------------------------------------------------------------
//登録内容をリストボックスに割り当て
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::AssignRegListBox()
{
	TCheckListBox *lp = RegListBox;
	lp->Tag = RegEnabled? 0 : LBTAG_OPT_INHI;
	lp->Items->Assign(DistrDefList);
	for (int i=0; i<lp->Count; i++) {
		//タイトル,有効,マスク,振り分け先
		lp->Checked[i] = equal_1(get_csv_item(lp->Items->Strings[i], 1));
	}
	lp->ItemIndex = -1;
	UpdateRegColumnWidths();
}

//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::UpdateRegColumnWidths()
{
	TCheckListBox *lp = RegListBox;
	TCanvas *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);

	RegTitleWidth = SCALED_THIS(50);
	RegMaskWidth = SCALED_THIS(100);
	for (int i=0; i<lp->Count; i++) {
		TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[i], DISTRLS_CSVITMCNT, true);
		RegTitleWidth = std::max(cv->TextWidth(itm_buf[0]), RegTitleWidth);
		if (!starts_AT(itm_buf[2]))
			RegMaskWidth = std::max(cv->TextWidth(itm_buf[2]), RegMaskWidth);
	}
}

//---------------------------------------------------------------------------
//振り分け登録ファイルの読み込み
//---------------------------------------------------------------------------
bool __fastcall TDistributionDlg::LoadDistrFile()
{
	auto distr_file = std::make_unique<UsrIniFile>(DistrFile);
	if (distr_file->SectionList->Count==1 && distr_file->SectionExists(L"DistrDefList")) {
		DistrDefList->Clear();
		distr_file->LoadListItems(L"DistrDefList", DistrDefList, 200, false);
		RegEnabled = true;
		IniFile->WriteStrGen(L"DistrDlgFileName", to_relative_name(DistrFile));
		return true;
	}

	msgbox_ERR(L"不正な振り分け登録ファイルです。");
	return false;
}
//---------------------------------------------------------------------------
//振り分け登録ファイルの保存
//---------------------------------------------------------------------------
bool __fastcall TDistributionDlg::SaveDistrFile()
{
	auto distr_file = std::make_unique<UsrIniFile>(DistrFile);
	distr_file->SaveListItems(L"DistrDefList", DistrDefList, 200);
	if (distr_file->UpdateFile()) return true;

	msgbox_ERR(USTR_FaildSave);
	return false;
}

//---------------------------------------------------------------------------
//プレビューのヘッダ
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::PrvListHeaderDrawSection(THeaderControl *HeaderControl,
	THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	draw_SortHeader(HeaderControl, Section, Rect, (Section->Index==PrvSortMode)?  1 : 0, true);
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::PrvListHeaderSectionResize(THeaderControl *HeaderControl,
	THeaderSection *Section)
{
	PrvListHeader->Sections->Items[1]->Width =
		std::max(ClientWidth - PrvListHeader->Sections->Items[0]->Width, 0);
	PrvListBox->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::PrvListHeaderSectionClick(THeaderControl *HeaderControl,
		THeaderSection *Section)
{
	if (Section==nullptr || Section->Index<0 || Section->Index>1) return;
	PrvSortMode = Section->Index;
	PrvListHeader->Invalidate();
	DistrList->CustomSort((PrvSortMode==1)? DistrCmp_Dest : DistrCmp_Name);
	PrvListBox->Invalidate();
}

//---------------------------------------------------------------------------
//プレビュー表示の更新
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::UpdatePreview(bool upd)
{
	SkipCount = 0;

	StatusBar1->Panels->Items[0]->Text =
		UnicodeString().sprintf(L"登録:%u/%u", get_CheckListCount(RegListBox), RegListBox->Count);

	if (!upd) return;

	struct def_rec {
		UnicodeString mask;
		UnicodeString dnam;
		bool is_regex;
	};

	UnicodeString tmp;

	ProgressScope progress(SttPrgBar.get(), L"検索中...");

	//適用ルールの抽出
	TCheckListBox *cp = RegListBox;
	std::vector<def_rec> def_list;
	for (int i=0; i<cp->Count; i++) {
		if (!cp->Checked[i]) continue;
		TStringDynArray itm_buf = get_csv_array(cp->Items->Strings[i], DISTRLS_CSVITMCNT, true);
		UnicodeString mask = itm_buf[2];
		UnicodeString dnam = itm_buf[3];
		//リストファイル
		if (remove_top_AT(mask)) {
			auto fbuf = std::make_unique<TStringList>();
			if (load_text_ex(to_absolute_name(mask), fbuf.get())==0) continue;
			for (int j=0; j<fbuf->Count; j++) {
				TStringDynArray l_buf = split_strings_tab(fbuf->Strings[j]);
				if (l_buf.Length!=2) continue;
				UnicodeString l_mask = l_buf[0];
				UnicodeString l_dnam = l_buf[1];
				if (!l_mask.IsEmpty() && !l_dnam.IsEmpty()) {
					bool is_regex = is_regex_slash(l_mask);
					if (is_regex) {
						l_mask = exclude_top_end(l_mask);
						if (!chk_RegExPtn(l_mask)) continue;
					}
					def_list.push_back(def_rec{l_mask, l_dnam, is_regex});
				}
			}
		}
		//通常項目
		else {
			bool is_regex = is_regex_slash(mask);
			if (is_regex) {
				mask = exclude_top_end(mask);
				if (!chk_RegExPtn(mask)) continue;
			}
			def_list.push_back(def_rec{mask, dnam, is_regex});
		}
	}

	//リストをクリア
	TListBox *lp = PrvListBox;
	lp->Count = 0;
	TStringList *lst = DistrList;
	lst->Clear();

	int m_cnt = 0;
	int f_cnt = 0;
	int d_cnt = 0;
	TRegExOptions opt; opt << roIgnoreCase;
	for (int i=0; i<ItemList->Count; i++) {
		SttPrgBar->SetPosI(i, ItemList->Count);

		UnicodeString fnam = ItemList->Strings[i];
		UnicodeString pnam = ExtractFilePath(fnam);
		UnicodeString nnam = get_dir_name(fnam);

		for (const auto &def : def_list) {
			UnicodeString dnam = def.dnam;
			//正規表現
			if (def.is_regex) {
				TMatch mt = TRegEx::Match(nnam, def.mask, opt);
				if (!mt.Success) continue;
				//\1,\2...を置換
				// \1 が \10 の一部に先に一致しないよう、大きい番号から置換する
				for (int k=mt.Groups.Count - 1; k>=1; k--) {
					if (mt.Groups.Item[k].Success) {
						dnam = ReplaceStr(dnam, tmp.sprintf(L"\\%u", k), mt.Groups.Item[k].Value);
					}
				}
			}
			//マスクマッチ
			else if (!str_match(def.mask, nnam)) {
				continue;
			}

			dnam = format_FileName(dnam, ExcludeTrailingPathDelimiter(fnam));
			lst->Add(tmp.sprintf(L"%s\t%s", fnam.c_str(), dnam.c_str()));
			UnicodeString anam = IncludeTrailingPathDelimiter(dnam.IsEmpty()? OppPath : to_absolute_name(dnam, OppPath));
			m_cnt++;
			if (SameText(pnam, anam) || (!CreDistrDirCheckBox->Checked && !dir_exists(anam)))
				SkipCount++;
			else if (ends_PathDlmtr(fnam))
				d_cnt++;
			else
				f_cnt++;
			break;
		}
	}

	//ソート状態を維持してリストボックスに割り当て(仮想)
	lst->CustomSort((PrvSortMode==1)? DistrCmp_Dest : DistrCmp_Name);
	lp->Count = lst->Count;

	//状態表示
	tmp.sprintf(L"マッチ:%u/%u (%u Dirs/ %u Files", m_cnt, ItemList->Count, d_cnt, f_cnt);
	if (SkipCount>0) tmp.cat_sprintf(L"  Skip:%u", SkipCount);
	tmp += L")";
	progress.Finish(tmp);
}

//---------------------------------------------------------------------------
//振り分け定義リストの描画
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::RegListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TCheckListBox *lp = (TCheckListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;
	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);

	TStringDynArray cur_buf = get_csv_array(lp->Items->Strings[Index], DISTRLS_CSVITMCNT, true);

	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);

	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + get_TopMargin(cv);
	cv->Font->Color = get_TextColor(State.Contains(odSelected));
	cv->TextOut(xp, yp, cur_buf[0]);	xp += RegTitleWidth + SCALED_THIS(8);
	cv->TextOut(xp, yp, cur_buf[2]);	xp += RegMaskWidth + SCALED_THIS(4);
	if (!starts_AT(cur_buf[2])) {
		out_Text(cv, xp, yp, L"→");	xp += cv->TextWidth(L"→") + SCALED_THIS(4);
		cv->TextOut(xp, yp, cur_buf[3]);
	}
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::RegListBoxClickCheck(TObject *Sender)
{
	//チェック状態を反映
	TCheckListBox *lp = RegListBox;
	int idx = lp->ItemIndex;
	if (idx>=0 && idx<lp->Count) {
		UpdateListItem(idx);
		//同一タイトルを同時にチェック
		if (GroupCheckAction->Checked) {
			TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[idx], DISTRLS_CSVITMCNT, true);
			UnicodeString tit = itm_buf[0];
			for (int i=0; i<lp->Count; i++) {
				if (i==idx) continue;
				itm_buf = get_csv_array(lp->Items->Strings[i], DISTRLS_CSVITMCNT, true);
				if (SameStr(itm_buf[0], tit)) {
					lp->Checked[i] = lp->Checked[idx];
					UpdateListItem(i);
				}
			}
		}
	}

	UpdatePreview();
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::RegListBoxClick(TObject *Sender)
{
	TCheckListBox *cp = RegListBox;
	int idx = cp->ItemIndex;
	if (idx>=0 && idx<cp->Count) {
		TStringDynArray itm_buf = get_csv_array(cp->Items->Strings[idx], DISTRLS_CSVITMCNT, true);
		TitleEdit->Text 	= itm_buf[0];
		DistrMaskEdit->Text = itm_buf[2];
		DistrDirEdit->Text	= itm_buf[3];

		//リストファイルのプレビュー
		TListBox *lp = ListListBox;
		lp->Clear();
		if (lp->Visible) {
			UnicodeString lnam = DistrMaskEdit->Text;
			if (remove_top_AT(lnam)) {
				try {
					lnam = to_absolute_name(lnam);
					if (file_exists(lnam)) {
						auto fbuf = std::make_unique<TStringList>();
						if (load_text_ex(lnam, fbuf.get())!=0) {
							lp->Items->Assign(fbuf.get());
							int ok_cnt = 0;
							int ng_cnt = 0;
							for (int i=0; i<fbuf->Count; i++) {
								UnicodeString lbuf = fbuf->Strings[i];
								if (lbuf.IsEmpty()) continue;
								if (split_strings_tab(lbuf).Length==2) ok_cnt++; else ng_cnt++;
							}
							if (ng_cnt>0)
								TextAbort(L"リストファイルの書式が間違っています。\n"
										  L"マスク/パターンと振り分け先をタブで区切って記述してください。");
							else if (ok_cnt==0)
								TextAbort(L"リストファイルに有効な登録内容がありません。");
						}
						else UserAbort(USTR_FaildLoad);
					}
					else throw EAbort(LoadUsrMsg(USTR_NotFound, L"リストファイル"));
				}
				catch (EAbort &e) {
					lp->EndDrag(false);
					msgbox_ERR(e.Message);
				}
			}
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::RegListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TListBox *lp = (TListBox*)Sender;
	UnicodeString KeyStr = get_KeyStr(Key, Shift);	if (KeyStr.IsEmpty()) return;
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);
	if (cmd_F.IsEmpty()) cmd_F = get_CsrKeyCmd(KeyStr);

	int last_idx = lp->ItemIndex;
	bool handled = true;
	if		(ExeCmdListBox(lp, cmd_F))				;
	else if (SameText(cmd_F, L"FileEdit"))			EditListAction->Execute();
	else if (equal_DEL(KeyStr)) 					DelRegAction->Execute();
	else if (UserModule->ListBoxOpeItem(KeyStr))	;
	else if (ListListBox->Visible && is_ToRightOpe(KeyStr, cmd_F))
													ListListBox->SetFocus();
	else handled = false;

	if (last_idx!=lp->ItemIndex) RegListBoxClick(NULL);

	if (!is_DialogKey(Key) || handled) Key = 0;
}

//---------------------------------------------------------------------------
//リストファイルのプレビューを描画
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::ListListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;
	TCanvas  *cv = lp->Canvas;

	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);

	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + get_TopMargin(cv);
	UnicodeString lbuf = lp->Items->Strings[Index];
	cv->Font->Color = get_TextColor(State.Contains(odSelected));
	if (!lbuf.IsEmpty() && (split_strings_tab(lbuf).Length!=2)) cv->Font->Color = col_Error;
	TabCrTextOut(lbuf, cv, xp, yp, cv->Font->Color);
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::ListListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TListBox *lp = (TListBox*)Sender;
	UnicodeString KeyStr = get_KeyStr(Key, Shift);	if (KeyStr.IsEmpty()) return;
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);
	if (cmd_F.IsEmpty()) cmd_F = get_CsrKeyCmd(KeyStr);

	bool handled = true;
	if		(ExeCmdListBox(lp, cmd_F))		;
	else if (SameText(cmd_F, L"FileEdit"))	EditListAction->Execute();
	else if (is_ToLeftOpe(KeyStr, cmd_F))	RegListBox->SetFocus();
	else handled = false;

	if (!is_DialogKey(Key) || handled) Key = 0;
}

//---------------------------------------------------------------------------
//プレビューの描画
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::PrvListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;
	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);
	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + get_TopMargin(cv);

	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);

	UnicodeString lbuf = lp->Items->Strings[Index];
	UnicodeString fnam = split_pre_tab(lbuf);
	UnicodeString pnam = ExtractFilePath(fnam);
	fnam = ends_PathDlmtr(fnam)? IncludeTrailingPathDelimiter(get_dir_name(fnam)) : ExtractFileName(fnam);
	UnicodeString dnam = lbuf;
	UnicodeString anam = IncludeTrailingPathDelimiter(dnam.IsEmpty()? OppPath : to_absolute_name(dnam, OppPath));

	THeaderSections *sp = PrvListHeader->Sections;
	int wd = sp->Items[0]->Width;
	cv->TextOut(xp, yp, minimize_str(fnam, cv, wd, OmitEndOfName));
	xp += wd + SCALED_THIS(4);
	out_Text(cv, xp, yp, L"→");
	xp += cv->TextWidth(L"→") + SCALED_THIS(4);

	cv->Font->Color = (SameText(pnam, anam) || (!CreDistrDirCheckBox->Checked && !dir_exists(anam)))? col_Error : get_TextColor();
	cv->TextOut(xp, yp, yen_to_delimiter(dnam));
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::PrvListBoxData(TWinControl *Control, int Index, UnicodeString &Data)
{
	Data = (Index>=0 && Index<DistrList->Count)? DistrList->Strings[Index] : EmptyStr;
}

//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::PrvListBoxDblClick(TObject *Sender)
{
	//該当する登録項目を検索
	UnicodeString nnam = get_dir_name(get_pre_tab(ListBoxGetStr(PrvListBox)));
	if (!nnam.IsEmpty()) {
		TCheckListBox *cp = RegListBox;
		cp->ItemIndex = -1;
		for (int i=0; i<cp->Count && cp->ItemIndex==-1; i++) {
			if (!cp->Checked[i]) continue;
			UnicodeString mask = get_csv_item(cp->Items->Strings[i], 2);
			//リストファイル
			if (remove_top_AT(mask)) {
				UnicodeString lnam = to_absolute_name(mask);
				auto fbuf = std::make_unique<TStringList>();
				if (load_text_ex(lnam, fbuf.get())!=0) {
					for (int j=0; j<fbuf->Count; j++) {
						TStringDynArray l_buf = split_strings_tab(fbuf->Strings[j]);
						if (l_buf.Length==2 && MatchRegMask(l_buf[0], nnam)) {
							cp->ItemIndex = i;
							RegListBoxClick(NULL);
							if (ListListBox->Visible) ListListBox->ItemIndex = j;
							break;
						}
					}
				}
			}
			//通常項目
			else if (MatchRegMask(mask, nnam)) {
				cp->ItemIndex = i;
				RegListBoxClick(NULL);
			}
		}
	}
}
//---------------------------------------------------------------------------
//ファイル名がマスクにマッチするか?
//---------------------------------------------------------------------------
bool __fastcall TDistributionDlg::MatchRegMask(
	UnicodeString mask,		//マスク
	const UnicodeString &nnam)	//ファイル名
{
	if (is_regex_slash(mask)) {
		mask = exclude_top_end(mask);
		if (!chk_RegExPtn(mask)) return false;
		TRegExOptions opt; opt << roIgnoreCase;
		return TRegEx::Match(nnam, mask, opt).Success;
	}

	return str_match(mask, nnam);
}

//---------------------------------------------------------------------------
//チェック状態をデータに反映
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::UpdateListItem(int idx)
{
	TCheckListBox *lp = RegListBox;
	if (idx<0 || idx>=lp->Count) return;
	TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[idx], DISTRLS_CSVITMCNT, true);
	itm_buf[1].sprintf(L"%s", lp->Checked[idx]? L"1" : L"0");
	lp->Items->Strings[idx] = make_csv_rec_str(itm_buf);
}

//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::CheckBtnClick(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	int chk_cnt = get_CheckListCount(lp);
	for (int i=0; i<lp->Count; i++) {
		lp->Checked[i] = (chk_cnt==0);
		UpdateListItem(i);
	}
	UpdatePreview();
}

//---------------------------------------------------------------------------
//登録項目文字列を作成
//---------------------------------------------------------------------------
UnicodeString __fastcall TDistributionDlg::MakeRegItem(int idx)
{
	bool checked = (idx>=0 && idx<RegListBox->Count && RegListBox->Checked[idx]);
	return (UnicodeString().cat_sprintf(L"%s,\"%u\",%s,%s",
				make_csv_str(TitleEdit->Text).c_str(),
				(checked? 1 : 0),
				make_csv_str(DistrMaskEdit->Text).c_str(),
				make_csv_str(!starts_AT(DistrMaskEdit->Text)? DistrDirEdit->Text : EmptyStr).c_str()));
}

//---------------------------------------------------------------------------
//登録
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::AddRegActionExecute(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	UnicodeString dnam = starts_AT(DistrMaskEdit->Text)? EmptyStr : DistrDirEdit->Text;
	bool found = false;
	for (int i=0; i<lp->Count && !found; i++) {
		TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[i], DISTRLS_CSVITMCNT, true);
		found = (SameText(DistrMaskEdit->Text, itm_buf[2]) && SameText(dnam, itm_buf[3]));
	}
	if (!found) {
		lp->ItemIndex = lp->Items->Add(MakeRegItem());
		UpdateRegColumnWidths();
		UpdatePreview();
	}
	else {
		msgbox_WARN(LoadUsrMsg(USTR_Registered));
	}
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::AddRegActionUpdate(TObject *Sender)
{
	UnicodeString mask = DistrMaskEdit->Text;
	bool regex_ng = (is_regex_slash(mask) && !chk_RegExPtn(exclude_top_end(mask)));
	bool is_lstfl = starts_AT(mask);
	bool lstfl_ng = is_lstfl? !file_exists(to_absolute_name(get_tkn_r(mask, '@'))) : false;

	ErrMarkList->SetErrFrame(this, DistrMaskEdit, regex_ng || lstfl_ng);

	DistrMaskEdit->Tag	  = EDTAG_RGEX_V|EDTAG_RGEX_E;
	DistrDirEdit->Enabled = !is_lstfl;
	RefDirButton->Enabled = !is_lstfl;

	((TAction*)Sender)->Enabled =
		(RegEnabled && !TitleEdit->Text.IsEmpty() && !mask.IsEmpty() && !regex_ng && !lstfl_ng && RegListBox->Count<200);	//***
}
//---------------------------------------------------------------------------
//変更
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::ChgRegActionExecute(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	int idx = lp->ItemIndex;
	if (idx>=0 && idx<lp->Count) {
		lp->Items->Strings[idx] = MakeRegItem(idx);
		UpdateRegColumnWidths();
		UpdatePreview(lp->Checked[idx]);
	}
}
//---------------------------------------------------------------------------
//削除
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::DelRegActionExecute(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	int idx = lp->ItemIndex;
	if (idx>=0 && idx<lp->Count) {
		bool is_chk = lp->Checked[idx];
		delete_ListItem(RegListBox);
		UpdateRegColumnWidths();
		if (is_chk) RegListBoxClick(NULL);
		UpdatePreview(is_chk);
	}
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::ChgRegActionUpdate(TObject *Sender)
{
	UnicodeString mask = DistrMaskEdit->Text;
	bool regex_ng = (is_regex_slash(mask) && !chk_RegExPtn(exclude_top_end(mask)));
	bool is_lstfl = starts_AT(mask);
	bool lstfl_ng = is_lstfl? !file_exists(to_absolute_name(get_tkn_r(mask, '@'))) : false;

	((TAction*)Sender)->Enabled = (RegEnabled && RegListBox->ItemIndex>=0
		&& RegListBox->ItemIndex<RegListBox->Count
		&& !TitleEdit->Text.IsEmpty() && !mask.IsEmpty() && !regex_ng && !lstfl_ng);
}

//---------------------------------------------------------------------------
//リストファイルの編集
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::EditListActionExecute(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	int idx = lp->ItemIndex;
	if (idx>=0 && idx<lp->Count) {
		TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[idx], DISTRLS_CSVITMCNT, true);
		UnicodeString lnam = itm_buf[2];
		if (remove_top_AT(lnam)) {
			lnam = to_absolute_name(lnam);
			if (file_exists(lnam)) {
				int line = ListListBox->Focused()? std::max(ListListBox->ItemIndex + 1, 1) : 1;
				open_by_TextEditor(lnam, line);
			}
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::EditListActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	TCheckListBox *lp = RegListBox;
	int idx = lp->ItemIndex;
	ap->Enabled = (idx>=0 && idx<lp->Count);
	if (ap->Enabled) {
		TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[idx], DISTRLS_CSVITMCNT, true);
		UnicodeString lnam = itm_buf[2];
		ap->Enabled = remove_top_AT(lnam)? file_exists(to_absolute_name(lnam)) : false;
	}
}
//---------------------------------------------------------------------------
//リストファイルの参照
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::RefListBtnClick(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"リストファイルの指定", F_FILTER_TXT, NULL);
	UnicodeString fnam;
	if (UserModule->OpenDlgToStr(fnam, true)) {
		DistrMaskEdit->Text = L"@" + fnam;
		DistrDirEdit->Text	= EmptyStr;
	}
}
//---------------------------------------------------------------------------
//振り分け先の参照
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::RefDirButtonClick(TObject *Sender)
{
	if (UserModule->SelectDirEx(L"振り分け先", LastDistDir))
		DistrDirEdit->Text = ReplaceStr(ExcludeTrailingPathDelimiter(LastDistDir), L"\\", L"\\\\");
}

//---------------------------------------------------------------------------
//登録項目の検索
//---------------------------------------------------------------------------
bool __fastcall TDistributionDlg::MatchRegItem(int idx)
{
	bool found = false;
	TCheckListBox *lp = RegListBox;
	UnicodeString kwd = FindEdit->Text;
	if (!kwd.IsEmpty() && idx>=0 && idx<lp->Count) {
		TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[idx], DISTRLS_CSVITMCNT, true);
		found = (pos_i(kwd, itm_buf[0])>0 || pos_i(kwd, itm_buf[2])>0 || pos_i(kwd, itm_buf[3])>0);
	}
	return found;
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FindEditChange(TObject *Sender)
{
	int idx = -1;
	if (!FindEdit->Text.IsEmpty()) for (int i=0; i<RegListBox->Count && idx==-1; i++) if (MatchRegItem(i)) idx = i;
	RegListBox->ItemIndex = idx;
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FindEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (!Shift.Empty()) return;

	if		(Key==VK_UP)	{ FindUpAction->Execute();		Key = 0; }
	else if (Key==VK_DOWN)	{ FindDownAction->Execute();	Key = 0; }
}
//---------------------------------------------------------------------------
//下方向に検索
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FindDownActionExecute(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	if (!FindEdit->Text.IsEmpty() && lp->Count>0) {
		int i0 = (lp->ItemIndex!=-1)? lp->ItemIndex : 0;
		if (MatchRegItem(i0)) i0++;
		int idx = -1;
		for (int i=i0; i<lp->Count && idx==-1; i++) if (MatchRegItem(i)) idx = i;
		if (idx!=-1) lp->ItemIndex = idx; else beep_Warn();
	}
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FindDownActionUpdate(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	int idx = -1;
	for (int i=lp->Count-1; i>=0 && idx==-1; i--) if (MatchRegItem(i)) idx = i;
	((TAction*)Sender)->Enabled = (idx!=-1 && idx>lp->ItemIndex);
}
//---------------------------------------------------------------------------
//上方向に検索
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FindUpActionExecute(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	if (!FindEdit->Text.IsEmpty() && lp->ItemIndex>0) {
		int i0 = lp->ItemIndex;
		if (MatchRegItem(i0)) i0--;
		int idx = -1;
		for (int i=i0; i>=0 && idx==-1; i--) if (MatchRegItem(i)) idx = i;
		if (idx!=-1) lp->ItemIndex = idx; else beep_Warn();
	}
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::FindUpActionUpdate(TObject *Sender)
{
	TCheckListBox *lp = RegListBox;
	int idx = -1;
	for (int i=0; i<lp->Count && idx==-1; i++) if (MatchRegItem(i)) idx = i;
	((TAction*)Sender)->Enabled = (idx!=-1 && idx<lp->ItemIndex);
}

//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::CreDistrDirCheckBoxClick(TObject *Sender)
{
	UpdatePreview();
}

//---------------------------------------------------------------------------
//コピー開始
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::ExeCopyActionExecute(TObject *Sender)
{
	if (msgbox_Sure(L"振り分け(コピー)を開始しますか?", SureCopy)) {
		IsMove		= false;
		ModalResult = mrOk;
	}
}
//---------------------------------------------------------------------------
//移動開始
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::ExeMoveActionExecute(TObject *Sender)
{
	if (msgbox_Sure(L"振り分け(移動)を開始しますか?", SureMove)) {
		IsMove		= true;
		ModalResult = mrOk;
	}
}
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::ExeActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (PrvListBox->Count>0 && PrvListBox->Count>SkipCount);
}

//---------------------------------------------------------------------------
//振り分け登録ファイルを作成
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::MakeFileActionExecute(TObject *Sender)
{
	UserModule->PrepareSaveDlg(L"振り分け登録ファイルの作成", F_FILTER_INI, DISTR_FILE);
	UnicodeString fnam = UserModule->SaveDlgExecute();
	if (!fnam.IsEmpty()) {
		UnicodeString old_file = DistrFile;
		DistrDefList->Assign(RegListBox->Items);
		DistrFile = fnam;
		if (SaveDistrFile()) {
			RegEnabled = true;
			RegListBox->Tag = 0;
			IniFile->WriteStrGen(L"DistrDlgFileName",	to_relative_name(DistrFile));
			Caption = L"振り分け - " + ExtractFileName(DistrFile);
			msgbox_OK(UnicodeString().sprintf(
				L"振り分け登録ファイル %s を作成しました。", ExtractFileName(DistrFile).c_str()));
		}
		else {
			DistrFile = old_file;
		}
	}
}
//---------------------------------------------------------------------------
//振り分け登録ファイルを選択
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::SelFileActionExecute(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"振り分け登録ファイルの選択", F_FILTER_INI, L"*.INI");
	UnicodeString fnam = UserModule->OpenDlgExecute();
	if (!fnam.IsEmpty()) {
		UnicodeString old_file = DistrFile;
		DistrFile = fnam;
		if (LoadDistrFile()) {
			Caption = L"振り分け - " + ExtractFileName(DistrFile);
			AssignRegListBox();
			UpdatePreview();
		}
		else {
			DistrFile = old_file;
		}
	}
}

//---------------------------------------------------------------------------
//同一タイトルを同時に設定
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::GroupCheckActionExecute(TObject *Sender)
{
	GroupCheckAction->Checked = !GroupCheckAction->Checked;
}

//---------------------------------------------------------------------------
//リストファイルのプレビューを表示
//---------------------------------------------------------------------------
void __fastcall TDistributionDlg::PrvListActionExecute(TObject *Sender)
{
	PrvListAction->Checked = !PrvListAction->Checked;
	if (PrvListAction->Checked) {
		ListSplitter->Visible = true;
		ListSplitter->Align   = alLeft;
		ListListBox->Visible  = true;
		ListSplitter->Align   = alRight;
		RegListBoxClick(NULL);
	}
	else {
		ListSplitter->Visible = false;
		ListListBox->Visible  = false;
	}
}
//---------------------------------------------------------------------------

