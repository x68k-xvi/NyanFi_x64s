//----------------------------------------------------------------------//
// シンプルスクロールバー・パネル										//
//																		//
//----------------------------------------------------------------------//
#include "usr_scrpanel.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
//リストボックスに関連付け
//---------------------------------------------------------------------------
UsrScrollPanel::UsrScrollPanel(TPanel *pp, TListBox *lp, int flag)
	: HitLinesOwner(std::make_unique<TStringList>()),
	  SelLinesOwner(std::make_unique<TStringList>()),
	  HitLines(HitLinesOwner.get()),
	  SelLines(SelLinesOwner.get())
{
	ParentPanel	   = pp;
	AssoListBox	   = lp;
	AssoChkListBox = NULL;
	AssoStrGrid	   = NULL;
	AssoScrollBar  = NULL;
	Flag		   = flag;

	InitializePanel();
}
//---------------------------------------------------------------------------
//チェックリストボックスに関連付け
//---------------------------------------------------------------------------
UsrScrollPanel::UsrScrollPanel(TPanel *pp, TCheckListBox *lp, int flag)
	: HitLinesOwner(std::make_unique<TStringList>()),
	  SelLinesOwner(std::make_unique<TStringList>()),
	  HitLines(HitLinesOwner.get()),
	  SelLines(SelLinesOwner.get())
{
	ParentPanel	   = pp;
	AssoChkListBox = lp;
	AssoListBox	   = NULL;
	AssoStrGrid	   = NULL;
	AssoScrollBar  = NULL;
	Flag		   = flag;

	InitializePanel();
}
//---------------------------------------------------------------------------
//グリッドに関連付け
//---------------------------------------------------------------------------
UsrScrollPanel::UsrScrollPanel(TPanel *pp, TStringGrid *gp, int flag)
	: HitLinesOwner(std::make_unique<TStringList>()),
	  SelLinesOwner(std::make_unique<TStringList>()),
	  HitLines(HitLinesOwner.get()),
	  SelLines(SelLinesOwner.get())
{
	ParentPanel	   = pp;
	AssoStrGrid	   = gp;
	AssoListBox	   = NULL;
	AssoChkListBox = NULL;
	AssoScrollBar  = NULL;
	Flag		   = flag;

	InitializePanel();
}
//---------------------------------------------------------------------------
//垂直スクロールバーに関連付け
//---------------------------------------------------------------------------
UsrScrollPanel::UsrScrollPanel(TPanel *pp, TScrollBar *sp, int flag)
	: HitLinesOwner(std::make_unique<TStringList>()),
	  SelLinesOwner(std::make_unique<TStringList>()),
	  HitLines(HitLinesOwner.get()),
	  SelLines(SelLinesOwner.get())
{
	ParentPanel    = pp;
	AssoScrollBar  = sp;
	AssoListBox    = NULL;
	AssoChkListBox = NULL;
	AssoStrGrid    = NULL;
	Flag		   = flag;

	InitializePanel();
}

//---------------------------------------------------------------------------
UsrScrollPanel::~UsrScrollPanel()
{
	ScrCatchKnob = false;
	if (ScrPanelV) ScrPanelV->Visible = false;
	if (ScrPanelH) ScrPanelH->Visible = false;
	if (ScrPaintBoxV) {
		ScrPaintBoxV->OnPaint = NULL;
		ScrPaintBoxV->OnMouseDown = NULL;
		ScrPaintBoxV->OnMouseMove = NULL;
		ScrPaintBoxV->OnMouseUp = NULL;
	}
	if (ScrPaintBoxH) {
		ScrPaintBoxH->OnPaint = NULL;
		ScrPaintBoxH->OnMouseDown = NULL;
		ScrPaintBoxH->OnMouseMove = NULL;
		ScrPaintBoxH->OnMouseUp = NULL;
	}

	if (ScrPanelV && org_ScrPanelVWndProc) ScrPanelV->WindowProc = org_ScrPanelVWndProc;
	if (ScrPanelH && org_ScrPanelHWndProc) 	ScrPanelH->WindowProc = org_ScrPanelHWndProc;

	if (org_ParentPanelWndProc)						ParentPanel->WindowProc    = org_ParentPanelWndProc;
	if (AssoListBox && org_AssoListWndProc) 		AssoListBox->WindowProc    = org_AssoListWndProc;
	if (AssoChkListBox && org_AssoChkListWndProc)	AssoChkListBox->WindowProc = org_AssoChkListWndProc;
	if (AssoStrGrid && org_AssoGridWndProc)			AssoStrGrid->WindowProc    = org_AssoGridWndProc;

}

