//----------------------------------------------------------------------//
// NyanFi																//
//  FTP接続ダイアログ													//
//----------------------------------------------------------------------//
#include "Global.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "FtpDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFtpConnectDlg *FtpConnectDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TFtpConnectDlg::TFtpConnectDlg(TComponent* Owner)
	: TForm(Owner),
	  HostList(std::make_unique<TStringList>())
{
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	set_ComboBoxText(SSLComboBox,
		L"暗号化しない\n"
		L"Explicit TLS\n"
		L"Implicit TLS\n"
		L"SFTP (SSH)\n");

	UnicodeString hntstr  = LoadUsrMsg(USTR_HintSndID);
	SndConnectEdit->Hint  = hntstr;
	SndDisconEdit->Hint   = hntstr;
	SndTransferEdit->Hint = hntstr;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this);

	TListBox *lp = HostListBox;
	set_ListBoxItemHi(lp);

	HostList->Clear();
	IniFile->LoadListItems(L"FtpHostList", HostList.get(), 20, false);
	lp->Items->Assign(HostList.get());
	if (lp->Count>0) {
		int idx = IniFile->ReadIntGen(L"FtpDlgHostIdx", 0);
		lp->ItemIndex = (idx>=0 && idx<lp->Count)? idx : 0;
	}

	UserModule->InitializeListBox(lp);

	HostNameEdit->Text	   = EmptyStr;
	HostAddrEdit->Text	   = EmptyStr;
	UserIdEdit->Text	   = EmptyStr;
	PassWdEdit->Text	   = EmptyStr;
	HostDirEdit->Text	   = EmptyStr;
	LocalDirEdit->Text	   = EmptyStr;
	KeyFileEdit->Text	   = EmptyStr;

	PasvCheckBox->Checked  = true;
	AnonyCheckBox->Checked = false;
	LastDirCheckBox->Checked = false;
	SyncLRCheckBox->Checked  = false;
	SSLComboBox->ItemIndex = -1;
	HostItem			   = EmptyStr;

	switch (FTPRemoteSide) {
	case  1: RSide1Btn->Checked = true; break;
	case  2: RSide2Btn->Checked = true; break;
	default: RSide0Btn->Checked = true;
	}

	TextFExtEdit->Text			= FTPTextModeFExt;
	DisconTimeEdit->Text		= FTPDisconTimeout;
	DlKeepTimeCheckBox->Checked = FTPDlKeepTime;
	UpKeepTimeCheckBox->Checked = FTPUpKeepTime;
	UpToLowerCheckBox->Checked	= FTPUpToLower;
	LogResCheckBox->Checked 	= FTPLogResponse;
	SndConnectEdit->Text		= FTPSndConnect;
	SndDisconEdit->Text 		= FTPSndDiscon;
	SndTransferEdit->Text		= FTPSndTransfer;

	PageControl1->ActivePage = HostSheet;
	HostListBox->SetFocus();
	HostListBoxClick(HostListBox);
	SSLComboBoxChange(SSLComboBox);
}

//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	UserModule->UninitializeListBox();

	FTPRemoteSide	 = RSide1Btn->Checked? 1 : RSide2Btn->Checked? 2 : 0;
	FTPTextModeFExt  = TextFExtEdit->Text;
	FTPDisconTimeout = EditToInt(DisconTimeEdit, 300);
	FTPDlKeepTime	 = DlKeepTimeCheckBox->Checked;
	FTPUpKeepTime	 = UpKeepTimeCheckBox->Checked;
	FTPUpToLower	 = UpToLowerCheckBox->Checked;
	FTPLogResponse	 = LogResCheckBox->Checked;
	FTPSndConnect	 = SndConnectEdit->Text;
	FTPSndDiscon	 = SndDisconEdit->Text;
	FTPSndTransfer	 = SndTransferEdit->Text;

	IniFile->SavePosInfo(this);

	HostList->Assign(HostListBox->Items);
	IniFile->SaveListItems(L"FtpHostList", HostList.get(), 20);
	IniFile->WriteIntGen(L"FtpDlgHostIdx", HostListBox->ItemIndex);
}

