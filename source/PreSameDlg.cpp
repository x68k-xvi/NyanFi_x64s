//----------------------------------------------------------------------//
// NyanFi																//
//  同名時処理の事前指定ダイアログ										//
//----------------------------------------------------------------------//
#include "Global.h"
#include "PreSameDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TPreSameNemeDlg *PreSameNemeDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TPreSameNemeDlg::TPreSameNemeDlg(TComponent* Owner)
	: TForm(Owner), PreMode(0)
{
}
//---------------------------------------------------------------------------
void __fastcall TPreSameNemeDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	PreMode = 0;
	PreModeRadioGroup->ItemIndex = PreMode;
	if (PreModeRadioGroup->CanFocus()) PreModeRadioGroup->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TPreSameNemeDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	if (ModalResult==mrOk) {
		const int idx = PreModeRadioGroup->ItemIndex;
		PreMode = (idx>=0 && idx<PreModeRadioGroup->Items->Count)? idx : 0;
	}
}

//---------------------------------------------------------------------------
void __fastcall TPreSameNemeDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift);
}
//---------------------------------------------------------------------------
