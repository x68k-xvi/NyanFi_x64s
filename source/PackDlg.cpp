//----------------------------------------------------------------------//
// NyanFi																//
//  アーカイブ作成ダイアログ											//
//----------------------------------------------------------------------//
#include "Global.h"
#include "usr_arc.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "PackDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TPackArcDlg *PackArcDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TPackArcDlg::TPackArcDlg(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TPackArcDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	usr_ARC->ZipPrm_x	= IniFile->ReadIntGen(L"ZipPrm_x",		5);
	usr_ARC->SevenPrm_x	= IniFile->ReadIntGen(L"SevenPrm_x",	5);
	usr_ARC->ZipPrm_sfx = IniFile->ReadBoolGen(L"ZipPrm_sfx");
	usr_ARC->TarPrm_z	= IniFile->ReadIntGen(L"TarPrm_z",		6);
	usr_ARC->CabPrm_z	= IniFile->ReadIntGen(L"CabPrm_z",		0);

	usr_ARC->ExSw_Zip	= IniFile->ReadStrGen(L"ExSw_Zip");
	usr_ARC->ExSw_7z	= IniFile->ReadStrGen(L"ExSw_7z");
	usr_ARC->ExSw_Lha 	= IniFile->ReadStrGen(L"ExSw_Lha");
	usr_ARC->ExSw_Cab 	= IniFile->ReadStrGen(L"ExSw_Cab");
	usr_ARC->ExSw_Tar 	= IniFile->ReadStrGen(L"ExSw_Tar");

	IncDirCheckBox->Checked   = IniFile->ReadBoolGen(L"PackArcDlgIncDir");
	SureSameCheckBox->Checked = IniFile->ReadBoolGen(L"SureSameArc", true);

	int idx = IniFile->ReadIntGen(L"SameArcMode");
	SameRadioGroup->ItemIndex = (idx==0 || idx==1)? idx : 0;

	FormatRadioGroup->Buttons[0]->Enabled = usr_ARC->IsAvailable(UARCTYP_ZIP);
	FormatRadioGroup->Buttons[1]->Enabled = usr_ARC->IsAvailable(UARCTYP_7Z);
	FormatRadioGroup->Buttons[2]->Enabled = usr_ARC->IsAvailable(UARCTYP_LHA);
	FormatRadioGroup->Buttons[3]->Enabled = usr_ARC->IsAvailable(UARCTYP_CAB);
	FormatRadioGroup->Buttons[4]->Enabled = usr_ARC->IsAvailable(UARCTYP_TAR);

	idx = IniFile->ReadIntGen(L"ArcFormat");
	if (idx>=0 && idx<FormatRadioGroup->Items->Count && FormatRadioGroup->Buttons[idx]->Enabled) {
		FormatRadioGroup->ItemIndex = idx;
	}
	else {
		FormatRadioGroup->ItemIndex = -1;
		for (int i=0; i<FormatRadioGroup->Items->Count; i++) {
			if (!FormatRadioGroup->Buttons[i]->Enabled) continue;
			FormatRadioGroup->ItemIndex = i;
			break;
		}
	}
	FormatRadioGroupClick(nullptr);

	PerDirCheckBoxClick(nullptr);
	if (ArcNameEdit->CanFocus()) {
		ArcNameEdit->SetFocus();
		ArcNameEdit->SelStart = ArcNameEdit->Text.Length();
	}
}
//---------------------------------------------------------------------------
void __fastcall TPackArcDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	IniFile->WriteBoolGen(L"PackArcDlgIncDir",	IncDirCheckBox);
	IniFile->WriteBoolGen(L"SureSameArc",		SureSameCheckBox);
	IniFile->WriteIntGen(L"SameArcMode",		SameRadioGroup->ItemIndex);
	IniFile->WriteIntGen(L"ArcFormat",			FormatRadioGroup);

	UnicodeString exsw = ExSwEdit->Text.Trim();
	switch (FormatRadioGroup->ItemIndex) {
	case 0: //ZIP
		usr_ARC->ZipPrm_x	= (ParamComboBox->ItemIndex==0)? 0 : ParamComboBox->ItemIndex*2 - 1;
		IniFile->WriteIntGen(L"ZipPrm_x",	usr_ARC->ZipPrm_x);
		usr_ARC->ExSw_Zip	= exsw;
		IniFile->WriteStrGen(L"ExSw_Zip",	exsw);
		break;
	case 1: //7Z
		usr_ARC->SevenPrm_x	= (ParamComboBox->ItemIndex==0)? 0 : ParamComboBox->ItemIndex*2 - 1;
		IniFile->WriteIntGen(L"SevenPrm_x",	usr_ARC->SevenPrm_x);
		usr_ARC->ZipPrm_sfx = SfxCheckBox->Checked;
		IniFile->WriteBoolGen(L"ZipPrm_sfx",	usr_ARC->ZipPrm_sfx);
		usr_ARC->ExSw_7z	= exsw;
		IniFile->WriteStrGen(L"ExSw_7z",	exsw);
		break;
	case 2:	//LHA
		usr_ARC->ExSw_Lha	= exsw;
		IniFile->WriteStrGen(L"ExSw_Lha",	exsw);
		break;
	case 3:	//CAB
		usr_ARC->CabPrm_z   = (ParamComboBox->ItemIndex==0)? 0 : ParamComboBox->ItemIndex + 14;
		IniFile->WriteIntGen(L"CabPrm_z",	usr_ARC->CabPrm_z);
		usr_ARC->ExSw_Cab	= exsw;
		IniFile->WriteStrGen(L"ExSw_Cab",	exsw);
		break;
	case 4:	//TAR
		usr_ARC->TarPrm_z	= ParamComboBox->ItemIndex;
		IniFile->WriteIntGen(L"TarPrm_z",	usr_ARC->TarPrm_z);
		usr_ARC->ExSw_Tar	= exsw;
		IniFile->WriteStrGen(L"ExSw_Tar",	exsw);
		break;
	}
}

