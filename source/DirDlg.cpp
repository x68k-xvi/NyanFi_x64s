//----------------------------------------------------------------------//
// NyanFi																//
//  登録ディレクトリ/特殊フォルダ一覧/参照								//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "MainFrm.h"
#include "FileInfDlg.h"
#include "DirDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TRegDirDlg *RegDirDlg = nullptr;

//---------------------------------------------------------------------------
#define SPITM_EXE  100	//項目は実行ファイル
#define SPITM_PATH 200	//項目はPATH

//---------------------------------------------------------------------------
__fastcall TRegDirDlg::TRegDirDlg(TComponent* Owner)
	: TForm(Owner), InputReady(false), ValidationLabel(nullptr)
{
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FormCreate(TObject *Sender)
{
	ListScrPanel = std::make_unique<UsrScrollPanel>(ListPanel, RegDirListBox,
		USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);
	EnvVarList = std::make_unique<TStringList>();
	SpDirList  = std::make_unique<TStringList>();
	SpDirBuff  = std::make_unique<TStringList>();

	IsSpecial  = false;
	ToFilter   = false;
	KeyHandled = false;
	SpDirColumnInitialized = false;
	IsAddMode  = IsSelect = false;
	ValidationLabel = new TLabel(this);
	ValidationLabel->Parent = OptPanel;
	ValidationLabel->AutoSize = false;
	ValidationLabel->EllipsisPosition = epEndEllipsis;
	ValidationLabel->Caption = EmptyStr;
	ValidationLabel->ShowHint = true;
	KeyEdit->OnChange = InputChanged;
	DescEdit->OnChange = InputChanged;
	DirEdit->OnChange = InputChanged;
	RegDirListBox->OnMouseMove = RegDirMouseMove;
}

//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	InputReady = false;
	ExecutionProblem = EmptyStr;
	ValidationLabel->Visible = !IsSpecial;
	ValidationLabel->Caption = EmptyStr;
	ValidationLabel->Hint = EmptyStr;
	RegDirListBox->Hint = EmptyStr;
	Caption = IsSpecial? L"特殊フォルダ一覧" : L"登録ディレクトリ";
	CmdStr	= EmptyStr;
	KeyHandled = false;
	SpDirColumnInitialized = false;

	OpeToolBar->Visible      = IsSpecial;
	ShowIconAction->Visible  = IsSpecial;
	AddNyanFiAction->Visible = IsSpecial;
	AddPathAction->Visible   = IsSpecial;

	if (IsSpecial) {
		setup_ToolBar(OpeToolBar);
		FilterEdit->Width = IniFile->ReadScaledIntGen(L"SpecialDirFilterWidth", 200, this);

		set_MigemoAction(MigemoAction, L"SpecialDirMigemo");
		AndOrAction->Checked	= IniFile->ReadBoolGen(L"SpecialDirFltAndOr");
		ShowIconAction->Checked = IniFile->ReadBoolGen(L"SpecialDirShowIcon", true);
	}

	IniFile->LoadPosInfo(this, DialogCenter, (IsSpecial? (IsSelect? L"SelSpecialDir" : L"SpecialDirList") : L""));

	//ヘッダ
	InitializeListHeader(RegDirHeader, L"キー|名前|場所");
	THeaderSections *sp = RegDirHeader->Sections;
	sp->Items[0]->MaxWidth	 = IsSpecial? 0 : 1000;
	sp->Items[1]->FixedWidth = false;
	sp->Items[1]->MinWidth = IsSpecial? SCALED_THIS(60) : 0;
	sp->Items[1]->MaxWidth = IsSpecial?
		std::max(SCALED_THIS(60), RegDirHeader->ClientWidth - SCALED_THIS(120)) : 10000;

	TListBox *lp = RegDirListBox;
	lp->Clear();
	set_StdListBox(lp, LBTAG_OPT_FOCS);
	set_UsrScrPanel(ListScrPanel.get());

	//特殊フォルダ
	if (IsSpecial) {
		UseEnvVarAction->Visible = true;
		UseEnvVarAction->Checked = IniFile->ReadBoolGen(L"SpecialDirUseEnv");
		if (UseEnvVarAction->Checked) lp->Tag |= LBTAG_OPT_SDIR;
		AddNyanFiAction->Checked = IniFile->ReadBoolGen(L"SpecialDirAddNyanFi");
		AddPathAction->Checked   = IniFile->ReadBoolGen(L"SpecialDirAddPath");

		//環境変数変換リストを作成
		EnvVarList->Clear();
		auto add_env_var = [this](const UnicodeString &name) {
			UnicodeString value = cv_env_var(name);
			if (!value.IsEmpty() && !SameText(value, name))
				EnvVarList->Add(value + L"\t" + name);
		};
		add_env_var(L"%APPDATA%");
		add_env_var(L"%LOCALAPPDATA%");
		add_env_var(L"%PUBLIC%");
		add_env_var(L"%PROGRAMDATA%");
		add_env_var(L"%USERPROFILE%");
		add_env_var(L"%WINDIR%");
		add_env_var(L"%PROGRAMFILES(X86)%");
		add_env_var(L"%PROGRAMFILES%");
		add_env_var(L"%PROGRAMW6432%");

		OptPanel->Visible	= false;
		BlankPanel->Visible = false;

		UpdateSpDirList(true);

		(ToFilter? (TWinControl*)FilterEdit : (TWinControl*)lp)->SetFocus();
	}
	//登録ディレクトリ
	else {
		UseEnvVarAction->Visible = false;

		set_BtnMarkStyle(HideOptBtn, UBMK_BDOWN);
		set_BtnMarkStyle(ShowOptBtn, UBMK_BUP);
		HideOptBtn->Hint = LoadUsrMsg(USTR_HideOptPanel);
		ShowOptBtn->Hint = LoadUsrMsg(USTR_ShowOptPanel);

		MoveTopCheckBox->Checked   = IniFile->ReadBoolGen(L"RegDirDlgMoveTop");
		CursorTopCheckBox->Checked = IniFile->ReadBoolGen(L"RegDirDlgCursorTop");
		OptPanel->Visible		   = IniFile->ReadBoolGen(L"RegDirDlgShowOpt",	true);
		BlankPanel->Visible 	   = !OptPanel->Visible;

		sp->Items[0]->Width = IniFile->ReadScaledInteger(L"RegDirGrid", L"ColWidth0",	 40, this);
		sp->Items[1]->Width = IniFile->ReadScaledInteger(L"RegDirGrid", L"ColWidth1",	200, this);
		adjust_HeaderSecWidth(RegDirHeader, 2);

		lp->Items->Assign(RegDirList);

		//タグ検索の結果リスト
		if (CurStt->is_Find && CurStt->find_TAG) {
			lp->Items->Add(EmptyStr);
			lp->ItemIndex = lp->Count - 1;
			KeyEdit->Text  = EmptyStr;
			DescEdit->Text = EmptyStr;
			UnicodeString tags = CurStt->find_Keywd;
			if (!CurStt->find_And) tags = ReplaceStr(tags, L";", L"|");
			DirEdit->Text = L"#:" + tags;
		}
		//その他
		else {
			if (CursorTopCheckBox->Checked) {
				if (lp->Count==0) lp->Items->Add(EmptyStr);
				lp->ItemIndex  = 0;
				KeyEdit->Text  = EmptyStr;
				DescEdit->Text = EmptyStr;
			}
			else {
				int idx = IndexOfDir(CurPathName);
				if (idx!=-1) {
					lp->ItemIndex = idx;
					IsAddMode = false;
				}
				else {
					lp->Items->Add(EmptyStr);
					lp->ItemIndex  = lp->Count - 1;
					KeyEdit->Text  = EmptyStr;
					DescEdit->Text = EmptyStr;
				}
			}
			DirEdit->Text = CurPathName;
		}

		SetOptBtn();
		lp->SetFocus();
	}

	ListScrPanel->UpdateKnob();
	lp->DragMode = IsSpecial? dmManual : dmAutomatic;
	UserModule->InitializeListBox(lp, ListScrPanel.get());
	SelIndex = -1;

	set_EditColor(FilterEdit, !ToFilter);
	InputReady = true;
	InputChanged(nullptr);

	if (use_VclStyle()) ::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::WmFormShowed(TMessage &msg)
{
	if (!Visible) return;

	RegDirListBox->Repaint();
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	InputReady = false;
	UserModule->UninitializeListBox();

	if (IsSpecial) {
		IniFile->WriteScaledIntGen(L"SpecialDirFilterWidth", FilterEdit->Width, this);
		IniFile->WriteScaledIntGen(L"SpecialDirNameWidth", RegDirHeader->Sections->Items[1]->Width, this);
		IniFile->WriteBoolGen(L"SpecialDirMigemo",		MigemoAction);
		IniFile->WriteBoolGen(L"SpecialDirFltAndOr",	AndOrAction);
		IniFile->WriteBoolGen(L"SpecialDirShowIcon",	ShowIconAction);
		IniFile->WriteBoolGen(L"SpecialDirUseEnv",		UseEnvVarAction);
		IniFile->WriteBoolGen(L"SpecialDirAddNyanFi",	AddNyanFiAction);
		IniFile->WriteBoolGen(L"SpecialDirAddPath",		AddPathAction);

		SpDirList->Clear();
		SpDirBuff->Clear();
	}
	else {
		TListBox *lp = RegDirListBox;
		int i = 0;
		while (i<lp->Count) {
			UnicodeString lbuf = lp->Items->Strings[i];
			if (lbuf.IsEmpty()) {
				lp->Items->Delete(i);
			}
			else {
				if (is_separator(get_csv_item(lbuf, 1))) lp->Items->Strings[i] = L",-,"; 
				i++;
			}
		}
		RegDirList->Assign(lp->Items);

		//使用項目をセパレータを考慮して先頭へ移動
		if (MoveTopCheckBox->Checked) move_top_RegDirItem(SelIndex);

		IniFile->WriteBoolGen(L"RegDirDlgMoveTop",		MoveTopCheckBox);
		IniFile->WriteBoolGen(L"RegDirDlgCursorTop",	CursorTopCheckBox);
		IniFile->WriteBoolGen(L"RegDirDlgShowOpt",		OptPanel->Visible);

		THeaderSections *sp = RegDirHeader->Sections;
		IniFile->WriteScaledInteger(L"RegDirGrid", L"ColWidth0",	sp->Items[0]->Width, this);
		IniFile->WriteScaledInteger(L"RegDirGrid", L"ColWidth1",	sp->Items[1]->Width, this);
	}

	IniFile->SavePosInfo(this, (IsSpecial? (IsSelect? L"SelSpecialDir" : L"SpecialDirList") : L""));

	IsSpecial = false;
	ToFilter  = false;
	IsAddMode = IsSelect = false;
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FormResize(TObject *Sender)
{
	if (!IsSpecial) SetOptBtn();

	RegDirListBox->Invalidate();
}

//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (!IsSpecial && SameText(get_KeyStr(Key, Shift), L"Alt+O")) {
		ChgOptBtnClick(NULL);
	}
	else {
		UnicodeString topic = IsSpecial
			? UnicodeString(HELPTOPIC_FL) + L"#SpecialDirList"
			: UnicodeString(L"hid00054.htm");
		SpecialKeyProc(this, Key, Shift, topic.c_str());
	}
}
//---------------------------------------------------------------------------
//特殊フォルダ一覧の更新
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::UpdateSpDirList(bool reload, bool force_update)
{
	if (!IsSpecial) return;
	if (reload) force_update = true;

	TListBox *lp = RegDirListBox;
	UnicodeString selected_item;
	if (lp->ItemIndex>=0 && lp->ItemIndex<lp->Count) {
		UnicodeString item = lp->Items->Strings[lp->ItemIndex];
		if (!get_pre_tab(item).IsEmpty()) selected_item = item;
	}

	//一覧を取得(ワークリスト形式)
	if (reload) {
		SpDirList->Clear();
		usr_SH->get_SpecialFolderList(SpDirList.get());
		//SpDirList->Objects でセパレータを識別(1～)
		int s_idx = 1;
		for (int i=0; i<SpDirList->Count; i++) {
			if (SameStr(SpDirList->Strings[i], L"\t-")) {
				SpDirList->Objects[i] = (TObject*)(NativeInt)s_idx;
				s_idx++;
			}
		}

		//NyanFi 固有
		if (AddNyanFiAction->Checked) {
			SpDirList->AddObject(L"\t-", (TObject*)5);		//セパレータ
			SpDirList->Add(ExePath   + L"\t実行パス");
			SpDirList->Add(TempPathA + L"\t一時ディレクトリ");
			if (!DownloadPath.IsEmpty())	SpDirList->Add(DownloadPath + L"\tダウンロード");
			if (usr_Migemo->Available)		SpDirList->Add(to_absolute_name(MigemoPath) + L"\tMigemo");
			if (!SpiDir.IsEmpty())			SpDirList->Add(to_absolute_name(SpiDir) + L"\tSusie プラグイン");
			if (!CmdGitExe.IsEmpty())		SpDirList->AddObject(CmdGitExe + L"\tgit.exe", (TObject*)SPITM_EXE);
			if (!CmdGrepExe.IsEmpty())		SpDirList->AddObject(CmdGrepExe + L"\tgrep.exe", (TObject*)SPITM_EXE);

			//エディタ
			SpDirList->AddObject(L"\t-", (TObject*)6);
			if (!TextEditor.IsEmpty())		SpDirList->AddObject(TextEditor + L"\tテキストエディタ", (TObject*)SPITM_EXE);
			if (!ImageEditor.IsEmpty())		SpDirList->AddObject(ImageEditor + L"\tイメージエディタ", (TObject*)SPITM_EXE);
			if (!BinaryEditor.IsEmpty())	SpDirList->AddObject(BinaryEditor + L"\tバイナリエディタ", (TObject*)SPITM_EXE);
			//その他のエディタ
			auto x_lst = std::make_unique<TStringList>();
			if (get_EtcEditorFiles(x_lst.get())>0) {
				for (int i=0; i<x_lst->Count; i++) {
					UnicodeString xnam = x_lst->ValueFromIndex[i];
					SpDirList->AddObject(xnam + ((i==0)? L"\t|" : L"\t") + get_base_name(xnam), (TObject*)SPITM_EXE);
				}
			}
			//外部ツール
			if (get_ExtToolFiles(x_lst.get())>0) {
				SpDirList->AddObject(L"\t-", (TObject*)7);
				for (int i=0; i<x_lst->Count; i++) {
					UnicodeString xnam = x_lst->Strings[i];
					SpDirList->AddObject(xnam + L"\t" + get_base_name(xnam), (TObject*)SPITM_EXE);
				}
			}
		}

		//PATH
		if (AddPathAction->Checked) {
			auto plst = std::make_unique<TStringList>();
			TStringDynArray elst = split_strings_semicolon(GetEnvironmentVariable(L"PATH"));
			for (int i=0; i<elst.Length; i++) if (!elst[i].IsEmpty()) plst->Add(elst[i]);
			plst->Sort();
			SpDirList->AddObject(L"\t-", (TObject*)8);	//セパレータ
			for (int i=0; i<plst->Count; i++) SpDirList->AddObject(plst->Strings[i] + L"\t", (TObject*)SPITM_PATH);
		}
	}

	if (!FilterEdit->Text.IsEmpty()
		&& (!MigemoAction->Checked || (MigemoAction->Checked && FilterEdit->Text.Length()>=IncSeaMigemoMin)))
	{
		SearchOption opt;
		if (MigemoAction->Checked) opt << soMigemo;
		if (AndOrAction->Checked)  opt << soAndOr;
		if (contains_upper(FilterEdit->Text)) opt << soCaseSens;
		filter_List(SpDirList.get(), SpDirBuff.get(), FilterEdit->Text, opt);
	}
	else {
		SpDirBuff->Assign(SpDirList.get());
	}

	bool list_changed = (SpDirBuff->Count != RegDirListBox->Count);
	if (!list_changed) {
		for (int i=0; i<SpDirBuff->Count; i++) {
			if (!SameStr(SpDirBuff->Strings[i], RegDirListBox->Items->Strings[i])
				|| SpDirBuff->Objects[i] != RegDirListBox->Items->Objects[i])
			{
				list_changed = true;
				break;
			}
		}
	}
	if (!list_changed && !force_update) return;

	// Initialize from the full list once; filtering and reloads preserve the width.
	if (!SpDirColumnInitialized) {
		lp->Canvas->Font->Assign(lp->Font);
		int n_wd = 0;
		int i_wd = ShowIconAction->Checked? SCALED_THIS(20) : 0;
		for (int i=0; i<SpDirList->Count; i++) {
			if (get_pre_tab(SpDirList->Strings[i]).IsEmpty()) continue;
			UnicodeString name = get_post_tab(SpDirList->Strings[i]);
			remove_top_s(name, L'|');
			int wd = lp->Canvas->TextWidth(name);
			if ((NativeInt)SpDirList->Objects[i]==SPITM_EXE) wd += i_wd;
			n_wd = std::max(n_wd, wd);
		}

		THeaderSections *sp = RegDirHeader->Sections;
		int width = IniFile->ReadScaledIntGen(L"SpecialDirNameWidth",
			UnscaledInt(n_wd + SCALED_THIS(24), this), this);
		sp->Items[0]->Width = 0;
		sp->Items[1]->Width = std::max(sp->Items[1]->MinWidth,
			std::min(width, sp->Items[1]->MaxWidth));
		adjust_HeaderSecWidth(RegDirHeader, 2);
		SpDirColumnInitialized = true;
	}

	lp->LockDrawing();
	try {
		if (list_changed) {
			lp->Items->Assign(SpDirBuff.get());
			int idx = -1;
			if (!selected_item.IsEmpty()) {
				for (int i=0; i<lp->Count; i++) {
					if (SameStr(lp->Items->Strings[i], selected_item)) {
						idx = i;
						break;
					}
				}
			}
			else if (FilterEdit->Text.IsEmpty()) {
				idx = IndexOfDir(CurPathName);
			}
			if (idx<0) {
				for (int i=0; i<lp->Count; i++) {
					if (!get_pre_tab(lp->Items->Strings[i]).IsEmpty()) {
						idx = i;
						break;
					}
				}
			}
			lp->ItemIndex = idx;
		}
		else {
			lp->Invalidate();
		}
	}
	__finally {
		lp->UnlockDrawing();
	}
	ListScrPanel->UpdateKnob();
}

