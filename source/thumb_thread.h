/**
 * @file thumb_thread.h
 * @brief サムネイル取得スレッド
 */
//---------------------------------------------------------------------------
#ifndef ThumbnailThreadH
#define ThumbnailThreadH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <Vcl.Graphics.hpp>
#include <memory>

struct ThumbnailListDeleter
{
	void operator()(TStringList *list) const;
};

//---------------------------------------------------------------------------
/**
 * @brief サムネイル取得スレッド
 */
class TThumbnailThread : public TThread
{
private:
	std::unique_ptr<TMultiReadExclusiveWriteSynchronizer> TaskRWLock;
	std::unique_ptr<TStringList, ThumbnailListDeleter> ThumbnailListOwner;

	//スレッドセーフを考慮したプロパティ
	bool FReqClear;
	bool __fastcall GetReqClear();
	void __fastcall SetReqClear(bool Value);

	bool FReqStart;
	bool __fastcall GetReqStart();
	void __fastcall SetReqStart(bool Value);

	bool FReqMake;
	bool __fastcall GetReqMake();
	void __fastcall SetReqMake(bool Value);

	bool __fastcall GetIsEmpty();

	int __fastcall GetCount();

	void __fastcall Execute();

public:
	HWND CallbackWnd;

	__property bool ReqClear = {read = GetReqClear, write = SetReqClear};	//!< リストのクリア要求
	__property bool ReqStart = {read = GetReqStart, write = SetReqStart};	//!< 取得スタート要求
	__property bool ReqMake  = {read = GetReqMake,  write = SetReqMake};	//!< 個別作成要求
	__property bool IsEmpty  = {read = GetIsEmpty};							//!< サムネイルリストの再構築が必要
	__property int  Count    = {read = GetCount};							//!< リスト項目数

	int MakeIndex;
	int StartIndex;

	TStringList *ThumbnailList;	//!< ThumbnailListOwner が所有するリストへの非所有ポインタ
	UnicodeString __fastcall GetListItem(int idx);
	void __fastcall SetListItem(int idx, UnicodeString s);
	Graphics::TBitmap* __fastcall GetListBitmap(int idx);
	Graphics::TBitmap* __fastcall GetListBitmap(UnicodeString fnam);

	/**
	 * @brief コンストラクタ
	 * @param CreateSuspended 
	 */
	__fastcall TThumbnailThread(bool CreateSuspended);

	bool __fastcall FitSize(int *wd, int *hi);
	void __fastcall MakeThumbnail(int idx);
};
//---------------------------------------------------------------------------
#endif
