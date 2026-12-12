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
