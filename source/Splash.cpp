//----------------------------------------------------------------------//
// スプラッシュ・フォーム												//
//	Scaled = false														//
//	！プロジェクトオプションで、自動生成フォームから外しておくこと		//
//----------------------------------------------------------------------//
#include "Splash.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TSplashForm *SplashForm = nullptr;

//---------------------------------------------------------------------------
__fastcall TSplashForm::TSplashForm(TComponent* Owner)
	: TForm(Owner),
	  SplashIcon(static_cast<HICON>(::LoadImage(HInstance, _T("NYANFI_ICO"), IMAGE_ICON,
		48, 48, LR_SHARED)))
{
}
//---------------------------------------------------------------------------
void __fastcall TSplashForm::FormClose(TObject *Sender, TCloseAction &Action)
{
	Action = caFree;
}
//---------------------------------------------------------------------------
void __fastcall TSplashForm::FormDestroy(TObject *Sender)
{
	SplashForm = NULL;
}

//---------------------------------------------------------------------------
//背景の描画
//---------------------------------------------------------------------------
void __fastcall TSplashForm::FormPaint(TObject *Sender)
{
	const COLORREF c0 = RGB( 16,   0,  64);
	const COLORREF c1 = RGB(128, 128, 192);
	const COLORREF c2 = RGB(128, 192, 255);
	const BYTE c0r = GetRValue(c0), c0g = GetGValue(c0), c0b = GetBValue(c0);
	const BYTE c1r = GetRValue(c1), c1g = GetGValue(c1), c1b = GetBValue(c1);
	const BYTE c2r = GetRValue(c2), c2g = GetGValue(c2), c2b = GetBValue(c2);
	int h = ClientHeight;
	int w = ClientWidth;
	if (w<=0 || h<=0) return;

	for (int y=0; y<h; y++) {
		double x = (cos(M_PI*4*(1.0*y/h - 0.5)) + 1.0)/2;
		double yr = 1.0* y / h;
		if (yr<0.25 || yr>=0.75) {
			Canvas->Pen->Color = TColor(RGB(
				std::min(static_cast<int>(c0r*x + c1r*(1 - x)), 255),
				std::min(static_cast<int>(c0g*x + c1g*(1 - x)), 255),
				std::min(static_cast<int>(c0b*x + c1b*(1 - x)), 255)));
		}
		else {
			Canvas->Pen->Color = TColor(RGB(
				std::min(static_cast<int>(c2r*x + c1r*(1 - x)), 255),
				std::min(static_cast<int>(c2g*x + c1g*(1 - x)), 255),
				std::min(static_cast<int>(c2b*x + c1b*(1 - x)), 255)));
		}
		Canvas->MoveTo(0, y);
		Canvas->LineTo(w, y);
	}

	//アイコン
	const int ico_size = 48;
	if (SplashIcon) ::DrawIconEx(Canvas->Handle, (w - ico_size)/2, (h - ico_size)/2,
						 SplashIcon, ico_size, ico_size, 0, NULL, DI_NORMAL);
}

//---------------------------------------------------------------------------
void __fastcall TSplashForm::SetMsgLabel(const _TCHAR *msg)
{
	const UnicodeString caption = msg? msg : EmptyStr;
	if (MsgLabel->Caption!=caption) {
		MsgLabel->Caption = caption;
		Repaint();
	}
}
//---------------------------------------------------------------------------
