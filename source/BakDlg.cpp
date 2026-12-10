//----------------------------------------------------------------------//
// NyanFi																//
//  バックアップダイアログ												//
//----------------------------------------------------------------------//
#include "Global.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "BakDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TBackupDlg *BackupDlg = nullptr;

namespace
{
bool IsValidSetupName(const UnicodeString &name)
{
	return !name.IsEmpty() && name.Pos(L"=")==0 && name.Pos(L"\"")==0 &&
		   name.Pos(L"\r")==0 && name.Pos(L"\n")==0;
}
}

//---------------------------------------------------------------------------
__fastcall TBackupDlg::TBackupDlg(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::FormCreate(TObject *Sender)
{
	SetupComboBox->Tag = CBTAG_HAS_POP;
	UserModule->SetUsrPopupMenu(this);

	BakIncMaskComboBox->Tag = CBTAG_HISTORY;
	BakExcMaskComboBox->Tag = CBTAG_HISTORY;

	UnicodeString hntstr = LoadUsrMsg(USTR_HintMltSepSC);
	BakExcMaskComboBox->Hint = hntstr;
	BakIncMaskComboBox->Hint = hntstr;
	BakSkipDirEdit->Hint	 = hntstr;
}
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	set_ComboBox_AutoComp(this);

	IniFile->LoadPosInfo(this, DialogCenter);

	IniFile->LoadComboBoxItems(BakIncMaskComboBox, L"BackupIncMaskHistory");
	BakIncMaskComboBox->Text = IniFile->ReadStrGen(L"BackupIncMask");
	IniFile->LoadComboBoxItems(BakExcMaskComboBox, L"BackupExcMaskHistory");
	BakExcMaskComboBox->Text = IniFile->ReadStrGen(L"BackupExcMask");

	BakSkipDirEdit->Text	 = IniFile->ReadStrGen(L"BackupSkipDir");
	SubDirCheckBox->Checked  = IniFile->ReadBoolGen(L"BackupSubDir");
	MirrorCheckBox->Checked  = IniFile->ReadBoolGen(L"BackupMirror");
	SyncCheckBox->Checked	 = IniFile->ReadBoolGen(L"BackupSync");
	SureCheckBox->Checked	 = IniFile->ReadBoolGen(L"BackupSureStart", true);

	SetupComboBox->Items->BeginUpdate();
	try {
		SetupComboBox->Clear();
		for (int i=0; i<BakSetupList->Count; i++) {
			SetupComboBox->Items->Add(BakSetupList->Names[i]);
		}
	}
	__finally {
		SetupComboBox->Items->EndUpdate();
	}
	int idx = IniFile->ReadIntGen(L"BakupSetupIdx");
	SetupComboBox->ItemIndex = (idx>=0 && idx<SetupComboBox->Items->Count)? idx : -1;
	if (SetupComboBox->ItemIndex<0) BakDateCondEdit->Clear();
	SetupComboBoxClick(SetupComboBox);

	if (BakIncMaskComboBox->CanFocus()) {
		BakIncMaskComboBox->SetFocus();
		BakIncMaskComboBox->SelStart = BakIncMaskComboBox->Text.Length();
	}

	auto dst_lst = std::make_unique<TStringList>();
	get_SyncDirList(DstDirEdit->Text, dst_lst.get());
	UnicodeString s = L"(同期ディレクトリ: ";
	if (dst_lst->Count>1)
		s += IntToStr(dst_lst->Count - 1);
	else
		s += L"なし";
	s += L")";
	SyncLabel->Caption = s;
}
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	if (ModalResult==mrOk) {
		add_ComboBox_history(BakIncMaskComboBox);
		add_ComboBox_history(BakExcMaskComboBox);
	}

	IniFile->SaveComboBoxItems(BakIncMaskComboBox, L"BackupIncMaskHistory");
	IniFile->SaveComboBoxItems(BakExcMaskComboBox, L"BackupExcMaskHistory");

	IniFile->WriteStrGen(L"BackupIncMask",	BakIncMaskComboBox->Text);
	IniFile->WriteStrGen(L"BackupExcMask",	BakExcMaskComboBox->Text);
	IniFile->WriteStrGen(L"BackupSkipDir",	BakSkipDirEdit);
	IniFile->WriteBoolGen(L"BackupSubDir",	SubDirCheckBox);
	IniFile->WriteBoolGen(L"BackupMirror",	MirrorCheckBox);
	IniFile->WriteBoolGen(L"BackupSync",	SyncCheckBox);
	IniFile->WriteBoolGen(L"BackupSureStart",SureCheckBox);
	IniFile->WriteIntGen(L"BakupSetupIdx",	SetupComboBox);
}

//---------------------------------------------------------------------------
void __fastcall TBackupDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}

//---------------------------------------------------------------------------
void __fastcall TBackupDlg::SetupComboBoxClick(TObject *Sender)
{
	int idx = SetupComboBox->ItemIndex;
	if (idx>=0 && idx<BakSetupList->Count) {
		TStringDynArray itm_buf  = get_csv_array(BakSetupList->ValueFromIndex[idx], 7, true);
		BakIncMaskComboBox->Text = itm_buf[0];
		BakExcMaskComboBox->Text = itm_buf[1];
		BakSkipDirEdit->Text	 = itm_buf[2];
		SubDirCheckBox->Checked  = equal_1(itm_buf[3]);
		MirrorCheckBox->Checked  = equal_1(itm_buf[4]);
		SyncCheckBox->Checked	 = equal_1(itm_buf[5]);
		BakDateCondEdit->Text	 = itm_buf[6];
	}
}

