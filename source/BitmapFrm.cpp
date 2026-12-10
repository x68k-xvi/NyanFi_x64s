//----------------------------------------------------------------------//
// NyanFi																//
//  ビットマップビュー													//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "Global.h"
#include "TxtViewer.h"
#include "BitmapFrm.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TBitmapForm *BitmapForm;

namespace
{
bool ViewerAvailable()
{
	return !UnInitializing && TxtViewer && TxtViewer->MMF.get();
}

void FocusMainForm()
{
	if (Application && Application->MainForm && Application->MainForm->CanFocus())
		Application->MainForm->SetFocus();
}

__int64 GetBitmapOffset(int x, int y, int map_width)
{
	if (!ViewerAvailable() || map_width<=0 || x<0 || x>=map_width || y<0) return -1;

	unsigned __int64 offset = static_cast<unsigned __int64>(y) * map_width + x;
	return (offset<TxtViewer->BinarySize)? static_cast<__int64>(offset) : -1;
}

TRGBTriple ToRGBTriple(TColor color)
{
	int rgb = ColorToRGB(color);
	TRGBTriple result;
	result.rgbtRed   = GetRValue(rgb);
	result.rgbtGreen = GetGValue(rgb);
	result.rgbtBlue  = GetBValue(rgb);
	return result;
}
}

