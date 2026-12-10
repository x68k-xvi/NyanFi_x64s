//----------------------------------------------------------------------//
// NyanFi																//
//  拡張入力ボックス													//
//  カレントリストの中央に表示											//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "usr_tag.h"
#include "InpExDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TInputExDlg *InputExDlg;

//---------------------------------------------------------------------------
__fastcall TInputExDlg::TInputExDlg(TComponent* Owner)
	: TForm(Owner),
	  KeyHandled(false),
	  IpuntExMode(0),
	  CustomWidth(0)
{
}
//---------------------------------------------------------------------------
void __fastcall TInputExDlg::FormCreate(TObject *Sender)
{
	IpuntExMode = 0;
	CustomWidth = 0;

	InputComboBox->Tag = CBTAG_HISTORY;

	for (int i=0; i<MAX_SAVE_CODEPAGES; i++) CodePageComboBox->Items->Add(SaveCodePages[i].name);
	CodePageComboBox->ItemIndex = 0;

	KeyHandled = false;
}
//---------------------------------------------------------------------------
void __fastcall TInputExDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ComboBox_AutoComp(this);
	KeyHandled = false;

	//拡張モードのキャプション設定
	switch (IpuntExMode) {
	case INPEX_CRE_DIR:
		Caption = L"ディレクトリの作成";
		if (!PathName.IsEmpty()) Caption += L" - " + yen_to_delimiter(PathName);
		break;
	case INPEX_NEW_TEXTFILE: Caption = L"新規テキストの作成";	break;
	case INPEX_CLONE:		 Caption = L"クローン作成";			break;
	case INPEX_CRE_TESTFILE: Caption = L"テストファイルの作成";	break;
	case INPEX_JUMP_LINE:	 Caption = L"指定行番号に移動";		break;
	case INPEX_JUMP_ADDR:	 Caption = L"指定アドレスに移動";	break;
	case INPEX_SET_TOPADDR:	 Caption = L"先頭アドレスを設定";	break;
	case INPEX_FIND_TAG:	 Caption = L"タグ検索";				break;
	case INPEX_ADD_TAG:		 Caption = L"タグの追加";			break;
	case INPEX_SET_TAG:		 Caption = L"タグの設定";			break;
	case INPEX_TAG_SELECT:	 Caption = L"タグ選択";				break;
	case INPEX_CLIP_PASTE:	 Caption = L"クリップボードから新規テキスト作成";	break;
	default:
		//メイン側で設定
		;
	}

	InputEdit->Visible	   = false;
	InputComboBox->Tag	   = (IpuntExMode==INPEX_CRE_DIR || IpuntExMode==INPEX_NEW_TEXTFILE ||
								IpuntExMode==INPEX_CLIP_PASTE)? EDTAG_REF_CDIR : 0;
	InputComboBox->Visible = false;
	NameLabel->Visible	   = false;
	int r_mgn = SCALED_THIS(8);

	//ComboBox
	if (IpuntExMode==INPEX_CRE_DIR || IpuntExMode==INPEX_NEW_TEXTFILE || IpuntExMode==INPEX_CLIP_PASTE
		|| IpuntExMode==INPEX_FIND_TAG || IpuntExMode==INPEX_ADD_TAG || IpuntExMode==INPEX_SET_TAG || IpuntExMode==INPEX_TAG_SELECT)
	{
		ClientWidth = 480;
		NameLabel->Visible	   = true;
		NameLabel->Caption	   = (IpuntExMode==INPEX_FIND_TAG || IpuntExMode==INPEX_ADD_TAG || IpuntExMode==INPEX_SET_TAG)? L"タグ" : L"名前";
		InputComboBox->Visible = true;
		UnicodeString def_str  = InputComboBox->Text;

		//タグ名リスト
		if (IpuntExMode==INPEX_FIND_TAG || IpuntExMode==INPEX_ADD_TAG || IpuntExMode==INPEX_SET_TAG || IpuntExMode==INPEX_TAG_SELECT) {
			InputComboBox->Items->Assign(usr_TAG->TagNameList);
		}
		//履歴
		else {
			IniFile->LoadComboBoxItems(InputComboBox, (IpuntExMode==INPEX_CRE_DIR)? L"CreateDirHistory" : L"NewTextHistory");
		}

		InputComboBox->Text  = def_str;
		InputComboBox->Width = ClientWidth - InputComboBox->Left - r_mgn;

		InputExDlg->InputComboBox->Hint =
			(IpuntExMode==INPEX_FIND_TAG || IpuntExMode==INPEX_TAG_SELECT)? L"; 区切りでAND検索、｜区切りでOR検索" :
				(IpuntExMode==INPEX_ADD_TAG || IpuntExMode==INPEX_SET_TAG)? L"; で区切って複数指定可能" : L"";

		InputComboBoxChange(NULL);
	}
	//Edit
	else {
		InputEdit->Visible = true;
		int c_wd = SCALED_THIS((CustomWidth>0)? CustomWidth : InputEdit->NumbersOnly? 260 : 480);
		int l_wd = Canvas->TextWidth(InputEdit->EditLabel->Caption);
		ClientWidth = std::max(c_wd, l_wd + SCALED_THIS(70));
		InputEdit->Left  = l_wd + SCALED_THIS(12);
		InputEdit->Width = ClientWidth - InputEdit->Left - r_mgn;
	}

	//表示位置を調整
	TPoint p(0, 0);
	TRect tmp_rc = BoundsRect; tmp_rc.SetHeight(SCALED_THIS(120));
	if (Screen->ActiveForm==Application->MainForm && StartsText(L"ファンクションキー", Caption)) {
		int idx = (extract_int_def(InputEdit->EditLabel->Caption, 1) - 1) / 4;
		TControl *cp = Application->MainForm;
		p = cp->ClientToScreen(cp->ClientRect.CenteredRect(tmp_rc).Location);
		p.y += cp->ClientHeight/4;
		if		(idx==0) p.x -= cp->ClientWidth/3;
		else if (idx==2) p.x += cp->ClientWidth/3;
	}
	else {
		TControl *cp = Screen->ActiveForm;
		if (!cp || cp==Application->MainForm) {
			cp = (ScrMode==SCMD_FLIST && CurListTag>=0 && CurListTag<MAX_FILELIST)?
				(TControl*)FileListBox[CurListTag] : nullptr;
			if (!cp) cp = Application->MainForm;
		}
		if (cp) p = cp->ClientToScreen(cp->ClientRect.CenteredRect(tmp_rc).Location);
	}

	NewTextPanel->Visible  = false;
	CreDirPanel->Visible   = false;
	CreTestPanel->Visible  = false;
	IniSttPanel->Visible   = false;
	NotationPanel->Visible = false;

	int hi = InputPanel->Height;
	switch (IpuntExMode) {
	case INPEX_CRE_DIR:
		DirChgCheckBox->Checked = CreDirChg;
		CnvChCheckBox->Checked	= CreDirCnvChar;
		CreDirPanel->Visible	= true;
		hi += CreDirPanel->Height;
		if (!InputComboBox->Text.IsEmpty()) {
			SelDefCheckBox->Checked = IniFile->ReadBoolGen(L"CreDirIniSel");
			IniSttPanel->Visible	= true;
		}
		HelpTopic.sprintf(L"%s", _T(HELPTOPIC_FL) L"#CreateDir");
		break;
	case INPEX_NEW_TEXTFILE:
	case INPEX_CLIP_PASTE:
		{
			int cp_index = IniFile->ReadIntGen(L"NewTextCodePage");
			CodePageComboBox->ItemIndex =
				(cp_index>=0 && cp_index<CodePageComboBox->Items->Count)? cp_index : 0;
		}
		CodePageComboBox->Width = ClientWidth - CodePageComboBox->Left - r_mgn;
		ClipCheckBox->Checked = IniFile->ReadBoolGen(L"NewTextClip");
		EditCheckBox->Checked = EditNewText;
		ClipPanel->Visible	  = (IpuntExMode!=INPEX_CLIP_PASTE);
		NewTextPanel->Visible = true;
		hi += NewTextPanel->Height;
		HelpTopic.sprintf(L"%s", _T(HELPTOPIC_FL) L"#NewTextFile");
		break;
	case INPEX_CLONE:
		SelDefCheckBox->Checked = IniFile->ReadBoolGen(L"CloneIniSel");
		IniSttPanel->Visible	= true;
		HelpTopic.sprintf(L"%s", _T(HELPTOPIC_FL) L"#Clone");
		break;
	case INPEX_CRE_TESTFILE:
		InputEdit->Text    = IniFile->ReadStrGen(L"CreTestFileName");
		TestSizeEdit->Text = IniFile->ReadStrGen(L"CreTestFileSize", L"1M");
		TestCntEdit->Text  = L"1";
		CreTestPanel->Visible = true;
		hi += CreTestPanel->Height;
		HelpTopic.sprintf(L"%s", _T(HELPTOPIC_FL) L"#CreateTestFile");
		break;
	case INPEX_JUMP_ADDR: case INPEX_SET_TOPADDR:
		InputEdit->Text = EmptyStr;
		if (IniFile->ReadBoolGen(L"HexAddress", true))
			HexRadioBtn->Checked = true;
		else
			DecRadioBtn->Checked = true;
		NotationPanel->Visible = true;

		if (IpuntExMode==INPEX_JUMP_ADDR)
			HelpTopic.sprintf(L"%s", _T(HELPTOPIC_TV) L"#JumpLine");
		else
			HelpTopic.sprintf(L"%s", _T(HELPTOPIC_TV) L"#SetTopAddr");
		break;
	case INPEX_JUMP_LINE:
		InputEdit->Text = EmptyStr;
		HelpTopic.sprintf(L"%s", _T(HELPTOPIC_TV) L"#JumpLine");
		break;
	case INPEX_FIND_TAG:	HelpTopic.sprintf(L"%s", _T(HELPTOPIC_FL) L"#FindTag");	break;
	case INPEX_ADD_TAG:		HelpTopic.sprintf(L"%s", _T(HELPTOPIC_FL) L"#AddTag");	break;
	case INPEX_SET_TAG:		HelpTopic.sprintf(L"%s", _T(HELPTOPIC_FL) L"#SetTag");	break;
	case INPEX_TAG_SELECT:	HelpTopic.sprintf(L"%s", _T(HELPTOPIC_FL) L"#TagSelect");	break;
	default:
		HelpTopic = EmptyStr;
	}

	hi += BottomPanel->Height;
	ClientHeight = hi;

	//高さ変更後の実サイズで表示位置を補正する
	TRect main_rc = Application->MainForm->BoundsRect;
	const long margin = SCALED_THIS(8);
	const long min_x = main_rc.Left + margin;
	const long max_x = main_rc.Right - Width - margin;
	const long min_y = main_rc.Top + margin;
	const long max_y = main_rc.Bottom - Height - margin;
	p.x = (max_x>=min_x)? std::clamp(p.x, min_x, max_x) : main_rc.Left;
	p.y = (max_y>=min_y)? std::clamp(p.y, min_y, max_y) : main_rc.Top;
	Left = p.x;
	Top  = p.y;

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}

