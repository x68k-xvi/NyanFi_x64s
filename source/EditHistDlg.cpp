//----------------------------------------------------------------------//
// NyanFi																//
//  最近編集/閲覧した/使ったファイル一覧								//
//  栞マーク一覧/ リポジトリ一覧/ ダイレクトタグジャンプ				//
//----------------------------------------------------------------------//
#include "usr_excmd.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "InpExDlg.h"
#include "FileInfDlg.h"
#include "MainFrm.h"
#include "EditHistDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TEditHistoryDlg *EditHistoryDlg;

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

struct EnabledRestorer
{
	explicit EnabledRestorer(TControl *control) : Control(control) {}

	~EnabledRestorer()
	{
		if (Control) Control->Enabled = true;
	}

	TControl *Control;
};
}

//---------------------------------------------------------------------------
__fastcall TEditHistoryDlg::TEditHistoryDlg(TComponent* Owner)
	: TForm(Owner),
	  DlgInitialized(false),
	  KeyHandled(false),
	  HistoryList(nullptr),
	  HistBufList(std::make_unique<TStringList>()),
	  MaxFextWd(0),
	  ListSortMode(0),
	  isView(false),
	  isRecent(false),
	  isMark(false),
	  isRepo(false),
	  isTags(false),
	  isTagPtn(false),
	  ToFilter(false),
	  TagJumpList(std::make_unique<TStringList>())
{
	for (int i=0; i<6; i++) ListSortOdr[i] = (i==2 || i==5)? -1 : 1;
}
//---------------------------------------------------------------------------
__fastcall TEditHistoryDlg::~TEditHistoryDlg()
{
	clear_FileList(HistBufList.get());
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FormCreate(TObject *Sender)
{
	GridScrPanel = std::make_unique<UsrScrollPanel>(GridPanel, EditHistGrid,
		USCRPNL_FLAG_P_WP | USCRPNL_FLAG_G_WP | USCRPNL_FLAG_HS);

	isView = isRecent = isMark = isRepo = isTags = isTagPtn = false;
	ToFilter   = false;
	KeyHandled = false;

	HistoryList = NULL;
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	DlgInitialized = false;

	TStringGrid *gp = EditHistGrid;
	InitializeListGrid(gp);

	IniFile->LoadPosInfo(this, DialogCenter,
		isRecent? L"RecentListDlg" : isMark? L"MarkListDlg" : isRepo? L"RepoListDlg" : isTags? L"TagJumpDlg" : L"");

	FilterEdit->Width = IniFile->ReadScaledIntGen(L"EditHistFilterWidth", 200, this);

	AssignScaledFont(StatusBar1, SttBarFont);
	StatusBar1->Panels->Items[0]->Width = StatusBar1->ClientWidth;
	StatusBar1->Visible = false;

	bool has_mode = (!isRecent && !isMark && !isRepo);
	OptMode0Action->Enabled = has_mode;
	OptMode0Action->Visible = has_mode;
	OptMode1Action->Enabled = has_mode;
	OptMode1Action->Visible = has_mode;
	OptMode2Action->Enabled = has_mode;
	OptMode2Action->Visible = has_mode;

	OpenAction->Enabled = isMark;
	OpenAction->Visible = isMark;
	MemoAction->Enabled = isMark;
	MemoAction->Visible = isMark;

	if (isRecent) {
		gp->Name = L"RecentListGrid";
		gp->ColCount = 5;
		IniFile->LoadGridColWidth(gp, 5, 24,200,50,120,200);
		ListSortMode   = IniFile->ReadIntGen(L"RecentListSortMode");
		ListSortOdr[0] = IniFile->ReadIntGen(L"RecentListSortOdr0",  1);
		ListSortOdr[1] = IniFile->ReadIntGen(L"RecentListSortOdr1",  1);
		ListSortOdr[2] = IniFile->ReadIntGen(L"RecentListSortOdr2", -1);
		ListSortOdr[3] = IniFile->ReadIntGen(L"RecentListSortOdr3",  1);
		ShowUsedTimeAction->Checked  = IniFile->ReadBoolGen(L"RecentListUsedTime", true);
		ShowStatusBarAction->Checked = IniFile->ReadBoolGen(L"RecentListSttBar",	  true);
	}
	else if (isMark) {
		gp->Name = L"MarkListGrid";
		gp->ColCount = 7;
		IniFile->LoadGridColWidth(gp, 7, 24,200,50,120,200,100,100);
		ListSortMode   = IniFile->ReadIntGen(L"MarkListSortMode");
		ListSortOdr[0] = IniFile->ReadIntGen(L"MarkListSortOdr0",  1);
		ListSortOdr[1] = IniFile->ReadIntGen(L"MarkListSortOdr1",  1);
		ListSortOdr[2] = IniFile->ReadIntGen(L"MarkListSortOdr2", -1);
		ListSortOdr[3] = IniFile->ReadIntGen(L"MarkListSortOdr3",  1);
		ListSortOdr[4] = IniFile->ReadIntGen(L"MarkListSortOdr4",  1);
		ListSortOdr[5] = IniFile->ReadIntGen(L"MarkListSortOdr5", -1);
		ShowStatusBarAction->Checked = IniFile->ReadBoolGen(L"MarkListSttBar",	true);
	}
	else if (isRepo) {
		gp->Name = L"RepoListGrid";
		gp->ColCount = 6;
		IniFile->LoadGridColWidth(gp, 6, 24,100,120,200,100,80);
		ListSortMode   = IniFile->ReadIntGen(L"RepoListSortMode");
		ListSortOdr[0] = IniFile->ReadIntGen(L"RepoListSortOdr0",  1);
		ListSortOdr[1] = IniFile->ReadIntGen(L"RepoListSortOdr1",  1);
		ListSortOdr[2] = IniFile->ReadIntGen(L"RepoListSortOdr2", -1);
		ListSortOdr[3] = IniFile->ReadIntGen(L"RepoListSortOdr3",  1);
		ListSortOdr[4] = IniFile->ReadIntGen(L"RepoListSortOdr4",  1);
		ShowStatusBarAction->Checked = IniFile->ReadBoolGen(L"RepoListSttBar",	true);
	}
	else if (isTags) {
		gp->Name = L"TagJumpGrid";
		gp->ColCount = 6;
		IniFile->LoadGridColWidth(gp, 6, 24,200,120,200,100,100);
	}
	else {
		gp->ColCount = 4;
		IniFile->LoadGridColWidth(gp, 4, 24,200,120,200);
		ShowStatusBarAction->Checked = IniFile->ReadBoolGen(L"EditHistSttBar",	 true);
	}

	if (isRecent || isMark || isRepo) {
		int max_sort_mode = isRecent? 3 : isMark? 5 : 4;
		if (ListSortMode<0 || ListSortMode>max_sort_mode) ListSortMode = 0;
		for (int i=0; i<=max_sort_mode; i++) {
			if (ListSortOdr[i]!=-1 && ListSortOdr[i]!=1)
				ListSortOdr[i] = (i==2 || i==5)? -1 : 1;
		}
	}
	gp->Name = L"EditHistGrid";

	StatusBar1->Visible = ShowStatusBarAction->Checked;
	OpeToolBar->Visible = (!isRecent && !isTags);
	if (OpeToolBar->Visible) {
		setup_ToolBar(OpeToolBar);
		if (StatusBar1->Visible) {
			OpeToolBar->Align = alTop;
			OpeToolBar->Align = alBottom;
		}
	}

	HelpContext = isTags? 83 : isMark? 70 : isRepo? 90 : 58;

	EditHistHeader->Style = (isRecent || isMark || isRepo)? hsButtons : hsFlat;
	OpenAction->Checked   = IniFile->ReadBoolGen(L"MarkListCnfOpen");

	int opt_mode = IniFile->ReadIntGen(L"EditHistOptMode");
	if		(opt_mode==2)	OptMode2Action->Checked = true;
	else if (opt_mode==1)	OptMode1Action->Checked = true;
	else					OptMode0Action->Checked = true;

	UnicodeString tit;
	EditHistHeader->Sections->Clear();
	if (isRecent) {
		tit = L"最近使ったファイル一覧";
		for (int i=0; i<gp->ColCount+1; i++) EditHistHeader->Sections->Add();
		InitializeListHeader(EditHistHeader, L" |名前|種類|更新日時|場所");
		EditHistGrid->PopupMenu = RecentPopupMenu;
	}
	else if (isMark) {
		tit = L"栞マーク一覧";
		for (int i=0; i<gp->ColCount+1; i++) EditHistHeader->Sections->Add();
		InitializeListHeader(EditHistHeader, L" |名前|種類|更新日時|場所|メモ|設定日時");
		EditHistGrid->PopupMenu = MarkPopupMenu;
	}
	else if (isRepo) {
		tit = L"リポジトリ一覧";
		for (int i=0; i<gp->ColCount+1; i++) EditHistHeader->Sections->Add();
		InitializeListHeader(EditHistHeader, L" |名前|.git/index 日時|場所|コミット|状態");
		EditHistGrid->PopupMenu = RepoPopupMenu;
	}
	else if (isTags) {
		tit.sprintf(L"ダイレクトタグジャンプ [%s] - %s", TagName.c_str(), (isView? L"閲覧" : L"編集"));
		for (int i=0; i<gp->ColCount+1; i++) EditHistHeader->Sections->Add();
		UnicodeString inam;
		if (TagJumpList->Count>0) {
			UnicodeString nptn = get_post_tab(get_post_tab(TagJumpList->Strings[0]));
			isTagPtn = (StartsStr(L'/', nptn) || StartsStr(L'?', nptn));
			inam = isTagPtn? L"パターン" : L"行番号";
		}
		UnicodeString hdr;
		hdr.sprintf(L" |名前|更新日時|場所|%s|備考", inam.c_str());
		InitializeListHeader(EditHistHeader, hdr.c_str());
		EditHistGrid->PopupMenu = NULL;
	}
	else {
		tit.sprintf(L"最近%sしたファイル一覧", isView? L"閲覧" : L"編集");
		for (int i=0; i<gp->ColCount+1; i++) EditHistHeader->Sections->Add();
		InitializeListHeader(EditHistHeader, L" |名前|更新日時|場所");
		EditHistGrid->PopupMenu = HistPopupMenu;
	}

	for (int i=0; i<EditHistHeader->Sections->Count; i++)
		EditHistHeader->Sections->Items[i]->Style = hsOwnerDraw;

	set_HeaderFromGrid(gp, EditHistHeader);
	set_UsrScrPanel(GridScrPanel.get());

	Caption = tit;

	set_MigemoAction(MigemoAction, L"EditHistMigemo");

	HistoryList = (isRecent || isMark || isRepo || isTags)? nullptr : isView? TextViewHistory : TextEditHistory;
	//存在しないファイルの履歴を削除
	if (HistoryList) {
		int i = 0;
		while (i<HistoryList->Count)
			if (!file_exists(get_csv_item(HistoryList->Strings[i], 0))) HistoryList->Delete(i); else i++;
	}
	DlgInitialized = true;
	UpdateActions();

	UpdateList();
	int row = isMark? IniFile->ReadIntGen(L"MarkListLastIdx") : 0;
	if (row<0) row = 0;
	if (row>=gp->RowCount) row = gp->RowCount - 1;
	gp->Row = row;
	GridScrPanel->UpdateKnob();
	SetSttBar();

	EditFileName = EmptyStr;
	CmdStr		 = EmptyStr;
	TagJumpInf	 = EmptyStr;

	((ToFilter && OpeToolBar->Visible)? (TWinControl*)FilterEdit : (TWinControl*)gp)->SetFocus();

	set_EditColor(FilterEdit, !ToFilter);
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	DlgInitialized = false;

	TStringGrid *gp = EditHistGrid;

	IniFile->SavePosInfo(this,
		isRecent? L"RecentListDlg" : isMark? L"MarkListDlg" : isRepo? L"RepoListDlg" : isTags? L"TagJumpDlg" : L"");

	if		(isRecent) gp->Name = L"RecentListGrid";
	else if (isMark)   gp->Name = L"MarkListGrid";
	else if (isRepo)   gp->Name = L"RepoListGrid";
	else if (isTags)   gp->Name = L"TagJumpGrid";
	IniFile->SaveGridColWidth(gp);
	gp->Name = L"EditHistGrid";

	if (isMark) IniFile->WriteIntGen(L"MarkListLastIdx",	gp->Row);

	IniFile->WriteBoolGen(L"EditHistMigemo",	MigemoAction);
	IniFile->WriteBoolGen(L"MarkListCnfOpen",	OpenAction);

	IniFile->WriteIntGen(L"EditHistOptMode",
							(OptMode2Action->Checked? 2 : OptMode1Action->Checked? 1 : 0));

	IniFile->WriteScaledIntGen(L"EditHistFilterWidth", FilterEdit->Width, this);

	if (isRecent) {
		IniFile->WriteIntGen(L"RecentListSortMode",	ListSortMode);
		IniFile->WriteIntGen(L"RecentListSortOdr0",	ListSortOdr[0]);
		IniFile->WriteIntGen(L"RecentListSortOdr1",	ListSortOdr[1]);
		IniFile->WriteIntGen(L"RecentListSortOdr2",	ListSortOdr[2]);
		IniFile->WriteIntGen(L"RecentListSortOdr3",	ListSortOdr[3]);
		IniFile->WriteBoolGen(L"RecentListUsedTime",ShowUsedTimeAction);
		IniFile->WriteBoolGen(L"RecentListSttBar",	ShowStatusBarAction);
	}
	else if (isMark) {
		IniFile->WriteIntGen(L"MarkListSortMode",	ListSortMode);
		IniFile->WriteIntGen(L"MarkListSortOdr0",	ListSortOdr[0]);
		IniFile->WriteIntGen(L"MarkListSortOdr1",	ListSortOdr[1]);
		IniFile->WriteIntGen(L"MarkListSortOdr2",	ListSortOdr[2]);
		IniFile->WriteIntGen(L"MarkListSortOdr3",	ListSortOdr[3]);
		IniFile->WriteIntGen(L"MarkListSortOdr4",	ListSortOdr[4]);
		IniFile->WriteIntGen(L"MarkListSortOdr5",	ListSortOdr[5]);
		IniFile->WriteBoolGen(L"MarkListSttBar",	ShowStatusBarAction);
	}
	else if (isRepo) {
		IniFile->WriteIntGen(L"RepoListSortMode",	ListSortMode);
		IniFile->WriteIntGen(L"RepoListSortOdr0",	ListSortOdr[0]);
		IniFile->WriteIntGen(L"RepoListSortOdr1",	ListSortOdr[1]);
		IniFile->WriteIntGen(L"RepoListSortOdr2",	ListSortOdr[2]);
		IniFile->WriteIntGen(L"RepoListSortOdr3",	ListSortOdr[3]);
		IniFile->WriteIntGen(L"RepoListSortOdr4",	ListSortOdr[4]);
		IniFile->WriteBoolGen(L"RepoListSttBar",	ShowStatusBarAction);
	}
	else if (!isTags) {
		IniFile->WriteBoolGen(L"EditHistSttBar",	ShowStatusBarAction);
	}

	clear_FileList(HistBufList.get());
	TagJumpList->Clear();
	isView = isRecent = isMark = isRepo = isTags = isTagPtn = false;
	ToFilter = false;
	HistoryList = NULL;
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FormResize(TObject *Sender)
{
	StatusBar1->Panels->Items[0]->Width = StatusBar1->ClientWidth;
}

//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
//ヘッダの描画
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::EditHistHeaderDrawSection(THeaderControl *HeaderControl,
	THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	int mk_mode = 0;
	if ((isRecent || isMark || isRepo)
		&& Section->Index>0 && Section->Index<EditHistGrid->ColCount)
	{
		int idx = Section->Index - 1;
		if (idx==ListSortMode) mk_mode = ListSortOdr[idx];
	}

	draw_SortHeader(HeaderControl, Section, Rect, mk_mode);
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::EditHistHeaderResize(TObject *Sender)
{
	set_HeaderFromGrid(EditHistGrid, EditHistHeader);
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::EditHistHeaderSectionResize(THeaderControl *HeaderControl,
	THeaderSection *Section)
{
	set_GridFromHeader(EditHistHeader, EditHistGrid);
	GridScrPanel->UpdateKnob();
}

//---------------------------------------------------------------------------
//ステータスバーの描画
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::StatusBar1DrawPanel(TStatusBar *StatusBar, TStatusPanel *Panel, const TRect &Rect)
{
	TCanvas *cv = StatusBar->Canvas;
	cv->Font->Assign(StatusBar->Font);
	cv->Brush->Color = TStyleManager::ActiveStyle->GetSystemColor(clBtnFace);
	TRect rc = Rect;
	cv->FillRect(rc);

	UnicodeString lbuf = Panel->Text;
	cv->Font->Color = TStyleManager::ActiveStyle->GetSystemColor(clBtnText);
	cv->TextOut(rc.Left + SCALED_THIS(2), rc.Top, split_pre_tab(lbuf));
	if (!lbuf.IsEmpty()) cv->TextOut(rc.Right - cv->TextWidth(lbuf) - SCALED_THIS(20), rc.Top, lbuf);
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::SetSttBar()
{
	if (!StatusBar1->Visible || !Enabled) return;

	UnicodeString stt_str;
	file_rec *cfp = get_CurFileRec();
	if (cfp) {
		if (cfp->inf_list->Count==0) GetFileInfList(cfp);
		NyanFiForm->SetSttBarInf(cfp, &stt_str);
	}
	StatusBar1->Panels->Items[0]->Text = stt_str;
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ShowStatusBarActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;
	StatusBar1->Visible = !StatusBar1->Visible;

	if (OpeToolBar->Visible && StatusBar1->Visible) {
		OpeToolBar->Align = alTop;
		OpeToolBar->Align = alBottom;
	}

	ShowStatusBarAction->Checked = StatusBar1->Visible;
	if (StatusBar1->Visible) SetSttBar();
}

//---------------------------------------------------------------------------
UnicodeString __fastcall TEditHistoryDlg::get_CurFileName()
{
	TStringGrid *gp = EditHistGrid;
	int idx = gp->Row;
	return (idx>=0 && idx<HistBufList->Count)? HistBufList->Strings[idx] : EmptyStr;
}
//---------------------------------------------------------------------------
file_rec * __fastcall TEditHistoryDlg::get_CurFileRec()
{
	TStringGrid *gp = EditHistGrid;
	int idx = gp->Row;
	return (idx>=0 && idx<HistBufList->Count)? (file_rec *) HistBufList->Objects[idx] : nullptr;
}

//---------------------------------------------------------------------------
//一覧内容の更新
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::UpdateList()
{
	if (!DlgInitialized) return;

	cursor_HourGlass();
	CursorRestorer cursor_restorer;

	UnicodeString cur_fnam = get_CurFileName();

	clear_FileList(HistBufList.get());

	UnicodeString ptn = OpeToolBar->Visible ? usr_Migemo->GetRegExPtn(MigemoAction->Checked, FilterEdit->Text)
										    : EmptyStr;
	TRegExOptions opt; opt << roIgnoreCase;

	//最近使ったファイル
	if (isRecent) {
		EditHistHeader->Sections->Items[3]->Text = ShowUsedTimeAction->Checked? L"使用日時" : L"更新日時";

		UnicodeString dnam = usr_SH->KnownGuidToPath(FOLDERID_Recent);
		if (!dnam.IsEmpty()) {
			auto lnk_lst = std::make_unique<TStringList>();
			auto unc_cache = std::make_unique<TStringList>();
			unc_cache->CaseSensitive = false;
			unc_cache->Sorted = true;
			unc_cache->Duplicates = System::Classes::dupIgnore;
			get_files(dnam, L"*.lnk", lnk_lst.get());
			for (int i=0; i<lnk_lst->Count; i++) {
				UnicodeString fnam = lnk_lst->Strings[i];
				UnicodeString lnam = usr_SH->get_LnkName(fnam);
				if (lnam.IsEmpty()) continue;
				if (StartsStr(L"::{", lnam)) continue;

				FileRecPtr fp(cre_new_file_rec());
				fp->f_name = lnam;
				fp->r_name = fnam;
				fp->p_name = ExtractFilePath(lnam);
				fp->n_name = ExtractFileName(lnam);
				fp->b_name = get_base_name(lnam);
				fp->f_ext  = get_extension(lnam);

				if (!NoCheckRecentUnc || !StartsStr(L"\\\\", fp->p_name)) {
					bool unc_ok = true;
					if (StartsStr(L"\\\\", fp->p_name)) {
						int idx = unc_cache->IndexOf(fp->p_name);
						if (idx!=-1) {
							unc_ok = (unc_cache->Objects[idx] != nullptr);
						}
						else {
							unc_ok = !is_InvalidUnc(fp->p_name) && NyanFiForm->CheckUncPath(fp->p_name);
							unc_cache->AddObject(fp->p_name,
								reinterpret_cast<TObject*>(static_cast<NativeInt>(unc_ok? 1 : 0)));
						}
					}

					WIN32_FILE_ATTRIBUTE_DATA fad = {};
					if (!unc_ok || !::GetFileAttributesEx(cv_ex_filename(lnam).c_str(),
						GetFileExInfoStandard, &fad) || (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
					{
						fp.reset();
					}
					else {
						FILETIME ft = fad.ftLastWriteTime;
						if (ShowUsedTimeAction->Checked) {
							WIN32_FILE_ATTRIBUTE_DATA lnk_fad = {};
							if (::GetFileAttributesEx(cv_ex_filename(fnam).c_str(),
								GetFileExInfoStandard, &lnk_fad)) ft = lnk_fad.ftLastWriteTime;
						}
						fp->f_time	 = utc_to_DateTime(&ft);
						fp->f_attr	 = fad.dwFileAttributes;
						fp->is_sym	 = (fp->f_attr & faSymLink);
						fp->attr_str = get_file_attr_str(fp->f_attr);
						fp->f_size	 = (static_cast<__int64>(fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
					}
				}
				else {		//NoCheckRecentUnc && StartsStr("\\\\", fp->p_name)
					if (fp->f_ext.IsEmpty()) {
						fp.reset();
					}
				}

				if (fp) {
					HistBufList->AddObject(fp->f_name, (TObject*)fp.get());
					fp.release();
				}
			}
		}

		SortItemList();
	}
	//栞マーク
	else if (isMark) {
		auto del_lst = std::make_unique<TStringList>();	//不在項目リスト
		for (int i=0; i<IniFile->MarkIdxList->Count; i++) {
			UnicodeString dnam = IniFile->MarkIdxList->Strings[i];
			if (!is_drive_accessible(dnam)) {
				//アクセスできないUNCパスは従来どおり削除対象とする
				if (StartsStr(L"\\\\", dnam)) {
					TStringList *klist = (TStringList*)(IniFile->MarkIdxList->Objects[i]);
					for (int k=0; k<klist->Count; k++) {
						UnicodeString fnam = get_pre_tab(klist->Strings[k]);
						del_lst->Add(ends_PathDlmtr(dnam)? dnam + fnam : dnam + L"/" + fnam);
					}
				}
				continue;
			}
			bool is_arc = !ends_PathDlmtr(dnam);	//アーカイブ
			TStringList *klist = (TStringList*)(IniFile->MarkIdxList->Objects[i]);
			int arc_exists = -1;	//フィルタ通過項目がある場合だけ確認
			for (int k=0; k<klist->Count; k++) {
				TStringDynArray sbuf = split_strings_tab(klist->Strings[k]);
				if (sbuf.Length==0) continue;
				UnicodeString fnam = sbuf[0];
				UnicodeString memo = get_array_item(sbuf, 1);	//メモ
				UnicodeString stim = get_array_item(sbuf, 2);	//設定日時

				//絞り込み
				if (!ptn.IsEmpty()) {
					UnicodeString s = fnam;
				if (!memo.IsEmpty()) s.cat_sprintf(L"\t%s", memo.c_str());
					if (!TRegEx::IsMatch(s, ptn, opt)) continue;
				}

				FileRecPtr fp;
				//アーカイブ
				if (is_arc) {
					if (arc_exists<0) arc_exists = file_exists(dnam)? 1 : 0;
					arc_find_inf inf;
					if (arc_exists && usr_ARC->GetFileInf(dnam, fnam, &inf)) {
						fp.reset(cre_new_file_rec());
						fp->is_virtual = true;
						fp->arc_name   = dnam;
				fp->f_name.sprintf(L"%s/%s", fp->arc_name.c_str(), fnam.c_str());
						fp->is_dir	   = inf.is_dir;
						if (fp->is_dir) {
							fp->b_name = ExtractFileName(fnam);
						}
						else {
							fp->f_ext  = get_extension(fp->f_name);
							fp->b_name = get_base_name(fnam);
						}
				fp->p_name.sprintf(L"%s/%s", fp->arc_name.c_str(), ExtractFilePath(fnam).c_str());
						fp->f_time = inf.f_time;
					}
					else {
				del_lst->Add(dnam + L"/" + fnam);
					}
				}
				//通常
				else {
					UnicodeString pnam = dnam + fnam;
					fp.reset(cre_new_file_rec(pnam));
					if (fp->f_attr==faInvalid) {
						fp.reset();
						del_lst->Add(pnam);
					}
					else if (fp->is_dir) {
						//末尾区切りなしで取得したディレクトリの表示名を補正
						fp->b_name = fp->n_name;
						fp->f_ext  = EmptyStr;
					}
				}

				if (fp) {
				fp->memo = memo.cat_sprintf(L"\t%s", stim.c_str());	//メモ \t 設定日時
					HistBufList->AddObject(fp->f_name, (TObject*)fp.get());
					fp.release();
				}
			}
		}

		//不在項目を削除
		for (int i=0; i<del_lst->Count; i++) IniFile->FileMark(del_lst->Strings[i], 0);

		SortItemList();
	}
	//リポジトリ一覧
	else if (isRepo) {
		int i = 0;
		while (i<GitInfList->Count) {
			UnicodeString dnam = IncludeTrailingPathDelimiter(GitInfList->Names[i]);
			const bool is_unc = StartsStr(L"\\\\", dnam);
			// UNC の接続確認は時間を要するため、キャッシュ一覧の表示中には行わない。
			// 既知の無効 UNC とローカルで削除済みのリポジトリだけを除外する。
			if (is_InvalidUnc(dnam) || (!is_unc && !dir_exists(dnam + L".git")))
			{
				GitInfList->Delete(i);
			}
			else {
				TStringDynArray ibuf = get_csv_array(GitInfList->ValueFromIndex[i], 3);

				bool ok = !match_path_list(dnam, NoRepoListPath);
				if (ok && !ptn.IsEmpty()) {
					UnicodeString s = dnam;
					for (int j=1; j<ibuf.Length; j++) s.cat_sprintf(L" %s", ibuf[j].c_str());
					ok = TRegEx::IsMatch(s, ptn, opt);
			}

			if (ok) {
				FileRecPtr fp(is_unc? cre_new_file_rec() : cre_new_file_rec(dnam));
				if (!fp) {
					i++;
					continue;
				}
				if (is_unc) {
					UnicodeString pnam = ExcludeTrailingPathDelimiter(dnam);
					fp->is_dir = true;
					fp->f_name = fp->r_name = pnam;
					fp->p_name = ExtractFilePath(pnam);
					fp->n_name = fp->b_name = ExtractFileName(pnam);
				}
				UnicodeString cmt_s, stt_s;
					for (int j=0; j<ibuf.Length; j++) {
						if (j==0) {
							TDateTime dt;
							if (ToDateTime(ibuf[0], &dt)) fp->f_time = dt;
						}
						else {
					UnicodeString inam = get_tkn(ibuf[j], L": ");
					UnicodeString ival = get_tkn_r(ibuf[j], L": ");
					if		(SameText(inam, L"Git-Commit")) cmt_s = ival;
					else if (SameText(inam, L"Git-Status")) stt_s = ival;
						}
					}
				fp->memo.sprintf(L"%s\t%s", cmt_s.c_str(), stt_s.c_str());
					HistBufList->AddObject(fp->f_name, (TObject*)fp.get());
					fp.release();
				}

				i++;
			}
		}
		SortItemList();
	}
	//ダイレクトタグジャンプ
	else if (isTags) {
		for (int i=0; i<TagJumpList->Count; i++) {
			UnicodeString lbuf = TagJumpList->Strings[i];
			UnicodeString fnam = get_post_tab(lbuf);
			UnicodeString nptn = get_post_tab(fnam);
			fnam = TagPath + get_pre_tab(fnam);
			FileRecPtr fp(cre_new_file_rec(fnam));
			if (fp) {
				fp->alias = get_tkn(lbuf, L";\"");
				fp->memo  = Trim(get_tkn_r(lbuf, L";\""));
				HistBufList->AddObject(fp->f_name, (TObject*)fp.get());
				fp.release();
			}
		}
	}
	//履歴
	else if (HistoryList) {
		for (int i=0; i<HistoryList->Count; i++) {
			UnicodeString fnam = get_csv_item(HistoryList->Strings[i], 0);
			if (OptMode0Action->Checked ||
			   (OptMode1Action->Checked && StartsText(CurPathName, fnam)) ||
			   (OptMode2Action->Checked && SameText(CurPathName, ExtractFilePath(fnam))))
			{
				if (!ptn.IsEmpty() && !TRegEx::IsMatch(ExtractFileName(fnam), ptn, opt)) continue;
				FileRecPtr fp(cre_new_file_rec(fnam));
				if (fp) {
					HistBufList->AddObject(fp->f_name, (TObject*)fp.get());
					fp.release();
				}
			}
		}
	}

	if (!isMark) {
		for (int i=0; i<HistBufList->Count; i++) {
			file_rec *fp = (file_rec*)HistBufList->Objects[i];
			fp->selected = IniFile->IsMarked(fp->f_name);
		}
	}

	UpdateGrid();

	//カーソル位置を復元
	TStringGrid *gp = EditHistGrid;
	int idx = std::max(HistBufList->IndexOf(cur_fnam), 0);
	if (idx<gp->RowCount) gp->Row = idx;

	GridScrPanel->UpdateKnob();
	SetSttBar();

}

//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::UpdateGrid()
{
	TStringGrid *gp = EditHistGrid;
	TCanvas *cv = gp->Canvas;
	cv->Font->Assign(gp->Font);

	gp->LockDrawing();
	try {
	if (HistBufList->Count>0) {
		//拡張子の最大幅を取得
		MaxFextWd = 0;
		if (!isRecent && !isMark) {
			for (int i=0; i<HistBufList->Count; i++) {
				file_rec *fp = (file_rec*)HistBufList->Objects[i];
				MaxFextWd = std::max(cv->TextWidth(fp->f_ext), MaxFextWd);
			}
			MaxFextWd = std::min(cv->TextWidth(get_FExtMaxStr()), MaxFextWd);
		}

		gp->RowCount = HistBufList->Count;

		for (int i=0; i<HistBufList->Count; i++) {
			file_rec *fp = (file_rec*)HistBufList->Objects[i];
			int col = 0;
				gp->Cells[col++][i] = (i<10)? UnicodeString().sprintf(L"%u", (i + 1)%10) : EmptyStr;
			//名前
			if (isRecent || isMark) {
				gp->Cells[col++][i] = fp->b_name;
				gp->Cells[col++][i] = fp->f_ext;
			}
			else if (isRepo) {
				gp->Cells[col++][i] = fp->b_name;
			}
			else {
				gp->Cells[col++][i] = fp->b_name + fp->f_ext;
			}
			//更新日時
				gp->Cells[col++][i] = (isRecent && NoCheckRecentUnc && StartsStr(L"\\\\", fp->p_name))?
									EmptyStr : get_TimeStampStr(fp->f_time);
			//場所
			UnicodeString lbuf = fp->p_name;
			if (isTags) {
				remove_top_text(lbuf, TagPath);
				if (lbuf.IsEmpty()) lbuf = L".\\";
			}
			else {
				if (UncToNetDrive) lbuf = UNC_to_NetDriveName(lbuf);
				if (DispRegName)   lbuf = get_RegDirName(lbuf);
			}
			gp->Cells[col++][i] = lbuf;

			//メモ,設定日時
			if (isMark) {
				gp->Cells[col++][i] = get_pre_tab(fp->memo);
				TDateTime dt;
				if (!ToDateTime(get_post_tab(fp->memo), &dt)) dt = fp->f_time;
				gp->Cells[col][i] = get_TimeStampStr(dt);
			}
			//コミット,状態
			else if (isRepo) {
				gp->Cells[col++][i] = get_pre_tab(fp->memo);
				gp->Cells[col][i]	= get_post_tab(fp->memo);
			}
			//行番号/パターン, 備考
			else if (isTags) {
				lbuf = get_post_tab(get_post_tab(fp->alias));
				gp->Cells[col++][i] = ReplaceStr(lbuf, L"\t", L" ");
				gp->Cells[col][i]	= ReplaceStr(fp->memo, L"\t", L" ");
			}
		}
	}
	else {
		gp->RowCount = 1;
		clear_GridRow(gp, 0);
	}
	}
	__finally {
		gp->UnlockDrawing();
	}
	gp->Invalidate();
}

//---------------------------------------------------------------------------
//指定インデックスの履歴項目を削除/マーク解除
//---------------------------------------------------------------------------
bool __fastcall TEditHistoryDlg::del_HistItem()
{
	try {
		if (!isRecent && !isMark && !isRepo && !HistoryList) Abort();

		int idx = EditHistGrid->Row;
		file_rec *fp = get_CurFileRec();  if (!fp) Abort();

		if (isRecent) {
			if (!FileExists(fp->r_name))  Abort();
			if (!delete_File(fp->r_name)) Abort();
		}
		else if (isMark) {
			IniFile->FileMark(fp->f_name, 0);
		}
		else if (isRepo) {
			int idx = GitInfList->IndexOfName(IncludeTrailingPathDelimiter(fp->r_name));
			if (idx!=-1) GitInfList->Delete(idx);
		}
		else {
			int i = 0;
			while (i<HistoryList->Count)
				if (SameText(fp->f_name, get_csv_item(HistoryList->Strings[i], 0))) HistoryList->Delete(i); else i++;
		}

		del_FileListItem(HistBufList.get(), idx);
		UpdateGrid();
		SetSttBar();
		GridScrPanel->UpdateKnob();
		return true;
	}
	catch (...) {
		return false;
	}
}
//---------------------------------------------------------------------------
bool __fastcall TEditHistoryDlg::set_FileName(int idx)
{
	EditFileName = EmptyStr;
	if (isTags) TagJumpInf = EmptyStr;

	if (idx>=0 && idx<HistBufList->Count) {
		file_rec *fp = (file_rec*)HistBufList->Objects[idx];
		if (fp) {
			EditFileName = fp->f_name;
			if (isTags) TagJumpInf = fp->alias;
		}
	}

	return !EditFileName.IsEmpty();
}

//---------------------------------------------------------------------------
//セルの描画
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::EditHistGridDrawCell(TObject *Sender, System::LongInt ACol, System::LongInt ARow,
	TRect &Rect, TGridDrawState State)
{
	TStringGrid *gp = (TStringGrid*)Sender;
	TCanvas *cv = gp->Canvas;
	cv->Font->Assign(gp->Font);

	int idx = ARow;
	if (idx<HistBufList->Count) {
		file_rec *fp = (file_rec*)HistBufList->Objects[ARow];

		//背景
		cv->Brush->Color = fp->is_virtual? col_bgArc :
				(!isMark && (ACol==1 ||(isRecent && ACol==2)) && fp->selected)? col_bgMark
																						   : get_AltBgCol(ARow);
		cv->FillRect(Rect);

		UnicodeString lbuf = gp->Cells[ACol][ARow];
		TColor col_fg = get_ListFgCol();

		//最近使ったファイル一覧/栞マーク一覧
		if (isRecent || isMark) {
			switch (ACol) {
			case 0: cv->Font->Style = cv->Font->Style << fsUnderline;		break;
			case 2: col_fg = get_ExtColor(fp->f_ext);						break;
			case 3: col_fg = get_TimeColor(fp->f_time, get_ListFgCol());	break;
			case 4: col_fg = col_Folder;									break;
			case 6: {
					TDateTime dt;
					if (ToDateTime(lbuf, &dt)) col_fg = get_TimeColor(dt, get_ListFgCol());
				}
				break;
			}
		}
		//その他の一覧
		else {
			switch (ACol) {
			case 0: cv->Font->Style = cv->Font->Style << fsUnderline;		break;
			case 2: col_fg = get_TimeColor(fp->f_time, get_ListFgCol());	break;
			case 3: col_fg = col_Folder;									break;
			case 5: if (isRepo && SameText(lbuf, L"Clean")) col_fg = AdjustColor(col_fg, ADJCOL_FGLIST);	break;
			}
		}
		cv->Font->Color = col_fg;

		int xp = Rect.Left + SCALED_THIS(4);
		int yp = Rect.Top + get_TopMargin2(cv);

		TColor col_x = get_ExtColor(fp->f_ext);
		TColor col_f = (fp->is_sym && SymColorToName)? col_SymLink : get_FileColor(fp, col_x);

		//ファイル名の共通処理
		if (ACol==1) {
			//アイコン
			if (IconMode==1 || (isRepo && IconMode>0)) {
		draw_SmallIcon(fp, cv, xp, std::max(yp + (cv->TextHeight(L"Q") - SCALED_THIS(16))/2, 0), false, this);
				xp += SCALED_THIS(20);
			}
		}

		//最近使ったファイル一覧/栞マーク一覧
		if (isRecent || isMark) {
			int mgn = SCALED_THIS(4);
			//ファイル名
			if (ACol==1) {
				cv->Font->Color = col_f;
				//ディレクトリ
				UnicodeString bnam;
				if (fp->is_dir) {
					bnam = (fp->is_dir && IconMode==0)? (DirBraStr + fp->b_name + DirKetStr) : fp->b_name;
					bnam = minimize_str(bnam, cv, Rect.Right - xp - mgn, OmitEndOfName);
					cv->TextOut(xp, yp, bnam);
				}
				//ファイル
				else {
					bnam = minimize_str(fp->b_name, cv, Rect.Right - xp - mgn, OmitEndOfName);
					cv->TextOut(xp, yp, bnam);
				}
			}
			//拡張子
			else if (ACol==2) {
				cv->Font->Color = col_x;
				if (!fp->is_dir) cv->TextOut(xp, yp, minimize_str(lbuf, cv, Rect.Width() - mgn, true));
			}
			//場所
			else if (ACol==4) {
				PathNameOut(lbuf, cv, xp, yp, gp->ColWidths[ACol] - SCALED_THIS(8));
			}
			else {
				cv->TextRect(Rect, xp, yp, lbuf);
			}
		}
		//リポジトリ一覧
		else if	(isRepo) {
			if (ACol==1) {
				cv->Font->Color = col_f;
				UnicodeString bnam = minimize_str(fp->b_name, cv, Rect.Right - xp - SCALED_THIS(4), OmitEndOfName);
				cv->TextOut(xp, yp, bnam);
			}
			//場所
			else if (ACol==3) {
				PathNameOut(lbuf, cv, xp, yp, gp->ColWidths[ACol] - SCALED_THIS(8));
			}
			//コミット
			else if (ACol==4) {
				UnicodeString s = get_in_paren(lbuf);
				if (!s.IsEmpty()) {
			lbuf = Trim(get_tkn_r(lbuf, L')'));
			TStringDynArray b_buf = SplitString(s, L',');
					for (int i=0; i<b_buf.Length; i++) {
						UnicodeString ss = Trim(b_buf[i]);
				if (remove_top_text(ss, L"tag: ")) {
							draw_GitTag(cv, xp, yp, ss, SCALED_THIS(4));
						}
						else {
							if (remove_top_text(ss, HEAD_Mark)) out_TextEx(cv, xp, yp, HEAD_Mark, col_GitHEAD);
							out_TextEx(cv, xp, yp, ss, get_ListBgCol(), col_GitBra, SCALED_THIS(8));
						}
					}
				}
				TRect rc = Rect; rc.Left = xp;
				cv->TextRect(rc, xp, yp, minimize_str(lbuf, cv, rc.Width() - SCALED_THIS(4), true));
			}
			else {
				cv->TextRect(Rect, xp, yp, lbuf);
			}
		}
		//その他の一覧
		else {
			int mgn = get_CharWidth(cv, 1);
			//ファイル名
			if (ACol==1) {
				//ディレクトリ or 拡張子非分離
				cv->Font->Color = col_f;
				UnicodeString bnam;
				if (NoSpaceFExt || fp->is_dir) {
					bnam = (fp->is_dir && IconMode==0)? (DirBraStr + fp->b_name + DirKetStr) : fp->b_name;
					bnam = minimize_str(bnam, cv, Rect.Right - xp - std::min(cv->TextWidth(fp->f_ext), MaxFextWd) - mgn, OmitEndOfName);
					cv->TextOut(xp, yp, bnam);
					xp += cv->TextWidth(bnam);
				}
				//拡張子分離
				else {
					int x_fx = Rect.Right - MaxFextWd - mgn;
					bnam = minimize_str(fp->b_name, cv, x_fx - xp, OmitEndOfName);
					cv->TextOut(xp, yp, bnam);
					xp = x_fx;
				}

				//拡張子
				if (!fp->is_dir) {
					if (PriorFExtCol) cv->Font->Color = col_x;
					cv->TextOut(xp, yp, minimize_str(fp->f_ext, cv, Rect.Right - xp - mgn, true));
				}
			}
			//場所
			else if (ACol==3) {
				PathNameOut(lbuf, cv, xp, yp, Rect.Width() - mgn);
			}
			else {
				if (isTagPtn && ACol==4) lbuf = minimize_str(lbuf, cv, Rect.Width() - mgn, true);
				cv->TextRect(Rect, xp, yp, lbuf);
			}
		}
	}
	else {
		cv->Brush->Color = get_ListBgCol();
		cv->FillRect(Rect);
	}

	//カーソル
	draw_GridCursor(gp, Rect, ARow, State);
}
//---------------------------------------------------------------------------
//キー操作
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::EditHistGridKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TStringGrid *gp = (TStringGrid*)Sender;

	UnicodeString KeyStr = get_KeyStr(Key, Shift);	if (KeyStr.IsEmpty()) return;
	CmdStr = Key_to_CmdF(KeyStr);

	try {
		//数字キーによるアクセス
		if (is_Num0to9(KeyStr)) {
			if (!set_FileName((KeyStr.ToIntDef(0) + 9)%10)) Abort();
			if (isRecent || isRepo) {
				CmdStr = EmptyStr;
				ModalResult = mrClose;	//移動
			}
			else {
				if (isMark)
					CmdStr.sprintf(L"%s", OpenAction->Checked? L"OpenStandard" : null_TCHAR);
				else
					CmdStr.sprintf(L"%s", isView? L"TextViewer" : L"FileEdit");
				ModalResult = mrOk;
			}
		}
		else if (equal_ENTER(KeyStr)) {
			if (!set_FileName(gp->Row)) Abort();
			CmdStr.sprintf(L"%s", (isMark && OpenAction->Checked)? L"OpenStandard" : null_TCHAR);
			ModalResult = mrClose;	//移動
		}
		//フィルタへ
		else if (StartsText(L"IncSearch", CmdStr) && OpeToolBar->Visible) {
			FilterEdit->SetFocus();
		}
		//閉じる
		else if (SameText(CmdStr, L"ReturnList")) {
			ModalResult = mrCancel;
		}
		//カーソル移動
		else if (GridCursorMove(CmdStr, gp)) {
			;
		}
		//項目削除/マーク解除
		else if (equal_DEL(KeyStr) || SameText(CmdStr, L"Delete")) {
			if (!del_HistItem()) Abort();
		}
		//メモ入力
		else if (isMark && SameText(CmdStr, L"Mark_IM")) {
			MemoAction->Execute();
		}
		//コマンド
		else if (isRepo && contained_wd_i(L"GitViewer|TextViewer", CmdStr)) {
			if (!set_FileName(gp->Row)) Abort();
			CmdStr = L"GitViewer";
			ModalResult = mrOk;
		}
		else if (!isTags && !isRepo
			&& contained_wd_i(L"FileEdit|TextViewer|ImageViewer|OpenByApp|OpenByWin|OpenByExp", CmdStr))
		{
			if (!set_FileName(gp->Row)) Abort();
			ModalResult = mrOk;
		}
		//ファイル情報
		else if (!isTags && StartsText(L"ShowFileInfo", CmdStr)) {
			ShowFileInfoAction->Execute();
		}
		//プロパティ
		else if (!isTags && SameText(CmdStr, L"PropertyDlg")) {
			ShowPropertyAction->Execute();
		}
		//ステータスバー
		else if (!isTags && SameText(CmdStr, L"ShowStatusBar")) {
			ShowStatusBarAction->Execute();
		}
		//右クリックメニュー
		else if (StartsText(L"ContextMenu", CmdStr)) {
			show_PopupMenu(gp);
		}
		//頭文字サーチ
		else if (is_IniSeaKey(KeyStr)) {	//KeyStr に正規表現パターンが返る
			TRegExOptions opt; opt << roIgnoreCase;
			int idx0 = -1, idx1 = -1;
			for (int i=0; i<HistBufList->Count && idx1==-1; i++) {
				if (i<=gp->Row && idx0!=-1) continue;
				UnicodeString fnam = HistBufList->Strings[i];
				if (contains_Slash(fnam)) fnam = get_tkn_r(fnam, L'/');
				fnam = ExtractFileName(fnam);
				if (TRegEx::IsMatch(fnam, KeyStr, opt)) ((i<=gp->Row)? idx0 : idx1) = i;
			}
			int f_idx = (idx1!=-1)? idx1 : idx0;
			if (f_idx!=-1) gp->Row = f_idx;
		}
		else {
			CmdStr = EmptyStr;
		}

		SetSttBar();
	}
	catch (EAbort &e) {
		CmdStr = EmptyStr;
		beep_Warn();
	}

	if (!is_DialogKey(Key)) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::EditHistGridClick(TObject *Sender)
{
	SetSttBar();
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::EditHistGridDblClick(TObject *Sender)
{
	perform_Key_RETURN((TControl*)Sender);
}

//---------------------------------------------------------------------------
//ソート
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::SortItemList()
{
	if (isRecent || isMark) {
		switch (ListSortMode) {
		case 0: case 1: case 4:
			DscNameOrder = (ListSortOdr[ListSortMode] == -1);	break;
		case 3:
			DscPathOrder = (ListSortOdr[ListSortMode] == -1);	break;
		case 2: case 5:
			OldOrder	 = (ListSortOdr[ListSortMode] == 1);	break;
		}

		PrimeSortMode = ListSortMode;
		switch (ListSortMode) {
		case 0: HistBufList->CustomSort(SortComp_Name);		break;
		case 1: HistBufList->CustomSort(SortComp_Ext);		break;
		case 2: HistBufList->CustomSort(SortComp_Time);		break;
		case 3: HistBufList->CustomSort(SortComp_PathName);	break;
		case 4: HistBufList->CustomSort(SortComp_Memo);		break;
		case 5: HistBufList->CustomSort(SortComp_MarkTime);	break;
		}
	}
	else if (isRepo) {
		switch (ListSortMode) {
		case 0: case 3: case 4:
			DscNameOrder = (ListSortOdr[ListSortMode] == -1);	break;
		case 2:
			DscPathOrder = (ListSortOdr[ListSortMode] == -1);	break;
		case 1:
			OldOrder	 = (ListSortOdr[ListSortMode] == 1);	break;
		}

		PrimeSortMode = ListSortMode;
		switch (ListSortMode) {
		case 0: HistBufList->CustomSort(SortComp_Name);		break;
		case 1: HistBufList->CustomSort(SortComp_Time);		break;
		case 2: HistBufList->CustomSort(SortComp_PathName);	break;
		case 3: HistBufList->CustomSort(SortComp_Memo);		break;
		case 4: HistBufList->CustomSort(SortComp_GitStt);	break;
		}
	}
}

//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::EditHistHeaderSectionClick(THeaderControl *HeaderControl,
		THeaderSection *Section)
{
	if ((!isRecent && !isMark && !isRepo)
		|| Section->Index<1 || Section->Index>=EditHistGrid->ColCount) return;

	int idx = Section->Index - 1;

	if (idx==ListSortMode)
		ListSortOdr[idx] = -ListSortOdr[idx];
	else
		ListSortMode = idx;

	EditHistHeader->Invalidate();

	UnicodeString fnam = get_CurFileName();
	SortItemList();
	UpdateGrid();

	TStringGrid *gp = EditHistGrid;
	idx = std::max(HistBufList->IndexOf(fnam), 0);
	if (idx<gp->RowCount) gp->Row = idx;
	gp->Invalidate();
	SetSttBar();
	GridScrPanel->UpdateKnob();
	gp->SetFocus();
}

//---------------------------------------------------------------------------
//メモの削除
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ClrMemoItemClick(TObject *Sender)
{
	int idx = EditHistGrid->Row;
	if (idx<0 || idx>=HistBufList->Count) return;

	file_rec *cfp = (file_rec*)HistBufList->Objects[idx];
	if (!cfp) return;
	UnicodeString fnam = HistBufList->Strings[idx];
	IniFile->FileMark(fnam, 1, EmptyStr);
	cfp->memo = IniFile->GetMarkMemo(fnam);
	UpdateList();
}
//---------------------------------------------------------------------------
//栞マーク解除
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::DelMarkItemClick(TObject *Sender)
{
	if (!del_HistItem()) beep_Warn();
}
//---------------------------------------------------------------------------
//すべての栞マークを解除
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ClrAllMarkItemClick(TObject *Sender)
{
	if (msgbox_Sure(USTR_ClrAllMarkQ)) {
		IniFile->ClearAllMark();
		UpdateList();
	}
}

//---------------------------------------------------------------------------
//フィルタによる一覧の更新
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FilterEditChange(TObject *Sender)
{
	UpdateList();
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FilterEditEnter(TObject *Sender)
{
	FilterEdit->Color = get_WinColor();
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FilterEditExit(TObject *Sender)
{
	CloseIME(Handle);
	InvColIfEmpty(FilterEdit);
}

//---------------------------------------------------------------------------
//フィルタ欄でのキー操作
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FilterEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);	if (KeyStr.IsEmpty()) return;

	if		(contained_wd_i(KeysStr_ToList, KeyStr))	EditHistGrid->SetFocus();
	else if (MovGridFromFilter(EditHistGrid, KeyStr))	;
	else if (SameText(KeyStr, KeyStr_Migemo))			MigemoAction->Checked = !MigemoAction->Checked;
	else return;

	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FilterEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled) {
		KeyHandled = false;
		Key = 0;
	}
	else if (Key==VK_RETURN) {
		if (set_FileName(EditHistGrid->Row)) {
			CmdStr.sprintf(L"%s", (isMark && OpenAction->Checked)? L"OpenStandard" : null_TCHAR);
			ModalResult = mrClose;	//移動
		}
		Key = 0;
	}
}

//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::FilterBtnClick(TObject *Sender)
{
	FilterEdit->SetFocus();
}
//---------------------------------------------------------------------------
//履歴をすべて削除
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ClearAllItemClick(TObject *Sender)
{
	if (HistoryList && msgbox_Sure(USTR_DelHistoryQ)) {
		HistoryList->Clear();
		UpdateList();
	}
}
//---------------------------------------------------------------------------
//履歴に入れないパスの設定
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::NoHistItemClick(TObject *Sender)
{
	if (!HistoryList) return;

	UnicodeString *p = isView? &NoViewHistPath : &NoEditHistPath;

	if (input_query_ex(L"表示しないパスの設定 (部分一致)",
			null_TCHAR, p, 0, false, LoadUsrMsg(USTR_HintMltSepSC)))
	{
		if (!(*p).IsEmpty()) {
			TStringDynArray path_lst = split_strings_semicolon(*p);
			int idx = 0;
			while (idx<HistoryList->Count) {
				UnicodeString pnam = ExtractFilePath(get_csv_item(HistoryList->Strings[idx], 0));
				for (int i=0; i<path_lst.Length && !pnam.IsEmpty(); i++) {
					if (path_lst[i].IsEmpty()) continue;
					if (ContainsText(pnam, cv_env_str(path_lst[i]))) pnam = EmptyStr;
				}

				if (pnam.IsEmpty()) HistoryList->Delete(idx); else idx++;
			}

			UpdateList();
		}
	}
}
//---------------------------------------------------------------------------
//最近使ったすべての項目を削除
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ClrAllRecentActionExecute(TObject *Sender)
{
	if (msgbox_Sure(LoadUsrMsg(USTR_DeleteQ, L"すべての項目"))) {
		SHAddToRecentDocs(SHARD_PATHA, NULL);
		UpdateList();
	}
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ClrAllRecentActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = (HistBufList->Count>0);
}
//---------------------------------------------------------------------------
//リンク切れ項目を整理
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ClrBrkRecentActionExecute(TObject *Sender)
{
	UnicodeString dnam = usr_SH->KnownGuidToPath(FOLDERID_Recent);
	if (!dnam.IsEmpty()) {
		auto lnk_lst = std::make_unique<TStringList>();
		auto brk_lst = std::make_unique<TStringList>();
		get_files(dnam, L"*.lnk", lnk_lst.get());
		for (int i=0; i<lnk_lst->Count; i++) {
			UnicodeString fnam = lnk_lst->Strings[i];
			UnicodeString lnam = usr_SH->get_LnkName(fnam);
			if (lnam.IsEmpty()) continue;
			if (StartsStr(L"::{", lnam)) continue;

			if (!NoCheckRecentUnc || !StartsStr(L"\\\\", lnam)) {
				if (is_InvalidUnc(ExtractFilePath(lnam)) || !file_exists(lnam)) brk_lst->Add(fnam);
			}
		}

		if (brk_lst->Count>0) {
			UnicodeString msg;
			if (msgbox_Sure(msg.sprintf(L"%u個のリンク切れ項目を削除しますか?", brk_lst->Count),
				!(NyanFiForm->ExeCmdsBusy && XCMD_MsgOff)))
			{
				cursor_HourGlass();
				for (int i=0; i<brk_lst->Count; i++) {
					UnicodeString fnam = brk_lst->Strings[i];
					UnicodeString msg  = make_LogHdr(L"DELETE", fnam);
					if (!delete_File(brk_lst->Strings[i])) set_LogErrMsg(msg);
					AddLog(msg);
				}
				Sleep(250);
				cursor_Default();
				UpdateList();
			}
		}
		else if (!(NyanFiForm->ExeCmdsBusy && XCMD_MsgOff)) {
			msgbox_OK(L"リンク切れはありません。");
		}
	}
}
//---------------------------------------------------------------------------
//使用日時を表示
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ShowUsedTimeActionExecute(TObject *Sender)
{
	ShowUsedTimeAction->Checked = !ShowUsedTimeAction->Checked;
	UpdateList();
}

//---------------------------------------------------------------------------
//ファイル情報
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ShowFileInfoActionExecute(TObject *Sender)
{
	UnicodeString fnam = get_CurFileName();
	if (!fnam.IsEmpty()) FileInfoDlg->ShowModalEx(fnam);
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ShowFileInfoActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = !get_CurFileName().IsEmpty();
}
//---------------------------------------------------------------------------
//プロパティ
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ShowPropertyActionExecute(TObject *Sender)
{
	UnicodeString fnam = get_CurFileName();
	if (fnam.IsEmpty()) return;

	TStringGrid *gp = EditHistGrid;
	TRect rc = gp->CellRect(1, gp->Row);
	Mouse->CursorPos = gp->ClientToScreen(Point(rc.Left + rc.Width()/2, rc.Top + rc.Height()));

	ShowPropertyDialog(fnam);
}

//---------------------------------------------------------------------------
//メモ
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::MemoActionExecute(TObject *Sender)
{
	int idx = EditHistGrid->Row;
	if (idx<0 || idx>=HistBufList->Count) return;

	file_rec *cfp = (file_rec*)HistBufList->Objects[idx];
	if (!cfp) return;
	UnicodeString mstr = get_pre_tab(cfp->memo);
	UnicodeString fnam = HistBufList->Strings[idx];
	if (input_query_ex(ExtractFileName(fnam).c_str(), L"メモ", &mstr, 480)) {
		IniFile->FileMark(fnam, 1, mstr);
		cfp->memo = IniFile->GetMarkMemo(fnam);
		UpdateList();
	}
	CloseIME(Handle);
}

//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::OptModeActionExecute(TObject *Sender)
{
	((TAction *)Sender)->Checked = true;

	UpdateList();

	TStringGrid *gp = EditHistGrid;
	gp->Row = 0;
	SetSttBar();
	gp->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::ToggleActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;

	if (ap==OpenAction) EditHistGrid->SetFocus();
}

//---------------------------------------------------------------------------
//最新の情報に更新
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::UpdateGitInfActionExecute(TObject *Sender)
{
	StatusBar1->Panels->Items[0]->Text = L"最新の情報に更新中...";
	TStringGrid *gp = EditHistGrid;
	gp->Row = 0;
	{
		Enabled = false;
		EnabledRestorer enabled_restorer(this);
		gp->LockDrawing();
		try {
			for (int i=0; i<HistBufList->Count; i++) {
				gp->Row = i;
				get_GitInf(HistBufList->Strings[i], NULL, true);
			}
		}
		__finally {
			gp->UnlockDrawing();
		}
		gp->Invalidate();
	}
	gp->Row = 0;
	UpdateList();
}
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::UpdateGitInfActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = (HistBufList->Count>0);
}
//---------------------------------------------------------------------------
//一覧に表示しないパスの設定
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::NoRepoItemClick(TObject *Sender)
{
	if (input_query_ex(L"一覧に表示しないパスの設定 (部分一致)",
		null_TCHAR, &NoRepoListPath, 0, false, LoadUsrMsg(USTR_HintMltSepSC)))
	{
		UpdateList();
	}
}
//---------------------------------------------------------------------------
//Gitビューアを開く
//---------------------------------------------------------------------------
void __fastcall TEditHistoryDlg::GitViewerActionExecute(TObject *Sender)
{
	if (set_FileName(EditHistGrid->Row)) {
		CmdStr = L"GitViewer";
		ModalResult = mrClose;
	}
}
//---------------------------------------------------------------------------