//---------------------------------------------------------------------------
__fastcall TBitmapForm::TBitmapForm(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::FormCreate(TObject *Sender)
{
	//ビットマップビュー用パレットの初期化
	for (int i=0; i<256; i++) {
		TColor color = (i==0)					? clBlack   :
					   (i>0 && i<=0x1f) 	? clFuchsia :
					   (i>=0x20 && i<=0x7f) ? clYellow  : clBlue;
		BitPalette[i] = ToRGBTriple(color);
	}

	MapWidth = 128;
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	SetToolWinBorder(this);
	SetMapWidth(IniFile->ReadIntGen(L"BitmapFormMapWidth",	128));

	set_BtnMarkStyle(TopButton, UBMK_VTOP);
	set_BtnMarkStyle(PreButton, UBMK_VUP);
	set_BtnMarkStyle(NxtButton, UBMK_VDOWN);
	set_BtnMarkStyle(EndButton, UBMK_VEND);

	BorderPanel->Color = TStyleManager::ActiveStyle->GetSystemColor(clAppWorkSpace);
	MapScrBox->Color   = BorderPanel->Color;

	setup_Panel(SttPanel, SttBarFont);
	SttPanel->Color 	  = TStyleManager::ActiveStyle->GetSystemColor(clBtnFace);
	SttPanel->Font->Color = TStyleManager::ActiveStyle->GetSystemColor(clBtnText);
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::FormHide(TObject *Sender)
{
	IniFile->SavePosInfo(this);
	IniFile->WriteIntGen(_T("BitmapFormMapWidth"),	MapWidth);
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	FocusMainForm();
}

//---------------------------------------------------------------------------
//ビットマップの描画
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::BitmapBoxPaint(TObject *Sender)
{
	if (!ViewerAvailable() || MapWidth<=0 || MapScrBox->ClientHeight<=0) return;

	try {
		auto bmp = std::make_unique<Graphics::TBitmap>();
		bmp->PixelFormat = pf24bit;
		bmp->SetSize(MapWidth, MapScrBox->ClientHeight);

		int top_y = MapScrBox->VertScrollBar->Position;
		unsigned __int64 adr = static_cast<unsigned __int64>(top_y) * MapWidth;
		const unsigned int binary_size = TxtViewer->BinarySize;
		const TRGBTriple background = ToRGBTriple(MapScrBox->Color);
		for (int y = 0; y<bmp->Height; y++) {
			TRGBTriple *pYX = reinterpret_cast<TRGBTriple *>(bmp->ScanLine[y]);
			for (int i=0; i<MapWidth; i++,adr++,pYX++) {
				*pYX = (adr<binary_size)? BitPalette[TxtViewer->MMF->Bytes[static_cast<unsigned int>(adr)]] : background;
			}
		}
		BitmapBox->Canvas->Draw(0, top_y, bmp.get());

		FileMapBox->Invalidate();
	}
	catch (...) {
		;
	}

	FocusMainForm();
}

//---------------------------------------------------------------------------
void __fastcall TBitmapForm::BitmapBoxMouseMove(TObject *Sender, TShiftState Shift, int X, int Y)
{
	__int64 offset = GetBitmapOffset(X, Y, MapWidth);
	__int64 adr = (offset>=0 && TxtViewer->TopAddress>=0)? TxtViewer->TopAddress + offset : -1;
	if (adr<0 || static_cast<unsigned __int64>(adr)>=TxtViewer->BinFileSize) adr = -1;
	SttPanel->Caption = (adr!=-1)? L" " + get_AddrStr(adr) : EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::BitmapBoxMouseDown(TObject *Sender, TMouseButton Button,
		TShiftState Shift, int X, int Y)
{
	if (Button==mbLeft) {
		__int64 offset = GetBitmapOffset(X, Y, MapWidth);
		if (offset>=0) TxtViewer->ToAddrR(static_cast<unsigned int>(offset));
		FocusMainForm();
	}
}
//---------------------------------------------------------------------------
//ファイルマップの描画
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::FileMapBoxPaint(TObject *Sender)
{
	if (!ViewerAvailable()) return;

	TPaintBox *pp = dynamic_cast<TPaintBox *>(Sender);
	if (!pp || pp->ClientWidth<=0 || pp->ClientHeight<=0) return;

	auto bmp = std::make_unique<Graphics::TBitmap>();
	bmp->SetSize(pp->ClientWidth, pp->ClientHeight);
	TCanvas *cv = bmp->Canvas;
	TRect rc = pp->ClientRect;
	cv->Brush->Color = col_bgPrgBar;
	cv->FillRect(rc);

	unsigned __int64 f_size = TxtViewer->BinFileSize;
	if (f_size>0) {
		long hi = pp->ClientHeight;
		unsigned __int64 top_address = (TxtViewer->TopAddress>=0)?
			static_cast<unsigned __int64>(TxtViewer->TopAddress) : 0;
		rc.Top	  = hi * (1.0*top_address/f_size);
		rc.Bottom = rc.Top + hi * (1.0*TxtViewer->BinarySize/f_size);
		rc.Top	  = std::max(std::min(rc.Top, hi), 0L);
		rc.Bottom = std::max(std::min(rc.Bottom, hi), 0L);
		cv->Brush->Color = clLime;
		cv->FillRect(rc);

		unsigned int p = MapScrBox->VertScrollBar->Position;
		unsigned __int64 adr0 = top_address + static_cast<unsigned __int64>(p) * MapWidth;
		unsigned __int64 adr1 = top_address +
			(static_cast<unsigned __int64>(p) + MapScrBox->ClientHeight) * MapWidth;
		rc.Top	  = hi * (1.0*adr0/f_size);
		rc.Bottom = hi * (1.0*adr1/f_size);
		rc.Top	  = std::max(std::min(rc.Top, hi), 0L);
		rc.Bottom = std::max(std::min(rc.Bottom, hi), 0L);
		cv->Brush->Color = clRed;
		cv->FrameRect(rc);
	}

	pp->Canvas->Draw(0, 0, bmp.get());
}
//---------------------------------------------------------------------------
__int64 __fastcall TBitmapForm::GetMapAddr(int X, int Y)
{
	if (!ViewerAvailable() || FileMapBox->ClientHeight<=0 ||
		Y<0 || Y>=FileMapBox->ClientHeight || TxtViewer->BinFileSize==0)
			return -1;

	unsigned __int64 adr = static_cast<unsigned __int64>(
		TxtViewer->BinFileSize * (static_cast<long double>(Y)/FileMapBox->ClientHeight));
	adr -= adr%16;
	return (adr<TxtViewer->BinFileSize && adr<=0x7FFFFFFFFFFFFFFFULL)?
			static_cast<__int64>(adr) : -1;
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::FileMapBoxMouseDown(TObject *Sender, TMouseButton Button,
		TShiftState Shift, int X, int Y)
{
	if (Button==mbLeft) {
		__int64 adr = GetMapAddr(X, Y);
		if (adr!=-1) {
			TxtViewer->AssignBin(adr, true);
			TxtViewer->ToAddrR(0);
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::FileMapBoxMouseMove(TObject *Sender, TShiftState Shift, int X, int Y)
{
	__int64 adr = GetMapAddr(X, Y);
	SttPanel->Caption = (adr!=-1)? " " + get_AddrStr(adr) : EmptyStr;
}
//---------------------------------------------------------------------------
//ビットマップ幅の変更
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::MapWidthActionExecute(TObject *Sender)
{
	TAction *action = dynamic_cast<TAction *>(Sender);
	if (action) SetMapWidth(action->Tag);
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::MapWidthActionUpdate(TObject *Sender)
{
	TAction *ap = dynamic_cast<TAction *>(Sender);
	if (ap) ap->Checked = (ap->Tag == MapWidth);
}
//---------------------------------------------------------------------------
//ビットマップ幅を設定
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetMapWidth(int w)
{
	if (w!=128 && w!=256) w = 128;
	MapWidth = w;

	Constraints->MinWidth
		= FileMapPanel->Width + MapWidth + (Width - ClientWidth) + get_SysMetricsForPPI(SM_CXVSCROLL, CurrentPPI)
			+ (BorderShape1->Visible? TlWinBorderWidth * 2 : 0) + SCALED_THIS(12);

	Constraints->MaxWidth = Constraints->MinWidth;

	BitmapBox->ClientWidth  = MapWidth;
	BitmapBox->ClientHeight = ViewerAvailable()? TxtViewer->BinarySize/MapWidth + 1 : 1;
	MapScrBox->VertScrollBar->Position = 0;
}
//---------------------------------------------------------------------------
//先頭アドレスをファイルの先頭に
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetTopAdrActionExecute(TObject *Sender)
{
	if (ViewerAvailable()) TxtViewer->TextTop();
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetTopAdrActionUpdate(TObject *Sender)
{
	TAction *action = dynamic_cast<TAction *>(Sender);
	if (action) action->Enabled = ViewerAvailable() && (TxtViewer->TopAddress!=0);
}
//---------------------------------------------------------------------------
//先頭アドレスをファイルの先行部に
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetPreAdrActionExecute(TObject *Sender)
{
	if (!ViewerAvailable()) return;

	__int64 adr = TxtViewer->TopAddress - ViewBinLimitSize;
	if (adr<0) adr = 0;
	TxtViewer->AssignBin(adr, true);
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetPreAdrActionUpdate(TObject *Sender)
{
	TAction *action = dynamic_cast<TAction *>(Sender);
	if (action) action->Enabled = ViewerAvailable() && (TxtViewer->TopAddress!=0);
}
//---------------------------------------------------------------------------
//先頭アドレスをファイルの後続部に
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetNextAdrActionExecute(TObject *Sender)
{
	if (ViewerAvailable())
		TxtViewer->AssignBin(TxtViewer->TopAddress + TxtViewer->BinarySize, true);
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetNextAdrActionUpdate(TObject *Sender)
{
	TAction *action = dynamic_cast<TAction *>(Sender);
	if (action) action->Enabled = ViewerAvailable() && TxtViewer->isContinue;
}
//---------------------------------------------------------------------------
//終端アドレスをファイルの最後に
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetEndAdrActionExecute(TObject *Sender)
{
	if (ViewerAvailable()) TxtViewer->TextEnd();
}
//---------------------------------------------------------------------------
void __fastcall TBitmapForm::SetEndAdrActionUpdate(TObject *Sender)
{
	TAction *action = dynamic_cast<TAction *>(Sender);
	if (action) action->Enabled = ViewerAvailable() && TxtViewer->isContinue;
}
//---------------------------------------------------------------------------
