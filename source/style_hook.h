/**
 * @file style_hook.h
 * @brief スタイル・フック
 */
//---------------------------------------------------------------------------
#ifndef StyleHookH
#define StyleHookH

#include <Vcl.StdCtrls.hpp>

//---------------------------------------------------------------------------
/**
 * @brief スタイル・フック
 * @details TEdit/TMaskEdit/TLabeledEdit 用のスタイル・フックです。@n
 * 背景色に Color を適用します(システム色の場合はスタイル用に変換)。
 */
class TEditStyleHookColor : public TEditStyleHook
{
	typedef TEditStyleHook inherited;

private:
	void __fastcall UpdateColors();

protected:
	void __fastcall WndProc(TMessage &Message) override;

public:
	__fastcall TEditStyleHookColor(TWinControl *AControl) override;
	__fastcall ~TEditStyleHookColor() override = default;
};
//---------------------------------------------------------------------------
#endif