//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::InitializePanel()
{
	KnobImgBuffV = NULL;
	KnobImgBuffH = NULL;

	OnRButtonUp  = NULL;

	KnobWidth = get_SysMetricsForPPI(SM_CXVSCROLL, ParentPanel->CurrentPPI);

	ListCsrVisible = false;

	//垂直スクロールバー
	ScrPanelV = new TPanel(ParentPanel);
	ScrPanelV->Parent		  = ParentPanel;
	ScrPanelV->DoubleBuffered = true;
	ScrPanelV->BevelOuter	  = bvNone;
	ScrPanelV->Align		  = alRight;
	ScrPanelV->Width		  = KnobWidth;

	org_ScrPanelVWndProc  = ScrPanelV->WindowProc;
	ScrPanelV->WindowProc = ScrPanelVWndProc;

	ScrPaintBoxV = new TPaintBox(ParentPanel);
	ScrPaintBoxV->Parent	  = ScrPanelV;
	ScrPaintBoxV->Align 	  = alClient;
	ScrPaintBoxV->OnPaint	  = ScrPaintBoxPaint;
	ScrPaintBoxV->OnMouseDown = ScrPaintBoxMouseDown;
	ScrPaintBoxV->OnMouseMove = ScrPaintBoxMouseMove;
	ScrPaintBoxV->OnMouseUp   = ScrPaintBoxMouseUp;
	ScrPaintBoxV->Tag		  = USCRPNL_SCRTYPE_V;

	//水平スクロール
	ScrPanelH	 = NULL;
	ScrPaintBoxH = NULL;
	org_ScrPanelHWndProc = NULL;
	if (Flag & USCRPNL_FLAG_HS) {
		ScrPanelH = new TPanel(ParentPanel);
		ScrPanelH->Parent		  = ParentPanel;
		ScrPanelH->DoubleBuffered = true;
		ScrPanelH->BevelOuter	  = bvNone;
		ScrPanelH->Height		  = KnobWidth;
		ScrPanelH->Width		  = ParentPanel->ClientWidth;
		ScrPanelH->Left 		  = 0;
		ScrPanelH->Top			  = ParentPanel->ClientHeight - ScrPanelH->Height;
		TAnchors anchor;
		anchor << akLeft << akRight << akBottom;
		ScrPanelH->Anchors	  = anchor;

		org_ScrPanelHWndProc  = ScrPanelH->WindowProc;
		ScrPanelH->WindowProc = ScrPanelHWndProc;

		ScrPaintBoxH = new TPaintBox(ParentPanel);
		ScrPaintBoxH->Parent	  = ScrPanelH;
		ScrPaintBoxH->Align 	  = alClient;
		ScrPaintBoxH->OnPaint	  = ScrPaintBoxPaint;
		ScrPaintBoxH->OnMouseDown = ScrPaintBoxMouseDown;
		ScrPaintBoxH->OnMouseMove = ScrPaintBoxMouseMove;
		ScrPaintBoxH->OnMouseUp   = ScrPaintBoxMouseUp;
		ScrPaintBoxH->Tag		  = USCRPNL_SCRTYPE_H;
	}

	ScrKnobRectV = Rect(0, 0, 0, 0);
	ScrKnobMaxY  = 0;
	ScrCatchYp	 = 0;

	ScrKnobRectH = Rect(0, 0, 0, 0);
	ScrKnobMaxX	 = 0;
	ScrCatchXp	 = 0;

	ScrCatchKnob = false;
	ScrCatchTag	 = -1;

	ScrPage 	 = 0;

	Color		 = clAppWorkSpace;
	KnobColor	 = clBtnFace;
	KnobBdrColor = clBtnShadow;
	KnobActColor = Graphics::clNone;
	HitLineColor = clYellow;
	PosLineAlpha = 128;			//***
	SelLineColor = Graphics::clNone;

	Visible 	 = false;
	VisibleV	 = VisibleH = false;

	org_ParentPanelWndProc = NULL;
	if (Flag & USCRPNL_FLAG_P_WP) {
		org_ParentPanelWndProc	= ParentPanel->WindowProc;
		ParentPanel->WindowProc = ParentPanelWndProc;
	}

	org_AssoListWndProc = NULL;
	if (AssoListBox && (Flag & USCRPNL_FLAG_L_WP)) {
		org_AssoListWndProc 	= AssoListBox->WindowProc;
		AssoListBox->WindowProc = AssoListWndProc;
	}

	org_AssoChkListWndProc = NULL;
	if (AssoChkListBox && (Flag & USCRPNL_FLAG_L_WP)) {
		org_AssoChkListWndProc	   = AssoChkListBox->WindowProc;
		AssoChkListBox->WindowProc = AssoChkListWndProc;
	}

	org_AssoGridWndProc = NULL;
	if (AssoStrGrid && (Flag & USCRPNL_FLAG_G_WP)) {
		org_AssoGridWndProc 	= AssoStrGrid->WindowProc;
		AssoStrGrid->WindowProc = AssoGridWndProc;
	}
}

//---------------------------------------------------------------------------
//グリッドの列幅の合計
//---------------------------------------------------------------------------
int __fastcall UsrScrollPanel::get_GridTotalWidth()
{
	if (!AssoStrGrid) return 1;

	__int64 wd = 0;
	for (int i=0; i<AssoStrGrid->ColCount; i++) wd += std::max(AssoStrGrid->ColWidths[i], 0);
	return (int)std::min(std::max(wd, (__int64)1), (__int64)0x7fffffff);
}
//---------------------------------------------------------------------------
//水平スクロール位置からグリッドの先頭列を設定
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::set_GridLefCol(int pos)
{
	if (!AssoStrGrid || AssoStrGrid->ColCount<=0) return;
	const int first_col = std::min(std::max(AssoStrGrid->FixedCols, 0), AssoStrGrid->ColCount - 1);

	if (ScrKnobMaxX<=0 || pos>=ScrKnobMaxX) {
		AssoStrGrid->LeftCol = std::max(AssoStrGrid->ColCount - 1, first_col);
	}
	else {
		int scr_p = (int)(1.0 * std::max(pos, 0) / ScrKnobMaxX * get_GridTotalWidth());
		int target = AssoStrGrid->ColCount - 1;
		__int64 w = 0;
		for (int i=0; i<AssoStrGrid->ColCount; i++) {
			if (scr_p<=w) {
				target = i;
				break;
			}
			w += std::max(AssoStrGrid->ColWidths[i], 0);
		}
		AssoStrGrid->LeftCol = std::max(target, first_col);
	}
}

