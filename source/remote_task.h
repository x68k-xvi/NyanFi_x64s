//----------------------------------------------------------------------//
// NyanFi																//
//  FTP/SFTP の転送・削除タスク											//
//----------------------------------------------------------------------//
#ifndef RemoteTaskH
#define RemoteTaskH

#include <System.Classes.hpp>
#include <System.SysUtils.hpp>
#include <IdFTP.hpp>
#include <IdSSLOpenSSL.hpp>
#include <functional>
#include <memory>
#include <vector>
#include "usr_sftp.h"
#include "task_thread.h"		//RemoteEntry

//---------------------------------------------------------------------------
/**
 * @brief タスクが専用に使う FTP/SFTP 接続
 *
 * 画面の接続とは別に接続するので、転送中も画面の操作や切断ができる。
 * パスは '/' 区切りの絶対パスで指定する。失敗は例外で通知する。
 */
class RemoteClient
{
private:
	TIdFTP *Ftp;
	TIdSSLIOHandlerSocketOpenSSL *Ssl;
	SftpClient *Sftp;
	void *CertStore;
	UnicodeString CertError;
	bool Transferring;

	bool __fastcall VerifyPeer(TIdX509 *Certificate, bool AOk, int ADepth, int AError);
	void __fastcall FtpWork(TObject *ASender, TWorkMode AWorkMode, __int64 AWorkCount);

	RemoteClient(const RemoteClient&) = delete;
	RemoteClient& operator=(const RemoteClient&) = delete;

public:
	std::function<void(__int64)> OnProgress;	//転送済みバイト数
	std::function<bool()>		 Canceled;		//中断するか (一時停止中はここで待つ)

	RemoteClient();
	~RemoteClient();

	//ホスト設定項目の内容で接続する。SFTP は登録済みのホスト鍵と一致する場合だけ認証する
	void Connect(const UnicodeString &host_item, const UnicodeString &host_key);
	bool Connected();

	void List(const UnicodeString &dnam, std::vector<RemoteEntry> &lst);
	void MakeDir(const UnicodeString &dnam);
	void RemoveDir(const UnicodeString &dnam);
	void Delete(const UnicodeString &fnam);
	//中断した場合は false
	bool Get(const UnicodeString &fnam, const UnicodeString &local_fnam, bool text);
	bool Put(const UnicodeString &local_fnam, const UnicodeString &fnam, bool text);
	void SetModTime(const UnicodeString &fnam, TDateTime dt);
};

//---------------------------------------------------------------------------
//イメージビューアの先読み項目
struct PrefetchItem
{
	UnicodeString Name;		//ファイルリストの f_name (対応付け用)
	UnicodeString Remote;	//サーバー上の絶対パス
	UnicodeString FileName;	//保存するファイル名
	UnicodeString Local;	//保存先 (取得できた場合)
	TDateTime Time;
	bool Ok;
};

/**
 * @brief イメージビューア用の先読み
 *
 * 画面の接続とは別の接続を持つスレッドで、指定された順にダウンロードする。
 * スレッドは VCL の画面に触らないので、呼び出し側が TakeDone で結果を受け取る。
 */
class RemotePrefetcher
{
public:
	struct Shared;

	RemotePrefetcher(const UnicodeString &host_item, const UnicodeString &host_key,
		const UnicodeString &tmp_dir, bool keep_time);
	~RemotePrefetcher();		//中止を要求する (終了は待たない)

	void SetQueue(const std::vector<PrefetchItem> &items);	//予定を入れ替える
	bool IsLoading(const UnicodeString &name);				//取得中か
	void Remove(const UnicodeString &name);					//予定から外す
	bool TakeDone(PrefetchItem &item);
	UnicodeString TakeError();								//接続できなかった場合の内容

	static void WaitAll(DWORD timeout);		//全スレッドの終了を待つ (終了処理用)

private:
	std::shared_ptr<Shared> Data;

	RemotePrefetcher(const RemotePrefetcher&) = delete;
	RemotePrefetcher& operator=(const RemotePrefetcher&) = delete;
};

//---------------------------------------------------------------------------
//容量を計算するサーバー上のディレクトリと、その結果
struct RemoteDirSize
{
	UnicodeString Name;		//ファイルリストの f_name (対応付け用)
	UnicodeString Path;		//サーバー上の絶対パス
	__int64 Size = 0;
	int FileCount = 0;
	int DirCount  = 0;
};

/**
 * @brief サーバー上のディレクトリ容量の計算
 *
 * 画面の接続とは別の接続を持つスレッドで、ディレクトリを順にたどる。
 * スレッドは VCL の画面に触らないので、呼び出し側が終了を確認して結果を受け取る。
 * リンクは循環を避けるため、中をたどらない。
 */
class RemoteSizeCalc
{
public:
	struct Shared;

	RemoteSizeCalc(const UnicodeString &host_item, const UnicodeString &host_key,
		const std::vector<RemoteDirSize> &targets);
	~RemoteSizeCalc();			//中止を要求する (終了は待たない)

	bool IsFinished();
	UnicodeString CurrentName();							//計算中の項目の Name
	void GetResults(std::vector<RemoteDirSize> &lst);		//計算できた項目
	void GetWarnings(TStringList *lst);						//取得できなかったディレクトリ
	UnicodeString Error();									//中断した原因

private:
	std::shared_ptr<Shared> Data;

	RemoteSizeCalc(const RemoteSizeCalc&) = delete;
	RemoteSizeCalc& operator=(const RemoteSizeCalc&) = delete;
};

