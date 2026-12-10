//----------------------------------------------------------------------//
// TEdit/TMaskEdit/TLabeledEdit のスタイル・フック						//
// 背景色に Color を使用(システム色の場合はスタイル用に変換)			//
//----------------------------------------------------------------------//
#include "style_hook.h"

#include <Vcl.ExtCtrls.hpp>
#include <Vcl.Mask.hpp>
#include <Vcl.Styles.hpp>

//---------------------------------------------------------------------------
__fastcall TEditStyleHookColor::TEditStyleHookColor(TWinControl *AControl)
	: TEditStyleHook(AControl)
{
	UpdateColors();
}
//---------------------------------------------------------------------------
void __fastcall TEditStyleHookColor::UpdateColors()
{
	if (!Control || !Brush) return;

	auto *style = StyleServices();
	if (!style) return;

	if (!Control->Enabled) {
		Brush->Color = style->GetStyleColor(scEditDisabled);
		FontColor = style->GetSystemColor(clGrayText);
		return;
	}

	TColor bg;

	if (Control->InheritsFrom(__classid(TEdit))) {
		bg = static_cast<TEdit *>(Control)->Color;
	}
	else if (Control->InheritsFrom(__classid(TMaskEdit))) {
		bg = static_cast<TMaskEdit *>(Control)->Color;
	}
	else if (Control->InheritsFrom(__classid(TLabeledEdit))) {
		bg = static_cast<TLabeledEdit *>(Control)->Color;
	}
	else {
		return;
	}

	if (static_cast<int>(bg)<0) bg = style->GetSystemColor(bg);
	Brush->Color = bg;
	FontColor = style->GetSystemColor(clWindowText);
}
//---------------------------------------------------------------------------
void __fastcall TEditStyleHookColor::WndProc(TMessage &Message)
{
	switch (Message.Msg) {
	case CN_CTLCOLOREDIT:
		if (!Message.WParam || !Brush) {
			Handled = false;
			break;
		}
		inherited::WndProc(Message);
		UpdateColors();
		SetTextColor(reinterpret_cast<HDC>(Message.WParam), ColorToRGB(FontColor));
		SetBkColor(reinterpret_cast<HDC>(Message.WParam), ColorToRGB(Brush->Color));
		Message.Result = reinterpret_cast<LRESULT>(Brush->Handle);
		Handled = true;
		break;
	case CM_ENABLEDCHANGED:
	case CM_COLORCHANGED:
		inherited::WndProc(Message);
		UpdateColors();
		break;
	default:
		inherited::WndProc(Message);
		break;
	}
}
//---------------------------------------------------------------------------