//---------------------------------------------------------------------------
void __fastcall TInputExDlg::WmFormShowed(TMessage &msg)
{
	if (InputEdit->Visible) {
		if (InputEdit->CanFocus()) InputEdit->SetFocus();
		if (!InputEdit->Text.IsEmpty()) {
			if (SameText(Caption, LoadUsrMsg(USTR_Rename))) {
				int p = pos_r(L".", InputEdit->Text) - 1;
				if (p<0) p = InputEdit->Text.Length();
				switch (IniFile->ReadIntGen(L"RenameDlgIniStt")) {
				case 1:
					InputEdit->SelStart = 0;
					break;
				case 2:
					InputEdit->SelStart  = 0;
					InputEdit->SelLength = p;
					break;
				case 3:
					InputEdit->SelectAll();
					break;
				default:
					InputEdit->SelStart = p;
				}
			}
			else {
				if (IniSttPanel->Visible && SelDefCheckBox->Checked)
					InputEdit->SelectAll();
				else
					InputEdit->SelStart = InputEdit->Text.Length();
			}
		}
	}
	else if (InputComboBox->Visible) {
		if (InputComboBox->CanFocus()) InputComboBox->SetFocus();
		if (IniSttPanel->Visible && SelDefCheckBox->Checked)
			InputComboBox->SelectAll();
		else
			InputComboBox->SelStart = InputComboBox->Text.Length();
	}
}

