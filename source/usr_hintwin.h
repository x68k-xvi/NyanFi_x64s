/**
 * @file usr_hintwin.h
 * @brief ヒントウィンドウ
 */
//---------------------------------------------------------------------------
#ifndef UsrHintWinH
#define UsrHintWinH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <Vcl.Controls.hpp>

//---------------------------------------------------------------------------
/**
 * @brief ヒントウィンドウ
 * 
 * 背景色変更のためにサブクラス化
 */
class UsrHintWindow : public THintWindow
{
protected:
	void __fastcall Paint(void) override;

public:
	__fastcall UsrHintWindow(TComponent* AOwner) override : THintWindow(AOwner) {}
	__fastcall ~UsrHintWindow() override = default;
	TRect __fastcall CalcHintRect(int max_w, const UnicodeString msg,
		TCustomData data) override;

	void __fastcall ActivateHintEx(UnicodeString msg, int max_w, int min_w,
		TControl *cp, TColor bg_col);

	void __fastcall ShowMsgHint(UnicodeString msg, TWinControl *cp, TColor bg_col);
};
//---------------------------------------------------------------------------
#endif
