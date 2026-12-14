//----------------------------------------------------------------------//
// NyanFi																//
//  ドライブ一覧														//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "InpExDlg.h"
#include "MainFrm.h"
#include "DrvGraph.h"
#include "DriveDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TSelDriveDlg *SelDriveDlg = nullptr;

namespace {
struct CursorRestorer
{
	~CursorRestorer()
	{
		cursor_Default();
	}
};

class ErrorModeRestorer
{
private:
	UINT OldMode;

public:
	explicit ErrorModeRestorer(UINT mode)
		: OldMode(::SetErrorMode(mode))
	{
	}

	~ErrorModeRestorer()
	{
		::SetErrorMode(OldMode);
	}
};
}

//---------------------------------------------------------------------------
__fastcall TSelDriveDlg::TSelDriveDlg(TComponent* Owner)
	: TForm(Owner),
	  MaxUsedTextWidth(0),
	  MaxFreeTextWidth(0),
	  RemoteRow(-1),
	  ToRemote(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::FormCreate(TObject *Sender)
{
	GridScrPanel = std::make_unique<UsrScrollPanel>(GridPanel, DriveGrid,
		USCRPNL_FLAG_P_WP | USCRPNL_FLAG_G_WP | USCRPNL_FLAG_HS);
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	ToRemote = false;
	IniFile->LoadPosInfo(this, DialogCenter);
	OptPanel->Visible	= IniFile->ReadBoolGen(L"DriveDlgShowOpt",	true);
	BlankPanel->Visible = !OptPanel->Visible;
	SetOptBtn();

	set_BtnMarkStyle(HideOptBtn, UBMK_BDOWN);
	set_BtnMarkStyle(ShowOptBtn, UBMK_BUP);
	HideOptBtn->Hint = LoadUsrMsg(USTR_HideOptPanel);
	ShowOptBtn->Hint = LoadUsrMsg(USTR_ShowOptPanel);

	TStringGrid *gp = DriveGrid;
	InitializeListGrid(gp);
	InitializeListHeader(DriveHeader, L"キー|ボリューム|種類 (I/F)|使用容量|空き容量|全体容量|システム");
	IniFile->LoadGridColWidth(gp, 7, 40,100,160,75,120,75,60);
	set_HeaderFromGrid(gp, DriveHeader);
	set_UsrScrPanel(GridScrPanel.get());

	OnlyAccCheckBox->Checked   = IniFile->ReadBoolGen(L"DriveDlgOnlyAcc");
	ShowIconCheckBox->Checked  = IniFile->ReadBoolGen(L"DriveDlgShowIcon");
	LargeIconCheckBox->Checked = IniFile->ReadBoolGen(L"DriveDlgLargeIcon");
	ToRootCheckBox->Checked    = IniFile->ReadBoolGen(L"DriveDlgToRoot");

	UpdateDriveList();

	UnicodeString dstr = ExtractFileDrive(CurPathName);
	if (dstr.Length()==2) {
		for (int i=0; i<gp->RowCount; i++) {
			if (SameText(gp->Cells[0][i], dstr[1])) {
				gp->Row = i; break;
			}
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);
	IniFile->WriteBoolGen(L"DriveDlgShowOpt",	OptPanel->Visible);

	IniFile->SaveGridColWidth(DriveGrid);
	IniFile->WriteBoolGen(L"DriveDlgOnlyAcc",	OnlyAccCheckBox);
	IniFile->WriteBoolGen(L"DriveDlgShowIcon",	ShowIconCheckBox);
	IniFile->WriteBoolGen(L"DriveDlgLargeIcon",	LargeIconCheckBox);
	IniFile->WriteBoolGen(L"DriveDlgToRoot",		ToRootCheckBox);
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (SameText(get_KeyStr(Key, Shift), L"Alt+O"))
		ChgOptBtnClick(NULL);
	else
		SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::FormResize(TObject *Sender)
{
	SetOptBtn();
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::DriveHeaderResize(TObject *Sender)
{
	set_HeaderFromGrid(DriveGrid, DriveHeader);
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::DriveHeaderSectionResize(THeaderControl *HeaderControl, THeaderSection *Section)
{
	set_GridFromHeader(DriveHeader, DriveGrid);
	GridScrPanel->UpdateKnob();
	SetOptBtn();
}

//---------------------------------------------------------------------------
//ヘッダの描画
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::DriveHeaderDrawSection(THeaderControl *HeaderControl,
	THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	draw_SortHeader(HeaderControl, Section, Rect);
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::SetOptBtn()
{
	if (ScrBarStyle==0)
		set_ControlRBCorner(DriveGrid, BlankPanel);
	else
		GridScrPanel->SetRBCornerPanel(BlankPanel);
}

//---------------------------------------------------------------------------
UnicodeString __fastcall TSelDriveDlg::getCurDrvStr(const _TCHAR *suf)
{
	if (DriveGrid->Row==RemoteRow) return EmptyStr;	//ドライブではない
	UnicodeString dstr = DriveGrid->Cells[0][DriveGrid->Row];
	if (!dstr.IsEmpty() && suf) dstr.cat_sprintf(L"%s", suf);
	return dstr;
}

//---------------------------------------------------------------------------
//ドライブ一覧の更新
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::UpdateDriveList()
{
	cursor_HourGlass();
	CursorRestorer cursor_restorer;

	TStringGrid *gp = DriveGrid;
	int icon_md = ShowIconCheckBox->Checked? (LargeIconCheckBox->Checked? 2 : 1) : 0;
	int icon_sz = SCALED_THIS((icon_md==2)? 32 : (icon_md==1)? 16 : 0);
	int s_4 = SCALED_THIS(4);
	gp->DefaultRowHeight = get_FontHeightMgnS(gp->Font, ListInterLn) + std::max(8 - ListInterLn/2, 0);
	if (icon_md==2 && gp->DefaultRowHeight<(icon_sz + s_4)) gp->DefaultRowHeight = icon_sz + s_4;

	//表示ドライブを抽出
	update_DriveInfo();
	VisibleDriveList.clear();
	for (int i=0; i<DriveInfoList->Count; i++) {
		drive_info *dp = (drive_info *)DriveInfoList->Objects[i];
		if (OnlyAccCheckBox->Checked && !dp->accessible) continue;
		VisibleDriveList.push_back(dp);
	}

	MaxUsedTextWidth = 0;
	MaxFreeTextWidth = 0;
	if (!VisibleDriveList.empty()) {
		gp->RowCount = (int)VisibleDriveList.size();

		ErrorModeRestorer error_mode(SEM_FAILCRITICALERRORS);
		for (int i=0; i<(int)VisibleDriveList.size(); i++) {
			drive_info *dp = VisibleDriveList[i];
			UnicodeString drv_str = dp->drive_str;
			UnicodeString typ_str = dp->is_virtual? UnicodeString(L"仮想ドライブ") : dp->type_str;
			if (!dp->is_virtual && !dp->bus_type.IsEmpty()) typ_str.cat_sprintf(L" (%s)", dp->bus_type.c_str());

			int rn = i;
			gp->Cells[0][rn] = get_tkn(drv_str, L':');	//ドライブ文字
			gp->Cells[2][rn] = typ_str;					//種類
			gp->Cells[6][rn] = dp->f_system;			//ファイルシステム

			//容量
			bool ok = false;
			if (!drv_str.IsEmpty() && dp->accessible &&
				(gp->ColWidths[3]>=COL_WD_HIDE || gp->ColWidths[4]>=COL_WD_HIDE || gp->ColWidths[5]>=COL_WD_HIDE))
			{
				int dn = (char)drv_str[1] - 'A' + 1;
				__int64 sTotal = DiskSize(dn);
				__int64 sFree  = DiskFree(dn);
				if (sTotal>0 && sFree>=0 && sFree<=sTotal) {
					__int64 sUsed = sTotal - sFree;
					gp->Cells[3][rn] = get_size_str_T(sUsed,  SizeDecDigits).cat_sprintf(L" (%4.1f%%)", 100.0*sUsed/sTotal);
					gp->Cells[4][rn] = get_size_str_T(sFree,  SizeDecDigits).cat_sprintf(L" (%4.1f%%)", 100.0*sFree/sTotal);
					gp->Cells[5][rn] = get_size_str_T(sTotal, SizeDecDigits);
					MaxUsedTextWidth = std::max(MaxUsedTextWidth, gp->Canvas->TextWidth(gp->Cells[3][rn]));
					MaxFreeTextWidth = std::max(MaxFreeTextWidth, gp->Canvas->TextWidth(gp->Cells[4][rn]));
					ok = true;
				}
			}

			if (!ok) clear_GridRow(gp, rn, 3);
		}
	}
	else {
		gp->RowCount = 1;
		clear_GridRow(gp, 0);
	}

	//ドライブの下に、このタブに残している接続を表示
	RemoteRow = -1;
	const UnicodeString rmt_cap = NyanFiForm->HiddenRemoteCaption();
	if (!rmt_cap.IsEmpty()) {
		RemoteRow = VisibleDriveList.empty()? 0 : gp->RowCount;
		gp->RowCount = RemoteRow + 1;
		clear_GridRow(gp, RemoteRow);
		gp->Cells[0][RemoteRow] = L"1";
		gp->Cells[1][RemoteRow] = rmt_cap;
	}

	GridScrPanel->UpdateKnob();

	gp->SetFocus();
}

//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::ToRootCheckBoxClick(TObject *Sender)
{
	DriveGrid->SetFocus();
}

//---------------------------------------------------------------------------
//セルの描画
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::DriveGridDrawCell(TObject *Sender, System::LongInt ACol, System::LongInt ARow,
		TRect &Rect, TGridDrawState State)
{
	TStringGrid *gp = (TStringGrid*)Sender;
	TRect rc = Rect;
	TCanvas *cv = gp->Canvas;
	cv->Font->Assign(gp->Font);

	cv->Brush->Color = State.Contains(gdSelected)? col_selItem : get_ListBgCol();
	cv->FillRect(rc);

	if (ACol==0 || gp->ColWidths[ACol]>=COL_WD_HIDE) {
		int xp = rc.Left + SCALED_THIS(4);
		int yp = rc.Top;
		if (ShowIconCheckBox->Checked && LargeIconCheckBox->Checked)
			yp += std::max(get_TopMargin2(cv), (rc.Height() - ListInterLn -get_FontHeightMgnS(cv->Font))/2);
		else
			yp += get_TopMargin2(cv);

		int c_wd = (rc.Right > xp + SCALED_THIS(4))?
			rc.Right - xp - SCALED_THIS(4) : 0;

		drive_info *dp = (ARow>=0 && ARow<(int)VisibleDriveList.size())? VisibleDriveList[ARow] : nullptr;

		cv->Font->Style = (ACol==0)? (cv->Font->Style << fsBold) : (cv->Font->Style >> fsBold);
		TColor fcol = (gp->Cells[3][ARow].IsEmpty() && ARow!=RemoteRow)? AdjustColor(get_ListFgCol(), ADJCOL_FGLIST) :
								is_SelFgCol(State)? col_fgSelItem : col_None;

		//残している接続
		if (ACol==1 && ARow==RemoteRow) {
			cv->Font->Color = (fcol==col_None)? get_ListFgCol() : fcol;
			cv->TextRect(rc, xp, yp, gp->Cells[1][ARow]);
		}
		//ボリューム/パス
		else if (ACol==1) {
			if (dp) {
				//アイコン
				if (ShowIconCheckBox->Checked) {
					int icon_sz = SCALED_THIS(ShowIconCheckBox->Checked? (LargeIconCheckBox->Checked? 32 : 16) : 0);
					TIcon *ip = LargeIconCheckBox->Checked? dp->large_ico : dp->small_ico;
					if (ip && ip->Handle) {
						::DrawIconEx(cv->Handle, rc.Left + SCALED_THIS(2), rc.Top + SCALED_THIS(2), 
										ip->Handle, icon_sz, icon_sz, 0, NULL, DI_NORMAL);
						xp += icon_sz + SCALED_THIS(4);
						rc.Left = xp;
						c_wd = (rc.Width()>SCALED_THIS(4))? rc.Width() - SCALED_THIS(4) : 0;
					}
				}

				UnicodeString vnam = dp->volume;
				UnicodeString pnam = (dp->drv_type==DRIVE_REMOTE)? dp->unc : dp->mnt_dir;
				//ボリューム
				if (pnam.IsEmpty() || (cv->TextWidth(vnam + pnam.SubString(1, pnam.Length()/2)) + SCALED_THIS(16) < c_wd)) {
					cv->Font->Color = (fcol==col_None)? get_ListFgCol() : fcol;
					cv->TextRect(rc, xp, yp, vnam);
					xp += cv->TextWidth(vnam) + SCALED_THIS(16);
					rc.Left = xp;
					c_wd = (rc.Width()>SCALED_THIS(4))? rc.Width() - SCALED_THIS(4) : 0;
				}

				//パス
				if (!pnam.IsEmpty()) {
					if (dp->is_virtual) {
						UnicodeString dnam = ExtractFileName(pnam);
						pnam = get_MiniPathName(pnam, c_wd, cv->Font);
						if (!ContainsText(pnam, dnam)) {
							int name_width = std::max(c_wd - cv->TextWidth(L"[]"), 0);
							pnam = L"[" + minimize_str(dnam, cv, name_width, true) + L"]";
						}
					}
					else if (dp->drv_type==DRIVE_REMOTE) {
						pnam = get_MiniPathName(pnam, c_wd, cv->Font);
					}
					cv->Font->Color = (fcol==col_None)? col_Folder : fcol;
					cv->TextRect(rc, xp, yp, pnam);
				}
			}
		}
		//種類
		else {
			UnicodeString cellstr = gp->Cells[ACol][ARow];
			if (ACol==2) {
				if (cv->TextWidth(cellstr)>c_wd) {
					remove_text(cellstr, L"・メディア");
					remove_text(cellstr, L"・ドライブ");
					remove_text(cellstr, L"ドライブ");
				}
				if (cv->TextWidth(cellstr)>c_wd) {
					cellstr = ReplaceStr(cellstr, L"CD-ROM",				L"CD");
					cellstr = ReplaceStr(cellstr, L"ハードディスク",		L"HDD");
					cellstr = ReplaceStr(cellstr, L"ソリッドステート",	L"SSD");
					cellstr = ReplaceStr(cellstr, L"リムーバブル",		L"RM");
					cellstr = ReplaceStr(cellstr, L"ネットワーク",		L"NET");
					remove_text(cellstr, L"ディスク");
				}
				if (cv->TextWidth(cellstr)>c_wd) cellstr = get_tkn(cellstr, L" (");
				//接続I/F を右寄せ
				int p = cellstr.Pos(L" (");
				if (p>0) while (cv->TextWidth(cellstr + L" ") < c_wd) cellstr.Insert(L" ", p);
			}
			//使用容量
			else if (ACol==3) {
				if (MaxUsedTextWidth>c_wd) cellstr = get_tkn(cellstr, L" (");
			}
			//空き容量
			else if (ACol==4) {
				if (MaxFreeTextWidth>c_wd) cellstr = get_tkn(cellstr, L" (");
			}

			int s_wd = cv->TextWidth(cellstr);

			switch (ACol) {
			case 0:	//ドライブ(キー)
				if (s_wd<c_wd) xp += (c_wd - s_wd)/2;	//センタリング
				break;
			case 3: case 4: case 5:	//容量
				if (s_wd<c_wd) xp += (c_wd - s_wd);	//右寄せ
				break;
			}

			cv->Font->Color = (fcol==col_None)? get_ListFgCol() : fcol;
			cv->TextRect(rc, xp, yp, cellstr);

			//使用率グラフ
			if (ACol==5) {
				UnicodeString s = get_tkn_m(gp->Cells[4][ARow], L'(', L'%');
				if (!s.IsEmpty()) {
					try {
						float r = 1.0 - StrToFloat(s)/100.0;
						InflateRect(rc, SCALED_THIS(-4), 0);
						rc.Top	  = yp + cv->TextHeight(L"Q");
						rc.Bottom = rc.Top + SCALED_THIS(4);
						draw_BarGraph(cv, rc, r);
					}
					catch (...) {
						;
					}
				}
			}
		}
	}

	//カーソル
	draw_GridCursor(gp, Rect, ARow, State);
}

//---------------------------------------------------------------------------
//キー操作
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::DriveGridKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);	if (KeyStr.IsEmpty()) return;

	//残している接続
	if (RemoteRow>=0 && ((equal_ENTER(KeyStr) && DriveGrid->Row==RemoteRow)
			|| SameStr(KeyStr, L"1") || SameStr(KeyStr, L"10Key_1"))) {
		ToRemote = true;
		Key = 0;
		Close();
		return;
	}

	UnicodeString dstr;
	if (equal_ENTER(KeyStr)) {
		dstr = getCurDrvStr();
	}
	else if (KeyStr.Length()==1) {
		for (int i=0; i<DriveGrid->RowCount; i++) {
			if (StartsText(KeyStr, DriveGrid->Cells[0][i])) {
				dstr = DriveGrid->Cells[0][i];
				break;
			}
		}
	}

	bool handled = true;
	if (!dstr.IsEmpty()) {
		if (ToRootCheckBox->Checked) dstr += L":\\"; else dstr += L":";
		if (is_drive_accessible(dstr)) {
			NyanFiForm->RecoverFileList2();
			NyanFiForm->UpdateCurDrive(dstr);
			Close();
		}
		else beep_Warn();
	}
	else {
		UnicodeString cmd_F = Key_to_CmdF(KeyStr);
		//コンテキストメニュー
		if (StartsText(L"ContextMenu", cmd_F)) {
			TStringGrid *gp = (TStringGrid*)Sender;
			Mouse->CursorPos = gp->ClientToScreen(Point(gp->ColWidths[0] + gp->ColWidths[1], 16));
			ClearKeyBuff(true);
			ShowDriveMenu();
		}
		//容量グラフ
		else if (StartsText(L"DriveGraph", cmd_F)) {
			ShowDriveGraph();
		}
		else handled = false;
	}

	if (!is_DialogKey(Key) || handled) Key = 0;
}

//---------------------------------------------------------------------------
//マウス操作
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::DriveGridMouseUp(TObject *Sender, TMouseButton Button,
		TShiftState Shift, int X, int Y)
{
	//ドライブのコンテキストメニューを開く
	if (Button==mbRight) ShowDriveMenu();
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::DriveGridDblClick(TObject *Sender)
{
	perform_Key_RETURN((TControl*)Sender);
}

//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::OptCheckBoxClick(TObject *Sender)
{
	LargeIconCheckBox->Enabled = ShowIconCheckBox->Checked;
	UpdateDriveList();
}
//---------------------------------------------------------------------------
//ドライブ使用率推移を表示
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::ShowDriveGraph()
{
	UnicodeString drive_name = getCurDrvStr();
	if (drive_name.IsEmpty()) return;

	if (!DriveGraph) DriveGraph = new TDriveGraph(this);	//初回に動的作成
	DriveGraph->DriveName = drive_name;
	DriveGraph->ShowModal();
}

//---------------------------------------------------------------------------
//ドライブのコンテキストメニューを表示
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::ShowDriveMenu()
{
	UnicodeString drvnam = getCurDrvStr(L":\\");
	if (drvnam.IsEmpty()) return;

	UnicodeString typstr = DriveGrid->Cells[2][DriveGrid->Row];

	auto ex_item = std::make_unique<TStringList>();
	ex_item->Text =
		L"-\n"
		L"ネットワークドライブの割り当て(&N)...	NetConnect\n"
		L"ネットワークドライブの切断(&D)...	NetDisConnect\n"
		L"-\n"
		L"ボリューム名の変更	Rename\n"
		L"最新の情報に更新	ReloadList\n"
		L"ドライブ使用率推移	DriveGraph\n";
	if (ContainsText(typstr, L"CD-ROM")) {
		ex_item->Add(L"-");
		ex_item->Add(L"ドライブのトレイを開く(&T)	EjectTray");
	}

	UnicodeString res_str = usr_SH->DriveContextMenu(Handle, drvnam, ex_item.get());
	TStringDynArray m_buf = split_strings_tab(res_str);
	if (m_buf.Length>1) {
		if		(SameText(m_buf[1], L"NetConnect"))		NyanFiForm->NetConnectAction->Execute();
		else if (SameText(m_buf[1], L"NetDisConnect"))	NyanFiForm->NetDisconnectAction->Execute();
		else if (SameText(m_buf[1], L"EjectTray"))		EjectTrayAction->Execute();
		else if (SameText(m_buf[1], L"ReloadList"))		UpdateDriveList();
		else if (SameText(m_buf[1], L"DriveGraph"))		ShowDriveGraph();
		else if (SameText(m_buf[1], L"Rename")) {
			UnicodeString new_name = get_VolumeInfo(drvnam);
			if (input_query_ex(USTR_Rename, L"名前", &new_name)) {
				if (::SetVolumeLabel(drvnam.c_str(), new_name.c_str())) UpdateDriveList();
			}
		}
	}
}

//---------------------------------------------------------------------------
//ドライブのプロパティ
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::DrivePropBtnClick(TObject *Sender)
{
	UnicodeString drive_name = getCurDrvStr(L":\\");
	if (!drive_name.IsEmpty()) ShowPropertyDialog(drive_name);
	DriveGrid->SetFocus();
}

//---------------------------------------------------------------------------
//ドライブの取り出し
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::EjectDriveActionExecute(TObject *Sender)
{
	UnicodeString drive_name = getCurDrvStr();
	if (drive_name.IsEmpty()) return;

	NyanFiForm->ExeEjectDrive(drive_name);
	UpdateDriveList();
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::EjectDriveActionUpdate(TObject *Sender)
{
	drive_info *dp = get_DriveInfo(getCurDrvStr());
	((TAction*)Sender)->Enabled = (dp && (dp->ejectable || dp->is_virtual));
}

//---------------------------------------------------------------------------
//ドライブのトレイを開く
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::EjectTrayActionExecute(TObject *Sender)
{
	MCI_OPEN_PARMS mci_prm = {};
	mci_prm.lpstrDeviceType = (LPCTSTR)MCI_DEVTYPE_CD_AUDIO;
	DWORD flag = MCI_OPEN_TYPE|MCI_OPEN_TYPE_ID|MCI_OPEN_SHAREABLE|MCI_WAIT|MCI_OPEN_ELEMENT;

	UnicodeString drive_name = getCurDrvStr(L":");
	if (drive_name.IsEmpty()) return;
	mci_prm.lpstrElementName = drive_name.c_str();

	if (::mciSendCommand(0, MCI_OPEN, flag, (DWORD_PTR)&mci_prm) == 0) {
		::mciSendCommand(mci_prm.wDeviceID, MCI_SET, MCI_SET_DOOR_OPEN, NULL);
		::mciSendCommand(mci_prm.wDeviceID, MCI_CLOSE, MCI_WAIT, NULL);
		UpdateDriveList();
	}
}
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::EjectTrayActionUpdate(TObject *Sender)
{
	drive_info *dp = get_DriveInfo(getCurDrvStr());
	((TAction*)Sender)->Enabled = (dp && dp->drv_type==DRIVE_CDROM);
}
//---------------------------------------------------------------------------
//エクスプローラで開く
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::OpenExpItemClick(TObject *Sender)
{
	UnicodeString drive_name = getCurDrvStr(L":\\");
	if (!drive_name.IsEmpty()) Execute_ex(drive_name);
}
//---------------------------------------------------------------------------
//プロパティ
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::PropertyActionExecute(TObject *Sender)
{
	UnicodeString drive_name = getCurDrvStr(L":\\");
	if (!drive_name.IsEmpty()) ShowPropertyDialog(drive_name);
	DriveGrid->SetFocus();
}

//---------------------------------------------------------------------------
//設定パネルの開閉
//---------------------------------------------------------------------------
void __fastcall TSelDriveDlg::ChgOptBtnClick(TObject *Sender)
{
	OptPanel->Visible	= !OptPanel->Visible;
	BlankPanel->Visible = !OptPanel->Visible;
	SetOptBtn();
}
//---------------------------------------------------------------------------