//---------------------------------------------------------------------------
void __fastcall TInputExDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	CloseIME(Handle);

	//履歴の保存
	if (ModalResult==mrOk && (IpuntExMode==INPEX_CRE_DIR || IpuntExMode==INPEX_NEW_TEXTFILE ||
		IpuntExMode==INPEX_CLIP_PASTE))
	{
		add_ComboBox_history(InputComboBox);
		IniFile->SaveComboBoxItems(InputComboBox,
					(IpuntExMode==INPEX_CRE_DIR)? L"CreateDirHistory" : L"NewTextHistory");
	}

	//その他のオプションの保存
	if (ModalResult==mrOk) {
		if (IpuntExMode==INPEX_CRE_DIR) {
			CreDirChg	  = DirChgCheckBox->Checked;
			CreDirCnvChar = CnvChCheckBox->Checked;
		}
		else if (IpuntExMode==INPEX_NEW_TEXTFILE || IpuntExMode==INPEX_CLIP_PASTE) {
			IniFile->WriteIntGen(L"NewTextCodePage", CodePageComboBox);
			if (IpuntExMode==INPEX_NEW_TEXTFILE)
				IniFile->WriteBoolGen(L"NewTextClip", ClipCheckBox);
			EditNewText = EditCheckBox->Checked;
		}
		else if (IpuntExMode==INPEX_CRE_TESTFILE) {
			IniFile->WriteStrGen(L"CreTestFileName", InputEdit->Text);
			IniFile->WriteStrGen(L"CreTestFileSize", TestSizeEdit->Text);
		}
		else if (IpuntExMode==INPEX_JUMP_ADDR || IpuntExMode==INPEX_SET_TOPADDR) {
			IniFile->WriteBoolGen(L"HexAddress", HexRadioBtn->Checked);
			UnicodeString lbuf = Trim(InputEdit->Text);
			if (HexRadioBtn->Checked) {
				// 16進の場合、符号の直後に 0x を付加する。
				// 呼び出し側が既に 0x/0X 付きの値を渡す場合は二重に付加しない。
				const int number_pos = starts_tchs(L"+-", lbuf)? 2 : 1;
				if (!lbuf.IsEmpty() && !SameText(lbuf.SubString(number_pos, 2), L"0x"))
					lbuf.Insert(L"0x", number_pos);
			}
			InputEdit->Text = lbuf;
		}

		if (IniSttPanel->Visible) {
			switch (IpuntExMode) {
			case INPEX_CLONE:	IniFile->WriteBoolGen(L"CloneIniSel",  SelDefCheckBox); break;
			case INPEX_CRE_DIR:	IniFile->WriteBoolGen(L"CreDirIniSel", SelDefCheckBox); break;
			}
		}
	}

	IpuntExMode = 0;
	CustomWidth = 0;
	PathName = EmptyStr;
	InputEdit->NumbersOnly = false;
	InputEdit->Hint 	= EmptyStr;
	InputComboBox->Hint = EmptyStr;
}

