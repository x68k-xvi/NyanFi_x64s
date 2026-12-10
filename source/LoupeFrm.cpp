//----------------------------------------------------------------------//
// NyanFi																//
//  ルーペ																//
//----------------------------------------------------------------------//
#include "usr_wic.h"
#include "Global.h"
#include "MainFrm.h"
#include "LoupeFrm.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TLoupeForm *LoupeForm;

//---------------------------------------------------------------------------
__fastcall TLoupeForm::TLoupeForm(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::DockTrackNoTarget(TDragDockObject *Source, int X, int Y)
{
	TForm::DockTrackNoTarget(Source, X, Y);
	if (!Floating) return;

	TRect rc = Source->DockRect;
	SetWindowPos(Handle, 0, rc.Left, rc.Top, 0, 0,
				 SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER);
}
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::DrawDragDockImage(TDragDockObject *)
{
	//仮想デスクトップ上で座標がずれるVCLのドッキング枠は描画しない
}
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::EraseDragDockImage(TDragDockObject *)
{
}
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::FormShow(TObject *Sender)
{
	if (Floating) IniFile->LoadPosInfo(this, 50, 100, 200, 200);

	SetToolWinBorder(this, Floating);

	DragKind = NyanFiForm->ImgSidePanel->Visible? dkDock : dkDrag;
	DragMode = NyanFiForm->ImgSidePanel->Visible? dmAutomatic : dmManual;

	OptPanel->Visible = IniFile->ReadBoolGen(_T("LoupeMagBtn"),	true);

	setup_ToolBar(MagToolBar);

	ImgPanel->Color = col_bgImage;

	int n = IniFile->ReadIntGen(_T("LoupeMag"),	1);
	bool selected = false;
	for (int i=0; i<MagToolBar->ButtonCount; i++) {
		MagToolBar->Buttons[i]->Down = (MagToolBar->Buttons[i]->Tag==n);
		selected |= MagToolBar->Buttons[i]->Down;
	}
	if (!selected && MagToolBar->ButtonCount>0) MagToolBar->Buttons[0]->Down = true;
}
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::FormHide(TObject *Sender)
{
	if (Floating) IniFile->SavePosInfo(this);
	SaveOption();

	if (!Floating && !UnInitializing) ShowLoupe = false;
}
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	Application->MainForm->SetFocus();
}

//---------------------------------------------------------------------------
void __fastcall TLoupeForm::FormEndDock(TObject *Sender, TObject *Target, int X, int Y)
{
	SetToolWinBorder(this, Floating);
}

//---------------------------------------------------------------------------
void __fastcall TLoupeForm::SaveOption()
{
	IniFile->WriteBoolGen(_T("LoupeFloating"),	Floating);

	IniFile->WriteBoolGen(_T("LoupeMagBtn"),	OptPanel->Visible);

	int n = 1;
	for (int i=0; i<MagToolBar->ButtonCount; i++)
		if (MagToolBar->Buttons[i]->Down) n = MagToolBar->Buttons[i]->Tag;
	IniFile->WriteIntGen(_T("LoupeMag"), n);

	if (!Floating) {
		TPanel *pp = NyanFiForm->LoupeDockPanel;
		IniFile->WriteScaledIntGen(_T("LoupeHeight"), pp->Height, this);
		if (UnInitializing) return;

		pp->Constraints->MinHeight = 1;
		pp->Constraints->MaxHeight = 1;
		NyanFiForm->SideDockPanel->Height = NyanFiForm->HistDockPanel->Height;
		NyanFiForm->SideDockSplitter->Height = 0;
	}
}

//---------------------------------------------------------------------------
void __fastcall TLoupeForm::ToolBtnClick(TObject *Sender)
{
	NyanFiForm->UpdateLoupe();
	Application->MainForm->SetFocus();
}

//---------------------------------------------------------------------------
//描画
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::DrawImage(Graphics::TBitmap *bmp, int x, int y)
{
	if (!bmp || bmp->Empty) {
		LoupeImage->Picture->Bitmap->Handle = NULL;
		return;
	}
	if (!ImgViewThread || LoupeImage->Width<=0 || LoupeImage->Height<=0) return;

	int n = 1;
	for (int i=0; i<MagToolBar->ButtonCount; i++)
		if (MagToolBar->Buttons[i]->Down) n = MagToolBar->Buttons[i]->Tag;
	n = std::max(n, 1);
	int vw = std::max(LoupeImage->Width / n, 1);
	int vh = std::max(LoupeImage->Height/ n, 1);
	TRect irc = Rect(x - vw/2, y - vh/2, x + vw/2, y + vh/2);

	Graphics::TBitmap *target_bmp = LoupeImage->Picture->Bitmap;
	target_bmp->SetSize(LoupeImage->Width, LoupeImage->Height);
	target_bmp->Canvas->Lock();
	try {
		target_bmp->Canvas->Brush->Color = col_bgImage;
		target_bmp->Canvas->FillRect(LoupeImage->ClientRect);
		target_bmp->Canvas->CopyRect(LoupeImage->ClientRect, bmp->Canvas, irc);
	}
	__finally {
		target_bmp->Canvas->Unlock();
	}
	if (ImgViewThread->GrayScaled) WIC_grayscale_image(target_bmp);
}

//---------------------------------------------------------------------------
//突き抜け表示
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::LoupeImageMouseMove(TObject *Sender, TShiftState Shift, int X, int Y)
{
	NyanFiForm->UpdateLoupe();
}

//---------------------------------------------------------------------------
//倍率
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::MagActionExecute(TObject *Sender)
{
	int idx = ((TAction *)Sender)->Tag;
	if (idx<0 || idx>=MagToolBar->ButtonCount) return;

	for (int i=0; i<MagToolBar->ButtonCount; i++)
		MagToolBar->Buttons[i]->Down = (i==idx);
}
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::MagActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Checked = (ap->Tag>=0 && ap->Tag<MagToolBar->ButtonCount)
				&& MagToolBar->Buttons[ap->Tag]->Down;
}

//---------------------------------------------------------------------------
//倍率ボタンの表示
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::ShowBtnActionExecute(TObject *Sender)
{
	OptPanel->Visible = !OptPanel->Visible;
}
//---------------------------------------------------------------------------
void __fastcall TLoupeForm::ShowBtnActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Checked = OptPanel->Visible;
}
//---------------------------------------------------------------------------

