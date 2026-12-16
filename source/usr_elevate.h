//----------------------------------------------------------------------//
// NyanFi																//
//  管理者権限が必要な操作を、一時的に昇格して実行する					//
//  (エクスプローラーと同じ、昇格 COM の IFileOperation を使う)			//
//----------------------------------------------------------------------//
#ifndef UsrElevateH
#define UsrElevateH

#include <windows.h>
#include <System.Classes.hpp>
#include <System.SysUtils.hpp>
#include <memory>

struct IFileOperation;

//---------------------------------------------------------------------------
/** @brief 管理者として実行中か (UAC が無効な環境や標準ユーザーでの管理者起動を含む) */
bool elev_IsElevated();

/** @brief 昇格の確認を出す対象のエラーか (ERROR_ACCESS_DENIED と、書き込み保護によるもの) */
bool elev_IsDeniedError(DWORD err);

/** @brief 削除の権限がないか (ごみ箱の削除は GetLastError が使えないので、開いて確かめる) */
bool elev_ProbeDeleteDenied(const UnicodeString &path);

/** @brief 昇格の確認の文面 */
UnicodeString elev_AskMsg(const UnicodeString &op, const UnicodeString &path);

/**
 * @brief 昇格の確認を出す (UI スレッド用)
 * @param apply_all 「すべてに適用」が選ばれたか
 * @return mrYes = 管理者として実行 / mrNo = スキップ / mrCancel = 中止
 */
int elev_Ask(const UnicodeString &op, const UnicodeString &path, bool &apply_all);

//---------------------------------------------------------------------------
//UI スレッドでの操作 (名前変更・移動・フォルダ作成)
//  失敗の原因が ERROR_ACCESS_DENIED のときに呼ぶ。確認の画面を出して、昇格して実行する。
//  elev_UiBegin / elev_UiEnd で挟むと、「すべてに適用」と昇格を複数の操作で共有する (UAC は 1 回)。
//  失敗した場合は、SetLastError で原因を残す。
//---------------------------------------------------------------------------
void elev_UiBegin();
void elev_UiEnd();
bool elev_UiRename(const UnicodeString &old_nam, const UnicodeString &new_nam);
bool elev_UiMove(const UnicodeString &old_nam, const UnicodeString &new_nam);
bool elev_UiMakeDir(const UnicodeString &dnam);

/** @brief elev_UiBegin / elev_UiEnd を、ブロックの出入りで呼ぶ */
struct ElevUiScope
{
	ElevUiScope()  { elev_UiBegin(); }
	~ElevUiScope() { elev_UiEnd(); }
	ElevUiScope(const ElevUiScope&) = delete;
	ElevUiScope& operator=(const ElevUiScope&) = delete;
};

//---------------------------------------------------------------------------
/**
 * @brief 昇格した IFileOperation による操作
 *
 * 最初の操作で UAC が表示される。同じオブジェクトで続けて操作すると、UAC は 1 回で済む。
 * 結果は、実際に作成・削除されたかを調べて返す (IFileOperation は項目の失敗を返さないことがあるため)。
 */
class ElevatedOp
{
private:
	IFileOperation *Op;
	HWND Owner;
	DWORD Err;
	bool  UserCanceled;		//UAC で拒否された

	bool Prepare(DWORD flags);
	bool Perform();
	void Release();

public:
	explicit ElevatedOp(HWND owner);
	~ElevatedOp();
	ElevatedOp(const ElevatedOp&) = delete;
	ElevatedOp& operator=(const ElevatedOp&) = delete;

	bool Copy(const UnicodeString &src, const UnicodeString &dst_fnam);		//dst_fnam は、コピー先のフルパス
	bool Move(const UnicodeString &src, const UnicodeString &dst_fnam);
	bool Delete(const UnicodeString &path, bool use_trash);
	bool Rename(const UnicodeString &path, const UnicodeString &new_fnam);	//同じフォルダ内での改名
	bool MakeDir(const UnicodeString &dnam);									//1 階層分

	DWORD GetError() const { return Err; }
	bool  IsCanceled() const { return UserCanceled; }
};
//---------------------------------------------------------------------------
#endif