//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RegDirHeaderDrawSection(THeaderControl *HeaderControl,
	THeaderSection *Section, const TRect &Rect, bool Pressed)
{
	draw_SortHeader(HeaderControl, Section, Rect);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RegDirHeaderResize(TObject *Sender)
{
	if (IsSpecial) {
		THeaderSection *section = RegDirHeader->Sections->Items[1];
		section->MaxWidth = std::max(SCALED_THIS(60), RegDirHeader->ClientWidth - SCALED_THIS(120));
		if (section->Width>section->MaxWidth) section->Width = section->MaxWidth;
	}
	adjust_HeaderSecWidth((THeaderControl *)Sender, 2);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RegDirHeaderSectionResize(THeaderControl *HeaderControl, THeaderSection *Section)
{
	adjust_HeaderSecWidth(HeaderControl, 2);
	RegDirListBox->Repaint();
}

//---------------------------------------------------------------------------
int __fastcall TRegDirDlg::IndexOfDir(UnicodeString dnam)
{
	int idx = -1;
	if (!StartsText(L"shell:", dnam) && !StartsText(L"#:", dnam))
		dnam = IncludeTrailingPathDelimiter(dnam);
	TListBox *lp = RegDirListBox;

	if (IsSpecial) {
		for (int i=0; i<lp->Count && idx==-1; i++) {
			UnicodeString pnam = get_pre_tab(lp->Items->Strings[i]);
			if ((NativeInt)lp->Items->Objects[i]==SPITM_EXE) pnam = ExtractFilePath(pnam);
			if (SameText(pnam, dnam)) idx = i;
		}
		//一致するものがなければ、一番近い親を探す
		if (idx==-1) {
			UnicodeString max_nam;
			for (int i=0; i<lp->Count; i++) {
				UnicodeString pnam = get_pre_tab(lp->Items->Strings[i]);
				if ((NativeInt)lp->Items->Objects[i]==SPITM_EXE) pnam = ExtractFilePath(pnam);
				if (StartsText(pnam, dnam)) {
					if (pnam.Length()>max_nam.Length()) {
						max_nam = pnam;
						idx = i;
					}
				}
			}
		}
	}
	else {
		for (int i=0; i<lp->Count && idx==-1; i++) {
			if (SameText(get_csv_item(lp->Items->Strings[i], 2), dnam)) idx = i;
		}
	}

	return idx;
}

//---------------------------------------------------------------------------
//カーソル位置項目のパスを取得
//---------------------------------------------------------------------------
UnicodeString __fastcall TRegDirDlg::GetCurDirItem(
	bool dsp_sw,	//true = 特殊フォルダの表示名を取得	(default = false)
	bool nam_sw,	//true = 特殊フォルダ名を付加		(default = false)
	bool exe_sw)	//true = 実行ファイル名として取得	(default = false)
{
	UnicodeString dnam;
	TListBox *lp = RegDirListBox;
	int idx = lp->ItemIndex;
	if (idx>=0 && idx<lp->Count) {
		UnicodeString lbuf = lp->Items->Strings[idx];
		if (IsSpecial) {
			TStringDynArray itm_buf = split_strings_tab(lbuf);
			if (itm_buf.Length==2 && !itm_buf[0].IsEmpty()) {
				dnam = itm_buf[0];
				if ((NativeInt)lp->Items->Objects[idx]==SPITM_EXE && !exe_sw) {
					dnam = ExtractFilePath(dnam);
				}
				if (dsp_sw && UseEnvVarAction->Checked) {
					if (contained_wd_i(L"TEMP|TMP", itm_buf[1]))
						dnam = L"%" + itm_buf[1] + L"%";
					else
						dnam = ExcludeTrailingPathDelimiter(replace_str_by_list(dnam, EnvVarList.get()));
				}
				if (nam_sw) dnam += (L"\t" + itm_buf[1]);
			}
		}
		else {
			TStringDynArray itm_buf = get_csv_array(lbuf, REGDIR_CSVITMCNT, true);
			if (!is_separator(itm_buf[1])) dnam = itm_buf[2];
		}
	}

	return dnam;
}

//---------------------------------------------------------------------------
//項目の描画
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RegDirListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	if (ModalResult!=mrNone) return;

	THeaderSections *sp = RegDirHeader->Sections;
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;
	TCanvas  *cv = lp->Canvas;
	cv->Font->Assign(lp->Font);
	TColor adj_col = AdjustColor(col_Folder, ADJCOL_LIGHT);

	cv->Brush->Color = get_ListBgCol();
	cv->FillRect(Rect);

	TRect rc = Rect;
	if (ScrBarStyle>0) {
		rc.SetWidth(ListScrPanel->ParentPanel->Width);
		if (ListScrPanel->VisibleV) rc.Right -= (ListScrPanel->KnobWidth - 1);
	}

	UnicodeString lbuf = lp->Items->Strings[Index];
	NativeInt flag = (NativeInt)lp->Items->Objects[Index];
	if (!lbuf.IsEmpty()) {
		//特殊フォルダ
		if (IsSpecial) {
			TStringDynArray itm_buf = split_strings_tab(lbuf);
			if (itm_buf.Length==2) {
				int xp = rc.Left + SCALED_THIS(4);
				int yp = rc.Top  + get_TopMargin2(cv);
				//セパレータ
				if (itm_buf[0].IsEmpty()) {
					draw_Separator(cv, rc);
					cv->Font->Color = col_Folder;
					UnicodeString snam;
					switch (flag) {
					case  1: snam = lp->Focused()? L"<All Users (&U)> " : L"<All Users> "; break;
					case  2: snam = lp->Focused()? L"<仮想フォルダ (&V)> " : L"<仮想フォルダ> "; break;
					case  5: snam = lp->Focused()? L"<NyanFi (&N)> " : L"<NyanFi> "; break;
					case  6: snam = lp->Focused()? L"<エディタ (&E)> " : L"<エディタ> "; break;
					case  7: snam = lp->Focused()? L"<外部ツール (&X)> " : L"<外部ツール> "; break;
					case  8: snam = lp->Focused()? L"<&PATH> " : L"<PATH> "; break;
					default: snam = L"";
					}
					if (!snam.IsEmpty()) {
						TRect tmp_rc = rc; tmp_rc.Left = xp; tmp_rc.Top = yp;
						::DrawText(cv->Handle, snam.c_str(), -1, &tmp_rc, DT_LEFT);
					}
				}
				//項目
				else {
					UnicodeString dnam = itm_buf[0];
					//アイコン
					if (ShowIconAction->Checked && flag==SPITM_EXE) {
						draw_SmallIconF(dnam, cv, xp, std::max(yp + (cv->TextHeight(L"Q") - SCALED_THIS(16))/2, 0), this);
						xp += SCALED_THIS(20);
					}
					//名前
					cv->Font->Color = get_ListFgCol();
					UnicodeString inam = itm_buf[1];
					bool brk = remove_top_s(inam, L'|');
					TRect name_rect = rc;
					name_rect.Left = xp;
					name_rect.Top = yp;
					name_rect.Right = std::max(xp,
						std::min((int)rc.Right, sp->Items[1]->Width - SCALED_THIS(4)));
					::DrawText(cv->Handle, inam.c_str(), inam.Length(), &name_rect,
						DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
					xp = sp->Items[1]->Width + 1;
					//場所
					lp->Tag &= 0x7fff0000;
					lp->Tag |= xp;			//表示位置を Tag に設定
					if (flag==SPITM_EXE) dnam = ExtractFilePath(dnam);
					bool err = (!StartsStr(L"\\\\", dnam) && !StartsStr(L"shell:", dnam) && !dir_exists(dnam));
					if (UseEnvVarAction->Checked) {
						if (contained_wd_i(L"TEMP|TMP", itm_buf[1]))
							dnam = L"%" + itm_buf[1] + L"%";
						else
							dnam = ExcludeTrailingPathDelimiter(replace_str_by_list(dnam, EnvVarList.get()));
						if (remove_top_s(dnam, L'%')) {
							UnicodeString envstr = L"%" + split_tkn(dnam, L'%') + L"%";
							cv->Font->Color = adj_col;
							cv->TextOut(xp, yp, envstr);
							xp += cv->TextWidth(envstr) + SCALED_THIS(2);
						}
					}
					cv->Font->Color = (StartsStr(L"shell:", dnam))? adj_col : err? col_Error : col_Folder;
					PathNameOut(dnam, cv, xp, yp,
						std::max<long>(rc.Right - xp - SCALED_THIS(4), 0L));
					//区切り線
					if (brk) draw_separateLine(cv, rc);
				}
			}
		}
		//登録ディレクトリ
		else {
			TStringDynArray itm_buf = get_csv_array(lbuf, REGDIR_CSVITMCNT, true);
			//セパレータ
			if (is_separator(itm_buf[1])) {
				draw_Separator(cv, rc);
			}
			//項目
			else {
				//キー
				cv->Font->Color = get_ListFgCol();
				cv->Font->Style = cv->Font->Style << fsBold;
				int s_wd = cv->TextWidth(itm_buf[0]);
				int c_wd = sp->Items[0]->Width - SCALED_THIS(4);
				int xp = rc.Left + SCALED_THIS(2);
				int yp = rc.Top  + get_TopMargin2(cv);
				if (s_wd<c_wd) xp += (c_wd - s_wd)/2;	//センタリング
				TRect key_rect = rc;
				key_rect.Left = xp;
				key_rect.Top = yp;
				key_rect.Right = std::max(xp, std::min((int)rc.Right, sp->Items[0]->Width));
				::DrawTextW(cv->Handle, itm_buf[0].c_str(), itm_buf[0].Length(), &key_rect,
					DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
				//名前
				xp = sp->Items[0]->Width + 1;
				cv->Font->Style = cv->Font->Style >> fsBold;
				TRect name_rect = rc;
				name_rect.Left = xp;
				name_rect.Top = yp;
				name_rect.Right = std::max(xp, std::min((int)rc.Right,
					xp + sp->Items[1]->Width - SCALED_THIS(2)));
				::DrawTextW(cv->Handle, itm_buf[1].c_str(), itm_buf[1].Length(), &name_rect,
					DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
				xp += sp->Items[1]->Width + 1;
				//場所
				lp->Tag &= 0x7fff0000;
				lp->Tag |= xp;			//表示位置を Tag に設定
				UnicodeString dnam = itm_buf[2];
				if (StartsStr(L"#:", dnam)) {
					cv->Font->Color = adj_col;
					usr_TAG->DrawTags(dnam, cv, xp, yp, RevTagColor? get_ListBgCol() : col_None);
				}
				else {
					if (remove_top_s(dnam, L'%')) {
						UnicodeString envstr = L"%" + split_tkn(dnam, L'%') + L"%";
						cv->Font->Color = adj_col;
						cv->TextOut(xp, yp, envstr);
						xp += cv->TextWidth(envstr) + SCALED_THIS(2);
					}
					cv->Font->Color = (StartsStr(L"shell:", dnam))? adj_col : col_Folder;
					PathNameOut(dnam, cv, xp, yp,
						std::max<long>(rc.Right - xp - SCALED_THIS(4), 0L));
					if (!itm_buf[3].IsEmpty()) {
						out_TextEx(cv, xp, yp, L" : ", adj_col);
						cv->Font->Color = get_ListFgCol();
						cv->TextOut(xp, yp, itm_buf[3]);
					}
				}
			}
		}
	}

	//カーソル
	draw_ListCursor2(lp, rc, Index, State);
}
//---------------------------------------------------------------------------
//キー操作
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RegDirListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);

	TListBox *lp = RegDirListBox;

	//呼び出しキーか？
	bool to_call = false;
	if (!IsSpecial) {
		for (int i=0; i<lp->Count && !to_call; i++) {
			to_call = SameText(KeyStr, get_tkn(lp->Items->Strings[i], L','));
		}
	}

	bool handled = true;
	if (to_call) {
		handled = false;
	}
	else if (lp->Count>0 && equal_UP(KeyStr) && lp->ItemIndex==0) {
		lp->ItemIndex = lp->Count - 1;
	}
	else if (lp->Count>0 && equal_DOWN(KeyStr) && lp->ItemIndex==lp->Count-1) {
		lp->ItemIndex = 0;
	}
	else if (contained_wd_i(KeysStr_Popup, KeyStr)) {
		show_PopupMenu(lp);
	}
	else if (IsSpecial && ExeCmdListBox(lp, cmd_F)) {
		;
	}
	else if (!IsSpecial && UserModule->ListBoxOpeItem(KeyStr)) {
		;
	}
	else if (StartsText(L"ContextMenu", cmd_F)) {
		show_PopupMenu(lp);
	}
	else if (IsSpecial && StartsText(L"IncSearch", cmd_F)) {
		FilterEdit->SetFocus();
	}
	//プロパティ
	else if (SameText(cmd_F, L"PropertyDlg")) {
		UnicodeString dnam = GetCurDirItem();
		if (!dnam.IsEmpty() && !StartsText(L"shell:", dnam) && !StartsText(L"#:", dnam)) {
			pos_ListBoxItem(lp);
			ShowPropertyDialog(dnam);
		}
	}
	//エクスプローラで開く
	else if (SameText(cmd_F, L"OpenByExp")) {
		ClearKeyBuff(true);		//OnKeyPress を抑止
		OpenByExpAction->Execute();
	}
	//アクセラレータで移動
	else if (IsSpecial) {
		int s_idx = SameText(KeyStr, L"Alt+U")? 1 :
					SameText(KeyStr, L"Alt+V")? 2 :
					SameText(KeyStr, L"Alt+N")? 5 :
					SameText(KeyStr, L"Alt+E")? 6 :
					SameText(KeyStr, L"Alt+X")? 7 :
					SameText(KeyStr, L"Alt+P")? 8 : 0;
		if (s_idx>0) {
			for (int i=0; i<lp->Count; i++) {
				if ((NativeInt)lp->Items->Objects[i]==s_idx && i+1<lp->Count) {
					ListBoxSetIndex(lp, i + 1, true);
					break;
				}
			}
		}
		else {
			handled = false;
		}
	}
	else {
		handled = false;
	}

	if (handled) Key = 0;

	ListScrPanel->UpdateKnob();
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RegDirListBoxKeyPress(TObject *Sender, System::WideChar &Key)
{
	UnicodeString jdir, unam;
	bool found = false;
	SelIndex = -1;

	TListBox *lp = (TListBox*)Sender;
	if (Key==VK_RETURN) {
		jdir = GetCurDirItem(false, IsSelect, true);
		if (!jdir.IsEmpty()) {
			SelIndex = lp->ItemIndex;
			unam = get_csv_item(lp->Items->Strings[SelIndex], 3);
			found = true;
		}
	}
	else if (!IsSpecial && !is_KeyDown(VK_CONTROL)) {
		//該当キーの登録数をカウント
		int f_cnt = 0;
		UnicodeString k = Key;
		for (int i=0; i<lp->Count; i++) {
			TStringDynArray itm_buf = get_csv_array(lp->Items->Strings[i], REGDIR_CSVITMCNT, true);
			if (SameText(k, itm_buf[0])) {
				jdir = itm_buf[2];
				unam = itm_buf[3];
				SelIndex = i;
				f_cnt++;
			}
		}

		if (f_cnt==0) {
			beep_Warn();
		}
		else if (f_cnt==1) {
			lp->ItemIndex = SelIndex;
			found = true;
		}
	}

	//確定
	if (found) {
		if (IsSelect) {
			CmdStr = jdir;
			ModalResult = mrOk;
		}
		else {
			//実行ファイル
			if (SelIndex!=-1 && (NativeInt)lp->Items->Objects[SelIndex]==SPITM_EXE) {
				CmdStr.sprintf(L"JumpTo_\"%s\"", jdir.c_str());
				ModalResult = mrOk;
			}
			//特殊フォルダ
			else if (StartsStr(L"shell:", jdir)) {
				CmdStr.sprintf(L"OpenByExp_\"%s\"", jdir.c_str());
				ModalResult = mrOk;
			}
			//タグ検索
			else if (remove_top_s(jdir, L"#:")) {
				NyanFiForm->RecoverFileList2();
				CmdStr.sprintf(L"FindTag_%s", jdir.c_str());
				ModalResult = mrOk;
			}
			//コンピュータ名
			else if (is_computer_name(jdir)) {
				CmdStr.sprintf(L"ShareList_\"%s\"", jdir.c_str());
				ModalResult = mrOk;
			}
			//通常ディレクトリ
			else {
				UnicodeString dnam = get_actual_path(jdir);
				if (!StartsStr(L"\\\\", dnam) && !is_dir_accessible(dnam)) {
					msgbox_ERR(USTR_CantAccessDir);
				}
				else {
					NyanFiForm->UpdateCurPath(dnam, -1, false, unam);
					ModalResult = mrOk;
				}
			}
		}
	}

	//特殊フォルダ一覧でのインクリメンタルサーチを回避
	if (IsSpecial && (_istalnum(Key) || Key==VK_SPACE || Key==VK_RETURN || is_KeyDown(VK_CONTROL))) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RegDirListBoxClick(TObject *Sender)
{
	if (IsSpecial || IsAddMode) return;

	int idx = RegDirListBox->ItemIndex;
	if (idx==-1) return;
	UnicodeString lbuf = RegDirListBox->Items->Strings[idx];
	if (!lbuf.IsEmpty()) {
		TStringDynArray itm_buf = get_csv_array(RegDirListBox->Items->Strings[idx], REGDIR_CSVITMCNT, true);
		if (is_separator(itm_buf[1])) itm_buf[0] = itm_buf[2] = EmptyStr;
		KeyEdit->Text  = itm_buf[0];
		DescEdit->Text = itm_buf[1];
			DirEdit->Text  = itm_buf[2] + (!itm_buf[3].IsEmpty()? L":" + itm_buf[3] : EmptyStr);
	}
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RegDirListBoxDblClick(TObject *Sender)
{
	WideChar key = VK_RETURN;
	RegDirListBoxKeyPress(Sender, key);
}

//---------------------------------------------------------------------------
//項目の追加・変更
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::ChangeItemActionExecute(
	int chg_mod)	//変更モード 0:追加/ 1:変更/ 2:挿入
{
	if (IsSpecial) return;
	const UnicodeString problem = InputProblem(chg_mod);
	if (!problem.IsEmpty()) {
		ValidationLabel->Caption = problem;
		ValidationLabel->Hint = problem;
		ValidationLabel->Font->Color = col_Error;
		return;
	}
	UnicodeString dnam = DirEdit->Text;
	UnicodeString unam = split_user_name(dnam);

	if (is_separator(DescEdit->Text)
		|| StartsText(L"shell:", dnam) || StartsText(L"#:", dnam)
		|| is_computer_name(dnam) || StartsStr(L"\\\\", dnam)
		|| dir_exists(get_actual_path(dnam)))
	{
		UnicodeString lbuf;
		if (is_separator(DescEdit->Text)) {
			lbuf = L",-,,";
		}
		else {
			if (!StartsText(L"shell:", dnam) && !StartsText(L"#:", dnam))
				dnam = IncludeTrailingPathDelimiter(dnam);
			lbuf = KeyEdit->Text.SubString(1, 1).UpperCase();
			lbuf.cat_sprintf(L",%s,%s,%s",
				make_csv_str(DescEdit->Text).c_str(), make_csv_str(dnam).c_str(), make_csv_str(unam).c_str());
		}

		TListBox *lp = RegDirListBox;
		switch (chg_mod) {
		case 0:	//追加
			if (lp->Count>0 && lp->Items->Strings[lp->Count - 1].IsEmpty())
				lp->Items->Strings[lp->Count - 1] = lbuf;
			else
				lp->Items->Add(lbuf);
			lp->ItemIndex = lp->Count - 1;
			break;
		case 1:	//変更
			if (lp->ItemIndex==-1) return;
			lp->Items->Strings[lp->ItemIndex] = lbuf;
			break;
		case 2:	//挿入
			if (lp->ItemIndex==-1) return;
			lp->Items->Insert(lp->ItemIndex, lbuf);
			break;
		}

		int i = 0;
		while (i<lp->Count) {
			if (lp->Items->Strings[i].IsEmpty()) lp->Items->Delete(i); else i++;
		}

		lp->SetFocus();
		ListScrPanel->UpdateKnob();
		IsAddMode = false;
		ExecutionProblem = EmptyStr;
		InputChanged(nullptr);
	}
	else {
		const UnicodeString reason = L"指定されたディレクトリが見つかりません。場所を確認してください。";
		ExecutionProblem = reason;
		InputChanged(nullptr);
		msgbox_WARN(LoadUsrMsg(USTR_DirNotFound));
	}
}

//---------------------------------------------------------------------------
//追加
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::AddItemActionExecute(TObject *Sender)
{
	ChangeItemActionExecute(0);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::AddItemActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (!IsSpecial && InputProblem(0).IsEmpty());
	InputChanged(nullptr);
	if (!IsSpecial) Caption = IsAddMode? L"登録ディレクトリ(追加)" : L"登録ディレクトリ";
}
//---------------------------------------------------------------------------
//変更/挿入
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::EditItemActionExecute(TObject *Sender)
{
	ChangeItemActionExecute(IsAddMode? 2 : 1);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::EditItemActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	if (IsAddMode) {
		ap->Caption = L"挿入";
		ap->Enabled = (!IsSpecial && RegDirListBox->ItemIndex!=-1 && InputProblem(-1).IsEmpty());
	}
	else {
		ap->Caption = L"変更";
		ap->Enabled = (!IsSpecial && !ListBoxGetStr(RegDirListBox).IsEmpty() && InputProblem(-1).IsEmpty());
	}
}
//---------------------------------------------------------------------------
//削除
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::DelItemActionExecute(TObject *Sender)
{
	TListBox *lp = RegDirListBox;
	delete_ListItem(lp);
	if (lp->Tag & LBTAG_OPT_FOCS) lp->SetFocus();
	ListScrPanel->UpdateKnob();
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::DelItemActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (!IsSpecial && !ListBoxGetStr(RegDirListBox).IsEmpty());
}

//---------------------------------------------------------------------------
//ディレクトリの参照
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RefDirBtnClick(TObject *Sender)
{
	UnicodeString dnam = DirEdit->Text;
	UnicodeString unam = split_user_name(dnam);
	if (UserModule->SelectDirEx(L"登録ディレクトリ", dnam)) {
		DirEdit->Text = to_path_name(dnam) + (!unam.IsEmpty()? L":" + unam : EmptyStr);
	}
}
//---------------------------------------------------------------------------
//特殊フォルダの参照
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RefSpBtnClick(TObject *Sender)
{
	auto sel_sp_dir_dlg = std::make_unique<TRegDirDlg>(nullptr);
	sel_sp_dir_dlg->IsSpecial = true;
	sel_sp_dir_dlg->IsSelect  = true;
	if (sel_sp_dir_dlg->ShowModal()==mrOk) {
		DirEdit->Text  = get_pre_tab(sel_sp_dir_dlg->CmdStr);
		DescEdit->Text = get_post_tab(sel_sp_dir_dlg->CmdStr);
		KeyEdit->SetFocus();
	}
}

//---------------------------------------------------------------------------
//パス名をコピー
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::CopyPathActionExecute(TObject *Sender)
{
	UnicodeString dnam = GetCurDirItem(IsSpecial);
	if (!dnam.IsEmpty()) copy_to_Clipboard(ExcludeTrailingPathDelimiter(dnam));
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::CopyPathActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !GetCurDirItem().IsEmpty();
}

//---------------------------------------------------------------------------
//環境変数を用いてパス名を表示
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::UseEnvVarActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;

	if (ap->Checked)
		RegDirListBox->Tag |= LBTAG_OPT_SDIR;
	else
		RegDirListBox->Tag &= ~LBTAG_OPT_SDIR;

	RegDirListBox->Repaint();
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::ToggleActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;
	UpdateSpDirList(false, true);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::AddNyanFiActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;
	UpdateSpDirList(true);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::AddPathActionExecute(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = !ap->Checked;
	UpdateSpDirList(true);
}

//---------------------------------------------------------------------------
//エクスプローラで開く
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::OpenByExpActionExecute(TObject *Sender)
{
	UnicodeString dnam = GetCurDirItem();
	if (dnam.IsEmpty() || StartsText(L"#:", dnam)) return;

	HINSTANCE result = ::ShellExecute(NULL, L"explore", dnam.c_str(), NULL, NULL, SW_SHOWNORMAL);
	if ((INT_PTR)result > 32)
		ModalResult = mrOk;
	else
		msgbox_ERR(USTR_FaildExec);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::OpenByExpActionUpdate(TObject *Sender)
{
	UnicodeString dnam = GetCurDirItem();
	((TAction*)Sender)->Enabled = (!dnam.IsEmpty() && !StartsText(L"#:", dnam));
}

//---------------------------------------------------------------------------
//ディレクトリのプロパティ
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::PropertyActionExecute(TObject *Sender)
{
	UnicodeString dnam = GetCurDirItem();
	if (!dnam.IsEmpty() && !StartsText(L"shell:", dnam) && !StartsText(L"#:", dnam))
		ShowPropertyDialog(dnam);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::PropertyActionUpdate(TObject *Sender)
{
	UnicodeString dnam = GetCurDirItem();
	((TAction*)Sender)->Enabled = (!dnam.IsEmpty() && !StartsText(L"shell:", dnam) && !StartsText(L"#:", dnam));
}

//---------------------------------------------------------------------------
//アプリケーション情報
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::AppInfoActionExecute(TObject *Sender)
{
	UnicodeString fnam = GetCurDirItem(false, false, true);
	if (!fnam.IsEmpty() && file_exists(fnam)) FileInfoDlg->ShowModalEx(fnam);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::AppInfoActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	TListBox *lp = RegDirListBox;
	ap->Visible = (lp->ItemIndex>=0 && lp->ItemIndex<lp->Count
		&& (NativeInt)lp->Items->Objects[lp->ItemIndex]==SPITM_EXE);
	ap->Enabled = ap->Visible && file_exists(GetCurDirItem(false, false, true));
}

//---------------------------------------------------------------------------
//一覧をワークリストとして保存
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::SaveAsWorkActionExecute(TObject *Sender)
{
	UserModule->PrepareSaveDlg(LoadUsrMsg(USTR_SaveAs, L"ワークリスト").c_str(),
		F_FILTER_NWL, L"SpecialDir.nwl", WorkListPath);

	UnicodeString fnam = UserModule->SaveDlgExecute();
	if (!fnam.IsEmpty()) {
		TListBox *lp = RegDirListBox;
		auto lst = std::make_unique<TStringList>();
		int s_cnt = 0;
		for (int i=0; i<lp->Count; i++) {
			UnicodeString lbuf = ReplaceStr(lp->Items->Strings[i], L"\t|", L"\t");
			if (get_pre_tab(lbuf).IsEmpty()) s_cnt++;
			if (s_cnt<2) lst->Add(lbuf);
		}

		if (!saveto_TextUTF8(fnam, lst.get())) msgbox_ERR(LoadUsrMsg(USTR_FaildSave, ExtractFileName(fnam)));
	}
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::SaveAsWorkActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Visible = IsSpecial;
	ap->Enabled = IsSpecial;
}

//---------------------------------------------------------------------------
//設定パネルの開閉
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::LayoutOptions()
{
	if (!ValidationLabel) return;
	Canvas->Font->Assign(MoveTopCheckBox->Font);
	const int margin = SCALED_THIS(8), gap = SCALED_THIS(6);
	const int option_gap = SCALED_THIS(18);
	const int available = std::max(OptPanel->ClientWidth - margin * 2, 0);
	const int item_height = std::max(SCALED_THIS(17), Canvas->TextHeight(L"Q") + SCALED_THIS(4));
	const int first_width = std::min(available,
		std::max(SCALED_THIS(135), Canvas->TextWidth(MoveTopCheckBox->Caption) + SCALED_THIS(24)));
	const int second_width = std::min(available,
		Canvas->TextWidth(CursorTopCheckBox->Caption) + SCALED_THIS(24));
	int button_right = 0, button_bottom = 0;
	TButton *buttons[] = {AddButton, EditButton, DelButton, UpButton, DowButton};
	for (TButton *button : buttons) {
		button_right = std::max(button_right, button->Left + button->Width);
		button_bottom = std::max(button_bottom, button->Top + button->Height);
	}
	const bool inline_options = button_right + option_gap + first_width + gap + second_width<=
		OptPanel->ClientWidth - margin;
	const int left = inline_options? button_right + option_gap : margin;
	const int top = inline_options?
		AddButton->Top + std::max((AddButton->Height - item_height)/2, 0) : button_bottom + gap;
	MoveTopCheckBox->SetBounds(left, top, first_width, item_height);
	const bool wrap = !inline_options && first_width + gap + second_width>available;
	const int second_top = wrap? top + item_height + gap : top;
	CursorTopCheckBox->SetBounds(wrap? margin : left + first_width + gap,
		second_top, second_width, item_height);
	const int message_top = std::max(button_bottom, second_top + item_height) + gap;
	ValidationLabel->SetBounds(margin, message_top,
		std::max(available - HideOptBtn->Width - gap, 0), item_height);
	OptPanel->Height = message_top + item_height + margin;
	HideOptBtn->Top = OptPanel->Height - HideOptBtn->Height - SCALED_THIS(2);
}
//---------------------------------------------------------------------------
UnicodeString __fastcall TRegDirDlg::InputProblem(int mode)
{
	if (DescEdit->Text.IsEmpty()) return L"名前を入力してください。区切り線は「-」を指定します。";
	if (is_separator(DescEdit->Text)) return EmptyStr;
	UnicodeString path = DirEdit->Text;
	split_user_name(path);
	if (path.IsEmpty()) return L"登録する場所を入力してください。";
	if (mode==0 && IndexOfDir(path)!=-1) return L"同じ場所が登録済みです。内容の編集には「変更」を使ってください。";
	return EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::InputChanged(TObject *Sender)
{
	if (!InputReady || IsSpecial) return;
	if (Sender) ExecutionProblem = EmptyStr;
	const UnicodeString common = InputProblem(-1);
	const UnicodeString add = InputProblem(0);
	const UnicodeString message = !common.IsEmpty()? common :
		!ExecutionProblem.IsEmpty()? ExecutionProblem : add;
	const UnicodeString hint = !ExecutionProblem.IsEmpty()? message + L"\n" + DirEdit->Text : message;
	if (!SameStr(ValidationLabel->Caption, message)) ValidationLabel->Caption = message;
	if (!SameStr(ValidationLabel->Hint, hint)) ValidationLabel->Hint = hint;
	ValidationLabel->Font->Color = (!common.IsEmpty() || !ExecutionProblem.IsEmpty() || IsAddMode)?
		col_Error : get_TextColor();
	AddButton->Hint = add;
	EditButton->Hint = common;
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::RegDirMouseMove(TObject *Sender, TShiftState Shift, int X, int Y)
{
	if (IsSpecial) return;
	UnicodeString hint;
	const int index = RegDirListBox->ItemAtPos(Point(X, Y), true);
	if (index>=0 && index<RegDirListBox->Count) {
		const UnicodeString item = RegDirListBox->Items->Strings[index];
		if (!item.IsEmpty()) {
			const TStringDynArray fields = get_csv_array(item, REGDIR_CSVITMCNT, true);
			if (!is_separator(fields[1])) {
				hint = L"名前: " + fields[1] + L"\n場所: " + fields[2];
				if (!fields[0].IsEmpty()) hint += L"\nキー: " + fields[0];
				if (!fields[3].IsEmpty()) hint += L"\nユーザ名: " + fields[3];
			}
		}
	}
	if (!SameStr(RegDirListBox->Hint, hint)) {
		Application->CancelHint();
		RegDirListBox->Hint = hint;
	}
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::SetOptBtn()
{
	if (!IsSpecial) LayoutOptions();
	if (ScrBarStyle==0)
		set_ControlRBCorner(RegDirListBox, BlankPanel);
	else
		ListScrPanel->SetRBCornerPanel(BlankPanel);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::ChgOptBtnClick(TObject *Sender)
{
	OptPanel->Visible	= !OptPanel->Visible;
	BlankPanel->Visible = !OptPanel->Visible;
	ListScrPanel->UpdateKnob();
	SetOptBtn();
	if (!OptPanel->Visible) RegDirListBox->SetFocus();
}

//---------------------------------------------------------------------------
//フィルタ
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FilterBtnClick(TObject *Sender)
{
	FilterEdit->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FilterEditEnter(TObject *Sender)
{
	FilterEdit->Color = get_WinColor();
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FilterEditExit(TObject *Sender)
{
	CloseIME(Handle);
	InvColIfEmpty(FilterEdit);
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FilterEditChange(TObject *Sender)
{
	UpdateSpDirList();
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FilterEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);	if (KeyStr.IsEmpty()) return;
	TListBox *lp = RegDirListBox;

	if (equal_ENTER(KeyStr)) {
		lp->SetFocus();
		if (lp->Count==1 && !get_pre_tab(lp->Items->Strings[0]).IsEmpty()) {
			lp->ItemIndex = 0;
			KeyHandled = true;
			Key = 0;
			WideChar key = VK_RETURN;
			RegDirListBoxKeyPress(lp, key);
			return;
		}
	}
	else if (contained_wd_i(KeysStr_ToList, KeyStr)) {
		lp->SetFocus();
	}
	else if (MovListBoxFromFilter(lp, KeyStr)) {
		;
	}
	else if (SameText(KeyStr, KeyStr_Migemo)) {
		MigemoAction->Checked = !MigemoAction->Checked;
	}
	else if (equal_ESC(KeyStr)) {
		ModalResult = mrCancel;
	}
	else return;

	lp->Invalidate();
	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TRegDirDlg::FilterEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled || Key==VK_RETURN || Key==VK_ESCAPE) {
		KeyHandled = false;
		Key = 0;
	}
}
//---------------------------------------------------------------------------
