//----------------------------------------------------------------------//
// スケーリング処理														//
//																		//
//----------------------------------------------------------------------//
#include "usr_scale.h"
#include <memory>

//---------------------------------------------------------------------------
//スケーリングされたフォントを割り当てる
//---------------------------------------------------------------------------
void AssignScaledFont(
	TFont *s_font, 		//割当先フォント
	TFont *font,
	TControl *cp,		//PPIを取得するコントロール
	int size,			//サイズ	(default = 0 : サイズ指定なし)
	TColor col)			//色		(default = clNone)
{
	if (!s_font) return;
	TFont *source_font = font;
	if (!source_font && Application) source_font = Application->DefaultFont;
	if (!source_font) return;

	s_font->Assign(source_font);
	if (size>0) s_font->Size = size;
	s_font->Height = ScaledInt(ScaleMulDiv(s_font->Size, -DEFAULT_PPI, 72), cp);
	if (col!=Graphics::clNone) s_font->Color = col;
}

//---------------------------------------------------------------------------
//指定フォントの描画高を取得
//---------------------------------------------------------------------------
int get_FontHeightMgn(TFont *font,
	int mgn,		//マージン		(default = 0)
	int min_mgn)	//最小マージン	(default = 2)
{
	TFont *source_font = font;
	if (!source_font && Application) source_font = Application->DefaultFont;
	if (!source_font) return 0;

	auto bmp = std::make_unique<Graphics::TBitmap>();
	TCanvas *cv = bmp->Canvas;
	cv->Font->Assign(source_font);
	int fh = cv->TextHeight(L"Q");
	if (mgn>0) {
		//内部レディングと相殺
		__int64 font_height = cv->Font->Height;
		if (font_height<0) font_height = -font_height;
		__int64 leading = static_cast<__int64>(fh) - font_height;
		__int64 adjusted_mgn = mgn;
		if (leading>0) adjusted_mgn -= leading;
		if (adjusted_mgn<min_mgn) adjusted_mgn = min_mgn;
		__int64 total = static_cast<__int64>(fh) + adjusted_mgn;
		if (total>std::numeric_limits<int>::max()) fh = std::numeric_limits<int>::max();
		else if (total<std::numeric_limits<int>::min()) fh = std::numeric_limits<int>::min();
		else fh = static_cast<int>(total);
	}
	return fh;
}
//---------------------------------------------------------------------------
int get_FontHeightMgnS(TFont *font,
	int mgn,		//	マージン		(default = 0)
	int min_mgn)	//	最小マージン	(default = 2)
{
	const int ppi = GetCurPPI();
	return get_FontHeightMgn(font,
		ScaleMulDiv(mgn, ppi, DEFAULT_PPI),
		ScaleMulDiv(min_mgn, ppi, DEFAULT_PPI));
}

//---------------------------------------------------------------------------
//コントロールにスケーリングされたフォントを設定
//---------------------------------------------------------------------------
void AssignScaledFont(TWinControl *cp, TFont *font)
{
	if (!cp) return;

	auto s_font = std::make_unique<TFont>();
	AssignScaledFont(s_font.get(), font, cp);

	if		(cp->ClassNameIs(L"TListBox"))		((TListBox *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TCheckListBox"))	((TCheckListBox *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TToolBar"))		((TToolBar *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TTabControl"))	((TTabControl *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TTreeView"))		((TTreeView *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TEdit"))			((TEdit *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TLabeledEdit"))	((TLabeledEdit *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TRichEdit"))		((TRichEdit *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TMemo"))			((TMemo *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TComboBox"))		((TComboBox *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TStringGrid"))	((TStringGrid *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TPanel"))			((TPanel *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"THeaderControl"))	((THeaderControl *)cp)->Font->Assign(s_font.get());
	else if (cp->ClassNameIs(L"TStatusBar")) {
		TStatusBar *sp = (TStatusBar *)cp;
		sp->Font->Assign(s_font.get());
		int h = get_FontHeightMgnS(sp->Font, 6);
		if (h>0 && sp->ClientHeight < h) sp->ClientHeight = h;
	}
}
//---------------------------------------------------------------------------
void AssignScaledFont(TLabel *lp, TFont *font)
{
	if (!lp) return;

	auto s_font = std::make_unique<TFont>();
	AssignScaledFont(s_font.get(), font, lp);
	lp->Font->Assign(s_font.get());
}
//---------------------------------------------------------------------------
void AssignScaledFont(TPaintBox *pp, TFont *font)
{
	if (!pp) return;

	auto s_font = std::make_unique<TFont>();
	AssignScaledFont(s_font.get(), font, pp);
	pp->Font->Assign(s_font.get());
}

//---------------------------------------------------------------------------
//サイズからスケーリングされたフォント高を取得
//---------------------------------------------------------------------------
int ScaledFontHeight(int sz, TControl *cp)
{
	return ScaledInt(ScaleMulDiv(sz, -DEFAULT_PPI, 72), cp);
}
//---------------------------------------------------------------------------