//---------------------------------------------------------------------------
//設定の保存
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::SaveSetupActionExecute(TObject *Sender)
{
	TComboBox *cp = SetupComboBox;
	UnicodeString snam = cp->Text.Trim();
	if (!IsValidSetupName(snam)) return;

	UnicodeString lbuf;
	lbuf.sprintf(L"%s=%s,%s,%s,%s,%s,%s,%s",
		snam.c_str(),
		make_csv_str(BakIncMaskComboBox->Text).c_str(),
		make_csv_str(BakExcMaskComboBox->Text).c_str(),
		make_csv_str(BakSkipDirEdit->Text).c_str(),
		make_csv_str(SubDirCheckBox->Checked).c_str(),
		make_csv_str(MirrorCheckBox->Checked).c_str(),
		make_csv_str(SyncCheckBox->Checked).c_str(),
		make_csv_str(BakDateCondEdit->Text).c_str());

	int idx = cp->Items->IndexOf(snam);
	if (idx!=-1) {
		BakSetupList->Strings[idx] = lbuf;
		cp->Items->Strings[idx] = snam;
		cp->ItemIndex = idx;
	}
	else {
		BakSetupList->Insert(0, lbuf);
		cp->Items->Insert(0, snam);
		cp->ItemIndex = 0;
	}
}
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::SaveSetupActionUpdate(TObject *Sender)
{
	UnicodeString snam = SetupComboBox->Text.Trim();
	((TAction*)Sender)->Enabled = IsValidSetupName(snam);

	BakSkipDirEdit->Enabled = SubDirCheckBox->Checked;
}
//---------------------------------------------------------------------------
//この項目を削除
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::DelSetupActionExecute(TObject *Sender)
{
	TComboBox *cp = SetupComboBox;
	int idx = cp->Items->IndexOf(cp->Text);
	if (idx!=-1) {
		BakSetupList->Delete(idx);
		cp->Items->Delete(idx);
		cp->ItemIndex = -1;
		cp->Text = EmptyStr;
	}
}
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::DelSetupActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (SetupComboBox->Items->IndexOf(SetupComboBox->Text) != -1);
}

//---------------------------------------------------------------------------
//コマンドファイルとして保存
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::MakeNbtActionExecute(TObject *Sender)
{
	int setup_idx = SetupComboBox->Items->IndexOf(SetupComboBox->Text);
	if (setup_idx<0) return;

	UnicodeString setup_name = SetupComboBox->Items->Strings[setup_idx];
	if (!IsValidSetupName(setup_name)) return;

	UserModule->PrepareSaveDlg(L"コマンドファイルとして保存", F_FILTER_NBT, NULL, CmdFilePath);
	UnicodeString fnam = UserModule->SaveDlgExecute();
	if (!fnam.IsEmpty()) {
		CmdFilePath = ExtractFilePath(fnam);

		auto fbuf = std::make_unique<TStringList>();
		fbuf->Text =
			L";バックアップ\r\n"
			L"PushDir\r\n"
			L"PushDir_OP\r\n"
			L"ChangeDir_\"" + SrcDirEdit->Text + L"\"\r\n"
			L"ChangeOppDir_\"" + DstDirEdit->Text + L"\"\r\n"
			L"BackUp_\"" + setup_name + L"\"\r\n"
			L"PopDir_OP\r\n"
			L"PopDir\r\n";

		if (!saveto_TextUTF8(fnam, fbuf.get())) msgbox_ERR(USTR_FaildSave);
	}
}
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::MakeNbtActionUpdate(TObject *Sender)
{
	int idx = SetupComboBox->Items->IndexOf(SetupComboBox->Text);
	((TAction*)Sender)->Enabled = (idx>=0 && IsValidSetupName(SetupComboBox->Items->Strings[idx]));
}

//---------------------------------------------------------------------------
//開始
//---------------------------------------------------------------------------
void __fastcall TBackupDlg::OkButtonClick(TObject *Sender)
{
	if (SureCheckBox->Checked) {
		UnicodeString msg = L"バックアップを開始しますか?\r\n\r\n";
		msg.cat_sprintf(L"バックアップ元: %s\r\n", SrcDirEdit->Text.c_str());
		msg.cat_sprintf(L"バックアップ先: %s\r\n", DstDirEdit->Text.c_str());
		if (SyncCheckBox->Checked) {
			auto dst_lst = std::make_unique<TStringList>();
			get_SyncDirList(DstDirEdit->Text, dst_lst.get());
			for (int i=1; i<dst_lst->Count; i++) {
				msg.cat_sprintf(L"同期先%d: %s\r\n", i, dst_lst->Strings[i].c_str());
			}
		}
		if (msgbox_Sure(msg)) ModalResult = mrOk;
	}
	else {
		ModalResult = mrOk;
	}
}
//---------------------------------------------------------------------------

