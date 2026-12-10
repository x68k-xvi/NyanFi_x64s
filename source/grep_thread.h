/**
 * @file grep_thread.h
 * @brief GREP処理スレッド
 */
//---------------------------------------------------------------------------
#ifndef TGrepThreadH
#define TGrepThreadH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <atomic>
#include <memory>

//---------------------------------------------------------------------------
#define MAX_GREP_THREAD		4		//!< 最大スレッド数
#define REFRESH_INTERVAL	250		//!< メインフォームの更新間隔

//---------------------------------------------------------------------------
enum GrepOpt {goRegEx, goAnd, goCaseSens, goWord, goOneMatch, goExcludeTag};

/*** @brief 検索オプション */
typedef Set <GrepOpt, goRegEx, goExcludeTag> GrepOption;

//---------------------------------------------------------------------------
/**
 * @brief GREP処理スレッド
 */
class TGrepThread : public TThread
{
private:
	void __fastcall Execute();
	void __fastcall SearchFile();

	int ID;						//!< スレッド識別ID
	int IndexTag;				//!< インデックスタグ
	UnicodeString FileName;		//!< 対象ファイル名
	UnicodeString Keyword;		//!< 検索文字列
	UnicodeString Filter;		//!< フィルタ
	GrepOption    Options;		//!< 検索オプション
	TStringList   *FileList;		//!< 検索対象リスト（検索中は不変）
	std::atomic<int> *NextFileIndex;	//!< 次に取得する対象番号
	int FileCount;

	std::unique_ptr<TStringList> ResultList;
	void __fastcall AddResult();

public:
	int MatchFileCount;			//!< マッチしたファイル数
	/**
	 * @brief コンストラクタ
	 * @param CreateSuspended 
	 * @param id スレッド識別ID
	 * @param idx_tag インデックスタグ
	 * @param fnam 対象ファイル名
	 * @param kwd 検索文字列
	 * @param opt 検索オプション
	 * @param filter フィルタ
	 */
	__fastcall TGrepThread(bool CreateSuspended, int id, TStringList *file_list,
					std::atomic<int> *next_file_index, UnicodeString kwd,
					GrepOption opt, UnicodeString filter = EmptyStr);
};
//---------------------------------------------------------------------------
#endif