//---------------------------------------------------------------------------
//グリッドの行高の合計
//---------------------------------------------------------------------------
int __fastcall UsrScrollPanel::get_GridTotalHeight()
{
	if (!AssoStrGrid) return 1;

	__int64 hi = 0;
	for (int i=0; i<AssoStrGrid->RowCount; i++) hi += std::max(AssoStrGrid->RowHeights[i], 0);
	return (int)std::min(std::max(hi, (__int64)1), (__int64)0x7fffffff);
}
//---------------------------------------------------------------------------
//垂直スクロール位置からグリッドの先頭行を設定
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::set_GridTopRow(int pos)
{
	if (!AssoStrGrid || AssoStrGrid->RowCount<=0) return;
	const int first_row = std::min(std::max(AssoStrGrid->FixedRows, 0), AssoStrGrid->RowCount - 1);

	if (ScrKnobMaxY<=0 || pos>=ScrKnobMaxY) {
		AssoStrGrid->TopRow = std::max(AssoStrGrid->RowCount - 1, first_row);
		return;
	}

	int scr_p = (int)(1.0 * std::max(pos, 0) / ScrKnobMaxY * get_GridTotalHeight());
	int target = AssoStrGrid->RowCount - 1;
	__int64 h = 0;
	for (int i=0; i<AssoStrGrid->RowCount; i++) {
		if (scr_p<=h) {
			target = i;
			break;
		}
		h += std::max(AssoStrGrid->RowHeights[i], 0);
	}
	AssoStrGrid->TopRow = std::max(target, first_row);
}

//---------------------------------------------------------------------------
//リストボックスの水平スクロール位置を取得しノブ位置に変換
//---------------------------------------------------------------------------
int __fastcall UsrScrollPanel::GetKnobPosH()
{
	int xp = 0;
	if (AssoListBox && AssoListBox->ScrollWidth>0) {
		SCROLLINFO si = {sizeof(SCROLLINFO), SIF_RANGE | SIF_PAGE | SIF_POS};
		if (::GetScrollInfo(AssoListBox->Handle, SB_HORZ, &si)) {
			int max_pos = si.nMax - ((si.nPage>0)? (int)si.nPage - 1 : 0);
			int scr_range = max_pos - si.nMin;
			if (scr_range>0)
				xp = (int)(1.0 * (si.nPos - si.nMin) / scr_range * ScrKnobMaxX);
		}
	}
	else if (AssoStrGrid && AssoStrGrid->ColCount>0) {
		__int64 x0 = 0;
		for (int i=0; i<AssoStrGrid->LeftCol; i++) x0 += AssoStrGrid->ColWidths[i];
		int scr_range = get_GridTotalWidth() - AssoStrGrid->ClientWidth;
		if (scr_range>0) xp = (int)(1.0 * x0 / scr_range * ScrKnobMaxX);
	}
	return std::max(std::min(xp, ScrKnobMaxX), 0);
}

