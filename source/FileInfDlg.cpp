//----------------------------------------------------------------------//
// NyanFi																//
//  ファイル情報/項目の集計												//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "MainFrm.h"
#include "SubView.h"
#include "FileInfDlg.h"
#include "TxtViewer.h"
#include "csv_calc_stats.h"
#include <algorithm>
#include <cmath>
#include <vector>

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFileInfoDlg *FileInfoDlg;

namespace {
struct FileRecDeleter
{
	void operator()(file_rec *fp) const
	{
		if (fp) del_file_rec(fp);
	}
};

using FileRecPtr = std::unique_ptr<file_rec, FileRecDeleter>;

class FileRecResetter
{
	file_rec *&FFileRec;

public:
	explicit FileRecResetter(file_rec *&file_rec_ref)
		: FFileRec(file_rec_ref)
	{
	}

	~FileRecResetter()
	{
		FFileRec = NULL;
	}
};
}

//---------------------------------------------------------------------------
__fastcall TFileInfoDlg::TFileInfoDlg(TComponent* Owner)
	: TForm(Owner),
	  DlgInitialized(false),
	  Max_freq(0),
	  MaxColWd0(0),
	  MaxColWd1(0),
	  MaxColWd2(0),
	  MaxColWd3(0),
	  FreqIndex(0),
	  CalcDetail(false),
	FileRec(nullptr),
	  isAppInfo(false),
	  isGitInfo(false),
	  inhNxtPre(false),
	  inhImgPrv(false),
	  useImgPrv(false),
	  isCalcItem(false),
	  CsvCol(-1),
	  TopIsHeader(false),
	DataList(nullptr),
	  ItemList(std::make_unique<TStringList>())
{
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::FormCreate(TObject *Sender)
{
	DlgInitialized = false;

	FileRec   = NULL;
	isAppInfo = isGitInfo = isCalcItem = false;
	inhNxtPre = inhImgPrv = useImgPrv = false;

	CsvCol	 = -1;
	DataList = NULL;

	ListScrPanel = std::make_unique<UsrScrollPanel>(ListPanel, InfListBox, USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);
	InfListBox->Tag = LBTAG_FIF_LIST | LBTAG_OPT_FIF2 | LBTAG_OPT_ZOOM;
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	DlgInitialized = false;

	CmdStr = EmptyStr;
	useImgPrv = !inhImgPrv && !isCalcItem && !isAppInfo && !isGitInfo;

	JumpFileName = EmptyStr;

	if (isCalcItem)
		IniFile->LoadPosInfo(this, DialogCenter, L"CalcItem");
	else
		IniFile->LoadPosInfo(this, DialogCenter);

	if (isCalcItem) CalcDetail = IniFile->ReadBoolGen(L"CsvCalcDetail", false);

	if (!isAppInfo && !isGitInfo) InfListBox->Clear();

	set_ListBoxItemHi(InfListBox, FileInfFont);
	set_UsrScrPanel(ListScrPanel.get());
	InfListBox->Color = get_InfBgCol();

	if (!UpdateInfo()) ::PostMessage(Handle, WM_CLOSE, 0, 0);

	ImgPreviewAction->Checked = useImgPrv? IniFile->ReadBoolGen(L"FileInfoImgPrv") : false;
	if (ImgPreviewAction->Checked) {
		if (!SubViewer->Visible) {
			SubViewer->formFileInf = true;
			SubViewer->Show();
		}
		if (FileRec) SubViewer->DrawImage(FileRec->f_name);
		SetFocus();
	}

	DlgInitialized = true;
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	if (isCalcItem) {
		IniFile->SavePosInfo(this, L"CalcItem");
		IniFile->WriteBoolGen(L"CsvCalcDetail", CalcDetail);
	}
	else {
		IniFile->SavePosInfo(this);
		if (useImgPrv) IniFile->WriteBoolGen(L"FileInfoImgPrv", ImgPreviewAction);
		if (SubViewer->Visible) SubViewer->Close();
	}

	FileRec    = NULL;
	isAppInfo  = isGitInfo = false;
	isCalcItem = inhNxtPre = inhImgPrv = useImgPrv = false;
	CsvCol	   = -1;
	DataList   = NULL;
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::FormResize(TObject *Sender)
{
	if (isCalcItem) InfListBox->Invalidate();
}

//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (isCalcItem)
		SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_TV) L"#CsvCalc");
	else
		SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#ShowFileInfo");
}
//---------------------------------------------------------------------------
//指定ファイルの情報表示 (前後移動禁止)
//---------------------------------------------------------------------------
int __fastcall TFileInfoDlg::ShowModalEx(UnicodeString fnam)
{
	int res = mrNone;
	if (file_exists(fnam)) {
		FileRecPtr cfp(cre_new_file_rec(fnam));
		if (!cfp) return res;

		FileRec   = cfp.get();
		FileRecResetter file_rec_resetter(FileRec);
		inhImgPrv = !test_FileExt(cfp->f_ext, FEXT_IMAGE + get_img_fext() + L".mp3.flac" + FEXT_INDIVICO);
		inhNxtPre = true;
		res = ShowModal();
	}

	return res;
}

