/**
 * @file usr_terminal.h
 * @brief 端末ソフトに渡すパラメータの組み立て
 */
//---------------------------------------------------------------------------
#ifndef usr_terminalH
#define usr_terminalH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <System.SysUtils.hpp>

//---------------------------------------------------------------------------
/** @brief 書式に差し込む値 */
struct TerminalValues
{
	UnicodeString Host;		//$H (IPv6 の [ ] は付けない)。$A は IPv6 に [ ] を付ける
	UnicodeString Port;		//$P
	UnicodeString User;		//$U
	UnicodeString Passwd;	//$W
	UnicodeString KeyFile;	//$K
	UnicodeString Name;		//$N
};

//---------------------------------------------------------------------------
/** @brief ひな形 */
struct TerminalPreset
{
	const wchar_t *Name;
	const wchar_t *PrmPass;		//パスワード認証
	const wchar_t *PrmKey;		//鍵認証
};

extern const TerminalPreset TerminalPresets[];
extern const int TerminalPresetCount;

//---------------------------------------------------------------------------
/**
 * @brief 書式を展開する
 * @details "{ }" で囲んだ部分は、中の値が空なら丸ごと省く。"$$" は "$"。
 * 値は必要に応じて引用符で囲む。dbl_quote は値の中の " を "" にする (Tera Term)。
 */
UnicodeString format_TerminalPrm(const UnicodeString &fmt, const TerminalValues &val, bool dbl_quote = false);

//---------------------------------------------------------------------------
#endif
