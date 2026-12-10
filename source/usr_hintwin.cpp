//----------------------------------------------------------------------//
// ヒントウィンドウ														//
//  背景色変更のためにサブクラス化										//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "usr_scale.h"
#include "usr_hintwin.h"

//---------------------------------------------------------------------------
namespace {

/** @brief 空行を除いて 1 行だけなら、その行を返す */
bool get_SingleNonEmptyLine(const UnicodeString &text, UnicodeString &line)
{
	line = EmptyStr;
	const int length = text.Length();
	int start = 1;
	for (int i=1; i<=length + 1; i++) {
		if (i<=length && text[i]!=L'\r' && text[i]!=L'\n') continue;
		if (i>start) {
			if (!line.IsEmpty()) return false;
			line = text.SubString(start, i - start);
		}
		start = i + 1;
	}
	return !line.IsEmpty();
}

} // namespace

//---------------------------------------------------------------------------
TRect __fastcall UsrHintWindow::CalcHintRect(
	int max_w,
	const UnicodeString msg,
	TCustomData data)
{
	(void)data;
	if (max_w<1) max_w = 1;

	Canvas->Font->Assign(Font);
	TRect rc(0, 0, max_w, 0);
	UINT fmt = DT_CALCRECT | DT_LEFT | DT_WORDBREAK | DT_NOPREFIX
		| DrawTextBiDiModeFlagsReadingOnly();
	::DrawText(Canvas->Handle, msg.c_str(), -1, &rc, fmt);
	rc.Right += 6;
	rc.Bottom += 2;
	return rc;
}

//---------------------------------------------------------------------------
void __fastcall UsrHintWindow::Paint(void)
{
	Canvas->Font->Assign(Font);
	Canvas->Brush->Color = Brush->Color;
	Canvas->FillRect(ClientRect);
	if (!Caption.IsEmpty()) {
		UnicodeString tbuf;
		const bool single_line = get_SingleNonEmptyLine(Caption, tbuf);

		TRect rc = ClientRect;
		InflateRect(rc, -4, -2);
		if (rc.Width()<=0 || rc.Height()<=0) return;

		UINT fmt = ((single_line && Canvas->TextWidth(tbuf)<rc.Width())? DT_CENTER : DT_WORDBREAK)
			| DT_NOPREFIX | DrawTextBiDiModeFlagsReadingOnly();
		::DrawText(Canvas->Handle, Caption.c_str(), -1, &rc, fmt);
	}
}

//---------------------------------------------------------------------------
void __fastcall UsrHintWindow::ActivateHintEx(
	UnicodeString msg,	//メッセージ
	int max_w,			//最大幅
	int min_w,			//最小幅
	TControl *cp,		//基準コントロール
	TColor bg_col)		//背景色
{
	if (msg.IsEmpty() || !cp) return;

	max_w = ScaledInt(max_w, cp);
	min_w = ScaledInt(min_w, cp);
	if (max_w<1) max_w = 1;
	if (min_w<0) min_w = 0;
	if (min_w>max_w) min_w = max_w;

	TRect rc = CalcHintRect(max_w, msg, NULL);
	rc.Right += ScaledInt(8, cp);
	if (rc.Width()<min_w) rc.SetWidth(min_w);

	TPoint p = cp->ClientToScreen(cp->ClientRect.CenteredRect(rc).Location);
	rc.Offset(p.x, p.y);
	Vcl::Forms::TMonitor *monitor = Screen->MonitorFromPoint(
		cp->ClientToScreen(Point(0, 0)), mdNearest);
	if (monitor) {
		TRect work = monitor->WorkareaRect;
		if (rc.Right>work.Right) rc.Offset(work.Right - rc.Right, 0);
		if (rc.Left<work.Left) rc.Offset(work.Left - rc.Left, 0);
		if (rc.Bottom + 4>work.Bottom) rc.Offset(0, work.Bottom - rc.Bottom - 4);
		if (rc.Top<work.Top) rc.Offset(0, work.Top - rc.Top);
	}

	Brush->Color = bg_col;
	ActivateHint(rc, msg);
	Repaint();
}
//---------------------------------------------------------------------------
void __fastcall UsrHintWindow::ShowMsgHint(UnicodeString msg, TWinControl *cp, TColor bg_col)
{
	if (msg.IsEmpty()) return;
	if (!cp) cp = Screen->ActiveControl;
	if (!cp) return;
	ActivateHintEx(L"\r\n" + msg + L"\r\n", 480, 240, cp, bg_col);
}
//---------------------------------------------------------------------------
