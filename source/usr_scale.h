/**
 * @file usr_scale.h
 * @brief スケーリング処理
 */
//----------------------------------------------------------------------//
#ifndef UsrScaleH
#define UsrScaleH

//---------------------------------------------------------------------------
#include <Vcl.ComCtrls.hpp>
#include <Vcl.CheckLst.hpp>
#include <Vcl.Grids.hpp>
#include <limits>

//---------------------------------------------------------------------------
#define DEFAULT_PPI	96	//!< デフォルト(100\%時)のPPI値

//---------------------------------------------------------------------------
/** @brief PPI値を有効範囲へ正規化 */
inline int NormalizePPI(int ppi)
{
	return (ppi>0)? ppi : DEFAULT_PPI;
}

//---------------------------------------------------------------------------
/** @brief オーバーフローしない整数倍率計算 */
inline int ScaleMulDiv(int value, int numerator, int denominator)
{
	if (denominator==0) return value;
	if (value==0 || numerator==denominator) return value;

	__int64 product = static_cast<__int64>(value) * numerator;
	__int64 divisor = denominator;
	if (divisor<0) {
		product = -product;
		divisor = -divisor;
	}
	__int64 half = divisor/2;
	__int64 result = (product>=0)? (product + half)/divisor : (product - half)/divisor;
	if (result>std::numeric_limits<int>::max()) return std::numeric_limits<int>::max();
	if (result<std::numeric_limits<int>::min()) return std::numeric_limits<int>::min();
	return static_cast<int>(result);
}

/**
 * @brief 現在のPPIを取得
 * @param cp 対象コントロール
 * @return int PPI値
 */
inline int GetCurPPI(TControl *cp = nullptr)
{
	if (cp) return NormalizePPI(cp->CurrentPPI);
	auto *active_form = Screen? Screen->ActiveForm : nullptr;
	if (active_form) return NormalizePPI(active_form->CurrentPPI);
	auto *main_form = Application? Application->MainForm : nullptr;
	if (main_form) return NormalizePPI(main_form->CurrentPPI);
	return DEFAULT_PPI;
}

//----------------------------------------------------------------------
/** @brief 自身のフォームでスケーリングされた整数値を取得 */
#define SCALED_THIS(n)		ScaleMulDiv((n), NormalizePPI(CurrentPPI), DEFAULT_PPI)

/** @brief 自身のフォームでスケーリングされる前(100\%時)の整数値を取得 */
#define UNSCALED_THIS(n)	ScaleMulDiv((n), DEFAULT_PPI, NormalizePPI(CurrentPPI))

/** @brief メインフォームでスケーリングされた整数値を取得 */
#define SCALED_MAIN(n)		ScaleMulDiv((n), GetCurPPI((Application)? Application->MainForm : nullptr), DEFAULT_PPI)

//----------------------------------------------------------------------
/**
 * @brief スケーリングされた整数値を取得
 * @param n 値
 * @param cp 対象コントロール
 * @return int 
 */
inline int ScaledInt(int n, TControl *cp = nullptr)
{
	return ScaleMulDiv(n, GetCurPPI(cp), DEFAULT_PPI);
}
//----------------------------------------------------------------------
/**
 * @brief スケーリングされる前(100\%時)の整数値を取得
 * @param n 値
 * @param cp 対象コントロール
 * @return int 
 */
inline int UnscaledInt(int n, TControl *cp = nullptr)
{
	return ScaleMulDiv(n, DEFAULT_PPI, GetCurPPI(cp));
}

//----------------------------------------------------------------------
/**
 * @brief システム・メトリックの取得
 * @param idx 
 * @param ppi 
 * @return int 
 */
inline int get_SysMetricsForPPI(int idx, int ppi)
{
	ppi = NormalizePPI(ppi);
	if (IsWindows10OrGreater())
		return GetSystemMetricsForDpi(idx, ppi);
	else
		return GetSystemMetrics(idx);
}

//---------------------------------------------------------------------------
/**
 * @brief 指定フォントの描画高を取得
 * @param font フォント
 * @param mgn マージン
 * @param min_mgn 最小マージン
 * @return int 描画高
 */
int get_FontHeightMgn(TFont *font, int mgn = 0, int min_mgn = 2);

/**
 * @brief 指定フォントの描画高を取得
 * @param font フォント
 * @param mgn マージン(100\%時の値、スケーリングされて適用)
 * @param min_mgn 最小マージン(100\%時の値、スケーリングされて適用)
 * @return int 描画高
 */
int get_FontHeightMgnS(TFont *font, int mgn = 0, int min_mgn = 2);

/**
 * @brief スケーリングされたフォントを割り当てる
 * @param s_font 割当先のフォント
 * @param font 割り当てるフォント
 * @param cp PPIを取得するコントロール
 * @param size サイズ
 * @param col 文字色
 */
void AssignScaledFont(TFont *s_font, TFont *font, TControl *cp, int size = 0, TColor col = Graphics::clNone);

/**
 * @brief コントロールにスケーリングされたフォントを設定
 * @param cp 対象コントロール
 * @param font フォント
 */
void AssignScaledFont(TWinControl *cp, TFont *font = nullptr);

/**
 * @brief TLabel にスケーリングされたフォントを設定
 * @param lp 対象ラベル
 * @param font フォント
 */
void AssignScaledFont(TLabel *lp, TFont *font = nullptr);

/**
 * @brief TPaintBox にスケーリングされたフォントを設定
 * @param pp 対象ペイントボックス
 * @param font フォント
 */
void AssignScaledFont(TPaintBox *pp, TFont *font = nullptr);

/**
 * @brief サイズからスケーリングされたフォント高を取得
 * @param sz サイズ
 * @param cp 対象コントロール
 * @return int フォント高
 */
int  ScaledFontHeight(int sz, TControl *cp);

//---------------------------------------------------------------------------
#endif

