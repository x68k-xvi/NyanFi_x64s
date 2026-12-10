//----------------------------------------------------------------------//
// NyanFi																//
//  パーミッション設定													//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "ChmodDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFtpChmodDlg *FtpChmodDlg = nullptr;

static bool __fastcall is_OctalPermission(const UnicodeString &prm)
{
	return prm.Length()==3 && prm[1]>=L'0' && prm[1]<=L'7'
		&& prm[2]>=L'0' && prm[2]<=L'7' && prm[3]>=L'0' && prm[3]<=L'7';
}

static bool __fastcall is_SymbolicPermission(const UnicodeString &prm)
{
	return prm.Length()>=10 && (prm[1]==L'-' || prm[1]==L'd' || prm[1]==L'l')
		&& (prm[2]==L'r' || prm[2]==L'-') && (prm[3]==L'w' || prm[3]==L'-') && (prm[4]==L'x' || prm[4]==L'-')
		&& (prm[5]==L'r' || prm[5]==L'-') && (prm[6]==L'w' || prm[6]==L'-') && (prm[7]==L'x' || prm[7]==L'-')
		&& (prm[8]==L'r' || prm[8]==L'-') && (prm[9]==L'w' || prm[9]==L'-') && (prm[10]==L'x' || prm[10]==L'-');
}

//---------------------------------------------------------------------------
__fastcall TFtpChmodDlg::TFtpChmodDlg(TComponent* Owner)
	: TForm(Owner), InhChange(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TFtpChmodDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);
	InhChange = false;
}
//---------------------------------------------------------------------------
void __fastcall TFtpChmodDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);
}
//---------------------------------------------------------------------------
void __fastcall TFtpChmodDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}

//---------------------------------------------------------------------------
void __fastcall TFtpChmodDlg::PrmCheckBoxClick(TObject *Sender)
{
	if (InhChange) return;

	int v1 = (R1CheckBox->Checked ? 4 : 0)
		   | (W1CheckBox->Checked ? 2 : 0)
		   | (X1CheckBox->Checked ? 1 : 0);
	int v2 = (R2CheckBox->Checked ? 4 : 0)
		   | (W2CheckBox->Checked ? 2 : 0)
		   | (X2CheckBox->Checked ? 1 : 0);
	int v3 = (R3CheckBox->Checked ? 4 : 0)
		   | (W3CheckBox->Checked ? 2 : 0)
		   | (X3CheckBox->Checked ? 1 : 0);

	InhChange = true;
	OctalEdit->Text = UnicodeString().sprintf(L"%d%d%d", v1, v2, v3);
	InhChange = false;
	OkButton->Enabled = true;
}
//---------------------------------------------------------------------------
void __fastcall TFtpChmodDlg::OctalEditChange(TObject *Sender)
{
	if (InhChange) return;

	UnicodeString prm = OctalEdit->Text;
	bool valid = is_OctalPermission(prm);
	OkButton->Enabled = valid;
	if (!valid) return;

	int v1 = prm[1] - L'0';
	int v2 = prm[2] - L'0';
	int v3 = prm[3] - L'0';

	InhChange = true;
	R1CheckBox->Checked = (v1 & 0x04);
	W1CheckBox->Checked = (v1 & 0x02);
	X1CheckBox->Checked = (v1 & 0x01);
	R2CheckBox->Checked = (v2 & 0x04);
	W2CheckBox->Checked = (v2 & 0x02);
	X2CheckBox->Checked = (v2 & 0x01);
	R3CheckBox->Checked = (v3 & 0x04);
	W3CheckBox->Checked = (v3 & 0x02);
	X3CheckBox->Checked = (v3 & 0x01);
	InhChange = false;
}

//---------------------------------------------------------------------------
//記号表記からパーミッションを設定
//---------------------------------------------------------------------------
bool __fastcall TFtpChmodDlg::SetPermission(const UnicodeString &prm)
{
	if (!is_SymbolicPermission(prm)) return false;

	InhChange = true;
	R1CheckBox->Checked = (prm[2]==L'r');
	W1CheckBox->Checked = (prm[3]==L'w');
	X1CheckBox->Checked = (prm[4]==L'x');
	R2CheckBox->Checked = (prm[5]==L'r');
	W2CheckBox->Checked = (prm[6]==L'w');
	X2CheckBox->Checked = (prm[7]==L'x');
	R3CheckBox->Checked = (prm[8]==L'r');
	W3CheckBox->Checked = (prm[9]==L'w');
	X3CheckBox->Checked = (prm[10]==L'x');
	InhChange = false;
	PrmCheckBoxClick(NULL);
	return true;
}
//---------------------------------------------------------------------------
