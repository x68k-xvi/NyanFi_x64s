//----------------------------------------------------------------------//
// ステータスバー上のプログレスバー										//
//																		//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "usr_spbar.h"
#include "UserFunc.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
SttProgressBar::SttProgressBar(TStatusBar *sp, int idx)
	: SttBar(sp),
	  PrgIndex(idx),
	  BarRatio(0.0),
	  PrgBox(nullptr),
	  MsgIndex(-1),
	  BgColor(TColor(RGB(0xe6, 0xe6, 0xe6))),
	  BarColor(TColor(RGB(0x25, 0xb0, 0x06)))
{
	if (SttBar && PrgIndex>=0 && PrgIndex<SttBar->Panels->Count) {
		PrgBoxOwner = std::make_unique<TPaintBox>(SttBar);
		PrgBox = PrgBoxOwner.get();
		PrgBox->Parent  = SttBar;
		PrgBox->OnPaint = PrgBoxPaint;
		PrgBox->Visible = false;
		ResetPos();
	}
}
//---------------------------------------------------------------------------
SttProgressBar::~SttProgressBar()
{
	if (PrgBox) PrgBox->OnPaint = nullptr;
	PrgBox = nullptr;
}

//---------------------------------------------------------------------------
void __fastcall SttProgressBar::PrgBoxPaint(TObject *Sender)
{
	TPaintBox *pp = dynamic_cast<TPaintBox*>(Sender);
	if (!pp) return;

	TCanvas *cv = pp->Canvas;
	TRect    rc = pp->ClientRect;
	cv->Brush->Color = BgColor;
	cv->FillRect(rc);
	InflateRect(rc, -1, -1);
	if (rc.Width()<=0 || rc.Height()<=0 || BarRatio<=0.0) return;
	rc.Right = rc.Left + (int)(rc.Width() * BarRatio);
	cv->Brush->Color = BarColor;
	cv->FillRect(rc);
}

//---------------------------------------------------------------------------
//プログレスバー位置のリセット
//---------------------------------------------------------------------------
void __fastcall SttProgressBar::ResetPos()
{
	if (SttBar && PrgBox && PrgIndex>=0 && PrgIndex<SttBar->Panels->Count) {
		PrgBox->Top = 3;
		int xp = 3;
		for (int i=0; i<PrgIndex; i++) xp += SttBar->Panels->Items[i]->Width;
		PrgBox->Left   = xp;
		PrgBox->Height = (SttBar->ClientHeight>4)? SttBar->ClientHeight - 4 : 0;
		int panel_width = SttBar->Panels->Items[PrgIndex]->Width;
		PrgBox->Width  = (panel_width>8)? panel_width - 8 : 0;
	}
}

//---------------------------------------------------------------------------
//プログレスバー表示開始
//---------------------------------------------------------------------------
void __fastcall SttProgressBar::Begin(const _TCHAR *s)
{
	TScreenCursorGuard cursor_guard;
	try {
		Screen->Cursor = crHourGlass;

		if (PrgBox && SttBar && PrgIndex>=0 && PrgIndex<SttBar->Panels->Count) {
			ResetPos();
			UnicodeString msg = s? s : null_TCHAR;
			if (MsgIndex>=0 && MsgIndex<SttBar->Panels->Count) SttBar->Panels->Items[MsgIndex]->Text = msg;
			SttBar->Panels->Items[PrgIndex]->Text = EmptyStr;
			SttBar->Repaint();
			BarRatio = 0.0;
			PrgBox->Visible = true;
			PrgBox->Repaint();
		}
	}
	catch (...) {
		if (PrgBox) PrgBox->Visible = false;
		throw;
	}
	// Begin may be repeated while a single progress operation is active.
	cursor_guard.Dismiss();
}

//---------------------------------------------------------------------------
//プログレスバー表示終了
//---------------------------------------------------------------------------
void __fastcall SttProgressBar::End(UnicodeString s, int wait)
{
	cursor_Default();
	try {
		if (PrgBox) {
			BarRatio = 1.0;
			PrgBox->Repaint();
			if (wait>0) Sleep((DWORD)wait);
			BarRatio = 0.0;
			PrgBox->Visible = false;
			if (SttBar && MsgIndex>=0 && MsgIndex<SttBar->Panels->Count) SttBar->Panels->Items[MsgIndex]->Text = s;
		}
	}
	__finally {
		cursor_Default();
	}
}
//---------------------------------------------------------------------------
//バー設定
//---------------------------------------------------------------------------
void __fastcall SttProgressBar::SetPosI(int cnt, int max_cnt)
{
	if (PrgBox) {
		double ratio = (max_cnt>0)? 1.0 * cnt/max_cnt : 0.0;
		if (ratio<0.0) ratio = 0.0;
		else if (ratio>1.0) ratio = 1.0;
		if (BarRatio==ratio) return;

		BarRatio = ratio;
		PrgBox->Repaint();
	}
}
//---------------------------------------------------------------------------
