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
