//----------------------------------------------------------------------//
// NyanFi																//
//  ヒストグラム表示													//
//----------------------------------------------------------------------//
#include "Global.h"
#include "MainFrm.h"
#include "LoupeFrm.h"
#include "HistFrm.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
THistForm *HistForm;
//---------------------------------------------------------------------------
__fastcall THistForm::THistForm(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall THistForm::DockTrackNoTarget(TDragDockObject *Source, int X, int Y)
{
	TForm::DockTrackNoTarget(Source, X, Y);
	if (!Floating) return;

	TRect rc = Source->DockRect;
	SetWindowPos(Handle, 0, rc.Left, rc.Top, 0, 0,
				 SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER);
}
//---------------------------------------------------------------------------
void __fastcall THistForm::DrawDragDockImage(TDragDockObject *)
{
	//仮想デスクトップ上で座標がずれるVCLのドッキング枠は描画しない
}
//---------------------------------------------------------------------------
void __fastcall THistForm::EraseDragDockImage(TDragDockObject *)
{
}
//---------------------------------------------------------------------------
void __fastcall THistForm::FormShow(TObject *Sender)
{
	if (Floating) IniFile->LoadPosInfo(this);

	ClientWidth  = 256 + H_LR_MARGIN*2 + 2;
	ClientHeight = CLHI_HISTOGRAM;

	DragKind = NyanFiForm->ImgSidePanel->Visible? dkDock : dkDrag;
	DragMode = NyanFiForm->ImgSidePanel->Visible? dmAutomatic : dmManual;

	HistImage->Picture->Bitmap->SetSize(ClientWidth, ClientHeight);
	HistPanel->Color = col_bgImage;

	if (!UnInitializing) DrawHistogram();
}
//---------------------------------------------------------------------------
void __fastcall THistForm::FormHide(TObject *Sender)
{
	if (Floating)
		IniFile->SavePosInfo(this);
	else {
		if (UnInitializing) return;

		TPanel *pp = NyanFiForm->HistDockPanel;
		pp->Constraints->MinHeight = 1;
		pp->Constraints->MaxHeight = 1;
		NyanFiForm->SideDockPanel->Height	 = NyanFiForm->SideDockPanel->Height - CLHI_HISTOGRAM;
		NyanFiForm->SideDockSplitter->Height = (LoupeForm->Visible && !LoupeForm->Floating)? SCALED_THIS(SplitterWidth2) : 0;
		ShowHistogram = false;
	}
}

//---------------------------------------------------------------------------
//ヒストグラムの描画
//---------------------------------------------------------------------------
void __fastcall THistForm::DrawHistogram(Graphics::TBitmap *i_bmp)
{
	if (UnInitializing || !HistImage) return;
	const int width = HistImage->ClientWidth, height = HistImage->ClientHeight;
	if (width<=0 || height<=0) return;

	//Complete the frame before changing the displayed bitmap. This also permits
	//the displayed bitmap to be passed as the input without erasing its pixels.
	auto frame = std::make_unique<Graphics::TBitmap>();
	frame->PixelFormat = pf24bit;
	frame->SetSize(width, height);
	TCanvas *cv = frame->Canvas;
	const int h_hi = 128;
	cv->Brush->Style = bsSolid;
	cv->Brush->Color = col_bgImage;
	cv->FillRect(Rect(0, 0, width, height));
	cv->Brush->Color = clBlack;
	cv->FillRect(Rect(H_LR_MARGIN, H_TOP_MARGIN, 256 + H_LR_MARGIN, h_hi + H_TOP_MARGIN));

	//Publish empty frames through the same path so their border stays visible.
	auto publish = [&]() {
		if (Floating && col_TlBorder!=col_None) {
			cv->Pen->Mode = pmCopy;
			cv->Pen->Style = psSolid;
			cv->Pen->Width = TlWinBorderWidth;
			cv->Pen->Color = col_TlBorder;
			cv->MoveTo(0, 0);
			cv->LineTo(0, height - 1);
			cv->LineTo(width - 1, height - 1);
			cv->LineTo(width - 1, 0);
			cv->LineTo(0, 0);
		}
		HistImage->Picture->Bitmap->Assign(frame.get());
	};
	if (!i_bmp || i_bmp->Empty || isViewIcon) {
		publish();
		return;
	}

	Graphics::TBitmap *h_bmp = i_bmp;
	auto converted_bmp = std::unique_ptr<Graphics::TBitmap>();
	if (h_bmp->PixelFormat!=pf24bit) {
		converted_bmp = std::make_unique<Graphics::TBitmap>();
		converted_bmp->Assign(h_bmp);
		converted_bmp->PixelFormat = pf24bit;
		h_bmp = converted_bmp.get();
	}

	unsigned __int64 r_buf[256] = {};
	unsigned __int64 g_buf[256] = {};
	unsigned __int64 b_buf[256] = {};

	for (int y=0; y<h_bmp->Height; y++) {
		const TRGBTriple *pYX = reinterpret_cast<const TRGBTriple *>(h_bmp->ScanLine[y]);
		for (int x=0; x<h_bmp->Width; x++,pYX++) {
			r_buf[pYX->rgbtRed]++;
			g_buf[pYX->rgbtGreen]++;
			b_buf[pYX->rgbtBlue]++;
		}
	}

	unsigned __int64 v_max = 0;
	for (int i=0; i<256; i++) {
		if (r_buf[i]>v_max) v_max = r_buf[i];
		if (g_buf[i]>v_max) v_max = g_buf[i];
		if (b_buf[i]>v_max) v_max = b_buf[i];
	}
	if (v_max==0) {
		publish();
		return;
	}
	//Divide before scaling to avoid overflowing the count, retaining MulDiv's
	//rounding for the positive bar heights.
	auto bar_height = [&](unsigned __int64 count) -> int {
		return (int)(h_hi * (static_cast<double>(count) / v_max) + 0.5);
	};

	cv->Pen->Width = 1;
	cv->Pen->Style = psSolid;
	cv->Pen->Mode  = pmMerge;
	int y0 = h_hi + H_TOP_MARGIN;
	//R
	cv->Pen->Color = TColor(RGB(255, 0, 0));
	int x = H_LR_MARGIN;
	for (int i=0; i<256; i++,x++) {
		cv->MoveTo(x, y0);	cv->LineTo(x, y0 - bar_height(r_buf[i]));
	}
	//G
	cv->Pen->Color = TColor(RGB(0, 255, 0));
	x = H_LR_MARGIN;
	for (int i=0; i<256; i++,x++) {
		cv->MoveTo(x, y0);	cv->LineTo(x, y0 - bar_height(g_buf[i]));
	}
	//B
	cv->Pen->Color = TColor(RGB(0, 0, 255));
	x = H_LR_MARGIN;
	for (int i=0; i<256; i++,x++) {
		cv->MoveTo(x, y0);	cv->LineTo(x, y0 - bar_height(b_buf[i]));
	}

	//グリッド
	cv->Pen->Mode  = pmCopy;
	cv->Pen->Color = clDkGray;
	cv->Pen->Width = 1;
	cv->Pen->Style = psSolid;
	x = H_LR_MARGIN + 64;
	for (int i=1; i<4; i++,x+=64) {
		cv->MoveTo(x, H_TOP_MARGIN);
		cv->LineTo( x, y0);
	}
	int y = H_TOP_MARGIN + 64;
	for (int i=1; i<3; i++,y+=64) {
		cv->MoveTo(H_LR_MARGIN, y);
		cv->LineTo(H_LR_MARGIN + 255, y);
	}

	publish();
}
//---------------------------------------------------------------------------