//---------------------------------------------------------------------------
void __fastcall TPackArcDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#Pack");
}

//---------------------------------------------------------------------------
void __fastcall TPackArcDlg::PerDirCheckBoxClick(TObject *Sender)
{
	IncDirCheckBox->Enabled = PerDirCheckBox->Enabled && PerDirCheckBox->Checked;
	ArcNameEdit->Enabled	= !IncDirCheckBox->Enabled;
	if (!ArcNameEdit->Enabled) ArcNameEdit->Text = EmptyStr;
}

//---------------------------------------------------------------------------
void __fastcall TPackArcDlg::FormatRadioGroupClick(TObject *Sender)
{
	// SameRadioGroup に誤って割り当てられたイベントからの呼び出しを無視する
	if (Sender && Sender!=FormatRadioGroup) return;

	ParamComboBox->Enabled = false;
	ParamComboBox->Clear();
	SfxCheckBox->Checked   = false;
	SfxCheckBox->Enabled   = false;
	PasswordEdit->Text	   = EmptyStr;
	PasswordEdit->Color    = TStyleManager::ActiveStyle->GetSystemColor(clBtnFace);
	PasswordEdit->Enabled  = false;

	UnicodeString fext;

	switch (FormatRadioGroup->ItemIndex) {
	case 0:	//ZIP
	case 1:	//7Z
		set_ComboBoxText(ParamComboBox,
			L"無圧縮\n"
			L"圧縮レベル1\n"
			L"圧縮レベル3\n"
			L"圧縮レベル5 (デフォルト)\n"
			L"圧縮レベル7\n"
			L"圧縮レベル9\n");
		ParamComboBox->Enabled = true;

		//ZIP
		if (FormatRadioGroup->ItemIndex==0) {
			int idx = (usr_ARC->ZipPrm_x + 1)/2;
			ParamComboBox->ItemIndex = (idx>=0 && idx<ParamComboBox->Items->Count)? idx : 3;
			SfxCheckBox->Enabled  = false;
			PasswordEdit->Color   = TStyleManager::ActiveStyle->GetSystemColor(clWindow);
			PasswordEdit->Enabled = true;
			fext = L".zip";
			ExSwEdit->Text = usr_ARC->ExSw_Zip;
		}
		//7Z
		else {
			int idx = (usr_ARC->SevenPrm_x + 1)/2;
			ParamComboBox->ItemIndex = (idx>=0 && idx<ParamComboBox->Items->Count)? idx : 3;
			SfxCheckBox->Checked  = usr_ARC->ZipPrm_sfx;
			SfxCheckBox->Enabled  = true;
			PasswordEdit->Color   = TStyleManager::ActiveStyle->GetSystemColor(!usr_ARC->ZipPrm_sfx? clWindow : clBtnFace);
			PasswordEdit->Enabled = !usr_ARC->ZipPrm_sfx;
			fext = usr_ARC->ZipPrm_sfx? L".exe" : L".7z";
			ExSwEdit->Text = usr_ARC->ExSw_7z;
		}
		break;

	case 2:	//LHA
		fext = L".lzh";
		ExSwEdit->Text = usr_ARC->ExSw_Lha;
		break;

	case 3:	//CAB
		set_ComboBoxText(ParamComboBox,
			L"MSZIP形式 (デフォルト)\n"
			L"LZX形式 圧縮レベル15\n"
			L"LZX形式 圧縮レベル16\n"
			L"LZX形式 圧縮レベル17\n"
			L"LZX形式 圧縮レベル18\n"
			L"LZX形式 圧縮レベル19\n"
			L"LZX形式 圧縮レベル20\n"
			L"LZX形式 圧縮レベル21\n");
		ParamComboBox->Enabled	 = true;
		ParamComboBox->ItemIndex = (usr_ARC->CabPrm_z>=15 && usr_ARC->CabPrm_z<=21)? usr_ARC->CabPrm_z - 14 : 0;
		fext = L".cab";
		ExSwEdit->Text = usr_ARC->ExSw_Cab;
		break;

	case 4:	//TAR
		set_ComboBoxText(ParamComboBox,
			L"無圧縮\n"
			L"圧縮レベル gzip1\n"
			L"圧縮レベル gzip2\n"
			L"圧縮レベル gzip3\n"
			L"圧縮レベル gzip4\n"
			L"圧縮レベル gzip5\n"
			L"圧縮レベル gzip6 (デフォルト)\n"
			L"圧縮レベル gzip7\n"
			L"圧縮レベル gzip8\n"
			L"圧縮レベル gzip9\n");
		ParamComboBox->Enabled	 = true;
		ParamComboBox->ItemIndex = (usr_ARC->TarPrm_z>=0 && usr_ARC->TarPrm_z<ParamComboBox->Items->Count)?
								   usr_ARC->TarPrm_z : 6;
		fext = L".tar";
		ExSwEdit->Text = usr_ARC->ExSw_Tar;
		break;
	}

	FextLabel->Caption = fext;
	int idx = FormatRadioGroup->ItemIndex;
	OkButton->Enabled = (idx>=0 && idx<FormatRadioGroup->Items->Count &&
						 FormatRadioGroup->Buttons[idx]->Enabled);
}

//---------------------------------------------------------------------------
void __fastcall TPackArcDlg::SfxCheckBoxClick(TObject *Sender)
{
	if (FormatRadioGroup->ItemIndex==1) {	//7z
		if (SfxCheckBox->Checked) {
			PasswordEdit->Text	  = EmptyStr;
			PasswordEdit->Color   = TStyleManager::ActiveStyle->GetSystemColor(clBtnFace);
			PasswordEdit->Enabled = false;
			FextLabel->Caption	  = L".exe";
		}
		else {
			PasswordEdit->Color   = TStyleManager::ActiveStyle->GetSystemColor(clWindow);
			PasswordEdit->Enabled = true;
			FextLabel->Caption	  = L".7z";
		}
	}
}
//---------------------------------------------------------------------------
