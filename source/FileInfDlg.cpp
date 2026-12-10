//----------------------------------------------------------------------//
// NyanFi																//
//  ファイル情報/項目の集計												//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "MainFrm.h"
#include "SubView.h"
#include "FileInfDlg.h"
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
	  FreqIndex(0),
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
			if (!DataList || DataList->Count==0) Abort();
			UnicodeString top_str = DataList->Strings[0];
			bool IsCSV = !ContainsStr(top_str, "\t");
			set_FormTitle(this, IsCSV? L"CSV項目の集計" : L"TSV項目の集計");
			TStringDynArray top_buf = IsCSV? get_csv_array(top_str, 99) : split_strings_tab(top_str);
			if (CsvCol<0) CsvCol = 0;
			if (CsvCol>=top_buf.Length) Abort();

			//項目名
			UnicodeString i_nam;
			if (TopIsHeader)
				i_nam = IsCSV? get_csv_item(top_str, CsvCol) : get_tsv_item(top_str, CsvCol);
			else
				i_nam.sprintf(L"項目%u", CsvCol + 1);

			long double total = 0.0;
			long double i_max = 0, i_min = 0;
			int f_w = 0;	//小数部の表示桁数
			std::vector<long double> s_values;
			s_values.reserve(DataList->Count - (TopIsHeader? 1 : 0));
			for (int i=(TopIsHeader? 1 : 0); i<DataList->Count; i++) {
				UnicodeString lbuf = DataList->Strings[i];
				UnicodeString istr = extract_top_num_str(IsCSV? get_csv_item(lbuf, CsvCol) : get_tsv_item(lbuf, CsvCol));
				if (istr.IsEmpty()) continue;
				try {
					long double r = istr.ToDouble();
					if (!std::isfinite(r)) continue;
					total += r;
					if (s_values.empty()) {
						i_min = i_max = r;
					}
					else {
						i_min = std::min(i_min, r);
						i_max = std::max(i_max, r);
					}

					s_values.push_back(r);

					int p = istr.Pos('.');
					if (p) f_w = std::max(f_w, istr.Length() - p);
				}
				catch (...) {
					;
				}
			}

			int i_cnt = static_cast<int>(s_values.size());
			if (i_cnt==0) Abort();

			//平均値
			long double i_ave = total/i_cnt;
			//中央値
			std::sort(s_values.begin(), s_values.end());
			long double i_med = (i_cnt%2==1)?
		 		s_values[(i_cnt - 1) / 2] :
				(s_values[i_cnt/2 - 1] + s_values[i_cnt/2]) /2;
			//分散
			long double sum = 0;
			for (long double v : s_values) {
				sum += (v - i_ave) * (v - i_ave);
			}
			long double i_var = sum/i_cnt;
			//標準偏差
			long double i_std = sqrtl(i_var);

			//階級数(スタージェスの公式)
			int k = 1 + (int)(log10l(i_cnt)/log10l(2) + 0.5);
			//階級幅
			long double d = (i_max - i_min)/k;
			//度数分布
			auto freq = std::make_unique<int[]>(k);
			auto f_lst = std::make_unique<TStringList>();
			for (long double v : s_values) {
				for (int j=0; j<k; j++) {
					long double lmt = i_min + d * (j + 1);
					if (f_w==0) lmt = floorl(lmt + 0.5);
					if ((j==(k - 1) && v <=i_max) || (v < lmt)) {
						freq[j]++;	break;
					}
				}
			}

			MaxColWd0 = MaxColWd1 = MaxColWd2 = 0;

			TCanvas *cv = lp->Canvas;
			cv->Font->Assign(lp->Font);

			Max_freq = 0;
			for (int i=0; i<k; i++) Max_freq = std::max(Max_freq, freq[i]);
			if (Max_freq>0) {
				int f_sum = 0;
				for (int i=0; i<k; i++) {
					UnicodeString s0, s1, s2;
					//階級下限値
					long double lmt = i_min + d * i;
					if (f_w==0) lmt = floorl(lmt + 0.5);
					s0.sprintf(L"%s～", ldouble_to_str(lmt, f_w).c_str());
					//度数
					s1 = IntToStr(freq[i]);
					f_sum += freq[i];
					//累積相対度数
					s2.sprintf(L"%.3f", 1.0*f_sum/i_cnt);
					f_lst->Add(s0 + L"\t" + s1 + L"\t" + s2);
					MaxColWd0 = std::max(MaxColWd0, cv->TextWidth(s0));
					MaxColWd1 = std::max(MaxColWd1, cv->TextWidth(s1));
					MaxColWd2 = std::max(MaxColWd2, cv->TextWidth(s2));
				}
			}

			//結果表示
			auto i_lst = std::make_unique<TStringList>();
			UnicodeString tmp;
			FreqIndex = 0;
			add_PropLine(L"項目名",		i_nam,	i_lst.get());
			i_lst->Add(EmptyStr);
			add_PropLine(L"有効項目数",	i_cnt,	i_lst.get());
			add_PropLine(L"合計値",		ldouble_to_str(total, f_w),	i_lst.get());
			add_PropLine(L"最小値",		ldouble_to_str(i_min, f_w),	i_lst.get());
			add_PropLine(L"最大値",		ldouble_to_str(i_max, f_w),	i_lst.get());
			i_lst->Add(EmptyStr);
			add_PropLine(L"平均値",		ldouble_to_str(i_ave, f_w + 1),	i_lst.get());
			add_PropLine(L"中央値",		ldouble_to_str(i_med, f_w),		i_lst.get());
			add_PropLine(L"分散",		ldouble_to_str(i_var, f_w + 1),	i_lst.get());
			add_PropLine(L"標準偏差",	ldouble_to_str(i_std, f_w + 1),	i_lst.get());
			if (f_lst->Count>0) {
				i_lst->Add(EmptyStr);
				FreqIndex = i_lst->Add(L"度数分布");
				i_lst->AddStrings(f_lst.get());
			}
			assign_InfListBox(lp, i_lst.get(), ListScrPanel.get());
			return true;
		}
		catch (...) {
			msgbox_ERR(L"有効な数値項目がありません");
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
		else if (itm_buf.Length==3) {
			//階級
			cv->Font->Color = use_fgsel? col_fgSelItem : get_InfFgCol();
			cv->TextOut(xp + MaxColWd0 - cv->TextWidth(itm_buf[0]), yp, itm_buf[0]);
			xp += MaxColWd0 + SCALED_THIS(8);
			//区切り線
			cv->Pen->Style = psSolid;
			cv->Pen->Width = 1;
			cv->Pen->Color = col_HR;
			cv->MoveTo(xp, Rect.Top);  cv->LineTo(xp, Rect.Bottom);
			//度数
			xp += SCALED_THIS(8);
			int n = itm_buf[1].ToIntDef(0);
			cv->TextOut(xp + MaxColWd1 - cv->TextWidth(itm_buf[1]), yp, itm_buf[1]);
			xp += MaxColWd1 + SCALED_THIS(4);
			cv->MoveTo(xp, Rect.Top);  cv->LineTo(xp, Rect.Bottom);
			//累積相対度数
			xp += SCALED_THIS(8);
			cv->TextOut(xp + MaxColWd2 - cv->TextWidth(itm_buf[2]), yp, itm_buf[2]);
			xp += MaxColWd2 + SCALED_THIS(4);

			//グラフ
			TRect rc = Rect;
			rc.Left  = xp;
			if (ScrBarStyle>0) {
				rc.Right = ListPanel->ClientWidth;
				if (ListScrPanel->VisibleV) rc.Right -= ListScrPanel->KnobWidth;
			}
			rc.Right -= SCALED_THIS(2);
			cv->Brush->Color = col_bgPrgBar;
			cv->FillRect(rc);
			if (Max_freq>0) {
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
//項目の値をコピー
//---------------------------------------------------------------------------
void __fastcall TFileInfoDlg::CopyValueActionExecute(TObject *Sender)
{
	copy_to_Clipboard(Trim(get_tkn_r(ListBoxGetStr(InfListBox), L": ")));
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
	int flag = (int)ListBoxGetObj(InfListBox);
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
