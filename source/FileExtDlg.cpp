//----------------------------------------------------------------------//
// NyanFi																//
//  拡張子別一覧														//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "FileInfDlg.h"
#include "FileExtDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFileExtensionDlg *FileExtensionDlg = nullptr;

namespace {
struct SearchUiRestorer
{
	explicit SearchUiRestorer(TPanel *panel) : Panel(panel) {}

	~SearchUiRestorer()
	{
		if (Panel) Panel->Visible = false;
		cursor_Default();
	}

	TPanel *Panel;
};

//---------------------------------------------------------------------------
//拡張子一覧ソート用比較関数
//---------------------------------------------------------------------------
int ExtSortOdr[4]  = {1, -1, -1, -1};	//拡張子一覧のソート方向
int FileSortOdr[2] = {1,  1};			//ファイル一覧のソート方向

//---------------------------------------------------------------------------
//拡張子
int __fastcall FextComp_Ext(TStringList *List, int Index1, int Index2)
{
	return (StrCmpLogicalW(List->Strings[Index1].c_str(), List->Strings[Index2].c_str()) * ExtSortOdr[0]);
}
//---------------------------------------------------------------------------
//ファイル数
int __fastcall FextComp_Count(TStringList *List, int Index1, int Index2)
{
	ext_inf_rec *ip0 = (ext_inf_rec*)List->Objects[Index1];
	ext_inf_rec *ip1 = (ext_inf_rec*)List->Objects[Index2];
	if (!ip0 || !ip1) return 0;

	return (ip0->f_count==ip1->f_count)?
		StrCmpLogicalW(List->Strings[Index1].c_str(), List->Strings[Index2].c_str()) * ExtSortOdr[0] :
		((ip1->f_count < ip0->f_count)? 1 : -1) * ExtSortOdr[1];
}
//---------------------------------------------------------------------------
//合計サイズ
int __fastcall FextComp_Size(TStringList *List, int Index1, int Index2)
{
	ext_inf_rec *ip0 = (ext_inf_rec*)List->Objects[Index1];
	ext_inf_rec *ip1 = (ext_inf_rec*)List->Objects[Index2];
	if (!ip0 || !ip1) return 0;

	return (ip0->f_size==ip1->f_size)?
		StrCmpLogicalW(List->Strings[Index1].c_str(), List->Strings[Index2].c_str()) * ExtSortOdr[0] :
		((ip1->f_size < ip0->f_size)? 1 : -1) * ExtSortOdr[2];
}
//---------------------------------------------------------------------------
//平均サイズ
int __fastcall FextComp_Ave(TStringList *List, int Index1, int Index2)
{
	ext_inf_rec *ip0 = (ext_inf_rec*)List->Objects[Index1];
	ext_inf_rec *ip1 = (ext_inf_rec*)List->Objects[Index2];
	if (!ip0 || !ip1) return 0;

	return (ip0->av_size==ip1->av_size)?
		StrCmpLogicalW(List->Strings[Index1].c_str(), List->Strings[Index2].c_str()) * ExtSortOdr[0] :
		((ip1->av_size < ip0->av_size)? 1 : -1) * ExtSortOdr[3];
}
//---------------------------------------------------------------------------
//ファイル名
int __fastcall FextComp_Name(TStringList *List, int Index1, int Index2)
{
	UnicodeString fnam0 = ExtractFileName(List->Strings[Index1]);
	UnicodeString fnam1 = ExtractFileName(List->Strings[Index2]);
	return SameText(fnam0, fnam1)?
		StrCmpLogicalW(ExtractFileDir(List->Strings[Index1]).c_str(), ExtractFileDir(List->Strings[Index2]).c_str()) * FileSortOdr[1] :
		StrCmpLogicalW(fnam0.c_str(), fnam1.c_str()) * FileSortOdr[0];
}
//---------------------------------------------------------------------------
//場所
int __fastcall FextComp_Path(TStringList *List, int Index1, int Index2)
{
	UnicodeString dnam0 = ExtractFileDir(List->Strings[Index1]);
	UnicodeString dnam1 = ExtractFileDir(List->Strings[Index2]);
	return SameText(dnam0, dnam1)?
		StrCmpLogicalW(ExtractFileName(List->Strings[Index1]).c_str(), ExtractFileName(List->Strings[Index2]).c_str()) * FileSortOdr[0] :
		StrCmpLogicalW(dnam0.c_str(), dnam1.c_str()) * FileSortOdr[1];
}
}