//---------------------------------------------------------------------------
//一覧の更新
//---------------------------------------------------------------------------
bool __fastcall TFileInfoDlg::UpdateInfo()
{
	TListBox *lp = InfListBox;

	if (isAppInfo) {
		set_FormTitle(this, L"アプリケーション情報");
		assign_InfListBox(lp, ItemList.get(), ListScrPanel.get());
		return true;
	}

	if (isGitInfo) {
		set_FormTitle(this, L"コミット情報");
		assign_InfListBox(lp, ItemList.get(), ListScrPanel.get());
		return true;
	}

	//項目の集計
	if (isCalcItem) {
		try {
			const int line_count = DataList? DataList->Count : 0;
			const int first_line = (TopIsHeader && line_count>0)? 1 : 0;
			const int row_count = line_count-first_line;
			const bool viewer_data = TxtViewer && DataList==TxtViewer->TxtBufList.get();
			UnicodeString top_str = line_count>0? DataList->Strings[0] : EmptyStr;
			const bool is_csv = viewer_data? !TxtViewer->isTSV : !ContainsStr(top_str, L"\t");
			set_FormTitle(this, is_csv? L"CSV項目の集計" : L"TSV項目の集計");
			if (CsvCol<0) CsvCol = 0;
			UnicodeString item_name;
			if (TopIsHeader && line_count>0)
				item_name = is_csv? get_csv_item(top_str, CsvCol) : get_tsv_item(top_str, CsvCol);
			if (item_name.IsEmpty()) item_name.sprintf(L"項目%d", CsvCol+1);

			int empty_count = 0, missing_count = 0, invalid_count = 0;
			std::vector<long double> values;
			values.reserve(row_count);
			for (int i=first_line; i<line_count; ++i) {
				UnicodeString line = DataList->Strings[i];
				if (Trim(line).IsEmpty()) { ++empty_count; continue; }
				TStringDynArray fields = is_csv? get_csv_array(line, CsvCol+1) : split_strings_tab(line);
				if (CsvCol>=fields.Length) { ++missing_count; continue; }
				UnicodeString field = Trim(fields[CsvCol]);
				if (field.IsEmpty()) { ++empty_count; continue; }
				long double value;
				if (!CsvCalcStats::ParseNumber(std::wstring(field.c_str(), field.Length()), value)) {
					++invalid_count;
					continue;
				}
				values.push_back(value);
			}
			const int count = static_cast<int>(values.size());
			auto result = CsvCalcStats::Calculate(values);
			auto number = [](long double v) { return UnicodeString(CsvCalcStats::FormatNumber(v).c_str()); };
			const auto boundary_labels = CsvCalcStats::FormatBoundaries(result.edges);
			auto info = std::make_unique<TStringList>();
			UnicodeString tmp;
			FreqIndex = 0;
			add_PropLine(L"項目名", item_name, info.get());
			if (CalcDetail) {
				add_PropLine(L"対象列", CsvCol+1, info.get());
				tmp = L"対象行なし";
				if (row_count>0) tmp.sprintf(L"読み込み済みの %d～%d 行", first_line+1, line_count);
				add_PropLine(L"集計範囲", tmp, info.get());
				add_PropLine(L"先頭行", TopIsHeader? L"項目名として除外" : L"集計に含む", info.get());
				if (viewer_data && TxtViewer->isLimited)
					add_PropLine(L"注意", L"読み込みサイズ制限あり。未読部分は集計対象外です。", info.get());
				add_PropLine(L"数値判定", L"項目全体が数値（符号・小数・3桁区切り・指数表記）", info.get());
			}
			info->Add(EmptyStr);
			if (CalcDetail) add_PropLine(L"対象行数", row_count, info.get());
			add_PropLine(L"有効項目数", count, info.get());
			if (CalcDetail) {
				add_PropLine(L"除外項目数", row_count-count, info.get());
				add_PropLine(L"空欄・空行", empty_count, info.get());
				add_PropLine(L"対象列なし", missing_count, info.get());
				add_PropLine(L"数値以外・変換範囲外", invalid_count, info.get());
			}
			if (count==0) {
				info->Add(EmptyStr);
				add_PropLine(L"集計結果", !CalcDetail? L"有効な数値がありません" : row_count==0? L"対象行がありません" :
					(empty_count==row_count? L"対象項目がすべて空欄です" :
					(missing_count==row_count? L"対象列がありません" : L"有効な数値がありません。除外項目の内訳を確認してください。")), info.get());
				assign_InfListBox(lp, info.get(), ListScrPanel.get());
				return true;
			}
			info->Add(EmptyStr);
			add_PropLine(L"合計値", number(result.total), info.get());
			add_PropLine(L"最小値", number(result.minimum), info.get());
			add_PropLine(L"最大値", number(result.maximum), info.get());
			add_PropLine(L"平均値", number(result.mean), info.get());
			add_PropLine(L"中央値", number(result.median), info.get());
			add_PropLine(CalcDetail? L"母分散" : L"分散", number(result.variance), info.get());
			add_PropLine(CalcDetail? L"母標準偏差" : L"標準偏差", number(result.standard_deviation), info.get());
			if (CalcDetail) {
				add_PropLine(L"不偏分散", count>1? number(result.variance*(static_cast<long double>(count)/(count-1))) : L"算出不可（2件以上必要）", info.get());
				add_PropLine(L"標本標準偏差 (n-1)", count>1? number(result.standard_deviation*std::sqrt(static_cast<long double>(count)/(count-1))) : L"算出不可（2件以上必要）", info.get());
				info->Add(EmptyStr);
				add_PropLine(L"第1四分位数", number(result.q1), info.get());
				add_PropLine(L"第3四分位数", number(result.q3), info.get());
				add_PropLine(L"四分位範囲", number(result.q3-result.q1), info.get());
				add_PropLine(L"四分位数の方式", L"位置 (n-1)×p の線形補間（Type 7）", info.get());
			}

			info->Add(EmptyStr);
			FreqIndex = info->Add(CalcDetail?
				L"度数分布（[下限, 上限)：下限を含み上限を含まない。最終区間は上限も含む）" : L"度数分布");
			if (CalcDetail) info->Add(L"区間\t度数\t相対度数\t累積相対度数");
			int cumulative = 0;
			Max_freq = 0;
			for (std::size_t i=0; i<result.frequencies.size(); ++i) {
				int frequency = result.frequencies[i];
				cumulative += frequency;
				Max_freq = std::max(Max_freq, frequency);
				UnicodeString lower = boundary_labels[i].c_str();
				UnicodeString upper = boundary_labels[result.edges.size()==1? 0 : i+1].c_str();
				UnicodeString interval = L"[" + lower + L", " + upper +
					(i+1==result.frequencies.size()? L"]" : L")");
				if (CalcDetail)
					tmp.sprintf(L"\t%d\t%.3f%%\t%.3f%%", frequency, 100.0*frequency/count, 100.0*cumulative/count);
				else
					tmp.sprintf(L"\t%d\t%.3f", frequency, 1.0*cumulative/count);
				info->Add(interval+tmp);
			}
			MaxColWd0 = MaxColWd1 = MaxColWd2 = MaxColWd3 = 0;
			TCanvas *canvas = lp->Canvas;
			canvas->Font->Assign(lp->Font);
			for (int i=FreqIndex+1; i<info->Count; ++i) {
				TStringDynArray fields = split_strings_tab(info->Strings[i]);
				MaxColWd0 = std::max(MaxColWd0, canvas->TextWidth(fields[0]));
				MaxColWd1 = std::max(MaxColWd1, canvas->TextWidth(fields[1]));
				MaxColWd2 = std::max(MaxColWd2, canvas->TextWidth(fields[2]));
				if (fields.Length==4) MaxColWd3 = std::max(MaxColWd3, canvas->TextWidth(fields[3]));
			}
			assign_InfListBox(lp, info.get(), ListScrPanel.get());
			return true;
		}
		catch (const Exception &e) {
			msgbox_ERR(L"CSV/TSV項目の集計に失敗しました。\r\n" + e.Message);
			return false;
		}
		catch (...) {
			msgbox_ERR(L"CSV/TSV項目の集計に失敗しました。");
			return false;
		}
	}

	//ファイル情報
	if (!FileRec) FileRec = NyanFiForm->GetCurFrecPtr(false, true);
	if (FileRec) {
		cursor_HourGlass();

		Caption = UnicodeString().sprintf(L"%s の情報", (FileRec->is_up? FileRec->p_name : FileRec->n_name).c_str());

		if (!FileRec->is_dir && FileRec->is_virtual && !FileRec->failed) FileRec->failed = !SetTmpFile(FileRec);
		if (!FileRec->is_dummy && FileRec->inf_list->Count==0) GetFileInfList(FileRec, true);

		auto i_lst = std::make_unique<TStringList>();
		i_lst->Assign(FileRec->inf_list);

		if (i_lst->Count>=3) {
			int idx = 0;
			if (!FileRec->is_up) {
				i_lst->Strings[idx] = make_PropLine(FileRec->is_dir? L"ディレクトリ名" : L"ファイル名", i_lst->Strings[idx]);
				i_lst->Objects[idx] = (TObject*)LBFLG_FILE_FIF;
				idx++;
				i_lst->Strings[idx] = make_PropLine(L"場所", i_lst->Strings[idx]);
				i_lst->Objects[idx] = (TObject*)LBFLG_PATH_FIF;
			}
			else {
				i_lst->Delete(0);
				i_lst->Strings[idx] = make_PropLine(L"ディレクトリ名", i_lst->Strings[idx]);
				i_lst->Objects[idx] = (TObject*)LBFLG_FILE_FIF;
			}
			idx++;
			i_lst->Strings[idx] = make_PropLine(FileRec->is_ftp? L"パーミッション" : L"属性", FileRec->attr_str);
			i_lst->Objects[idx] = (TObject*)LBFLG_ATTR_FIF;
			idx++;

			//ファイルサイズ
			if (!FileRec->is_dir) {
				//サイズ
				if (FileRec->f_size>=0) {
					i_lst->Insert(idx++,
						get_PropTitle(L"サイズ").cat_sprintf(L"%s (%s)",
							get_size_str_G(FileRec->f_size, 10, SizeDecDigits, 1).c_str(),
							get_size_str_B(FileRec->f_size, 5).c_str()));
				}
				//占有サイズ
				if (!FileRec->is_virtual && !FileRec->is_ftp) {
					int clu_sz = get_ClusterSize(FileRec->p_name);	//クラスタサイズ
					if (clu_sz>0) {
						__int64 o_size;
						if (FileRec->is_dir)
							o_size = FileRec->o_size;
						else {
							__int64 clu_n = FileRec->f_size/clu_sz;
							if (FileRec->f_size%clu_sz>0) clu_n++;
							o_size = (clu_n * clu_sz);
						}
						if (o_size>=0) {
							i_lst->Insert(idx++,
								get_PropTitle(L"占有サイズ").cat_sprintf(L"%s (%s)",
									get_size_str_G(o_size, 10, SizeDecDigits, 1).c_str(),
									get_size_str_B(o_size, 5).c_str()));
						}
					}
				}
			}

			//日時
			i_lst->InsertObject(idx++,
				make_PropLine(L"更新日時", format_DateTime(FileRec->f_time)), (TObject*)LBFLG_TIME_FIF);

			if (!FileRec->is_virtual && !FileRec->is_ftp) {
				HANDLE hFile = ::CreateFile(cv_ex_filename(FileRec->f_name).c_str(),
					GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
				if (hFile!=INVALID_HANDLE_VALUE) {
					FILETIME c_tm, a_tm, w_tm, f_tm;
					if (::GetFileTime(hFile, &c_tm, &a_tm, &w_tm)) {
						i_lst->InsertObject(idx++,
							make_PropLine(L"作成日時", format_DateTime(utc_to_DateTime(&c_tm))),
							(TObject*)LBFLG_TIME_FIF);
						i_lst->InsertObject(idx++,
							make_PropLine(L"アクセス日時", format_DateTime(utc_to_DateTime(&a_tm))),
							(TObject*)LBFLG_TIME_FIF);
					}
					::CloseHandle(hFile);
				}
			}
			i_lst->Insert(idx, EmptyStr);
		}
		assign_InfListBox(lp, i_lst.get());
		cursor_Default();
	}
	else {
		set_FormTitle(this, L"ファイル情報");
	}

	ListScrPanel->UpdateKnob();
	return true;
}

//---------------------------------------------------------------------------
//一覧の描画
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::InfListBoxDrawItem(TWinControl *Control, int Index,
		TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Items->Count) return;

	//度数分布
	if (isCalcItem && FreqIndex>0 && Index>=FreqIndex) {
		TCanvas *cv = lp->Canvas;
		cv->Font->Assign(lp->Font);

		cv->Brush->Color = (State.Contains(odSelected) && lp->Focused())? col_selItem : get_InfBgCol();
		cv->FillRect(Rect);

		int xp = Rect.Left + SCALED_THIS(8);
		int yp = Rect.Top  + SCALED_THIS(1);
		bool use_fgsel = lp->Focused() && is_SelFgCol(State);

		TStringDynArray itm_buf = split_strings_tab(lp->Items->Strings[Index]);
		if (itm_buf.Length==1) {
			cv->Font->Color = use_fgsel? col_fgSelItem : col_fgInfNam;
			cv->TextOut(xp, yp, itm_buf[0]);
		}
		else if (itm_buf.Length==3 || itm_buf.Length==4) {
			cv->Font->Color = use_fgsel? col_fgSelItem : get_InfFgCol();
			const int widths[] = {MaxColWd0, MaxColWd1, MaxColWd2, MaxColWd3};
			for (int column=0; column<itm_buf.Length; ++column) {
				cv->TextOut(xp + widths[column] - cv->TextWidth(itm_buf[column]), yp, itm_buf[column]);
				xp += widths[column] + SCALED_THIS(8);
				cv->Pen->Style = psSolid;
				cv->Pen->Width = 1;
				cv->Pen->Color = col_HR;
				cv->MoveTo(xp, Rect.Top); cv->LineTo(xp, Rect.Bottom);
				xp += SCALED_THIS(8);
			}
			if (CalcDetail && Index==FreqIndex+1) {
				draw_ListCursor2(lp, Rect, Index, State);
				return;
			}
			int n = itm_buf[1].ToIntDef(0);

			//グラフ
			TRect rc = Rect;
			rc.Left  = xp;
			if (ScrBarStyle>0) {
				rc.Right = ListPanel->ClientWidth;
				if (ListScrPanel->VisibleV) rc.Right -= ListScrPanel->KnobWidth;
			}
			rc.Right -= SCALED_THIS(2);
			cv->Brush->Color = col_bgPrgBar;
			if (rc.Right>rc.Left) cv->FillRect(rc);
			if (Max_freq>0 && rc.Right>rc.Left) {
				rc.Right = rc.Left + rc.Width() * (0.9 * n / Max_freq);
				cv->Brush->Color = col_fgPrgBar;
				cv->FillRect(rc);
				cv->Brush->Color = TStyleManager::ActiveStyle->GetSystemColor(clWindowText);
				cv->FrameRect(rc);
			}
		}
	}
	//一般
	else {
		draw_InfListBox(lp, Rect, Index, State);
	}

	draw_ListCursor2(lp, Rect, Index, State);
}

