/**
 * @file imgv_thread.h
 * @brief 画像表示処理スレッド 
 */
//---------------------------------------------------------------------------
#ifndef ImgViewThreadH
#define ImgViewThreadH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <Vcl.Graphics.hpp>
#include <deque>
#include <list>
#include <memory>
#include <vector>

//展開済み画像のキャッシュの上限
#define IMG_CACHE_MAX_COUNT	100
#define IMG_CACHE_MAX_BYTES	(512LL * 1024 * 1024)

//---------------------------------------------------------------------------
/**
 * @brief 画像表示処理スレッド
 * 
 * イメージプレビューおよびイメージビューアの表示処理を行います。@n
 * さまざまな表示処理は、AddRequest メソッドでコマンドを指定することによって実行されます。@n
 * 使用できるコマンドは以下の通りです。@n
 * - CLEAR: 画面クリア
 * - REDRAW: 再描画
 * - RELOAD: リロード
 * - WAIT: 待ち要求
 * - EMPTY: ファイル名をクリア
 * - FILE: 画像ファイルを指定
 * - VIDEO: 動画ファイルを指定
 * - USEBUF: アイコン/フォント/色見本などを指定
 * - FITTED: フィット表示
 * - GRAY: グレースケール表示
 * - GRID: グリッドを表示
 * - ZOOM: ズーム倍率
 * - ROTATION:  回転/反転
 * - EXIFORI: Exifの方向情報
 * - CACHE: 読み込んだ画像をキャッシュするか
 * - PRELOAD: 画像を空き時間に展開してキャッシュする
 * - PRELOADCLEAR: 展開の予定を取り消す
 * - CACHECLEAR: キャッシュを解放する
 *
 */
class TImgViewThread : public TThread
{
private:
	UnicodeString Img_f_name;
	__int64		  Img_f_size;
	TDateTime	  Img_f_time;
	UnicodeString Img_rot_str;		//!< メタファイルの回転・反転処理履歴
	bool ChgPrvCur;					//!< プレビュー上のマウスポインタを変更
	bool Img_checker;				//!< 透過マスクを作成する条件で読み込んだ

	UnicodeString MsgStr;
	bool MsgIsErr;

	TStringList *RequestList;		//!< 処理キュー

	TMultiReadExclusiveWriteSynchronizer *TaskRWLock;

	//スレッドセーフを考慮したプロパティ
	bool FTaskBusy;
	bool __fastcall GetTaskBusy();
	void __fastcall SetTaskBusy(bool Value);
	__property bool TaskBusy = {read = GetTaskBusy,  write = SetTaskBusy};

	//展開済み画像のキャッシュ (このスレッドだけが扱う)
	struct ImgCacheItem {
		UnicodeString Name;
		__int64 Size;
		TDateTime Time;
		__int64 Bytes;
		int Result;		//load_ImageFile の戻り値
		std::unique_ptr<Graphics::TBitmap> Bmp;
		bool MaskDone;	//透過度を取得済み
		std::unique_ptr<Graphics::TBitmap> Mask;	//透過度 (不透明なら持たない)
	};
	std::list<ImgCacheItem> Cache;				//先頭が最後に使ったもの
	__int64 CacheBytes;
	bool UseCache;
	std::deque<UnicodeString> PreloadQueue;
	std::vector<UnicodeString> PreloadWanted;	//今回の先読み対象 (先読みでは追い出さない)

	int  __fastcall LoadImageCached(UnicodeString fnam, __int64 f_size, TDateTime f_time, Graphics::TBitmap *bmp,
		Graphics::TBitmap *mask, bool *mask_done);
	bool __fastcall MakeCacheRoom(__int64 bytes, bool keep_wanted);
	void __fastcall AddCache(UnicodeString fnam, __int64 f_size, TDateTime f_time,
		Graphics::TBitmap *bmp, int res, bool keep_wanted,
		Graphics::TBitmap *mask = NULL, bool mask_done = false);
	void __fastcall PreloadImage(UnicodeString fnam);
	void __fastcall ClearCache();

	void __fastcall ClearImage();
	void __fastcall DrawImage();
	void __fastcall DrawViewBuff();
	void __fastcall DrawMessage();
	void __fastcall Execute();

public:
	UnicodeString FileName;		//!< 要求画像ファイル名
	UnicodeString FileName2;

	bool ReqRedraw;				//!< 再描画を要求
	bool ReqReload;				//!< リロードを要求
	bool ReqClear;				//!< 画面クリアを要求
	bool ReqVideo;				//!< 動画(サムネイル表示を要求)
	bool ReqWait;				//!< MinShowTime による待ち要求
	bool UseViewBuff;			//!< メイン側で設定されたバッファ内容を使用
	int  Rotation;				//!< 回転/反転を要求 (1,3,4,5)
	int  ExifOri;				//!< Exif の方向情報
	int  ZoomRatio;				//!< ズーム倍率(%)
	double ZoomRatioF;

	bool Fitted;				//!< フィット表示
	bool GrayScaled;			//!< グレースケール表示
	bool ShowGrid;				//!< グリッドを表示

	bool ImgIsWmf;

	Graphics::TBitmap *ImgBuff;		//!< 画像バッファ(元サイズ)
	Graphics::TBitmap *ViewBuff;	//!< 表示バッファ
	Graphics::TBitmap *ChgBuff;
	Graphics::TBitmap *MaskBuff;	//!< 画像バッファの透過度 (0:不透明～255:透明、空なら不透明)
	TMetafile *MetaBuff;			//!< メタファイル用バッファ

	/**
	 * @brief コンストラクタ
	 * @param CreateSuspended 
	 */
	__fastcall TImgViewThread(bool CreateSuspended);

	bool __fastcall IsReady();
	bool __fastcall IsWaiting();

	/**
	 * @brief キューに処理要求を追加
	 * @param cmd コマンド
	 * @param prm1 パラメータ1
	 * @param prm2 パラメータ2
	 */
	void __fastcall AddRequest(const _TCHAR *cmd, UnicodeString prm1 = EmptyStr, UnicodeString prm2 = EmptyStr);

	/**
	 * @brief キューに処理要求を追加
	 * @param cmd コマンド
	 * @param prm パラメータ
	 */
	void __fastcall AddRequest(const _TCHAR *cmd, int prm);
};
//---------------------------------------------------------------------------
#endif