//---------------------------------------------------------------------------
void __fastcall TInputExDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if (SameText(Caption, LoadUsrMsg(USTR_Rename)) && SameText(KeyStr, L"F2")) {
		ChangeSelFileNameEdit((TCustomEdit *)InputEdit);
		Key = 0;
	}
	else if (equal_F1(KeyStr) && !HelpTopic.IsEmpty()) {
		HtmlHelpTopic(HelpTopic.c_str());
		Key = 0;
	}
}
//---------------------------------------------------------------------------
void __fastcall TInputExDlg::OptionClick(TObject *Sender)
{
	if		(InputEdit->Visible && InputEdit->CanFocus()) InputEdit->SetFocus();
	else if (InputComboBox->Visible && InputComboBox->CanFocus()) InputComboBox->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TInputExDlg::SelDefCheckBoxClick(TObject *Sender)
{
	if (InputEdit->Visible) {
		if (InputEdit->CanFocus()) InputEdit->SetFocus();
		if (IniSttPanel->Visible && SelDefCheckBox->Checked)
			InputEdit->SelectAll();
		else
			InputEdit->SelStart = InputEdit->Text.Length();
	}
	else if (InputComboBox->Visible) {
		if (InputComboBox->CanFocus()) InputComboBox->SetFocus();
		if (IniSttPanel->Visible && SelDefCheckBox->Checked)
			InputComboBox->SelectAll();
		else
			InputComboBox->SelStart = InputComboBox->Text.Length();
	}
}

//---------------------------------------------------------------------------
void __fastcall TInputExDlg::InputEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	KeyHandled = SpecialEditProc(Sender, Key, Shift);
}
//---------------------------------------------------------------------------
void __fastcall TInputExDlg::InputEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled) {
		KeyHandled = false;
		Key = 0;
	}
}
//---------------------------------------------------------------------------
void __fastcall TInputExDlg::InputComboBoxChange(TObject *Sender)
{
	if (IpuntExMode==INPEX_CRE_DIR) {
		int f_len = InputComboBox->Text.Length();
		int p_len = PathName.Length() + f_len;
		TColor fg = get_TextColor();
		PathInfLabel->Font->Color = (p_len<248 || PathName.Pos(L'/'))? fg : col_Error;
		NameInfLabel->Font->Color = (f_len<256)? fg : col_Error;
		UnicodeString tmp;
		PathInfLabel->Caption = tmp.sprintf(L"フルパス名の文字数 = %d", p_len);
		NameInfLabel->Caption = tmp.sprintf(L"名前の文字数 = %d", f_len);
	}
}