//---------------------------------------------------------------------------
//キー操作
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::InfListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);
	UnicodeString cmd_V  = Key_to_CmdV(KeyStr);
	TListBox *lp = (TListBox*)Sender;

	bool handled = true;
	if (ExeCmdListBox(lp, cmd_F) || ExeCmdListBox(lp, cmd_V)) {
		;
	}
	//前後のファイルへ切り替え
	else if (FileRec && !FileRec->is_ftp && !inhNxtPre && contained_wd_i(L"PrevFile|NextFile", cmd_V)) {
		CmdStr = cmd_V;
		//画面を消さずに残す
		this->Perform(WM_SETREDRAW, 0, (NativeInt)0);
		if (SubViewer->Visible) SubViewer->Perform(WM_SETREDRAW, 0, (NativeInt)0);
		ModalResult = mrRetry;
	}
	else if (SameText(cmd_F, L"PropertyDlg")) {
		PropertyDlgAction->Execute();
	}
	else if (SameText(cmd_F, L"ShowPreview") || SameText(cmd_V, L"ImgPreview")) {
		ImgPreviewAction->Execute();
	}
	else if (SameText(KeyStr, KeyStr_Copy)) {
		CopyAction->Execute();
	}
	else if (contained_wd_i(KeysStr_Popup, KeyStr)) {
		show_PopupMenu(lp);
	}
	else if	(equal_ESC(KeyStr)) {
		ModalResult = mrOk;
	}
	else handled = false;

	if (handled) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::InfListBoxKeyPress(TObject *Sender, System::WideChar &Key)
{
	//インクリメンタルサーチを回避
	if (_istalnum(Key) || Key==VK_SPACE) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::InfListBoxDblClick(TObject *Sender)
{
	OpenLocAction->Execute();
}

//---------------------------------------------------------------------------
//ファイル情報をコピー
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::CopyInfoActionExecute(TObject *Sender)
{
	copy_to_Clipboard(InfListBox->Items->Text);
}
//---------------------------------------------------------------------------
//パス付きファイル名をコピー
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::CopyFileNameActionExecute(TObject *Sender)
{
	CopyFileNameActionUpdate(CopyFileNameAction);
	if (!CopyFileNameAction->Enabled) return;

	UnicodeString fnam = FileRec->is_up? FileRec->p_name : FileRec->f_name;
	copy_to_Clipboard(FileRec->is_ftp? yen_to_slash(fnam) : fnam);
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::CopyFileNameActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	int idx = InfListBox->ItemIndex;
	ap->Visible = !isAppInfo && !isGitInfo && !isCalcItem && FileRec
		&& idx>=0 && idx<2 && idx<InfListBox->Count
		&& ((NativeInt)InfListBox->Items->Objects[idx] & (LBFLG_FILE_FIF|LBFLG_PATH_FIF));
	ap->Enabled = ap->Visible && Active && !FileRec->is_dummy
		&& !(FileRec->is_up? FileRec->p_name : FileRec->f_name).IsEmpty();
}

//---------------------------------------------------------------------------
//項目の値をコピー
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::CopyValueActionExecute(TObject *Sender)
{
	copy_to_Clipboard(Trim(get_tkn_r(ListBoxGetStr(InfListBox), L": ")));
}

//---------------------------------------------------------------------------
//CsvCalc の詳細表示を切り換え
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::CalcDetailActionExecute(TObject *Sender)
{
	if (!isCalcItem) return;
	CalcDetail = !CalcDetail;
	UpdateInfo();
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::CalcDetailActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = isCalcItem;
	ap->Enabled = isCalcItem;
	ap->Checked = CalcDetail;
}

//---------------------------------------------------------------------------
//この項目内容を強調表示
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::EmpItemActionExecute(TObject *Sender)
{
	UnicodeString inam = Trim(get_tkn(ListBoxGetStr(InfListBox), L": "));
	if (!inam.IsEmpty()) {
		auto n_lst = std::make_unique<TStringList>();
		n_lst->Delimiter = L'|';
		n_lst->QuoteChar = L'\0';
		n_lst->DelimitedText = EmpInfItems;
		int idx = n_lst->IndexOf(inam);
		if (idx!=-1) n_lst->Delete(idx); else n_lst->Add(inam);
		EmpInfItems = n_lst->DelimitedText;
		InfListBox->Invalidate();
	}
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::EmpItemActionUpdate(TObject *Sender)
{
	TAction *ap  = (TAction *)Sender;
	NativeInt flag = (NativeInt)ListBoxGetObj(InfListBox);
	UnicodeString inam = ((flag & LBFLG_STD_FINF)==0)? Trim(get_tkn(ListBoxGetStr(InfListBox), L": ")) : EmptyStr;
	ap->Enabled = !inam.IsEmpty();
	ap->Checked = test_word_i(inam, EmpInfItems);
}

//---------------------------------------------------------------------------
//コピー
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::CopyActionExecute(TObject *Sender)
{
	ExeCmdListBox(InfListBox, L"ClipCopy");
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::CopyActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (Active && InfListBox->SelCount>0);
}
//---------------------------------------------------------------------------
//すべて選択
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::SelAllActionExecute(TObject *Sender)
{
	ListBoxSelectAll(InfListBox);
}
//---------------------------------------------------------------------------
//URL/場所を開く
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::OpenLocActionExecute(TObject *Sender)
{
	UnicodeString url = ListBoxGetURL(InfListBox);
	if (Active && !url.IsEmpty()) {
		Execute_ex(url);
	}
	else if (ScrMode==SCMD_FLIST && !isAppInfo && !isGitInfo && !isCalcItem) {
		JumpFileName = InfListBoxGetDir(InfListBox);
		if (!JumpFileName.IsEmpty()) ModalResult = mrOk;
	}
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::OpenLocActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	if (Active && !ListBoxGetURL(InfListBox).IsEmpty()) {
		ap->Caption = L"URLを開く(&W)";
		ap->Visible = true;
	}
	else if (ScrMode==SCMD_FLIST && !isAppInfo && !isGitInfo && !isCalcItem && !InfListBoxGetDir(InfListBox).IsEmpty()) {
		ap->Caption = L"場所を開く(&L)";
		ap->Visible = true;
	}
	else {
		ap->Visible = false;
	}

	ap->Enabled = ap->Visible;
}

//---------------------------------------------------------------------------
//プロパティ
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::PropertyDlgActionExecute(TObject *Sender)
{
	if (FileRec && !FileRec->is_virtual) ShowPropertyDialog(FileRec->f_name);
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::PropertyDlgActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (FileRec && !FileRec->is_virtual);
}
//---------------------------------------------------------------------------
//イメージプレビュー
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::ImgPreviewActionExecute(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Checked = !ap->Checked;

	if (ap->Checked) {
		if (!SubViewer->Visible) {
			SubViewer->formFileInf = true;
			SubViewer->Show();
		}
		if (FileRec) SubViewer->DrawImage(FileRec->f_name);
	}
	else {
		if (SubViewer->Visible) SubViewer->Close();
	}

	SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::ImgPreviewActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Visible = useImgPrv;
	ap->Enabled = ap->Visible && FileRec;
	ap->Checked = ap->Enabled && SubViewer->Visible;
}
//---------------------------------------------------------------------------
