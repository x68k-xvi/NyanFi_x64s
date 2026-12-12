//----------------------------------------------------------------------//
// NyanFi																//
//  SFTP クライアント (libssh2.dll を実行時に読み込む)					//
//----------------------------------------------------------------------//
#ifndef UsrSftpH
#define UsrSftpH

#include <System.Classes.hpp>
#include <System.SysUtils.hpp>
#include <functional>
#include <vector>

//---------------------------------------------------------------------------
/** @brief SFTP の一覧の 1 項目 */
struct SftpEntry
{
	UnicodeString Name;
	bool	  IsDir = false;
	bool	  IsLink = false;
	__int64   Size = 0;
	TDateTime Time;
	unsigned  Mode = 0;		//UNIX のパーミッション
};

struct SftpSession;			//libssh2 の型はヘッダーに出さない

//---------------------------------------------------------------------------
/**
 * @brief SFTP クライアント
 *
 * 失敗は Exception で通知する。通信は非ブロッキングで行い、待ち時間に OnIdle を呼ぶ。
 * パスは '/' 区切り。相対パスはカレントディレクトリから解決する。
 */
class SftpClient
{
public:
	std::function<void()>		 OnIdle;		//通信待ちの間に呼ぶ
	std::function<void(__int64)> OnProgress;	//転送済みバイト数

	SftpClient();
	~SftpClient();

	//接続してサーバーのホスト鍵を受け取る。認証はまだ行わない
	void Connect(const UnicodeString &host, int port, bool ipv6);
	//ホスト鍵の指紋 (SHA256:base64)
	UnicodeString Fingerprint();
	//認証して SFTP を開始する。keyfile が空ならパスワード認証
	void Login(const UnicodeString &user, const UnicodeString &password, const UnicodeString &keyfile);
	void Disconnect();
	bool Connected() const;
	UnicodeString Banner();

	UnicodeString CurDir() const { return Cwd; }
	void ChangeDir(const UnicodeString &dnam);		//".." で親へ
	void List(std::vector<SftpEntry> &lst);
	void NoOp();									//接続の確認

	void MakeDir(const UnicodeString &dnam);
	void RemoveDir(const UnicodeString &dnam);
	void Delete(const UnicodeString &fnam);
	void Rename(const UnicodeString &old_nam, const UnicodeString &new_nam);
	void Chmod(const UnicodeString &fnam, unsigned mode);
	void SetModTime(const UnicodeString &fnam, TDateTime dt);

	//中断した場合も例外にせず戻る (呼び出し側は Aborted() で確認)
	void Get(const UnicodeString &fnam, const UnicodeString &local_fnam);
	void Put(const UnicodeString &local_fnam, const UnicodeString &fnam);
	void Abort()		 { AbortRequested = true; }
	bool Aborted() const { return AbortRequested; }

private:
	SftpSession *S;
	UnicodeString Cwd;
	bool AbortRequested;

	UnicodeString FullPath(const UnicodeString &path) const;

	SftpClient(const SftpClient&) = delete;
	SftpClient& operator=(const SftpClient&) = delete;
};
//---------------------------------------------------------------------------
#endif