//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#FtpConnect");
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::PageControl1DrawTab(TCustomTabControl *Control,
	int TabIndex, const TRect &Rect, bool Active)
{
	draw_OwnerTab(Control, TabIndex, Rect, Active);
}

//---------------------------------------------------------------------------
//一覧の描画
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	TCanvas *cv  = lp->Canvas;
	cv->Font->Assign(lp->Font);
	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);

	int xp = Rect.Left + SCALED_THIS(2);
	int yp = Rect.Top  + get_TopMargin(cv);
	cv->TextOut(xp, yp, get_csv_item(lp->Items->Strings[Index], 0));
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostListBoxClick(TObject *Sender)
{
	TListBox *lp = (TListBox*)Sender;
	if (lp->Count==0) return;

	if (lp->ItemIndex==-1) lp->ItemIndex = 0;
	int idx = lp->ItemIndex;
	UnicodeString lbuf = lp->Items->Strings[idx];
	TStringDynArray itm_buf = get_csv_array(lbuf, 8, true);
	HostNameEdit->Text = itm_buf[0];
	HostAddrEdit->Text = itm_buf[1];
	UserIdEdit->Text   = itm_buf[2];
	PassWdEdit->Text   = uncipher(itm_buf[3]);
	HostDirEdit->Text  = itm_buf[4];
	LocalDirEdit->Text = itm_buf[5];

	KeyFileEdit->Text  = itm_buf[7];

	SSLComboBox->ItemIndex   = ContainsText(itm_buf[6], L"SFTP")? 3 :
								ContainsText(itm_buf[6], L"EXPLICIT")? 1 : ContainsText(itm_buf[6], L"IMPLICIT")? 2 : 0;
	LastDirCheckBox->Checked = ContainsText(itm_buf[6], L"LastDir");
	SyncLRCheckBox->Checked  = ContainsText(itm_buf[6], L"SyncLR");
	PasvCheckBox->Checked	 = !ContainsText(itm_buf[6], L"PORT");
	AnonyCheckBox->Checked	 = SameText(UserIdEdit->Text, L"anonymous");
	SSLComboBoxChange(SSLComboBox);
}
//---------------------------------------------------------------------------
//SFTP で使わない項目と、SFTP だけで使う項目を切り替える
void __fastcall TFtpConnectDlg::SSLComboBoxChange(TObject *Sender)
{
	const bool is_sftp = (SSLComboBox->ItemIndex==3);
	PasvCheckBox->Enabled = !is_sftp;
	KeyFileEdit->Enabled  = is_sftp;
	RefKeyBtn->Enabled	  = is_sftp;
}
//---------------------------------------------------------------------------
//秘密鍵ファイルの選択
void __fastcall TFtpConnectDlg::RefKeyBtnClick(TObject *Sender)
{
	UnicodeString inidir = KeyFileEdit->Text.IsEmpty()?
		IncludeTrailingPathDelimiter(GetEnvironmentVariable(L"USERPROFILE")) + L".ssh" : ExtractFileDir(KeyFileEdit->Text);
	UserModule->PrepareOpenDlg(L"秘密鍵ファイルの指定", L"すべてのファイル (*.*)|*.*", NULL, inidir);
	UnicodeString fnam;
	if (UserModule->OpenDlgToStr(fnam, true)) KeyFileEdit->Text = fnam;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (UserModule->ListBoxOpeItem(get_KeyStr(Key, Shift))) Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::AnonyCheckBoxClick(TObject *Sender)
{
	if (AnonyCheckBox->Checked) UserIdEdit->Text = L"anonymous";
}

//---------------------------------------------------------------------------
UnicodeString __fastcall TFtpConnectDlg::MakeHostItem()
{
	UnicodeString optstr;
	if (!PasvCheckBox->Checked)	  optstr += L"PORT;";

	if		(SSLComboBox->ItemIndex==1) optstr += L"EXPLICIT;";
	else if (SSLComboBox->ItemIndex==2) optstr += L"IMPLICIT;";
	else if (SSLComboBox->ItemIndex==3) optstr += L"SFTP;";

	if (LastDirCheckBox->Checked) optstr += L"LastDir;";
	if (SyncLRCheckBox->Checked)  optstr += L"SyncLR;";

	return make_csv_rec_str({
			HostNameEdit->Text, HostAddrEdit->Text, UserIdEdit->Text,
			cipher(PassWdEdit->Text), HostDirEdit->Text, LocalDirEdit->Text, optstr, KeyFileEdit->Text});
}

//---------------------------------------------------------------------------
//追加
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::AddHostActionExecute(TObject *Sender)
{
	int idx = HostListBox->Items->Add(MakeHostItem());
	HostListBox->ItemIndex = idx;
}
//---------------------------------------------------------------------------
//変更
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ChgHostActionExecute(TObject *Sender)
{
	int idx = HostListBox->ItemIndex;  if (idx==-1) return;
	HostListBox->Items->Strings[idx] = MakeHostItem();
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostItemActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled
		= !HostNameEdit->Text.IsEmpty() && !HostAddrEdit->Text.IsEmpty() &&
		  !UserIdEdit->Text.IsEmpty() && (AnonyCheckBox->Checked || !PassWdEdit->Text.IsEmpty() ||
		   (SSLComboBox->ItemIndex==3 && !KeyFileEdit->Text.IsEmpty()));
}

//---------------------------------------------------------------------------
//ローカル開始ディレクトリの選択
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::RefDirBtnClick(TObject *Sender)
{
	UnicodeString dnam = LocalDirEdit->Text;
	if (UserModule->SelectDirEx(L"ローカル開始ディレクトリ", dnam)) LocalDirEdit->Text = dnam;
}

//---------------------------------------------------------------------------
//接続
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ConnectActionExecute(TObject *Sender)
{
	TListBox *lp = HostListBox;
	if (lp->ItemIndex!=-1) HostItem = lp->Items->Strings[lp->ItemIndex];
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ConnectActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (HostListBox->ItemIndex!=-1);

	UserIdEdit->Enabled 	 = !AnonyCheckBox->Checked;
	PassWdEdit->PasswordChar = !AnonyCheckBox->Checked? '*' : '\0';
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostListBoxDblClick(TObject *Sender)
{
	ConnectAction->Execute();
	ModalResult = mrOk;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::RefSoundBtnClick(TObject *Sender)
{
	int tag = ((TComponent*)Sender)->Tag;

	UnicodeString inidir = def_if_empty(
		ExtractFileDir(to_absolute_name((tag==0)? SndConnectEdit->Text : (tag==1)? SndDisconEdit->Text : SndTransferEdit->Text)), ExePath);
	UserModule->PrepareOpenDlg(L"サウンドファイルの指定", F_FILTER_WAV, NULL, inidir);
	UnicodeString fnam;
	if (UserModule->OpenDlgToStr(fnam, true)) {
		switch (tag) {
		case 0: SndConnectEdit->Text  = fnam;	break;
		case 1: SndDisconEdit->Text   = fnam;	break;
		case 2: SndTransferEdit->Text = fnam;	break;
		}
		play_sound(UserModule->OpenDlg->FileName);
	}
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::TestSoundBtnClick(TObject *Sender)
{
	switch (((TComponent*)Sender)->Tag) {
	case 0: play_sound(SndConnectEdit->Text);	break;
	case 1: play_sound(SndDisconEdit->Text);	break;
	case 2: play_sound(SndTransferEdit->Text);	break;
	}
}
//---------------------------------------------------------------------------