//---------------------------------------------------------------------------
//InputExDlg 用関数
//---------------------------------------------------------------------------
UnicodeString inputbox_ex(
	const _TCHAR *tit,		//タイトル
	const _TCHAR *prm,		//プロンプト
	UnicodeString def,		//デフォルト	(default = EmptyStr)
	bool num_only)			//数字のみ入力	(default = false)
{
	InputExDlg->Caption = tit;
	InputExDlg->InputEdit->EditLabel->Caption = prm? prm : null_TCHAR;
	InputExDlg->InputEdit->NumbersOnly = num_only;
	InputExDlg->InputEdit->Text = def;
	return ((InputExDlg->ShowModal()==mrOk)? InputExDlg->InputEdit->Text : EmptyStr);
}
//---------------------------------------------------------------------------
int inputbox_ex_n(
	const _TCHAR *tit,
	const _TCHAR *prm,
	UnicodeString def_s,	//デフォルト文字列	(default = EmptyStr)
	int def_n)				//デフォルト数値	(default = 0)
{
	return inputbox_ex(tit, prm, def_s, true).ToIntDef(def_n);
}
//---------------------------------------------------------------------------
bool input_query_ex(
	const _TCHAR *tit,		//タイトル
	const _TCHAR *prm,		//プロンプト
	UnicodeString *value,
	int width,				//表示幅指定	(default = 0 : なし)
	bool num_only,			//数字のみ入力	(default = false)
	UnicodeString hint)		//ヒント		(default = EmptyStr)
{
	InputExDlg->Caption = tit;
	InputExDlg->InputEdit->EditLabel->Caption = prm;
	InputExDlg->CustomWidth = width;
	InputExDlg->InputEdit->NumbersOnly = num_only;
	InputExDlg->InputEdit->Hint = hint;
	InputExDlg->InputEdit->Text = *value;
	bool res = (InputExDlg->ShowModal()==mrOk);
	if (res) *value = InputExDlg->InputEdit->Text;
	return res;
}
//---------------------------------------------------------------------------
bool input_query_ex(
	int tid,				//メッセージID
	const _TCHAR *prm,
	UnicodeString *value,
	int width,
	bool num_only,
	UnicodeString hint)
{
	return input_query_ex(LoadUsrMsg(tid).c_str(), prm, value, width, num_only, hint);
}
//---------------------------------------------------------------------------