//---------------------------------------------------------------------------
//表示、ノブサイズ等の更新
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::UpdateKnob()
{
	if (Visible) {
		if (LastPPI!=ParentPanel->CurrentPPI) KnobWidth = ScaledInt(UsKnobWidth, ParentPanel);

		ScrKnobRectV = Rect(0, 0, 0, 0);
		ScrKnobRectH = Rect(0, 0, 0, 0);
		ScrKnobMaxY = 0;
		ScrKnobMaxX = 0;
		ScrPanelV->Width	= KnobWidth;
		ScrPaintBoxV->Width = ScrPanelV->ClientWidth;

		if (ScrPanelH && ScrPaintBoxH) {
			ScrPanelH->Width	 = ParentPanel->ClientWidth;
			ScrPanelH->Height	 = KnobWidth;
			ScrPanelH->Top		 = ParentPanel->ClientHeight - ScrPanelH->Height;
			ScrPaintBoxH->Height = ScrPanelH->ClientHeight;
		}
		int s_hi = get_SysMetricsForPPI(SM_CYHSCROLL, ParentPanel->CurrentPPI);	//水平スクロールバーの幅を取得

		//リストボックス
		if (AssoListBox) {
			TListBox *lp = AssoListBox;
			//垂直スクロールバー
			if (lp->ItemHeight>0 && lp->Count>0 && lp->ClientHeight>0) {
				int lst_hi = lp->ClientHeight;
				ScrPage = std::max(lst_hi/lp->ItemHeight, 1);
				if (lp->Count>ScrPage) {
					double r = 1.0 * ScrPage / lp->Count;
					int knob_hi = std::min(std::max((int)(lst_hi * r), KnobWidth), lst_hi);
					ScrKnobRectV = Rect(0, 0, ScrPaintBoxV->Width, knob_hi);
					ScrKnobMaxY  = std::max(lst_hi - knob_hi - 1, 0);
					int max_top = std::max(lp->Count - ScrPage, 1);
					int yp = std::max(std::min((int)(1.0 * lp->TopIndex / max_top * ScrKnobMaxY), ScrKnobMaxY), 0);
					ScrKnobRectV.Location = Point(0, yp);
					ScrPanelV->Visible = true;
					ScrPaintBoxV->Invalidate();
				}
				else {
					ScrPanelV->Visible = false;
				}
			}
			else {
				ScrPanelV->Visible = false;
			}

			//水平スクロールバー
			if (ScrPanelH && ScrPaintBoxH) {
				int hscr_wd = ParentPanel->ClientWidth - KnobWidth;
				if (lp->ScrollWidth>lp->ClientWidth && hscr_wd>0) {
					double r = 1.0 * lp->ClientWidth / lp->ScrollWidth;
					int knob_wd = std::min(std::max((int)(hscr_wd * r), std::max(KnobWidth - 2, 1)), hscr_wd);
					ScrKnobRectH = Rect(0, 0, knob_wd, ScrPaintBoxH->Height);
					ScrKnobMaxX  = std::max(hscr_wd - knob_wd - 1, 0);
					ScrKnobRectH.Location = Point(GetKnobPosH(), 0);
					ScrPanelH->Visible = true;
					ScrPaintBoxH->Invalidate();
				}
				else {
					ScrPanelH->Visible = false;
				}

				//リストボックスの高さ調整
				lp->Height = ParentPanel->ClientHeight + (ScrPanelH->Visible? (s_hi - ScrPanelH->Height + 1) : 0);
			}
		}
		//チェックリストボックス
		else if (AssoChkListBox) {
			TCheckListBox *lp = AssoChkListBox;
			//垂直スクロールバー
			if (lp->ItemHeight>0 && lp->Count>0 && lp->ClientHeight>0) {
				int lst_hi = lp->ClientHeight;
				ScrPage = std::max(lst_hi/lp->ItemHeight, 1);
				if (lp->Count>ScrPage) {
					double r = 1.0 * ScrPage / lp->Count;
					int knob_hi = std::min(std::max((int)(lst_hi * r), KnobWidth), lst_hi);
					ScrKnobRectV = Rect(0, 0, ScrPaintBoxV->Width, knob_hi);
					ScrKnobMaxY  = std::max(lst_hi - knob_hi - 1, 0);
					int max_top = std::max(lp->Count - ScrPage, 1);
					int yp = std::max(std::min((int)(1.0 * lp->TopIndex / max_top * ScrKnobMaxY), ScrKnobMaxY), 0);
					ScrKnobRectV.Location = Point(0, yp);
					ScrPanelV->Visible = true;
					ScrPaintBoxV->Invalidate();
				}
				else {
					ScrPanelV->Visible = false;
				}
			}
			else {
				ScrPanelV->Visible = false;
			}
		}
		//グリッド
		else if (AssoStrGrid) {
			TStringGrid *gp = AssoStrGrid;
			//垂直スクロールバー
			if (gp->RowCount>0 && gp->ClientHeight>0) {
				int grid_hi = gp->ClientHeight;
				ScrPage = std::max(gp->VisibleRowCount, 1);
				if (gp->RowCount > ScrPage) {
					double r = 1.0 * grid_hi / get_GridTotalHeight();
					int knob_hi = std::min(std::max((int)(grid_hi * r), KnobWidth), grid_hi);
					ScrKnobRectV = Rect(0, 0, ScrPaintBoxV->Width, knob_hi);
					ScrKnobMaxY  = std::max(grid_hi - knob_hi - 1, 0);
					int min_top = gp->FixedRows;
					int max_top = std::max(gp->RowCount - ScrPage, min_top + 1);
					int yp = std::max(std::min((int)(1.0 * (gp->TopRow - min_top) /
						(max_top - min_top) * ScrKnobMaxY), ScrKnobMaxY), 0);
					ScrKnobRectV.Location = Point(0, yp);
					ScrPanelV->Visible = true;
					ScrPaintBoxV->Invalidate();
				}
				else {
					ScrPanelV->Visible = false;
				}
			}
			else {
				ScrPanelV->Visible = false;
			}

			//水平スクロールバー
			if (ScrPanelH && ScrPaintBoxH) {
				int hscr_wd = ParentPanel->ClientWidth - KnobWidth;
				if (gp->ColCount>gp->VisibleColCount && gp->ClientWidth>0 && hscr_wd>0) {
					double r = 1.0 * gp->ClientWidth / get_GridTotalWidth();
					int knob_wd = std::min(std::max((int)(hscr_wd * r), std::max(KnobWidth - 2, 1)), hscr_wd);
					ScrKnobRectH = Rect(0, 0, knob_wd, ScrPaintBoxH->Height);
					ScrKnobMaxX  = std::max(hscr_wd - knob_wd - 1, 0);
					ScrKnobRectH.Location = Point(GetKnobPosH(), 0);
					ScrPanelH->Visible = true;
					ScrPaintBoxH->Invalidate();
				}
				else {
					ScrPanelH->Visible = false;
				}

				//グリッドの高さ調整
				gp->Height = ParentPanel->ClientHeight + (ScrPanelH->Visible? (s_hi - ScrPanelH->Height + 1) : 0);
			}
		}
		//スクロールバー
		else if (AssoScrollBar) {
			TScrollBar *bp = AssoScrollBar;
			//垂直スクロールバー
			int scr_range = bp->Max - bp->Min;
			if (scr_range>0 && ScrPanelV->ClientHeight>0) {
				ScrPage = (int)bp->LargeChange;
				if (scr_range>ScrPage) {
					int scr_hi = ScrPanelV->ClientHeight;
					double r = 1.0 * ScrPage / scr_range;
					int knob_hi = std::min(std::max((int)(scr_hi * r), KnobWidth), scr_hi);
					ScrKnobRectV = Rect(0, 0, ScrPaintBoxV->Width, knob_hi);
					ScrKnobMaxY  = std::max(scr_hi - knob_hi - 1, 0);
					int max_pos = std::max(bp->Max - ScrPage, bp->Min + 1);
					int yp = std::max(std::min((int)(1.0 * (bp->Position - bp->Min) /
						(max_pos - bp->Min) * ScrKnobMaxY), ScrKnobMaxY), 0);
					ScrKnobRectV.Location = Point(0, yp);
					ScrPanelV->Visible = true;
					ScrPaintBoxV->Invalidate();
				}
				else {
					ScrPanelV->Visible = false;
				}
			}
			else {
				ScrPanelV->Visible = false;
			}
		}
		else {
			ScrPanelV->Visible = false;
		}
	}
	else {
		ScrPanelV->Visible = false;
		if (ScrPanelH) ScrPanelH->Visible = false;
	}

	VisibleV = ScrPanelV->Visible;
	VisibleH = (ScrPanelH && ScrPanelH->Visible);
}