//---------------------------------------------------------------------------
//編集用コピーのアップロード結果
struct RemoteEditResult
{
	enum Type { OK, CONFLICT, MISSING, ERR };
	Type Kind;
	UnicodeString HostItem;
	UnicodeString Remote;		//サーバー上の絶対パス
	UnicodeString Local;		//編集用コピー
	UnicodeString Message;
	bool PutFailed;				//アップロードの途中で失敗した
};

/**
 * @brief サーバー上のファイルの編集用コピーを管理し、保存されたら書き戻す
 *
 * 呼び出しは画面のスレッドから行う。アップロードは別の接続を持つスレッドで実行し、
 * 結果は TakeResult で受け取る。
 */
class RemoteEditor
{
public:
	struct Shared;

	RemoteEditor();
	~RemoteEditor();		//中止を要求する (終了は待たない)

	//未反映の変更がある編集用コピーがあれば、そのパスを返す (取り直さない)
	UnicodeString FindUnsynced(const UnicodeString &host_item, const UnicodeString &host_key,
		const UnicodeString &remote);
	//取得したファイルから編集用コピーを作る。失敗は例外
	UnicodeString Add(const UnicodeString &host_item, const UnicodeString &host_key,
		const UnicodeString &remote, const UnicodeString &downloaded);
	void Poll();			//保存を検知してアップロードを予約する
	bool TakeResult(RemoteEditResult &res);
	void Retry(const UnicodeString &local, bool force);
	bool IsBusy();			//アップロード中か
	void GetUnsynced(TStringList *lst);		//未反映のファイル (サーバー上のパス)

	static UnicodeString RootDir();
	static void CleanupOld(int days);		//反映済みの古いコピーを削除

private:
	struct Item
	{
		UnicodeString HostItem, HostKey, Remote, Local;
		__int64 DoneTime, DoneSize;		//処理済みの状態
		__int64 SeenTime, SeenSize;		//前回確認した状態
		bool Busy, Unsynced;
	};

	std::vector<Item> Items;
	std::shared_ptr<Shared> Data;

	Item *Find(const UnicodeString &local);
	UnicodeString LocalName(const UnicodeString &host_item, const UnicodeString &remote);
	void Upload(Item &item, bool force);

	RemoteEditor(const RemoteEditor&) = delete;
	RemoteEditor& operator=(const RemoteEditor&) = delete;
};

//---------------------------------------------------------------------------
class SpiUnit;

//書庫内のファイルの編集用コピーを、書庫へ書き戻した結果
struct ArcEditResult
{
	enum Type { OK, CONFLICT, MISSING, ERR };
	Type Kind;
	UnicodeString Arc;			//書庫のファイル名
	UnicodeString Name;			//書庫内の名前
	UnicodeString Local;		//編集用コピー
	UnicodeString Message;
};

/**
 * @brief 書き込みに対応した Susie 書庫内のファイルの編集用コピーを管理し、保存されたら書き戻す
 *
 * 編集用コピーは RemoteEditor と同じ場所に置く (古いコピーは CleanupOld で削除される)。
 * 呼び出しはすべて画面のスレッドから行い、書き込みもそのスレッドで実行する。
 */
class ArcEditor
{
public:
	//編集用コピーのパスを返す。未反映のコピーがあれば取り直さない。失敗は例外
	UnicodeString Prepare(SpiUnit *spi, const UnicodeString &arc, const UnicodeString &name, bool &unsynced);
	//保存を検知して書き戻す。no_wait は書き込みが落ち着くのを待たない
	void Poll(SpiUnit *spi, std::vector<ArcEditResult> &results, bool no_wait = false);
	//もう一度書き戻す。force は書庫側の内容を確かめない
	bool Retry(SpiUnit *spi, const UnicodeString &local, bool force, ArcEditResult &res);
	void GetUnsynced(TStringList *lst);		//未反映のファイル (書庫名\書庫内の名前)

	ArcEditor() {}

private:
	struct Item
	{
		UnicodeString Arc, Name, Local;
		__int64 DoneTime, DoneSize;		//処理済みの状態
		__int64 SeenTime, SeenSize;		//前回確認した状態
		bool Unsynced;
	};

	std::vector<Item> Items;

	Item *Find(const UnicodeString &local);
	UnicodeString LocalName(const UnicodeString &arc, const UnicodeString &name);
	void WriteBack(SpiUnit *spi, Item &item, bool force, ArcEditResult &res);

	ArcEditor(const ArcEditor&) = delete;
	ArcEditor& operator=(const ArcEditor&) = delete;
};

//---------------------------------------------------------------------------
//接続先の文字列をホスト名とポートに分ける
void ParseFTPAddress(const UnicodeString &address, UnicodeString &host, int &port, bool &ipv6);

//FTP のカレントディレクトリの一覧を取得する。
//戻り値は ftp->DirectoryListing か own の中身で、次の取得まで有効
TIdFTPListItems *get_ftp_list(TIdFTP *ftp, std::unique_ptr<TIdFTPListItems> &own);

//サーバー証明書を Windows の信頼ストアで検証する (OnVerifyPeer 用)
bool verify_server_cert(TIdX509 *Certificate, int ADepth, const UnicodeString &host,
	void *&store, UnicodeString &error);
void clear_cert_store(void *&store);

//タスクに渡す項目 (cmd: FTPGET / FTPPUT / FTPDEL)
UnicodeString make_RemoteTaskItem(const UnicodeString &cmd, const UnicodeString &path,
	bool is_dir, bool is_link, __int64 size, TDateTime time, const UnicodeString &dst);

//---------------------------------------------------------------------------
#endif