//---------------------------------------------------------------------------
// TFileExtensionDlg クラス
//---------------------------------------------------------------------------
__fastcall TFileExtensionDlg::TFileExtensionDlg(TComponent* Owner)
	: TForm(Owner),
	  AllFextInfoList(std::make_unique<TStringList>()),
	  FextInfoList(std::make_unique<TStringList>()),
	  FileItemList(std::make_unique<TStringList>()),
	  CurExtInfo(nullptr),
	  TotalFileCount(0),
	  TotalSize(0),
	  AverageSize(0),
	  CurFileCount(0),
	  ClusterSize(0),
	  FExtSctWd(0),
	  FCntSctWd(0),
	  SizeSctWd(0),
	  PercSctWd(0),
	  ExtSortMode(0),
	  FileSortMode(0),
	  AccDeniedCnt(0),
	  Scanning(false),
	  CancelScan(false),
	  FilteredFileCount(0),
	  FilteredSize(0)
{
}
//---------------------------------------------------------------------------
__fastcall TFileExtensionDlg::~TFileExtensionDlg()
{
	ClearFextInfoList();
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FormCreate(TObject *Sender)
{
	InfoScrPanel = std::make_unique<UsrScrollPanel>(ListPanel, InfoListBox,	USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);
	FileScrPanel = std::make_unique<UsrScrollPanel>(FilePanel, FileListBox,	USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	Scanning = true;
	FilterEdit->Clear();
	SubDirCheckBox->Checked = IniFile->ReadBoolGen(L"FileExtSubDir", true);
	SummaryLabel->Caption = EmptyStr;
	Caption = UnicodeString().sprintf(L"拡張子別一覧 - [%s]", yen_to_delimiter(PathName).c_str());
	IniFile->LoadPosInfo(this, DialogCenter);

	ExtSortMode    = IniFile->ReadIntGen(L"FileExtSortModeX");
	ExtSortOdr[0]  = IniFile->ReadIntGen(L"FileExtSortOdrX0", 1);
	ExtSortOdr[1]  = IniFile->ReadIntGen(L"FileExtSortOdrX1", -1);
	ExtSortOdr[2]  = IniFile->ReadIntGen(L"FileExtSortOdrX2", -1);
	ExtSortOdr[3]  = IniFile->ReadIntGen(L"FileExtSortOdrX3", -1);
	if (ExtSortMode<0 || ExtSortMode>=4) ExtSortMode = 0;
	for (int i=0; i<4; i++) {
		if (ExtSortOdr[i]!=-1 && ExtSortOdr[i]!=1) ExtSortOdr[i] = (i==0)? 1 : -1;
	}

	FileSortMode   = IniFile->ReadIntGen(L"FileExtSortModeF");
	FileSortOdr[0] = IniFile->ReadIntGen(L"FileExtSortOdrF0", 1);
	FileSortOdr[1] = IniFile->ReadIntGen(L"FileExtSortOdrF1", 1);
	if (FileSortMode<0 || FileSortMode>=2) FileSortMode = 0;
	for (int i=0; i<2; i++) {
		if (FileSortOdr[i]!=-1 && FileSortOdr[i]!=1) FileSortOdr[i] = 1;
	}

	//クラスタサイズ取得
	ClusterSize = get_ClusterSize(PathName);

	//拡張子一覧の初期化
	set_StdListBox(InfoListBox);
	set_UsrScrPanel(InfoScrPanel.get());
	TCanvas *cv = InfoListBox->Canvas;

	//ヘッダを初期化
	InitializeListHeader(FextInfHeader, L"拡張子|ファイル数|合計サイズ|平均サイズ");
	FExtSctWd = get_CharWidth(cv, 14, SCALED_THIS((IconMode==1)? 20 : 0));	//" .XXXXXXXXXXXX"
	FCntSctWd = get_CharWidth(cv, 10);	//" 9,999,999"
	SizeSctWd = get_CharWidth(cv, 13);	//" 1999.999 MB "
	PercSctWd = get_CharWidth(cv,  8);	//" 100.0% "
	set_HeaderSecWidth(FextInfHeader, 4, FExtSctWd, FCntSctWd, SizeSctWd + PercSctWd + SCALED_THIS(110), SizeSctWd + SCALED_THIS(8));
	THeaderSections *sp = FextInfHeader->Sections;
	for (int i=0; i<sp->Count; i++) FextInfBar->Panels->Items[i]->Width = sp->Items[i]->Width;

	AssignScaledFont(FextInfBar, ListFont);
	FextInfBar->Height = get_FontHeightMgnS(FextInfBar->Font, 6);
	for (int i=0; i<FextInfBar->Panels->Count; i++) FextInfBar->Panels->Items[i]->Text = EmptyStr;

	//ファイル一覧の初期化
	int panel_h = IniFile->ReadScaledIntGen(L"FileExtListHeight", 150, this);
	if (panel_h<0) panel_h = 0;
	if (panel_h>ClientHeight) panel_h = ClientHeight;
	FilePanel->Height = panel_h;
	InitializeListHeader(FileListHeader, L"ファイル名|場所");
	int hdr_w = IniFile->ReadScaledIntGen(L"FileExtFileHdrW0", 200, this);
	if (hdr_w<0) hdr_w = 0;
	if (hdr_w>ClientWidth) hdr_w = ClientWidth;
	FileListHeader->Sections->Items[0]->Width = hdr_w;
	FileListHeader->Sections->Items[1]->Width = ClientWidth - hdr_w;

	FileListBox->Tag = LBTAG_OPT_LCPY;
	set_StdListBox(FileListBox);
	set_UsrScrPanel(FileScrPanel.get());

	AssignScaledFont(FileInfBar, SttBarFont);
	FileInfBar->Panels->Items[0]->Text = EmptyStr;

	ListSplitter->Color = get_SplitterCol();

	FextMask  = EmptyStr;
	ErrMesage = EmptyStr;

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}

//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::WmFormShowed(TMessage &msg)
{
	RebuildInfo();
}

//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::RebuildInfo()
{
	Scanning = true;
	CancelScan = false;
	FilterPanel->Enabled = false;
	InfoPanel->Enabled = false;
	FilePanel->Enabled = false;
	try {
	InfoListBox->Count = 0;
	FileListBox->Count = 0;
	ClearFextInfoList();
	FileItemList->Clear();
	CurFileCount = 0;
	FilteredFileCount = 0;
	FilteredSize = 0;
	FileInfBar->Panels->Items[0]->Text = EmptyStr;
	SummaryLabel->Caption = EmptyStr;
	SummaryLabel->Hint = EmptyStr;
	ErrMesage = EmptyStr;
	for (int i=0; i<FextInfBar->Panels->Count; i++)
		FextInfBar->Panels->Items[i]->Text = EmptyStr;
	Repaint();

	//検索中ヒント表示の設定
	AssignScaledFont(HintLabel, HintFont);
	
	HintLabel->Caption	  = LoadUsrMsg(USTR_SearchingESC);
	HintLabel->BoundsRect = HintPanel->ClientRect.CenteredRect(HintLabel->ClientRect);
	HintPanel->Color	  = col_bgHint;
	HintPanel->BoundsRect = InfoListBox->ClientRect.CenteredRect(HintPanel->ClientRect);
	HintPanel->Visible	  = true;
	HintPanel->Repaint();
	cursor_HourGlass();
	SearchUiRestorer search_ui_restorer(HintPanel);

	TotalFileCount = TotalSize = 0;
	AccDeniedCnt = 0;
	// 集計中は拡張子をソート状態で保持し、IndexOf を二分探索にする。
	AllFextInfoList->Sorted = true;

	if (GetInfo(PathName)) {
		AllFextInfoList->Sorted = false;
		//平均サイズ計算/ 拡張子の最大表示幅を取得
		TCanvas *cv = InfoListBox->Canvas;
		cv->Font->Assign(InfoListBox->Font);
		for (int i=0; i<AllFextInfoList->Count; i++) {
			ext_inf_rec *ip = (ext_inf_rec*)AllFextInfoList->Objects[i];
			ip->av_size = (ip->f_count>0)? ip->f_size/ip->f_count : 0;
		}
		AverageSize = (TotalFileCount>0)? TotalSize/TotalFileCount : 0;
		ApplyFilter();

	}
	else {
		AllFextInfoList->Sorted = false;
		InfoListBox->Count = 0;
		ClearFextInfoList();
		FileListBox->Count = 0;
		FileItemList->Clear();
		CurFileCount = 0;
		TotalFileCount = 0;
		TotalSize = AverageSize = 0;
		for (int i=0; i<FextInfBar->Panels->Count; i++)
			FextInfBar->Panels->Items[i]->Text = EmptyStr;
		FileInfBar->Panels->Items[0]->Text = EmptyStr;
		InfoScrPanel->UpdateKnob();
		FileScrPanel->UpdateKnob();
		SummaryLabel->Caption = L"集計を中断しました。範囲を切り替えると再集計します。";
	}
	HintPanel->Visible = false;
	cursor_Default();

	if (AccDeniedCnt>0)
		msgbox_OK(ErrMesage.sprintf(L"警告: %u個のディレクトリでアクセスが拒否されました。", AccDeniedCnt));

	}
	__finally {
		Scanning = false;
		FilterPanel->Enabled = true;
		InfoPanel->Enabled = true;
		FilePanel->Enabled = true;
	}
	InfoListBox->SetFocus();
}

//---------------------------------------------------------------------------
//集計結果から表示する拡張子を絞り込む(集計データは保持)
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::ApplyFilter()
{
	UnicodeString cur_ext;
	int idx = InfoListBox->ItemIndex;
	if (idx>=0 && idx<FextInfoList->Count) cur_ext = FextInfoList->Strings[idx];
	SaveFileListPosition();
	CurExtInfo = nullptr;
	InfoListBox->Count = 0;
	FextInfoList->Clear();
	FilteredFileCount = 0;
	FilteredSize = 0;

	TStringDynArray patterns = split_strings_semicolon(FilterEdit->Text);
	for (int i=0; i<patterns.Length; i++) {
		patterns[i] = Trim(patterns[i]);
		if (!patterns[i].IsEmpty() && patterns[i][1]!=L'.' && patterns[i][1]!=L'*'
			&& patterns[i][1]!=L'?') patterns[i] = L"." + patterns[i];
	}
	bool has_pattern = false;
	for (int i=0; i<patterns.Length; i++) if (!patterns[i].IsEmpty()) has_pattern = true;
	for (int i=0; i<AllFextInfoList->Count; i++) {
		UnicodeString ext = AllFextInfoList->Strings[i];
		bool match = !has_pattern;
		for (int j=0; j<patterns.Length && !match; j++) {
			if (!patterns[j].IsEmpty()) match = str_match(patterns[j], ext);
		}
		if (!match) continue;
		ext_inf_rec *ip = (ext_inf_rec*)AllFextInfoList->Objects[i];
		FextInfoList->AddObject(ext, (TObject*)ip);
		FilteredFileCount += ip->f_count;
		FilteredSize += ip->f_size;
	}
	SortListX();
	InfoListBox->Count = FextInfoList->Count;
	if (FextInfoList->Count>0) {
		idx = FextInfoList->IndexOf(cur_ext);
		InfoListBox->ItemIndex = (idx>=0)? idx : 0;
	}
	InfoListBoxClick(NULL);
	InfoScrPanel->UpdateKnob();
	InfoListBox->Invalidate();

	__int64 average = (FilteredFileCount>0)? FilteredSize/FilteredFileCount : 0;
	FextInfBar->Panels->Items[0]->Text = FextInfoList->Count;
	FextInfBar->Panels->Items[1]->Text = get_size_str_B(FilteredFileCount, 0);
	FextInfBar->Panels->Items[2]->Text = get_size_str_G(FilteredSize, 10, SizeDecDigits);
	FextInfBar->Panels->Items[3]->Text = get_size_str_G(average, 10, SizeDecDigits);
	SummaryLabel->Caption = UnicodeString().sprintf(
		L"表示: %u種類 / %sファイル / %s   全体: %u種類 / %sファイル / %s",
		FextInfoList->Count, get_size_str_B(FilteredFileCount, 0).c_str(),
		get_size_str_G(FilteredSize, 0, SizeDecDigits).c_str(),
		AllFextInfoList->Count, get_size_str_B(TotalFileCount, 0).c_str(),
		get_size_str_G(TotalSize, 0, SizeDecDigits).c_str());
	SummaryLabel->Hint = SummaryLabel->Caption + L"\r\nサイズ比率とグラフは全体に対する割合です。";
}

//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FilterEditChange(TObject *Sender)
{
	if (!Scanning && Visible) ApplyFilter();
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FilterEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if ((Key==VK_RETURN || Key==VK_DOWN) && InfoListBox->Count>0) {
		InfoListBox->SetFocus();
		Key = 0;
	}
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::SubDirCheckBoxClick(TObject *Sender)
{
	if (!Scanning && Visible) RebuildInfo();
}

//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FormCloseQuery(TObject *Sender, bool &CanClose)
{
	//集計中のメッセージ処理で閉じられても、使用中の集計データを破棄しない
	if (Scanning) {
		CancelScan = true;
		CanClose = false;
	}
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);
	IniFile->WriteBoolGen(L"FileExtSubDir", SubDirCheckBox->Checked);
	IniFile->WriteScaledIntGen(L"FileExtListHeight",	FilePanel->Height, this);
	IniFile->WriteScaledIntGen(L"FileExtFileHdrW0",	FileListHeader->Sections->Items[0]->Width, this);

	IniFile->WriteIntGen(L"FileExtSortModeX",	ExtSortMode);
	IniFile->WriteIntGen(L"FileExtSortOdrX0",	ExtSortOdr[0]);
	IniFile->WriteIntGen(L"FileExtSortOdrX1",	ExtSortOdr[1]);
	IniFile->WriteIntGen(L"FileExtSortOdrX2",	ExtSortOdr[2]);
	IniFile->WriteIntGen(L"FileExtSortOdrX3",	ExtSortOdr[3]);

	IniFile->WriteIntGen(L"FileExtSortModeF",	FileSortMode);
	IniFile->WriteIntGen(L"FileExtSortOdrF0",	FileSortOdr[0]);
	IniFile->WriteIntGen(L"FileExtSortOdrF1",	FileSortOdr[1]);

	InfoListBox->Count = 0;
	ClearFextInfoList();

	FileListBox->Count = 0;
	FileItemList->Clear();
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::ClearFextInfoList()
{
	CurExtInfo = nullptr;
	FextInfoList->Clear();
	for (int i=0; i<AllFextInfoList->Count; i++) {
		delete reinterpret_cast<ext_inf_rec *>(AllFextInfoList->Objects[i]);
	}
	AllFextInfoList->Clear();
}

//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FormResize(TObject *Sender)
{
	set_HeaderSecWidth(FextInfHeader, 4, FExtSctWd, FCntSctWd, SizeSctWd + PercSctWd + SCALED_THIS(110), SizeSctWd + SCALED_THIS(8));
	int wd = ClientWidth - FileListHeader->Sections->Items[0]->Width;
	FileListHeader->Sections->Items[1]->Width = (wd>0)? wd : 0;
	FileListBox->Repaint();
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (Scanning) {
		if (Key==VK_ESCAPE) CancelScan = true;
		Key = 0;
		return;
	}
	if (Key==L'F' && Shift.Contains(ssCtrl) && !Shift.Contains(ssAlt)) {
		FilterEdit->SetFocus();
		FilterEdit->SelectAll();
		Key = 0;
		return;
	}
	if (FilterEdit->Focused() && Key==VK_ESCAPE && !FilterEdit->Text.IsEmpty()) {
		FilterEdit->Clear();
		Key = 0;
		return;
	}
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::ListSplitterMoved(TObject *Sender)
{
	InfoScrPanel->UpdateKnob();
	FileScrPanel->UpdateKnob();
}

//---------------------------------------------------------------------------
//拡張子一覧を取得
//  戻り値: false=キャンセルされた
//---------------------------------------------------------------------------
bool __fastcall TFileExtensionDlg::GetInfo(UnicodeString pnam)
{
	bool res = true;

	pnam = IncludeTrailingPathDelimiter(pnam);
	UnicodeString snam = pnam;  split_tkn(snam, PathName);

	TSearchRec sr;
	int err = FindFirst(cv_ex_filename(pnam + L"*"), faAnyFile, sr);
	if (err==0) {
		try {
			do {
				UnicodeString fext = ((sr.Attr & faDirectory)==0)? get_extension(sr.Name).LowerCase() : EmptyStr;
				//サブディレクトリを検索
				if (sr.Attr & faDirectory) {
					if (SubDirCheckBox->Checked && (sr.Attr & faSymLink)==0
						&& !ContainsStr(L"..", sr.Name) && !GetInfo(pnam + sr.Name)) Abort();
				}
				//ライブラリ
				else if (SubDirCheckBox->Checked && snam.IsEmpty() && test_LibExt(fext)) {
					auto lib = std::make_unique<TStringList>();
					get_LibraryList(pnam + sr.Name, lib.get());
					for (int i=0; i<lib->Count; i++) if (!GetInfo(lib->Strings[i])) Abort();
				}
				//ファイル
				else {
					if (fext.IsEmpty()) fext = L".";
					int idx = AllFextInfoList->IndexOf(fext);
					//既存
					if (idx!=-1) {
						ext_inf_rec *ip = (ext_inf_rec*)AllFextInfoList->Objects[idx];
						ip->f_count++;
						ip->f_size += sr.Size;
						if (ClusterSize>0) {
							__int64 clu_n = sr.Size/ClusterSize + ((sr.Size%ClusterSize>0)? 1 : 0);
							ip->oc_size += (clu_n * ClusterSize);
						}

						if (ip->f_count<=MAX_FLIST_CNT)
							ip->f_names.cat_sprintf(L"%s%s\r\n", snam.c_str(), sr.Name.c_str());
					}
					//新規
					else {
						auto ip = std::make_unique<ext_inf_rec>();
						ip->f_count = 1;
						ip->f_size  = sr.Size;
						if (ClusterSize>0) {
							__int64 clu_n = sr.Size/ClusterSize + ((sr.Size%ClusterSize>0)? 1 : 0);
							ip->oc_size = (clu_n * ClusterSize);
						}
						ip->f_names.sprintf(L"%s%s\r\n", snam.c_str(), sr.Name.c_str());

						AllFextInfoList->AddObject(fext, reinterpret_cast<TObject *>(ip.get()));
						ip.release();
						//拡張子数表示更新
						FextInfBar->Panels->Items[0]->Text = AllFextInfoList->Count;
					}
					TotalFileCount++;
					TotalSize += sr.Size;
				}
				//ファイル数表示更新
				if (TotalFileCount%256==255) {
					FextInfBar->Panels->Items[1]->Text = get_size_str_B(TotalFileCount, 0);
					FextInfBar->Repaint();
				}

				if (is_KeyPress_ESC() || CancelScan) Abort();
			} while(FindNext(sr)==0);
			res = true;
		}
		catch (...) {
			res = false;
		}

		FindClose(sr);
	}
	else {
		if (err==ERROR_ACCESS_DENIED) AccDeniedCnt++;
	}

	return res;
}

//---------------------------------------------------------------------------
//結果一覧を取得
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::GetResult(TStringList *lst, int mode)
{
	//拡張子一覧
	if (InfoListBox->Focused()) {
		int max_fext = 6;
		for (int i=0; i<FextInfoList->Count; i++) max_fext = std::max(max_fext, FextInfoList->Strings[i].Length());

		UnicodeString hr_str = make_RuledLine(5, max_fext - 1, 9, 11, 6, 13);
		UnicodeString lbuf;

		switch (mode) {
		case 1:	//CSV
			lst->Add(L"\"拡張子\",\"ファイル数\",\"合計サイズ\",\"平均サイズ\"");
			break;
		case 2:	//TSV
			lst->Add(L"拡張子\tファイル数\t合計サイズ\t平均サイズ");
			break;
		default:
			lst->Add(PathName);
			lst->Add(lbuf.sprintf(L"拡張子%*sファイル数   サイズ    比率      平均", max_fext - 6, L" "));
			lst->Add(hr_str);
		}
		//項目
		for (int i=0; i<FextInfoList->Count; i++) {
			UnicodeString fext = FextInfoList->Strings[i];
			if (fext.IsEmpty()) fext = L".";
			ext_inf_rec *ip = (ext_inf_rec*)FextInfoList->Objects[i];
			switch (mode) {
			case 1:	//CSV
				lst->Add(lbuf.sprintf(L"\"%s\",%u,%llu,%llu", fext.c_str(), ip->f_count, ip->f_size, ip->av_size));
				break;
			case 2:	//TSV
				lst->Add(lbuf.sprintf(L"%s\t%u\t%llu\t%llu",  fext.c_str(), ip->f_count, ip->f_size, ip->av_size));
				break;
			default:
				lst->Add(lbuf.sprintf(L"%-*s  %s  %s %5.1f%%  %s",
						max_fext, fext.c_str(),
						get_size_str_B(ip->f_count, 7).c_str(),
						get_size_str_G(ip->f_size, 10, SizeDecDigits).c_str(),
						(TotalSize>0)? 100.0*ip->f_size/TotalSize : 0.0,
						get_size_str_G(ip->av_size, 10, SizeDecDigits).c_str()));
			}
		}
		//計
		if (mode==0) {
			lst->Add(hr_str);
			lst->Add(lbuf.sprintf(L"%-*u  %s  %s         %s",
				max_fext, FextInfoList->Count,
				get_size_str_B(FilteredFileCount, 7).c_str(),
				get_size_str_G(FilteredSize, 10, SizeDecDigits).c_str(),
				get_size_str_G((FilteredFileCount>0)? FilteredSize/FilteredFileCount : 0,
					10, SizeDecDigits).c_str()));
			//警告
			if (!ErrMesage.IsEmpty()) lst->Add(ErrMesage);
		}
	}
	//ファイル一覧
	else if (FileListBox->Focused()) {
		lst->Assign(FileItemList.get());
		lst->Insert(0, PathName);
	}
}

//---------------------------------------------------------------------------
//一覧のソート
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::SortListX(int mode)
{
	UnicodeString cur_fext;
	int cur_idx = InfoListBox->ItemIndex;
	if (cur_idx>=0 && cur_idx<FextInfoList->Count) cur_fext = FextInfoList->Strings[cur_idx];

	if (mode>=0 && mode<4) ExtSortMode = mode;
	if (ExtSortMode<0 || ExtSortMode>=4) ExtSortMode = 0;

	switch (ExtSortMode) {
	case 1:  FextInfoList->CustomSort(FextComp_Count); break;
	case 2:  FextInfoList->CustomSort(FextComp_Size);  break;
	case 3:  FextInfoList->CustomSort(FextComp_Ave);   break;
	default: FextInfoList->CustomSort(FextComp_Ext);
	}

	if (!cur_fext.IsEmpty()) {
		int idx = FextInfoList->IndexOf(cur_fext);
		if (idx!=-1) InfoListBox->ItemIndex = idx;
	}
	FextInfHeader->Repaint();
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::SortListF(int mode)
{
	UnicodeString cur_fnam;
	int cur_idx = FileListBox->ItemIndex;
	if (cur_idx>=0 && cur_idx<FileItemList->Count) cur_fnam = FileItemList->Strings[cur_idx];

	if (mode>=0 && mode<2) FileSortMode = mode;
	if (FileSortMode<0 || FileSortMode>=2) FileSortMode = 0;

	switch (FileSortMode) {
	case 0:  FileItemList->CustomSort(FextComp_Name); break;
	default: FileItemList->CustomSort(FextComp_Path);
	}

	if (!cur_fnam.IsEmpty()) {
		int idx = FileItemList->IndexOf(cur_fnam);
		if (idx!=-1) FileListBox->ItemIndex = idx;
	}
	FileListHeader->Repaint();
}

//---------------------------------------------------------------------------
//頭文字サーチ
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::IniSearchList(TListBox *lp, UnicodeString ptn)
{
	TStringList *lst = (lp->Tag==0)? FextInfoList.get() : FileItemList.get();
	TRegExOptions opt; opt << roIgnoreCase;
	int idx = lp->ItemIndex;
	int idx0=-1, idx1=-1;
	for (int i=0; i<lst->Count && idx1==-1; i++) {
		if (i<=idx && idx0!=-1) continue;
		UnicodeString lbuf = (lp->Tag==0)? get_tkn_r(lst->Strings[i], L'.')
										 : ExtractFileName(lst->Strings[i]);
		if (TRegEx::IsMatch(lbuf, ptn, opt)) ((i<=idx)? idx0 : idx1) = i;
	}
	idx = (idx1!=-1)? idx1 : idx0;
	if (idx!=-1) {
		lp->ItemIndex = idx;
		lp->OnClick(lp);
	}
}

//---------------------------------------------------------------------------
//カーソル位置のファイル名を取得
//---------------------------------------------------------------------------
UnicodeString __fastcall TFileExtensionDlg::GetCurFileItem(int idx)
{
	UnicodeString fnam;
	if (idx==-1) idx = FileListBox->ItemIndex;
	if (idx>=0 && idx<FileItemList->Count) {
		fnam = FileItemList->Strings[idx];
		if (!fnam.IsEmpty()) fnam = IncludeTrailingPathDelimiter(PathName) + fnam;
	}
	return fnam;
}

//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FextInfBarDrawPanel(TStatusBar *StatusBar, TStatusPanel *Panel,
		const TRect &Rect)
{
	TCanvas *cv = StatusBar->Canvas;
	cv->Font->Assign(StatusBar->Font);
	cv->Brush->Color = TStyleManager::ActiveStyle->GetSystemColor(clBtnFace);
	cv->FillRect(Rect);

	UnicodeString lbuf = Panel->Text;
	int xp = ((Panel->Index==2)? Rect.Left + SizeSctWd - SCALED_THIS(4) : Rect.Right)
				- cv->TextWidth(lbuf) - SCALED_THIS(4);
	int yp = Rect.Top + (Rect.Height() - cv->TextHeight(lbuf)) / 2;
	cv->Font->Color = TStyleManager::ActiveStyle->GetSystemColor(clBtnText);
	cv->TextOut(xp, yp, lbuf);
}
//---------------------------------------------------------------------------
//ヘッダの描画
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FextHeaderDrawSection(THeaderControl *HeaderControl,
		THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	int mk_mode = 0;

	if (HeaderControl->Tag==0) {
		if (Section->Index>=0 && Section->Index<4 && Section->Index==ExtSortMode)
			mk_mode = ExtSortOdr[Section->Index];
	}
	else {
		if (Section->Index>=0 && Section->Index<2 && Section->Index==FileSortMode)
			mk_mode = FileSortOdr[Section->Index];
	}

	draw_SortHeader(HeaderControl, Section, Rect, mk_mode);
}

//---------------------------------------------------------------------------
//拡張子一覧: ソート変更
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FextInfHeaderSectionClick(THeaderControl *HeaderControl,
		THeaderSection *Section)
{
	int idx = Section->Index;
	if (idx<0 || idx>=4) return;

	if (idx==ExtSortMode)  ExtSortOdr[idx] = -ExtSortOdr[idx];
	SortListX(idx);
	InfoListBox->Invalidate();
	InfoListBoxClick(NULL);
}

//---------------------------------------------------------------------------
//拡張子一覧の描画
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::InfoListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	if (Index<0 || Index>=FextInfoList->Count) return;

	ext_inf_rec *ip = (ext_inf_rec*)FextInfoList->Objects[Index];

	TListBox *lp = (TListBox*)Control;
	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);

	TColor bgcol = get_AltBgCol(Index);
	cv->Brush->Color = bgcol;
	cv->FillRect(Rect);

	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + get_TopMargin(cv);

	UnicodeString fext = FextInfoList->Strings[Index];
	//アイコン
	if (IconMode==1) {
		HICON hIcon = get_fext_SmallIcon(fext);
		if (hIcon) ::DrawIconEx(cv->Handle, xp, yp, hIcon, SCALED_THIS(16), SCALED_THIS(16), 0, NULL, DI_NORMAL);
	}

	//拡張子
	cv->Font->Color = get_ExtColor(fext);
	int i_w = SCALED_THIS(IconMode==1? 20 : 0);
	cv->TextOut(xp + i_w, yp, minimize_str(fext, cv, FExtSctWd - i_w, true));
	xp += FExtSctWd - SCALED_THIS(8);

	//ファイル数
	UnicodeString lbuf = get_size_str_B(ip->f_count, 7);
	cv->Font->Color = get_ListFgCol();
	cv->TextOut(xp + FCntSctWd - cv->TextWidth(lbuf), yp, lbuf);
	xp += FCntSctWd;

	//合計サイズ
	lbuf = get_size_str_G(ip->f_size, ((SizeFormatMode>0)? 7 : 10), SizeDecDigits, SizeFormatMode);

	float r = (TotalSize>0)? (1.0 * ip->f_size/TotalSize) : 0.0;
	cv->Font->Color = get_SizeColor(ip->f_size, get_ListFgCol());
	cv->TextOut(xp + SizeSctWd - cv->TextWidth(lbuf), yp, lbuf);
	cv->Font->Color = get_ListFgCol();
	lbuf.sprintf(L" %4.1f%%", r * 100.0);
	cv->TextOut(xp + SizeSctWd + PercSctWd - cv->TextWidth(lbuf), yp, lbuf);
	xp += SizeSctWd + PercSctWd + SCALED_THIS(8);

	//グラフ
	TRect rc = Rect;
	rc.Left = xp; rc.Right = xp + SCALED_THIS(100);
	rc.Top += SCALED_THIS(6); rc.Bottom -= SCALED_THIS(6);
	draw_BarGraph(cv, rc, r);
	xp += SCALED_THIS(108);

	//平均サイズ
	lbuf = get_size_str_G(ip->av_size, 10, SizeDecDigits);
	cv->Brush->Color = bgcol;
	cv->Font->Color  = get_SizeColor(ip->av_size, get_ListFgCol());
	cv->TextOut(xp + SizeSctWd - cv->TextWidth(lbuf), yp, lbuf);

	//カーソル
	draw_ListCursor2(lp, Rect, Index, State);
}

//---------------------------------------------------------------------------
//拡張子一覧: キー操作
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::InfoListBoxKeyDown(TObject *Sender, WORD &Key,
		TShiftState Shift)
{
	TListBox *lp = (TListBox*)Sender;
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);
	UnicodeString cmd_V  = Key_to_CmdV(KeyStr);

	if (ExeCmdListBox(lp, cmd_F) || ExeCmdListBox(lp, cmd_V))
		InfoListBoxClick(NULL);
	else if (SameText(cmd_F, L"ReturnList"))
		ModalResult = mrCancel;
	else if (is_ToRightOpe(KeyStr, cmd_F) || equal_ENTER(KeyStr))
		FileListBox->SetFocus();
	//頭文字サーチ
	else if (is_IniSeaKey(KeyStr))	//KeyStr に正規表現パターンが返る
		IniSearchList(lp, KeyStr);
	//右クリックメニュー
	else if (contained_wd_i(KeysStr_Popup, KeyStr))
		show_PopupMenu(lp);
	else return;

	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::InfoListBoxKeyPress(TObject *Sender, System::WideChar &Key)
{
	//インクリメンタルサーチを回避
	Key = 0;
}

//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::InfoListBoxClick(TObject *Sender)
{
	SaveFileListPosition();
	CurExtInfo = nullptr;
	FileListBox->Clear();
	FileItemList->Clear();
	CurFileCount = 0;
	FileInfBar->Panels->Items[0]->Text = EmptyStr;

	int idx = InfoListBox->ItemIndex;
	if (idx>=0 && idx<FextInfoList->Count) {
		ext_inf_rec *ip = (ext_inf_rec*)FextInfoList->Objects[idx];
		CurFileCount = ip->f_count;
		FileItemList->Text = ip->f_names;
		SortListF();
		FileListBox->Count = FileItemList->Count + ((ip->f_count>MAX_FLIST_CNT)? 1 : 0);
		CurExtInfo = ip;
		if (FileItemList->Count>0) {
			int file_idx = FileItemList->IndexOf(ip->cur_file);
			FileListBox->ItemIndex = (file_idx>=0)? file_idx : 0;
			//ソート順が変わった場合も、カーソルの画面内の位置を保つ
			int top_idx = ip->top_index;
			if (file_idx>=0 && ip->cur_index>=0) top_idx += file_idx - ip->cur_index;
			FileListBox->TopIndex = std::max(0, std::min(top_idx, FileListBox->Count - 1));
		}
		UnicodeString msg = FextInfoList->Strings[idx];
		__int64 g_size = ip->oc_size - ip->f_size;
		msg.cat_sprintf(L"    ファイル数:%s  合計:%s  占有:%s",
			get_size_str_B(ip->f_count, 0).c_str(),
			get_size_str_G(ip->f_size, 0, SizeDecDigits).c_str(),
			get_size_str_G(ip->oc_size, 0, SizeDecDigits).c_str());
		if (ip->oc_size>0) {
			msg.cat_sprintf(L"  ギャップ:%s(%.1f%%)",
				get_size_str_G(g_size, 0, SizeDecDigits).c_str(), 100.0 * g_size/ip->oc_size);
		}
		msg.cat_sprintf(L"  平均:%s", get_size_str_G(ip->av_size, 0, SizeDecDigits).c_str());
		FileInfBar->Panels->Items[0]->Text = msg;
	}

	FileScrPanel->UpdateKnob();
}
//---------------------------------------------------------------------------
//ファイル一覧の描画
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FileListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	if (Index<0 || Index>=FileListBox->Count) return;

	TListBox *lp = (TListBox*)Control;
	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);

	cv->Brush->Color = get_AltBgCol(Index);
	cv->FillRect(Rect);

	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + get_TopMargin(cv);

	if (Index==MAX_FLIST_CNT) {
		cv->Font->Color = col_Teal;
		cv->TextOut(xp, yp, UnicodeString().sprintf(L"…他 %u Files", CurFileCount - MAX_FLIST_CNT));
	}
	else {
		int w_fn = FileListHeader->Sections->Items[0]->Width;
		UnicodeString fnam = GetCurFileItem(Index);
		if (IniFile->IsMarked(fnam)) {
			cv->Brush->Color = col_bgMark;
			TRect mrc  = Rect;
			mrc.Left   = xp;
			mrc.Right  = xp + w_fn + SCALED_THIS(4);
			mrc.Bottom = yp + cv->TextHeight(L"Q");
			cv->FillRect(mrc);
		}

		cv->Font->Color = get_ListFgCol();

		//拡張子非分離
		if (NoSpaceFExt) {
			cv->TextOut(xp, yp, minimize_str(ExtractFileName(fnam), cv, w_fn, OmitEndOfName));
		}
		//拡張子分離
		else {
			UnicodeString fext = get_extension(fnam);
			int x_wd = std::min(cv->TextWidth(get_FExtMaxStr()), cv->TextWidth(fext.UpperCase()));
			int x_fx = Rect.Left + w_fn - x_wd - SCALED_THIS(8);
			cv->TextOut(xp, yp, minimize_str(get_base_name(fnam), cv, x_fx - xp, OmitEndOfName));
			cv->TextOut(x_fx, yp, minimize_str(fext, cv, x_wd, true));
		}
		xp += w_fn;

		UnicodeString pnam = ExtractFilePath(fnam).Delete(1, PathName.Length());
		if (!pnam.IsEmpty()) {
			TRect rc = Rect;
			if (ScrBarStyle>0) {
				rc.SetWidth(FileScrPanel->ParentPanel->Width);
				if (FileScrPanel->VisibleV) rc.Right -= (FileScrPanel->KnobWidth - 1);
			}
			cv->Font->Color = col_Folder;
			PathNameOut(pnam, cv, xp, yp, rc.Right - xp - SCALED_THIS(4));
		}
	}

	//カーソル
	if (lp->Focused() || FileInfoDlg->Visible) draw_ListCursor2(lp, Rect, Index, State);
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FileListBoxData(TWinControl *Control, int Index, UnicodeString &Data)
{
	Data = (Index<=MAX_FLIST_CNT)? GetCurFileItem(Index) : EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FileListBoxEnter(TObject *Sender)
{
	TListBox *lp = (TListBox*)Sender;
	if (lp->Count>0 && lp->ItemIndex<0) lp->ItemIndex = 0;
	FileListBoxClick(NULL);
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FileListBoxExit(TObject *Sender)
{
	SaveFileListPosition();

	FileInfBar->Panels->Items[0]->Text = EmptyStr;
}

//---------------------------------------------------------------------------
//拡張子ごとにファイル一覧の位置を保持
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::SaveFileListPosition()
{
	if (!CurExtInfo) return;
	int idx = FileListBox->ItemIndex;
	if (idx>=0 && idx<FileItemList->Count) {
		CurExtInfo->cur_file = FileItemList->Strings[idx];
		CurExtInfo->cur_index = idx;
	}
	CurExtInfo->top_index = FileListBox->TopIndex;
}

//---------------------------------------------------------------------------
//ファイル一覧: キー操作
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FileListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);
	UnicodeString cmd_V  = Key_to_CmdV(KeyStr);
	UnicodeString fnam	 = GetCurFileItem();

	TListBox *lp = (TListBox*)Sender;
	if (ExeCmdListBox(lp, cmd_F) || ExeCmdListBox(lp, cmd_V)) {
		FileListBoxClick(NULL);
	}
	else if (contained_wd_i(L"Mark|Mark_ND", cmd_F)) {
		if (!fnam.IsEmpty()) {
			IniFile->FileMark(fnam, -1);
			if (SameText(cmd_F, L"Mark")) ListBoxCursorDown(lp);
			lp->Invalidate();
		}
		else beep_Warn();
	}
	else if (SameText(cmd_F, L"ReturnList")) {
		ModalResult = mrCancel;
	}
	else if (is_ToLeftOpe(KeyStr, cmd_F)) {
		InfoListBox->SetFocus();
	}
	else if (equal_ENTER(KeyStr)) {
		if (!fnam.IsEmpty()) {
			FileName = fnam;  ModalResult = mrOk;
		}
		else beep_Warn();
	}
	//頭文字サーチ
	else if (is_IniSeaKey(KeyStr)) {	//KeyStr に正規表現パターンが返る
		IniSearchList(lp, KeyStr);
	}
	//ファイル情報
	else if (StartsText(L"ShowFileInfo", cmd_F)) {
		ShowFileInfoAction->Execute();
	}
	//プロパティ
	else if (SameText(cmd_F, L"PropertyDlg")) {
		PropertyAction->Execute();
	}
	//右クリックメニュー
	else if (contained_wd_i(KeysStr_Popup, KeyStr)) {
		show_PopupMenu(lp);
	}
	else return;

	Key = 0;
}

//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FileListBoxClick(TObject *Sender)
{
	UnicodeString fnam = GetCurFileItem();
	if (!fnam.IsEmpty()) {
		UnicodeString lbuf = get_file_attr_str(file_GetAttr(fnam));
		__int64 f_size = get_file_size(fnam);
		lbuf.cat_sprintf(L"  %s    サイズ:%s",
			format_DateTime(get_file_age(fnam)).c_str(), get_size_str_G(f_size, 0, SizeDecDigits).c_str());
		if (ClusterSize>0) {
			__int64 clu_n  = f_size/ClusterSize + ((f_size%ClusterSize>0)? 1 : 0);
			__int64 o_size = clu_n * ClusterSize;
			lbuf.cat_sprintf(L"  占有:%s", get_size_str_G(o_size, 0, SizeDecDigits).c_str());
			if (o_size>0) {
				__int64 g_size = o_size - f_size;
				lbuf.cat_sprintf(L"  ギャップ:%s(%.1f%%)",
					get_size_str_G(g_size, 0, SizeDecDigits).c_str(), 100.0 * g_size/o_size);
			}
		}
		FileInfBar->Panels->Items[0]->Text = lbuf;
	}
	else {
		FileInfBar->Panels->Items[0]->Text = EmptyStr;
	}
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FileListHeaderSectionResize(THeaderControl *HeaderControl,
		THeaderSection *Section)
{
	int wd = ClientWidth - FileListHeader->Sections->Items[0]->Width;
	FileListHeader->Sections->Items[1]->Width = (wd>0)? wd : 0;
	FileListBox->Invalidate();
}

//---------------------------------------------------------------------------
//ソート変更
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FileListHeaderSectionClick(THeaderControl *HeaderControl,
		THeaderSection *Section)
{
	int idx = Section->Index;
	if (idx<0 || idx>=2) return;

	if (idx==FileSortMode)  FileSortOdr[idx] = -FileSortOdr[idx];
	SortListF(idx);
	FileListBox->Invalidate();
	FileListBoxClick(NULL);
}

//---------------------------------------------------------------------------
//クリップボードにコピー
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FextClipCopyActionExecute(TObject *Sender)
{
	auto r_lst = std::make_unique<TStringList>();
	GetResult(r_lst.get());
	copy_to_Clipboard(r_lst->Text);
}
//---------------------------------------------------------------------------
//ログに出力
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FextLogOutActionExecute(TObject *Sender)
{
	auto r_lst = std::make_unique<TStringList>();
	GetResult(r_lst.get());
	AddLogStrings(r_lst.get());
}
//---------------------------------------------------------------------------
//ファイルに保存
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FextSaveActionExecute(TObject *Sender)
{
	int mode = ((TAction*)Sender)->Tag;

	UserModule->SaveTxtDlg->Title = LoadUsrMsg(USTR_SaveAs, (mode==1)? L"一覧(CSV)" : (mode==2)? L"一覧(TSV)" : L"一覧");
	UserModule->SaveTxtDlg->Filter		  = (mode==1)? F_FILTER_CSV : (mode==2)? F_FILTER_TSV : F_FILTER_TXT;
	UserModule->SaveTxtDlg->DefaultExt	  = (mode==1)? L"csv" : (mode==2)? L"tsv" : L"txt";
	UserModule->SaveTxtDlg->FileName	  = (mode==1)? L"*.csv" : (mode==2)? L"*.tsv" : L"*.txt";
	UserModule->SaveTxtDlg->InitialDir	  = PathName;
	UserModule->SaveTxtDlg->EncodingIndex = SaveEncIndex;
	if (UserModule->SaveTxtDlg->Execute()) {
		SaveEncIndex = UserModule->SaveTxtDlg->EncodingIndex;

		auto fbuf = std::make_unique<TStringList>();
		GetResult(fbuf.get(), mode);

		if (!saveto_TextFile(UserModule->SaveTxtDlg->FileName, fbuf.get(), SaveEncIndex))
			msgbox_ERR(LoadUsrMsg(USTR_FaildSave, USTR_List));
	}
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FextOutActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (FextInfoList->Count>0);
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FextCsvActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = InfoListBox->Focused();
	ap->Enabled = (FextInfoList->Count>0);
}

//---------------------------------------------------------------------------
//ファイラーで拡張子検索
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::FextMaskFindActionExecute(TObject *Sender)
{
	int idx = InfoListBox->ItemIndex;
	if (idx>=0 && idx< FextInfoList->Count) {
		FextMask	= L"*" + FextInfoList->Strings[idx];
		ModalResult = mrOk;
	}
}

//---------------------------------------------------------------------------
//拡張子一覧: ソート
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::SortFextActionExecute(TObject *Sender)
{
	SortListX(((TAction*)Sender)->Tag);
	InfoListBox->Invalidate();
	InfoListBoxClick(NULL);
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::SortFextActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = InfoListBox->Focused();
	ap->Checked = (ap->Tag==ExtSortMode);
}

//---------------------------------------------------------------------------
//ファイル一覧: ソート
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::SortFileActionExecute(TObject *Sender)
{
	SortListF(((TAction*)Sender)->Tag);
	FileListBox->Invalidate();
	FileListBoxClick(NULL);
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::SortFileActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = FileListBox->Focused();
	ap->Checked = (ap->Tag==FileSortMode);
}

//---------------------------------------------------------------------------
//ファイル情報
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::ShowFileInfoActionExecute(TObject *Sender)
{
	FileInfoDlg->ShowModalEx(GetCurFileItem());
}
//---------------------------------------------------------------------------
//ファイルのプロパティ
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::PropertyActionExecute(TObject *Sender)
{
	pos_ListBoxItem(FileListBox, FileListHeader->Sections->Items[0]->Width/2);
	ShowPropertyDialog(GetCurFileItem());
}
//---------------------------------------------------------------------------
void __fastcall TFileExtensionDlg::PropertyActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = FileListBox->Focused();
	ap->Enabled = !GetCurFileItem().IsEmpty();
}
//---------------------------------------------------------------------------

