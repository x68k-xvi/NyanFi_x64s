//----------------------------------------------------------------------//
// NyanFi																//
//  .nyanfi ファイルの設定												//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "CmdListDlg.h"
#include "DotDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TDotNyanDlg *DotNyanDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TDotNyanDlg::TDotNyanDlg(TComponent* Owner)
	: TForm(Owner),
	  ColBufList(std::make_unique<TStringList>()),
	  InheritList(std::make_unique<TStringList>())
{
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	PathMaskComboBox->Tag = CBTAG_HISTORY;
	GrepMaskComboBox->Tag = CBTAG_HISTORY;

	PathMaskComboBox->Hint = LoadUsrMsg(USTR_HintMltSepSC);
	GrepMaskComboBox->Hint = LoadUsrMsg(USTR_HintMltSepSC);
	SoundEdit->Hint 	   = LoadUsrMsg(USTR_HintSndID);

	set_ComboBoxText(ColorComboBox,
		L"Color_bgDirInf=ディレクトリ情報の背景色\n"
		L"Color_fgDirInf=ディレクトリ情報の文字色\n"
		L"Color_bgDrvInf=ドライブ情報の背景色\n"
		L"Color_fgDrvInf=ドライブ情報の文字色\n"
		L"Color_Cursor=ラインカーソルの色\n"
		L"Color_selItem=選択項目の背景色\n");

	SwatchPanel = new UsrSwatchPanel(this);
	SwatchPanel->Parent = this;
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	SwatchPanel->SetPanelSize16x8(15);
	SwatchPanel->Left = ColGroupBox->Left + ColGroupBox->Width - SwatchPanel->Width;
	SwatchPanel->Top  = ColGroupBox->Top + ColGroupBox->Height;

	Caption = get_MiniPathName(DotNyanName + L" の設定", ClientWidth - SCALED_THIS(48), Font);

	IniFile->LoadComboBoxItems(PathMaskComboBox, L"DotMaskHistory");
	IniFile->LoadComboBoxItems(GrepMaskComboBox, L"GrepMaskHistory");

	ColBufList->Text =
		L"Color_bgDirInf=\n"
		L"Color_fgDirInf=\n"
		L"Color_bgDrvInf=\n"
		L"Color_fgDrvInf=\n"
		L"Color_Cursor=\n"
		L"Color_selItem=\n";

	NyanExists = file_exists(DotNyanName);
	if (NyanExists) {
		auto cfg_lst = std::make_unique<TStringList>();
		if (load_text_ex(DotNyanName, cfg_lst.get())==0) {
			msgbox_ERR(LoadUsrMsg(USTR_FaildLoad));
			ModalResult = mrCancel;
			return;
		}
		UnicodeString vstr = cfg_lst->Values[L"SortMode"];
		SortRadioGroup->ItemIndex = vstr.IsEmpty()? 0 : SortIdStr.Pos(vstr[1]);

		SetOderOption(cfg_lst.get());

		SoundEdit->Text			 = cfg_lst->Values[L"PlaySound"];
		BgImgEdit->Text			 = cfg_lst->Values[L"BgImage"];
		UnicodeString tmp		 = cfg_lst->Values[L"ExeCommands"];
		remove_top_AT(tmp);
		ExeCmdsEdit->Text		 = tmp;
		HandledCheckBox->Checked = ListVal_equal_1(cfg_lst.get(), L"Handled");
		HideCheckBox->Checked    = (file_GetAttr(DotNyanName) & faHidden);
	}
	else {
		SortRadioGroup->ItemIndex = 0;
		NoOderCheckBox->Checked	  = true;
		NoOderCheckBoxClick(NULL);

		HideRadioGroup->ItemIndex = 0;
		SysRadioGroup->ItemIndex  = 0;
		SizeRadioGroup->ItemIndex = 0;
		IconRadioGroup->ItemIndex = 0;
		SyncRadioGroup->ItemIndex = 0;

		PathMaskComboBox->Text	  = EmptyStr;
		GrepMaskComboBox->Text	  = EmptyStr;
		ListWdEdit->Text		  = EmptyStr;
		SoundEdit->Text 		  = EmptyStr;
		BgImgEdit->Text 		  = EmptyStr;
		DescEdit->Text			  = EmptyStr;
		ExeCmdsEdit->Text		  = EmptyStr;
		HandledCheckBox->Checked  = false;
		HideCheckBox->Checked	  = false;
	}

	const UnicodeString path_mask = PathMaskComboBox->Text;
	const UnicodeString grep_mask = GrepMaskComboBox->Text;
	PathMaskComboBox->ItemIndex = -1;
	GrepMaskComboBox->ItemIndex = -1;
	PathMaskComboBox->Text = path_mask;
	GrepMaskComboBox->Text = grep_mask;
	PathMaskComboBox->SelStart = path_mask.Length();
	PathMaskComboBox->SelLength = 0;
	GrepMaskComboBox->SelStart = grep_mask.Length();
	GrepMaskComboBox->SelLength = 0;

	set_ComboBox_AutoComp(this);
	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);

	//上位から強制的に継承内容を取得
	InheritList->Clear();
	InheritLabel->Caption = EmptyStr;
	UnicodeString inam = get_dotNaynfi(ExtractFilePath(DotNyanName), true, true);
	if (file_exists(inam)) {
		load_text_ex(inam, InheritList.get());
		InheritLabel->Caption = UnicodeString().sprintf(L"[%s] から継承可能",
									get_MiniPathName(ExtractFileDir(inam), 400, Font).c_str());
	}
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::WmFormShowed(TMessage &msg)
{
	if (!Visible) return;

	const UnicodeString path_mask = PathMaskComboBox->Text;
	const UnicodeString grep_mask = GrepMaskComboBox->Text;
	PathMaskComboBox->ItemIndex = -1;
	GrepMaskComboBox->ItemIndex = -1;
	PathMaskComboBox->Text = path_mask;
	GrepMaskComboBox->Text = grep_mask;
	PathMaskComboBox->SelStart = path_mask.Length();
	PathMaskComboBox->SelLength = 0;
	GrepMaskComboBox->SelStart = grep_mask.Length();
	GrepMaskComboBox->SelLength = 0;

	if (CreNyanBtn->CanFocus()) CreNyanBtn->SetFocus();
}
//---------------------------------------------------------------------------
//設定をコントロールに反映
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::SetOderOption(TStringList *lst)
{
	NoOderCheckBox->Checked = ListVal_is_empty(lst, L"NaturalOrder") &&
							  ListVal_is_empty(lst, L"DscNameOrder") &&
							  ListVal_is_empty(lst, L"SmallOrder") &&
							  ListVal_is_empty(lst, L"OldOrder") &&
							  ListVal_is_empty(lst, L"DscAttrOrder");
	NoOderCheckBoxClick(NULL);
	if (!NoOderCheckBox->Checked) {
		NaturalCheckBox->Checked = ListVal_equal_1(lst, L"NaturalOrder");
		DscNameCheckBox->Checked = ListVal_equal_1(lst, L"DscNameOrder");
		SmallCheckBox->Checked	 = ListVal_equal_1(lst, L"SmallOrder");
		OldCheckBox->Checked	 = ListVal_equal_1(lst, L"OldOrder");
		DscAttrCheckBox->Checked = ListVal_equal_1(lst, L"DscAttrOrder");
	}

	int n;
	n = get_ListIntVal(lst, L"ShowHideAtr",   -1);	HideRadioGroup->ItemIndex = (n==1)? 1 : (n==0)? 2 : 0;
	n = get_ListIntVal(lst, L"ShowSystemAtr", -1);	SysRadioGroup->ItemIndex  = (n==1)? 1 : (n==0)? 2 : 0;
	n = get_ListIntVal(lst, L"ShowByteSize",  -1);	SizeRadioGroup->ItemIndex = (n==1)? 1 : (n==0)? 2 : 0;
	n = get_ListIntVal(lst, L"ShowIcon",      -1);	IconRadioGroup->ItemIndex = (n==1)? 1 : (n==0)? 2 : (n==2)? 3 : 0;
	n = get_ListIntVal(lst, L"SyncLR",        -1);	SyncRadioGroup->ItemIndex = (n==1)? 1 : (n==0)? 2 : 0;

	PathMaskComboBox->Text = lst->Values[L"PathMask"];
	GrepMaskComboBox->Text = lst->Values[L"GrepMask"];
	ListWdEdit->Text	   = lst->Values[L"ListWidth"];
	DescEdit->Text		   = lst->Values[L"Description"];

	SetColorOption(lst);
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::SetColorOption(TStringList *lst)
{
	TStringDynArray n_lst =
		SplitString(L"Color_bgDirInf|Color_fgDirInf|Color_bgDrvInf|Color_fgDrvInf|Color_Cursor|Color_selItem", L"|");
	int idx = -1;
	for (int i=0; i<n_lst.Length; i++) {
		UnicodeString lbuf = lst->Values[n_lst[i]];
		ColBufList->Values[n_lst[i]] = lbuf;
		if ((TColor)lbuf.ToIntDef(col_None)!=col_None && idx==-1) idx = i;
	}

	ColorComboBox->ItemIndex = idx;
	ColorComboBox->Repaint();
}

//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::NoOderCheckBoxClick(TObject *Sender)
{
	if (NoOderCheckBox->Checked) {
		NaturalCheckBox->Checked = FlOdrNatural[CurListTag];
		DscNameCheckBox->Checked = FlOdrDscName[CurListTag];
		SmallCheckBox->Checked	 = FlOdrSmall[CurListTag];
		OldCheckBox->Checked	 = FlOdrOld[CurListTag];
		DscAttrCheckBox->Checked = FlOdrDscAttr[CurListTag];
	}
}

//---------------------------------------------------------------------------
//サウンドの参照
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::RefSndBtnClick(TObject *Sender)
{
	UnicodeString inidir = def_if_empty(ExtractFileDir(to_absolute_name(SoundEdit->Text)), ExePath);
	UserModule->PrepareOpenDlg(L"サウンドファイルの指定", F_FILTER_WAV, NULL, inidir);
	if (UserModule->OpenDlgToEdit(SoundEdit, true)) play_sound(SoundEdit->Text);
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::TestSndBtnClick(TObject *Sender)
{
	play_sound(SoundEdit->Text);
}

//---------------------------------------------------------------------------
//背景画像の参照
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::RefImgBtnClick(TObject *Sender)
{
	UserModule->OpenImgDlg->Title = L"背景画像の指定";
	UserModule->SetOpenImgFilter(BgImgEdit->Text);
	UserModule->OpenImgDlg->InitialDir = to_absolute_name(ExtractFilePath(BgImgEdit->Text), ExePath);
	UserModule->OpenImgDlg->FileName   = EmptyStr;
	UserModule->OpenImgDlgToEdit(BgImgEdit, true);
}

//---------------------------------------------------------------------------
//配色
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::ColorComboBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TComboBox *cp = (TComboBox*)Control;
	TCanvas   *cv = cp->Canvas;
	int yp = Rect.Top + get_TopMargin(cv);

	cv->Brush->Style = bsSolid;
	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);
	if (Index<0 || Index>=cp->Items->Count) return;

	UnicodeString col_nam = cp->Items->Names[Index];
	UnicodeString vbuf	  = cp->Items->ValueFromIndex[Index];

	cv->TextOut(Rect.Left + SCALED_THIS(34), yp, vbuf);

	//カラー
	TRect rc = Rect;  rc.Right = rc.Left + SCALED_THIS(30);
	cv->Brush->Color = (TColor)ColBufList->Values[col_nam].ToIntDef(col_None);
	if (cv->Brush->Color!=col_None) {
		cv->FillRect(rc);
	}
	else {
		cv->Brush->Color = get_PanelColor();
		cv->FillRect(rc);
		cv->Brush->Style = bsClear;
		out_Text(cv, rc.Left + SCALED_THIS(2), yp, L"無効", get_LabelColor());
		cv->Brush->Style = bsSolid;
	}
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::RefColBtnClick(TObject *Sender)
{
	TComboBox *cp = ColorComboBox;
	int idx = cp->ItemIndex;	if (idx==-1) return;

	UnicodeString col_nam = cp->Items->Names[idx];
	UserModule->ColorDlg->Color = (TColor)ColBufList->Values[col_nam].ToIntDef(clBlack);
	if (UserModule->ColorDlg->Execute()) {
		ColBufList->Values[col_nam] = IntToStr(UserModule->ColorDlg->Color);
		cp->Repaint();
	}
}
//---------------------------------------------------------------------------
//スポイト
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::SpuitImageMouseDown(TObject *Sender, TMouseButton Button,
		TShiftState Shift, int X, int Y)
{
	TComboBox *cp = ColorComboBox;
	if (Button!=mbLeft || cp->ItemIndex==-1) return;

	//スウォッチブック
	SetCustomColToSwatch(UserModule->ColorDlg->CustomColors);
	SwatchPanel->Visible = true;
	SwatchPanel->BringToFront();

	TColor col_def = (TColor)ColBufList->Values[cp->Items->Names[cp->ItemIndex]].ToIntDef(col_None);
	UserModule->BeginSpuit(SpuitPanel, SpuitImage, col_def);
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::SpuitImageMouseUp(TObject *Sender, TMouseButton Button,
		TShiftState Shift, int X, int Y)
{
	SwatchPanel->Visible = false;

	if (UserModule->SpuitEnabled()) {
		TColor col = UserModule->EndSpuit();
		TComboBox *cp = ColorComboBox;
		if (cp->ItemIndex!=-1) {
			ColBufList->Values[cp->Items->Names[cp->ItemIndex]] = col;
			cp->Repaint();
		}
	}
}
//---------------------------------------------------------------------------
//配色の無効化
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::DisableColActionExecute(TObject *Sender)
{
	TComboBox *cp = ColorComboBox;
	if (cp->ItemIndex!=-1) {
		ColBufList->Values[cp->Items->Names[cp->ItemIndex]] = IntToStr(col_None);
		cp->Invalidate();
	}
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::DisableColActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (ColorComboBox->ItemIndex!=-1);
}

//---------------------------------------------------------------------------
//コマンドファイルの参照
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::RefCmdsBtnClick(TObject *Sender)
{
	if (CmdFileListDlg->ShowToSelect(get_cmdfile(ExeCmdsEdit->Text))==mrOk)
		ExeCmdsEdit->Text = to_relative_name(CmdFileListDlg->CmdFileName);
}

//---------------------------------------------------------------------------
//キャンセル
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::CancelBtnClick(TObject *Sender)
{
	//スポイトのキャンセル
	if (UserModule->SpuitEnabled()) {
		SwatchPanel->Visible = false;
		UserModule->EndSpuit();
		SpuitImage->Visible = true;
	}
	//閉じる
	else {
		ModalResult = mrCancel;
	}
}

//---------------------------------------------------------------------------
//作成/変更
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::CreNyanActionExecute(TObject *Sender)
{
	UnicodeString lbuf;

	if (SortRadioGroup->ItemIndex>0)
		lbuf.cat_sprintf(L"SortMode=%s\r\n", SortIdStr.SubString(SortRadioGroup->ItemIndex, 1).c_str());

	if (!NoOderCheckBox->Checked) {
		lbuf.cat_sprintf(L"NaturalOrder=%u\r\n", NaturalCheckBox->Checked? 1 : 0);
		lbuf.cat_sprintf(L"DscNameOrder=%u\r\n", DscNameCheckBox->Checked? 1 : 0);
		lbuf.cat_sprintf(L"SmallOrder=%u\r\n", SmallCheckBox->Checked  ? 1 : 0);
		lbuf.cat_sprintf(L"OldOrder=%u\r\n", OldCheckBox->Checked    ? 1 : 0);
		lbuf.cat_sprintf(L"DscAttrOrder=%u\r\n", DscAttrCheckBox->Checked? 1 : 0);
	}

	if (HideRadioGroup->ItemIndex>0) lbuf.cat_sprintf(L"ShowHideAtr=%u\r\n",   (HideRadioGroup->ItemIndex==1)? 1 : 0);
	if (SysRadioGroup->ItemIndex>0)  lbuf.cat_sprintf(L"ShowSystemAtr=%u\r\n", (SysRadioGroup->ItemIndex==1) ? 1 : 0);
	if (SizeRadioGroup->ItemIndex>0) lbuf.cat_sprintf(L"ShowByteSize=%u\r\n",  (SizeRadioGroup->ItemIndex==1)? 1 : 0);
	if (IconRadioGroup->ItemIndex>0) lbuf.cat_sprintf(L"ShowIcon=%u\r\n",      (IconRadioGroup->ItemIndex==1)? 1 :
																				  (IconRadioGroup->ItemIndex==2)? 0 : 2);
	if (SyncRadioGroup->ItemIndex>0) lbuf.cat_sprintf(L"SyncLR=%u\r\n",        (SyncRadioGroup->ItemIndex==1)? 1 : 0);

	if (!PathMaskComboBox->Text.IsEmpty())	{
		lbuf.cat_sprintf(L"PathMask=%s\r\n", PathMaskComboBox->Text.c_str());
		add_ComboBox_history(PathMaskComboBox);
	}
	IniFile->SaveComboBoxItems(PathMaskComboBox, L"DotMaskHistory");

	if (!GrepMaskComboBox->Text.IsEmpty()) {
		lbuf.cat_sprintf(L"GrepMask=%s\r\n", GrepMaskComboBox->Text.c_str());
		add_ComboBox_history(GrepMaskComboBox);
	}
	IniFile->SaveComboBoxItems(GrepMaskComboBox, L"GrepMaskHistory");
	if (!ListWdEdit->Text.IsEmpty())		lbuf.cat_sprintf(L"ListWidth=%s\r\n",     ListWdEdit->Text.c_str());
	if (!SoundEdit->Text.IsEmpty())			lbuf.cat_sprintf(L"PlaySound=%s\r\n",     SoundEdit->Text.c_str());
	if (!BgImgEdit->Text.IsEmpty())			lbuf.cat_sprintf(L"BgImage=%s\r\n",       BgImgEdit->Text.c_str());
	if (!DescEdit->Text.IsEmpty())			lbuf.cat_sprintf(L"Description=%s\r\n",   DescEdit->Text.c_str());
	if (!ExeCmdsEdit->Text.IsEmpty())		lbuf.cat_sprintf(L"ExeCommands=@%s\r\n",  ExeCmdsEdit->Text.c_str());
	if (HandledCheckBox->Checked)			lbuf += L"Handled=1\r\n";

	for (int i=0; i<ColBufList->Count; i++)
		if ((TColor)ColBufList->ValueFromIndex[i].ToIntDef(col_None)!=col_None)
			lbuf.cat_sprintf(L"%s\r\n", ColBufList->Strings[i].c_str());

	auto cfg_lst = std::make_unique<TStringList>();
	cfg_lst->Text = lbuf;

	//隠し/システム属性だったら一旦解除してから保存・再設定
	int attr = NyanExists? file_GetAttr(DotNyanName) : faArchive;
	bool chg_atr = (attr & (faHidden | faSysFile));
	if (chg_atr) file_SetAttr(DotNyanName, faArchive);

	if (saveto_TextUTF8(DotNyanName, cfg_lst.get())) {
		if (HideCheckBox->Checked) attr |= faHidden; else attr &= ~faHidden;
		file_SetAttr(DotNyanName, attr);
		cursor_HourGlass(); Sleep(250); cursor_Default();
		ModalResult = mrOk;
	}
	else {
		if (chg_atr) file_SetAttr(DotNyanName, attr);
		msgbox_ERR(LoadUsrMsg(USTR_FaildSave, get_dotNaynfi()));
	}
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::CreNyanActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Caption = NyanExists? L"変更" : L"作成";

	NaturalCheckBox->Enabled = !NoOderCheckBox->Checked;
	DscNameCheckBox->Enabled = !NoOderCheckBox->Checked;
	SmallCheckBox->Enabled	 = !NoOderCheckBox->Checked;
	OldCheckBox->Enabled	 = !NoOderCheckBox->Checked;
	DscAttrCheckBox->Enabled = !NoOderCheckBox->Checked;

	ExeCmdsEdit->Enabled = PermitDotCmds;
	RefCmdsBtn->Enabled  = PermitDotCmds;
	HandledCheckBox->Enabled = ExeCmdsEdit->Text.IsEmpty();
	if (!ExeCmdsEdit->Text.IsEmpty()) HandledCheckBox->Checked = false;
	if (!UserModule->SpuitEnabled()) SpuitImage->Visible = (ColorComboBox->ItemIndex!=-1);

	bool inherit = (InheritList->Count>0);
	InhSndBtn->Enabled	= inherit;
	InhImgBtn->Enabled	= inherit;
	InhColBtn->Enabled	= inherit;
	InhCmdBtn->Enabled	= inherit;
	InheritBtn->Enabled = inherit;
}

//---------------------------------------------------------------------------
//継承
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::InhSndBtnClick(TObject *Sender)
{
	SoundEdit->Text = InheritList->Values[L"PlaySound"];
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::InhImgBtnClick(TObject *Sender)
{
	BgImgEdit->Text = InheritList->Values[L"BgImage"];
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::InhColBtnClick(TObject *Sender)
{
	SetColorOption(InheritList.get());
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::InhCmdBtnClick(TObject *Sender)
{
	UnicodeString tmp = InheritList->Values[L"ExeCommands"];
	remove_top_AT(tmp);
	ExeCmdsEdit->Text = tmp;
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::InheritBtnClick(TObject *Sender)
{
	UnicodeString vstr;
	vstr = InheritList->Values[L"SortMode"];
	SortRadioGroup->ItemIndex = vstr.IsEmpty()? 0 : SortIdStr.Pos(vstr[1]);

	SetOderOption(InheritList.get());

	HandledCheckBox->Checked = equal_1(InheritList->Values[L"Handled"]);
	HideCheckBox->Checked    = (file_GetAttr(DotNyanName) & faHidden);

	InhSndBtn->Click();
	InhImgBtn->Click();
	InhColBtn->Click();
	InhCmdBtn->Click();
}

//---------------------------------------------------------------------------
//削除
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::DelNyanActionExecute(TObject *Sender)
{
	UnicodeString msg = make_LogHdr(L"DELETE", DotNyanName);
	try {
		if (msgbox_Sure(LoadUsrMsg(USTR_DeleteQ, get_dotNaynfi()), SureDelete)) {
			if (ForceDel && !set_FileWritable(DotNyanName))	Abort();
			if (!delete_File(DotNyanName, DelUseTrash))	 	Abort();
			AddLog(msg);
			cursor_HourGlass(); Sleep(250); cursor_Default();
			ModalResult = mrOk;
		}
	}
	catch (EAbort &e) {
		set_LogErrMsg(msg);
		AddLog(msg);
	}
}
//---------------------------------------------------------------------------
void __fastcall TDotNyanDlg::DelNyanActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = NyanExists;
}
//---------------------------------------------------------------------------