//---------------------------------------------------------------------------
//描画
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::ScrPaintBoxPaint(TObject *Sender)
{
	if (ScrPanelV->Visible || (ScrPanelH && ScrPanelH->Visible)) {
		TPaintBox *pp = (TPaintBox *)Sender;
		if (!pp || pp->ClientWidth<=0 || pp->ClientHeight<=0) return;
		TCanvas *cv = pp->Canvas;

		//背景
		cv->Brush->Color = Color;
		cv->FillRect(pp->ClientRect);

		//つまみ
		TRect rc = (pp->Tag==USCRPNL_SCRTYPE_H)? ScrKnobRectH : ScrKnobRectV;
		Graphics::TBitmap *bp = (pp->Tag==USCRPNL_SCRTYPE_H)? KnobImgBuffH : KnobImgBuffV;
		if (bp && !bp->Empty) {
			InflateRect(rc, -1, -1);
			if (pp->Tag==USCRPNL_SCRTYPE_H) rc.Right += 1; else rc.Bottom += 1;
			cv->StretchDraw(rc, bp);
		}
		else {
			cv->Brush->Style = bsSolid;
			cv->Brush->Color = (ScrCatchKnob && ScrCatchTag==pp->Tag && KnobActColor!=Graphics::clNone)? KnobActColor : KnobColor;
			if (KnobBdrColor==Graphics::clNone) {
				InflateRect(rc, -1, -1);
				if (pp->Tag==USCRPNL_SCRTYPE_H) rc.Right += 1; else rc.Bottom += 1;
				cv->FillRect(rc);
			}
			else {
				if (pp->Tag==USCRPNL_SCRTYPE_H) {
					InflateRect(rc, 0, -2);  rc.Left += 1;
				}
				else {
					InflateRect(rc, -2, 0);  rc.Top += 1;
				}
				cv->FillRect(rc);

				//輪郭
				cv->Pen->Style = psSolid;
				cv->Pen->Width = 1;
				cv->Pen->Color = KnobBdrColor;
				cv->MoveTo(rc.Left,		rc.Top - 1);	cv->LineTo(rc.Right, 	rc.Top - 1);
				cv->MoveTo(rc.Left - 1, rc.Top);		cv->LineTo(rc.Left - 1,	rc.Bottom);
				cv->MoveTo(rc.Left, 	rc.Bottom);		cv->LineTo(rc.Right,	rc.Bottom);
				cv->MoveTo(rc.Right, 	rc.Top);		cv->LineTo(rc.Right,	rc.Bottom);
			}
		}

		//位置表示
		bool has_hit = (HitLineColor!=Graphics::clNone && HitLines->Count>1);
		bool has_sel = (SelLineColor!=Graphics::clNone && SelLines->Count>1);
		if (pp->Tag==USCRPNL_SCRTYPE_V && (has_hit || has_sel)) {
			BLENDFUNCTION blend_f;
			blend_f.BlendOp 			= AC_SRC_OVER;
			blend_f.BlendFlags			= 0;
			blend_f.AlphaFormat 		= 0;
			blend_f.SourceConstantAlpha = (BYTE)std::max(std::min(PosLineAlpha, 255), 0);

			auto bp_l = std::make_unique<Graphics::TBitmap>();
			int w = pp->ClientWidth;
			bp_l->SetSize(w, 1);
			bp_l->Canvas->Brush->Style = bsSolid;

			//ヒット位置
			if (has_hit) {
				int max_n = (int)(NativeInt)HitLines->Objects[0];	//総行数
				if (max_n>0) {
					bp_l->Canvas->Brush->Color = HitLineColor;
					bp_l->Canvas->FillRect(TRect(0, 0, w, 1));

					const int h = pp->ClientHeight;
					const int mark_hi = std::min(h, std::max(ScaledInt(2, ParentPanel), 1));
					int band_top = -1;
					int band_bottom = -1;
					// HitLines is sorted by line index; merge markers before blending.
					for (int i=1; i<HitLines->Count; i++) {
						const int n = (int)(NativeInt)HitLines->Objects[i];
						if (n<0 || n>=max_n) continue;
						const int y = (int)((__int64)n * h / max_n);
						const int top = std::max(0, std::min(y - mark_hi/2, h-mark_hi));
						const int bottom = top + mark_hi;
						if (band_top<0) {
							band_top = top;
							band_bottom = bottom;
						}
						else if (top<=band_bottom) {
							band_bottom = std::max(band_bottom, bottom);
						}
						else {
							::AlphaBlend(cv->Handle, 0, band_top, w, band_bottom-band_top,
								bp_l->Canvas->Handle, 0, 0, w, 1, blend_f);
							band_top = top;
							band_bottom = bottom;
						}
					}
					if (band_top>=0) {
						::AlphaBlend(cv->Handle, 0, band_top, w, band_bottom-band_top,
							bp_l->Canvas->Handle, 0, 0, w, 1, blend_f);
					}
				}
			}

			//選択位置
			if (has_sel) {
				int max_n = (int)(NativeInt)SelLines->Objects[0];	//総行数
				if (max_n>0) {
					bp_l->Canvas->Brush->Color = SelLineColor;
					bp_l->Canvas->FillRect(TRect(0, 0, w, 1));

					const int h = pp->ClientHeight;
					const int min_hi = std::min(h, std::max(ScaledInt(2, ParentPanel), 1));
					int band_top = -1;
					int band_bottom = -1;
					// SelLines is sorted by item index; blend overlapping bands only once.
					for (int i=1; i<SelLines->Count; i++) {
						const int n = (int)(NativeInt)SelLines->Objects[i];
						if (n<0 || n>=max_n) continue;
						int top = (int)((__int64)n * h / max_n);
						int bottom = (int)(((__int64)n + 1) * h / max_n);
						// Show the item range, with a DPI-scaled minimum height.
						if (bottom-top<min_hi) {
							top -= (min_hi - (bottom-top)) / 2;
							top = std::max(0, std::min(top, h-min_hi));
							bottom = top + min_hi;
						}
						if (band_top<0) {
							band_top = top;
							band_bottom = bottom;
						}
						else if (top<=band_bottom) {
							band_bottom = std::max(band_bottom, bottom);
						}
						else {
							::AlphaBlend(cv->Handle, 0, band_top, w, band_bottom-band_top,
								bp_l->Canvas->Handle, 0, 0, w, 1, blend_f);
							band_top = top;
							band_bottom = bottom;
						}
					}
					if (band_top>=0) {
						::AlphaBlend(cv->Handle, 0, band_top, w, band_bottom-band_top,
							bp_l->Canvas->Handle, 0, 0, w, 1, blend_f);
					}
				}
			}
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::Repaint()
{
	//垂直スクロールバー
	if (ScrPanelV->Visible && ScrKnobRectV.Height()>0) {
		int yp = -1;
		//リストボックス
		if (AssoListBox && AssoListBox->Count>0) {
			int max_top = std::max(AssoListBox->Count - ScrPage, 1);
			yp = (int)(1.0 * AssoListBox->TopIndex / max_top * ScrKnobMaxY);
		}
		//チェックリストボックス
		else if (AssoChkListBox && AssoChkListBox->Count>0) {
			int max_top = std::max(AssoChkListBox->Count - ScrPage, 1);
			yp = (int)(1.0 * AssoChkListBox->TopIndex / max_top * ScrKnobMaxY);
		}
		//グリッド
		else if (AssoStrGrid && AssoStrGrid->RowCount>0) {
			int min_top = AssoStrGrid->FixedRows;
			int max_top = std::max(AssoStrGrid->RowCount - ScrPage, min_top + 1);
			yp = (int)(1.0 * (AssoStrGrid->TopRow - min_top) /
				(max_top - min_top) * ScrKnobMaxY);
		}
		//スクロールバー
		else if (AssoScrollBar && AssoScrollBar->Max>AssoScrollBar->Min) {
			int max_pos = std::max(AssoScrollBar->Max - ScrPage, AssoScrollBar->Min + 1);
			double r = 1.0 * (AssoScrollBar->Position - AssoScrollBar->Min) /
				(max_pos - AssoScrollBar->Min);
			yp = (int)(r * ScrKnobMaxY);
		}
	
		if (yp>=0) {
			ScrKnobRectV.Location = Point(0, std::min(yp, ScrKnobMaxY));
			ScrPaintBoxV->Repaint();
		}
	}

	//水平スクロールバー
	if (ScrPanelH && ScrPaintBoxH && ScrPanelH->Visible && ScrKnobRectH.Width()>0) {
		if ((AssoListBox && AssoListBox->Count>0) || (AssoStrGrid && AssoStrGrid->RowCount>0)) {
			ScrKnobRectH.Location = Point(GetKnobPosH(), 0);
			ScrPaintBoxH->Repaint();
		}
	}
}

//---------------------------------------------------------------------------
//マウス操作
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::ScrPaintBoxMouseDown(TObject *Sender, TMouseButton Button, TShiftState Shift, int X, int Y)
{
	if (Button==mbLeft) {
		TPaintBox *pp = (TPaintBox *)Sender;
		TRect rc = (pp->Tag==USCRPNL_SCRTYPE_H)? ScrKnobRectH : ScrKnobRectV;
		ScrCatchKnob = rc.PtInRect(Point(X, Y));
		ScrCatchTag  = pp->Tag;
		//ノブ移動開始
		if (ScrCatchKnob) {
			if (pp->Tag==USCRPNL_SCRTYPE_V)
				ScrCatchYp = Y - rc.Top;
			else
				ScrCatchXp = X - rc.Left;
		}
		//前後ページ
		else {
			//リストボックス
			if (AssoListBox) {
				TListBox *lp = AssoListBox;
				//垂直スクロールバー
				if (pp->Tag==USCRPNL_SCRTYPE_V) {
					if (Y<rc.Top)
						lp->TopIndex = std::max(lp->TopIndex - ScrPage, 0);
					else if (Y>rc.Bottom)
						lp->TopIndex = lp->TopIndex + ScrPage;
				}
				//水平スクロールバー
				else {
					if (X<rc.Left) {
						lp->Perform(WM_HSCROLL, MAKEWPARAM(SB_PAGELEFT,  0), (NativeInt)0);
						lp->Perform(WM_HSCROLL, MAKEWPARAM(SB_ENDSCROLL, 0), (NativeInt)0);
					}
					else if (X>rc.Right) {
						lp->Perform(WM_HSCROLL, MAKEWPARAM(SB_PAGERIGHT, 0), (NativeInt)0);
						lp->Perform(WM_HSCROLL, MAKEWPARAM(SB_ENDSCROLL, 0), (NativeInt)0);
					}
				}
			}
			//チェックリストボックス
			else if (AssoChkListBox) {
				TCheckListBox *lp = AssoChkListBox;
				//垂直スクロールバー
				if (pp->Tag==USCRPNL_SCRTYPE_V) {
					if (Y<rc.Top)
						lp->TopIndex = std::max(lp->TopIndex - ScrPage, 0);
					else if (Y>rc.Bottom)
						lp->TopIndex = lp->TopIndex + ScrPage;
				}
			}
			//グリッド
			else if (AssoStrGrid) {
				TStringGrid *gp = AssoStrGrid;
				//垂直スクロールバー
				if (pp->Tag==USCRPNL_SCRTYPE_V) {
					if (Y<rc.Top)
						gp->TopRow = std::max(gp->TopRow - ScrPage, gp->FixedRows);
					else if (Y>rc.Bottom)
						gp->TopRow = gp->TopRow + ScrPage;
				}
				//水平スクロールバー
				else {
					if (X<rc.Left) {
						gp->Perform(WM_HSCROLL, MAKEWPARAM(SB_PAGELEFT,  0), (NativeInt)0);
						gp->Perform(WM_HSCROLL, MAKEWPARAM(SB_ENDSCROLL, 0), (NativeInt)0);
					}
					else if (X>rc.Right) {
						gp->Perform(WM_HSCROLL, MAKEWPARAM(SB_PAGERIGHT, 0), (NativeInt)0);
						gp->Perform(WM_HSCROLL, MAKEWPARAM(SB_ENDSCROLL, 0), (NativeInt)0);
					}
				}
			}
			//スクロールバー
			else if (AssoScrollBar) {
				if (Y<rc.Top)
					AssoScrollBar->Position = std::max(AssoScrollBar->Position - ScrPage, AssoScrollBar->Min);
				else if (Y>rc.Bottom)
					AssoScrollBar->Position = std::min(AssoScrollBar->Position + ScrPage,
						std::max(AssoScrollBar->Max - ScrPage, AssoScrollBar->Min));
			}
		}

		Repaint();
	}
}
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::ScrPaintBoxMouseMove(TObject *Sender, TShiftState Shift, int X, int Y)
{
	if (ScrCatchKnob) {
		TPaintBox *pp = (TPaintBox *)Sender;
		//垂直スクロールバー
		if (pp->Tag==USCRPNL_SCRTYPE_V) {
			int yp = std::min(std::max(Y - ScrCatchYp, 0), ScrKnobMaxY);
			ScrKnobRectV.Location = Point(0, yp);
			pp->Repaint();

			//リストボックス
			if (AssoListBox) {
				int max_top = std::max(AssoListBox->Count - ScrPage, 0);
				if (ScrKnobMaxY>0)
					AssoListBox->TopIndex = (int)(1.0 * yp / ScrKnobMaxY * max_top);

				if (Flag & (USCRPNL_FLAG_FL|USCRPNL_FLAG_GL)) AssoListBox->Perform(WM_NYANFI_USCROLL, 0, (NativeInt)0);

				//カーソルを常に可視領域に
				if (ListCsrVisible && AssoListBox->ItemHeight>0 && AssoListBox->Count>0) {
					if (AssoListBox->ItemIndex < AssoListBox->TopIndex)
						AssoListBox->ItemIndex = AssoListBox->TopIndex;
					else {
						int idx_btm = AssoListBox->TopIndex + AssoListBox->ClientHeight/AssoListBox->ItemHeight - 1;
						idx_btm = std::max(std::min(idx_btm, AssoListBox->Count - 1), 0);
						if (AssoListBox->ItemIndex > idx_btm) AssoListBox->ItemIndex = idx_btm;
					}
				}
			}
			//チェックリストボックス
			else if (AssoChkListBox) {
				int max_top = std::max(AssoChkListBox->Count - ScrPage, 0);
				if (ScrKnobMaxY>0)
					AssoChkListBox->TopIndex = (int)(1.0 * yp / ScrKnobMaxY * max_top);

				if (Flag & (USCRPNL_FLAG_FL|USCRPNL_FLAG_GL)) AssoChkListBox->Perform(WM_NYANFI_USCROLL, 0, (NativeInt)0);

				//カーソルを常に可視領域に
				if (ListCsrVisible && AssoChkListBox->ItemHeight>0 && AssoChkListBox->Count>0) {
					if (AssoChkListBox->ItemIndex < AssoChkListBox->TopIndex) {
						AssoChkListBox->ItemIndex = AssoChkListBox->TopIndex;
					}
					else {
						int idx_btm = AssoChkListBox->TopIndex + AssoChkListBox->ClientHeight/AssoChkListBox->ItemHeight - 1;
						idx_btm = std::max(std::min(idx_btm, AssoChkListBox->Count - 1), 0);
						if (AssoChkListBox->ItemIndex > idx_btm) AssoChkListBox->ItemIndex = idx_btm;
					}
				}
			}
			//グリッド
			else if (AssoStrGrid) {
				set_GridTopRow(yp);
			}
			//スクロールバー
			else if (AssoScrollBar) {
				int max_pos = std::max(AssoScrollBar->Max - ScrPage, AssoScrollBar->Min);
				if (ScrKnobMaxY>0)
					AssoScrollBar->Position = AssoScrollBar->Min +
						(int)(1.0 * yp / ScrKnobMaxY * (max_pos - AssoScrollBar->Min));
			}
		}
		//水平スクロールバー
		else {
			if (ScrPaintBoxH && (AssoListBox || AssoStrGrid) && ScrKnobMaxX>0) {
				int xp = std::min(std::max(X - ScrCatchXp, 0), ScrKnobMaxX);
				ScrKnobRectH.Location = Point(xp, 0);
				ScrPaintBoxH->Repaint();

				//リストボックス
				if (AssoListBox) {
					int scr_p = (int)(1.0 * xp / ScrKnobMaxX * AssoListBox->ScrollWidth);
					AssoListBox->Perform(WM_HSCROLL, MAKEWPARAM(SB_THUMBPOSITION, scr_p), (NativeInt)0);
					AssoListBox->Perform(WM_HSCROLL, MAKEWPARAM(SB_ENDSCROLL, 0), (NativeInt)0);
				}
				//グリッド
				else if (AssoStrGrid && AssoStrGrid->ColCount>0) {
					set_GridLefCol(xp);
				}
			}
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::ScrPaintBoxMouseUp(TObject *Sender, TMouseButton Button, TShiftState Shift, int X, int Y)
{
	TPaintBox *pp = (TPaintBox *)Sender;
	ScrCatchKnob = false;
	Repaint();

	//右クリックイベント
	if (Button==mbRight && OnRButtonUp && pp->Tag==USCRPNL_SCRTYPE_V) OnRButtonUp(Sender, Button, Shift, X, Y);
}

//---------------------------------------------------------------------------
//コーナーパネルの設定
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::SetRBCornerPanel(TPanel *pp)
{
	if (!pp || !ParentPanel) return;
	pp->Left = ParentPanel->ClientWidth  - pp->Width  - (VisibleV? KnobWidth : 0);
	pp->Top  = ParentPanel->ClientHeight - pp->Height - (VisibleH? KnobWidth : 0);
	pp->BringToFront();
}

//---------------------------------------------------------------------------
//検索語が変化したか?
//  変化した場合 HitLines を初期化
//  先頭項目 = 検索語 [TAB] オプションなど
//---------------------------------------------------------------------------
bool __fastcall UsrScrollPanel::KeyWordChanged(
	UnicodeString kwd,	//検索語
	int  max_cnt,		//最大行数
	bool case_sw,		//大小文字を区別	(default = false)
	bool word_sw,		//単語単位			(default = false)
	int  code_page)		//バイナリ・コードページ	(default = 0)
{
	if (HitLineColor==Graphics::clNone) {
		HitLines->Clear();
		return false;
	}

	UnicodeString lst_stt = (HitLines->Count>0)? HitLines->Strings[0] : EmptyStr;
	int           lst_cnt = (HitLines->Count>0)? (int)(NativeInt)HitLines->Objects[0] : 0;
	UnicodeString new_stt = kwd;
	if (!kwd.IsEmpty()) new_stt.cat_sprintf(L"\t%u:%u:%d", (case_sw? 1 : 0), (word_sw? 1 : 0), code_page);

	bool ret = false;
	if (new_stt.IsEmpty() || max_cnt==0 || !SameStr(new_stt, lst_stt) || max_cnt!=lst_cnt) {
		HitLines->Clear();
		if (!new_stt.IsEmpty() && max_cnt>0) {
			HitLines->AddObject(new_stt, (TObject *)(NativeInt)max_cnt);
			ret = true;
		}
	}
	return ret;
}
//---------------------------------------------------------------------------
//ヒット行を追加
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::AddHitLine(int n)
{
	HitLines->AddObject(EmptyStr, (TObject *)(NativeInt)n);
}
//---------------------------------------------------------------------------
//ヒット行をクリア
//---------------------------------------------------------------------------
void __fastcall UsrScrollPanel::ClearHitLine()
{
	HitLines->Clear();
	Repaint();
}
//---------------------------------------------------------------------------
