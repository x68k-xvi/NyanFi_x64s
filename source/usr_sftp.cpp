//----------------------------------------------------------------------//
// NyanFi																//
//  SFTP クライアント (libssh2.dll を実行時に読み込む)					//
//----------------------------------------------------------------------//
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdlib.h>
#include <System.DateUtils.hpp>
#include <System.StrUtils.hpp>
#include <memory>

#include "libssh2\libssh2.h"
#include "libssh2\libssh2_sftp.h"
#include "usr_sftp.h"

#pragma comment(lib, "ws2_32")

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
//使用する libssh2 の関数
#define SSH2_FUNCS(X) \
	X(libssh2_init) \
	X(libssh2_session_init_ex) \
	X(libssh2_session_handshake) \
	X(libssh2_session_disconnect_ex) \
	X(libssh2_session_free) \
	X(libssh2_session_set_blocking) \
	X(libssh2_session_last_error) \
	X(libssh2_session_last_errno) \
	X(libssh2_session_block_directions) \
	X(libssh2_session_banner_get) \
	X(libssh2_hostkey_hash) \
	X(libssh2_userauth_list) \
	X(libssh2_userauth_authenticated) \
	X(libssh2_userauth_password_ex) \
	X(libssh2_userauth_keyboard_interactive_ex) \
	X(libssh2_userauth_publickey_fromfile_ex) \
	X(libssh2_sftp_init) \
	X(libssh2_sftp_shutdown) \
	X(libssh2_sftp_last_error) \
	X(libssh2_sftp_open_ex) \
	X(libssh2_sftp_close_handle) \
	X(libssh2_sftp_read) \
	X(libssh2_sftp_write) \
	X(libssh2_sftp_readdir_ex) \
	X(libssh2_sftp_stat_ex) \
	X(libssh2_sftp_symlink_ex) \
	X(libssh2_sftp_unlink_ex) \
	X(libssh2_sftp_mkdir_ex) \
	X(libssh2_sftp_rmdir_ex) \
	X(libssh2_sftp_rename_ex)

//---------------------------------------------------------------------------
namespace {

const DWORD SFTP_TIMEOUT = 30000;	//応答がない場合に打ち切る時間 (ms)
const int	SFTP_BUFSIZE = 256 * 1024;

struct Ssh2Api {
	#define DECL_FUNC(f) decltype(&::f) p_##f = nullptr;
	SSH2_FUNCS(DECL_FUNC)
	#undef DECL_FUNC
} api;

HMODULE hSsh2 = nullptr;

//---------------------------------------------------------------------------
void load_libssh2()
{
	if (hSsh2) return;

	UnicodeString dll = ExtractFilePath(ParamStr(0)) + L"libssh2.dll";
	HMODULE h = ::LoadLibraryW(dll.c_str());
	if (!h) throw Exception(L"libssh2.dll を読み込めません。NyanFi.exe と同じフォルダに置いてください");

	bool ok = true;
	#define LOAD_FUNC(f) \
		api.p_##f = reinterpret_cast<decltype(&::f)>(::GetProcAddress(h, #f)); \
		if (!api.p_##f) ok = false;
	SSH2_FUNCS(LOAD_FUNC)
	#undef LOAD_FUNC

	WSADATA wsa;
	if (!ok || ::WSAStartup(MAKEWORD(2, 2), &wsa)!=0 || api.p_libssh2_init(0)!=0) {
		::FreeLibrary(h);
		throw Exception(L"libssh2.dll を初期化できません");
	}
	hSsh2 = h;
}

//---------------------------------------------------------------------------
UnicodeString from_utf8(const char *s, int len)
{
	if (!s || len<=0) return EmptyStr;
	int n = ::MultiByteToWideChar(CP_UTF8, 0, s, len, nullptr, 0);
	UnicodeString ret;
	ret.SetLength(n);
	if (n>0) ::MultiByteToWideChar(CP_UTF8, 0, s, len, ret.c_str(), n);
	return ret;
}

//---------------------------------------------------------------------------
//libssh2 内の確保と解放をこちらの CRT にそろえる (対話認証の応答を渡すため)
LIBSSH2_ALLOC_FUNC(ssh2_alloc)		{ return malloc(count); }
LIBSSH2_REALLOC_FUNC(ssh2_realloc)	{ return realloc(ptr, count); }
LIBSSH2_FREE_FUNC(ssh2_free)		{ free(ptr); }

} // namespace

//---------------------------------------------------------------------------
struct SftpSession {
	SOCKET			 sock	 = INVALID_SOCKET;
	LIBSSH2_SESSION *session = nullptr;
	LIBSSH2_SFTP	*sftp	 = nullptr;
	bool			 broken	 = false;	//通信が壊れた (プロトコル上の切断はしない)
	int				 depth	 = 0;		//通信中の入れ子数
	std::function<void()> *idle = nullptr;
	UTF8String		 kbd_password;

	//ソケットの準備を待つ
	void wait(DWORD start)
	{
		if (::GetTickCount() - start > SFTP_TIMEOUT) {
			broken = true;
			throw Exception(L"SFTP サーバーからの応答がありません");
		}

		fd_set rfd, wfd;
		FD_ZERO(&rfd);
		FD_ZERO(&wfd);
		int dir = session? api.p_libssh2_session_block_directions(session) : LIBSSH2_SESSION_BLOCK_INBOUND;
		if (dir & LIBSSH2_SESSION_BLOCK_OUTBOUND) FD_SET(sock, &wfd);
		if ((dir & LIBSSH2_SESSION_BLOCK_INBOUND) || !(dir & LIBSSH2_SESSION_BLOCK_OUTBOUND)) FD_SET(sock, &rfd);
		timeval tv = {0, 20000};
		::select(0, &rfd, &wfd, nullptr, &tv);
		//短い待ちではメッセージ処理をしない (操作中の再入を減らす)
		if (::GetTickCount() - start > 200 && idle && *idle) (*idle)();
	}

	//通信中であることを示す (OnIdle から再入して切断されないように)
	struct Busy {
		int &n;
		explicit Busy(int &depth) : n(depth) { ++n; }
		~Busy() { --n; }
	};

	//戻り値が EAGAIN の間は繰り返す
	template <class F> auto run(F func) -> decltype(func())
	{
		check();
		Busy busy(depth);
		DWORD start = ::GetTickCount();
		for (;;) {
			auto rc = func();
			if (rc!=LIBSSH2_ERROR_EAGAIN) return rc;
			wait(start);
		}
	}

	//ポインタを返す関数用
	template <class F> auto open(F func) -> decltype(func())
	{
		check();
		Busy busy(depth);
		DWORD start = ::GetTickCount();
		for (;;) {
			auto p = func();
			if (p || api.p_libssh2_session_last_errno(session)!=LIBSSH2_ERROR_EAGAIN) return p;
			wait(start);
		}
	}

	void check()
	{
		if (!session || broken) throw Exception(L"SFTP は接続されていません");
	}

	//直前のエラーで例外を投げる
	void fail(const UnicodeString &what)
	{
		UnicodeString msg;
		int err = session? api.p_libssh2_session_last_errno(session) : 0;

		if (err==LIBSSH2_ERROR_SFTP_PROTOCOL && sftp) {
			unsigned long code = api.p_libssh2_sftp_last_error(sftp);
			switch (code) {
			case LIBSSH2_FX_NO_SUCH_FILE:		msg = L"ファイルまたはディレクトリがありません";	break;
			case LIBSSH2_FX_PERMISSION_DENIED:	msg = L"権限がありません";	break;
			case LIBSSH2_FX_FILE_ALREADY_EXISTS:msg = L"すでに存在します";	break;
			default:							msg = L"SFTP エラー " + IntToStr((int)code);
			}
		}
		else if (session) {
			char *buf = nullptr;
			int len = 0;
			api.p_libssh2_session_last_error(session, &buf, &len, 0);
			msg = from_utf8(buf, len);
			if (err==LIBSSH2_ERROR_SOCKET_SEND || err==LIBSSH2_ERROR_SOCKET_RECV ||
				err==LIBSSH2_ERROR_SOCKET_DISCONNECT || err==LIBSSH2_ERROR_SOCKET_TIMEOUT ||
				err==LIBSSH2_ERROR_CHANNEL_CLOSED) broken = true;
		}
		throw Exception(what + L": " + msg);
	}

	void close_handle(LIBSSH2_SFTP_HANDLE *h)
	{
		if (!h || broken) return;
		try {
			run([&]{ return api.p_libssh2_sftp_close_handle(h); });
		}
		catch (...) { broken = true; }
	}

	bool stat(const UTF8String &path, LIBSSH2_SFTP_ATTRIBUTES &attr)
	{
		return run([&]{ return api.p_libssh2_sftp_stat_ex(sftp, path.c_str(), path.Length(),
							LIBSSH2_SFTP_STAT, &attr); })==0;
	}

	void setstat(const UTF8String &path, LIBSSH2_SFTP_ATTRIBUTES &attr, const UnicodeString &what)
	{
		if (run([&]{ return api.p_libssh2_sftp_stat_ex(sftp, path.c_str(), path.Length(),
							LIBSSH2_SFTP_SETSTAT, &attr); })!=0) fail(what);
	}
};

//---------------------------------------------------------------------------
namespace {

//キーボード対話認証には、パスワードをそのまま返す
LIBSSH2_USERAUTH_KBDINT_RESPONSE_FUNC(kbd_response)
{
	SftpSession *s = static_cast<SftpSession*>(*abstract);
	for (int i=0; i<num_prompts; i++) {
		int len = s->kbd_password.Length();
		responses[i].text = static_cast<char*>(malloc(len + 1));
		if (!responses[i].text) continue;
		memcpy(responses[i].text, s->kbd_password.c_str(), len);
		responses[i].text[len] = '\0';
		responses[i].length = len;
	}
}

} // namespace

//---------------------------------------------------------------------------
SftpClient::SftpClient() : S(new SftpSession()), AbortRequested(false)
{
	S->idle = &OnIdle;
}
//---------------------------------------------------------------------------
SftpClient::~SftpClient()
{
	S->depth = 0;
	Disconnect();
	delete S;
}

//---------------------------------------------------------------------------
void SftpClient::Connect(const UnicodeString &host, int port, bool ipv6)
{
	load_libssh2();
	Disconnect();
	S->broken = false;
	AbortRequested = false;

	ADDRINFOW hints = {};
	hints.ai_family   = ipv6? AF_INET6 : AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	ADDRINFOW *res = nullptr;
	if (::GetAddrInfoW(host.c_str(), IntToStr(port).c_str(), &hints, &res)!=0)
		throw Exception(L"ホスト名を解決できません: " + host);

	int err = 0;
	for (ADDRINFOW *ai=res; ai && S->sock==INVALID_SOCKET; ai=ai->ai_next) {
		SOCKET sock = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
		if (sock==INVALID_SOCKET) continue;
		u_long nonblock = 1;
		::ioctlsocket(sock, FIONBIO, &nonblock);
		bool ok = ::connect(sock, ai->ai_addr, (int)ai->ai_addrlen)==0;
		if (!ok && ::WSAGetLastError()==WSAEWOULDBLOCK) {
			DWORD start = ::GetTickCount();
			while (::GetTickCount() - start <= SFTP_TIMEOUT) {
				fd_set wfd, efd;
				FD_ZERO(&wfd);	FD_SET(sock, &wfd);
				FD_ZERO(&efd);	FD_SET(sock, &efd);
				timeval tv = {0, 20000};
				int n = ::select(0, nullptr, &wfd, &efd, &tv);
				if (n>0) {
					ok = FD_ISSET(sock, &wfd)!=0;
					if (!ok) err = WSAECONNREFUSED;
					break;
				}
				if (n<0) break;
				if (OnIdle) OnIdle();
			}
			if (!ok && err==0) err = WSAETIMEDOUT;
		}
		else if (!ok) err = ::WSAGetLastError();

		if (ok) S->sock = sock; else ::closesocket(sock);
	}
	::FreeAddrInfoW(res);
	if (S->sock==INVALID_SOCKET) throw Exception(L"サーバーに接続できません: " + SysErrorMessage(err));

	S->session = api.p_libssh2_session_init_ex(ssh2_alloc, ssh2_free, ssh2_realloc, S);
	if (!S->session) throw Exception(L"SSH セッションを作成できません");
	api.p_libssh2_session_set_blocking(S->session, 0);
	if (S->run([&]{ return api.p_libssh2_session_handshake(S->session, S->sock); })!=0)
		S->fail(L"SSH の接続に失敗しました");
}

//---------------------------------------------------------------------------
UnicodeString SftpClient::Fingerprint()
{
	S->check();
	const unsigned char *hash = reinterpret_cast<const unsigned char*>(
		api.p_libssh2_hostkey_hash(S->session, LIBSSH2_HOSTKEY_HASH_SHA256));
	if (!hash) throw Exception(L"ホスト鍵の指紋を取得できません");

	//ssh-keygen と同じ、末尾の '=' を省いた base64
	static const wchar_t tbl[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	UnicodeString ret = L"SHA256:";
	unsigned acc = 0;
	int bits = 0;
	for (int i=0; i<32; i++) {
		acc = (acc << 8) | hash[i];
		bits += 8;
		while (bits>=6) {
			bits -= 6;
			ret += UnicodeString(tbl[(acc >> bits) & 0x3f]);
		}
	}
	if (bits>0) ret += UnicodeString(tbl[(acc << (6 - bits)) & 0x3f]);
	return ret;
}

//---------------------------------------------------------------------------
UnicodeString SftpClient::Banner()
{
	if (!S->session) return EmptyStr;
	const char *p = api.p_libssh2_session_banner_get(S->session);
	return p? from_utf8(p, (int)strlen(p)) : UnicodeString();
}

//---------------------------------------------------------------------------
void SftpClient::Login(const UnicodeString &user, const UnicodeString &password, const UnicodeString &keyfile)
{
	S->check();
	UTF8String u_user = user;
	UTF8String u_pass = password;
	const char *methods = S->open([&]{ return api.p_libssh2_userauth_list(S->session, u_user.c_str(), u_user.Length()); });
	UnicodeString m_list = methods? from_utf8(methods, (int)strlen(methods)) : UnicodeString();

	if (!api.p_libssh2_userauth_authenticated(S->session)) {
		int rc = -1;
		if (!keyfile.IsEmpty()) {
			if (!FileExists(keyfile)) throw Exception(L"秘密鍵ファイルがありません: " + keyfile);
			//libssh2 はファイル名を ANSI で扱う
			AnsiString a_key = keyfile;
			UnicodeString pub = keyfile + L".pub";
			AnsiString a_pub = pub;
			const char *p_pub = FileExists(pub)? a_pub.c_str() : nullptr;
			rc = S->run([&]{ return api.p_libssh2_userauth_publickey_fromfile_ex(S->session,
						u_user.c_str(), u_user.Length(), p_pub, a_key.c_str(), u_pass.c_str()); });
			if (rc!=0) S->fail(L"鍵認証に失敗しました");
		}
		else {
			if (ContainsText(m_list, L"password")) {
				rc = S->run([&]{ return api.p_libssh2_userauth_password_ex(S->session,
							u_user.c_str(), u_user.Length(), u_pass.c_str(), u_pass.Length(), nullptr); });
			}
			if (rc!=0 && ContainsText(m_list, L"keyboard-interactive")) {
				S->kbd_password = u_pass;
				rc = S->run([&]{ return api.p_libssh2_userauth_keyboard_interactive_ex(S->session,
							u_user.c_str(), u_user.Length(), kbd_response); });
				S->kbd_password = UTF8String();
			}
			if (rc!=0) throw Exception(L"パスワード認証に失敗しました (サーバーが許可する方式: " + m_list + L")");
		}
	}

	S->sftp = S->open([&]{ return api.p_libssh2_sftp_init(S->session); });
	if (!S->sftp) S->fail(L"SFTP を開始できません");

	//ログイン直後のディレクトリ
	Cwd = L".";
	char buf[4096];
	int n = S->run([&]{ return api.p_libssh2_sftp_symlink_ex(S->sftp, ".", 1, buf, sizeof(buf) - 1,
				LIBSSH2_SFTP_REALPATH); });
	if (n<=0) S->fail(L"現在のディレクトリを取得できません");
	Cwd = from_utf8(buf, n);
}

//---------------------------------------------------------------------------
void SftpClient::Disconnect()
{
	if (S->depth>0) {
		//通信中は閉じずに中断だけ要求する
		AbortRequested = true;
		return;
	}

	if (S->session) {
		try {
			if (!S->broken) {
				if (S->sftp) S->run([&]{ return api.p_libssh2_sftp_shutdown(S->sftp); });
				S->sftp = nullptr;
				S->run([&]{ return api.p_libssh2_session_disconnect_ex(S->session,
							SSH_DISCONNECT_BY_APPLICATION, "bye", ""); });
			}
		}
		catch (...) { ; }
		//壊れた接続はソケットを先に閉じてから解放する
		if (S->sock!=INVALID_SOCKET) {
			::closesocket(S->sock);
			S->sock = INVALID_SOCKET;
		}
		api.p_libssh2_session_set_blocking(S->session, 1);
		api.p_libssh2_session_free(S->session);		//SFTP のチャネルもここで解放される
	}
	if (S->sock!=INVALID_SOCKET) ::closesocket(S->sock);
	S->sock    = INVALID_SOCKET;
	S->session = nullptr;
	S->sftp	   = nullptr;
	Cwd = EmptyStr;
}

//---------------------------------------------------------------------------
bool SftpClient::Connected() const
{
	return S->sftp && !S->broken;
}

//---------------------------------------------------------------------------
UnicodeString SftpClient::FullPath(const UnicodeString &path) const
{
	if (path.IsEmpty()) return Cwd;
	if (path[1]==L'/') return path;
	return (Cwd.Length()>0 && Cwd[Cwd.Length()]==L'/')? Cwd + path : Cwd + L"/" + path;
}

//---------------------------------------------------------------------------
void SftpClient::ChangeDir(const UnicodeString &dnam)
{
	S->check();
	UnicodeString path;
	if (SameStr(dnam, L"..")) {
		int p = Cwd.LastDelimiter(L"/");
		path = (p<=1)? UnicodeString(L"/") : Cwd.SubString(1, p - 1);
	}
	else path = FullPath(dnam);

	UTF8String u_path = path;
	char buf[4096];
	int n = S->run([&]{ return api.p_libssh2_sftp_symlink_ex(S->sftp, u_path.c_str(), u_path.Length(),
				buf, sizeof(buf) - 1, LIBSSH2_SFTP_REALPATH); });
	if (n<=0) S->fail(L"ディレクトリを変更できません");

	UTF8String u_real(buf, n);
	LIBSSH2_SFTP_ATTRIBUTES attr = {};
	if (!S->stat(u_real, attr)) S->fail(L"ディレクトリを変更できません");
	if ((attr.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS) && !LIBSSH2_SFTP_S_ISDIR(attr.permissions))
		throw Exception(L"ディレクトリではありません: " + path);
	Cwd = from_utf8(buf, n);
}

//---------------------------------------------------------------------------
void SftpClient::List(std::vector<SftpEntry> &lst)
{
	S->check();
	lst.clear();
	UTF8String u_dir = Cwd;
	LIBSSH2_SFTP_HANDLE *h = S->open([&]{ return api.p_libssh2_sftp_open_ex(S->sftp,
						u_dir.c_str(), u_dir.Length(), 0, 0, LIBSSH2_SFTP_OPENDIR); });
	if (!h) S->fail(L"一覧を取得できません");

	try {
		std::vector<char> name(4096);
		for (;;) {
			LIBSSH2_SFTP_ATTRIBUTES attr = {};
			int n = S->run([&]{ return api.p_libssh2_sftp_readdir_ex(h, name.data(), name.size(), nullptr, 0, &attr); });
			if (n==0) break;
			if (n<0) S->fail(L"一覧を取得できません");

			SftpEntry e;
			e.Name = from_utf8(name.data(), n);
			//'\' を含む名前は NyanFi のパスとして扱えないので除く
			if (e.Name==L"." || e.Name==L".." || e.Name.Pos(L'\\')>0) continue;

			e.Mode	 = (attr.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS)? (unsigned)attr.permissions : 0;
			e.IsLink = LIBSSH2_SFTP_S_ISLNK(e.Mode);
			e.IsDir	 = LIBSSH2_SFTP_S_ISDIR(e.Mode);
			e.Size	 = (attr.flags & LIBSSH2_SFTP_ATTR_SIZE)? (__int64)attr.filesize : 0;
			e.Time	 = (attr.flags & LIBSSH2_SFTP_ATTR_ACMODTIME)? UnixToDateTime((__int64)attr.mtime, false) : TDateTime(0);
			lst.push_back(e);
		}
	}
	catch (...) {
		S->close_handle(h);
		throw;
	}
	S->close_handle(h);

	//リンク先がディレクトリか調べる
	for (auto &e : lst) {
		if (!e.IsLink) continue;
		LIBSSH2_SFTP_ATTRIBUTES attr = {};
		UTF8String u_path = FullPath(e.Name);
		if (S->stat(u_path, attr)) {
			e.IsDir = (attr.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS) && LIBSSH2_SFTP_S_ISDIR(attr.permissions);
			if (!e.IsDir && (attr.flags & LIBSSH2_SFTP_ATTR_SIZE)) e.Size = (__int64)attr.filesize;
		}
	}
}

//---------------------------------------------------------------------------
void SftpClient::NoOp()
{
	S->check();
	char buf[4096];
	if (S->run([&]{ return api.p_libssh2_sftp_symlink_ex(S->sftp, ".", 1, buf, sizeof(buf) - 1,
				LIBSSH2_SFTP_REALPATH); })<=0) S->fail(L"接続を確認できません");
}

//---------------------------------------------------------------------------
void SftpClient::MakeDir(const UnicodeString &dnam)
{
	S->check();
	UTF8String p = FullPath(dnam);
	if (S->run([&]{ return api.p_libssh2_sftp_mkdir_ex(S->sftp, p.c_str(), p.Length(), 0755); })!=0)
		S->fail(L"ディレクトリを作成できません");
}
//---------------------------------------------------------------------------
void SftpClient::RemoveDir(const UnicodeString &dnam)
{
	S->check();
	UTF8String p = FullPath(dnam);
	if (S->run([&]{ return api.p_libssh2_sftp_rmdir_ex(S->sftp, p.c_str(), p.Length()); })!=0)
		S->fail(L"ディレクトリを削除できません");
}
//---------------------------------------------------------------------------
void SftpClient::Delete(const UnicodeString &fnam)
{
	S->check();
	UTF8String p = FullPath(fnam);
	if (S->run([&]{ return api.p_libssh2_sftp_unlink_ex(S->sftp, p.c_str(), p.Length()); })!=0)
		S->fail(L"ファイルを削除できません");
}
//---------------------------------------------------------------------------
void SftpClient::Rename(const UnicodeString &old_nam, const UnicodeString &new_nam)
{
	S->check();
	UTF8String p1 = FullPath(old_nam);
	UTF8String p2 = FullPath(new_nam);
	if (S->run([&]{ return api.p_libssh2_sftp_rename_ex(S->sftp, p1.c_str(), p1.Length(), p2.c_str(), p2.Length(),
				LIBSSH2_SFTP_RENAME_ATOMIC | LIBSSH2_SFTP_RENAME_NATIVE); })!=0)
		S->fail(L"名前を変更できません");
}
//---------------------------------------------------------------------------
void SftpClient::Chmod(const UnicodeString &fnam, unsigned mode)
{
	S->check();
	LIBSSH2_SFTP_ATTRIBUTES attr = {};
	attr.flags = LIBSSH2_SFTP_ATTR_PERMISSIONS;
	attr.permissions = mode & 07777;
	S->setstat(UTF8String(FullPath(fnam)), attr, L"パーミッションを変更できません");
}
//---------------------------------------------------------------------------
void SftpClient::SetModTime(const UnicodeString &fnam, TDateTime dt)
{
	S->check();
	LIBSSH2_SFTP_ATTRIBUTES attr = {};
	attr.flags = LIBSSH2_SFTP_ATTR_ACMODTIME;
	attr.atime = attr.mtime = (unsigned long)DateTimeToUnix(dt, false);
	S->setstat(UTF8String(FullPath(fnam)), attr, L"更新日時を変更できません");
}

//---------------------------------------------------------------------------
void SftpClient::Get(const UnicodeString &fnam, const UnicodeString &local_fnam)
{
	S->check();
	AbortRequested = false;
	UTF8String p = FullPath(fnam);
	LIBSSH2_SFTP_HANDLE *h = S->open([&]{ return api.p_libssh2_sftp_open_ex(S->sftp,
						p.c_str(), p.Length(), LIBSSH2_FXF_READ, 0, LIBSSH2_SFTP_OPENFILE); });
	if (!h) S->fail(L"サーバーのファイルを開けません");

	try {
		auto fs = std::make_unique<TFileStream>(local_fnam, fmCreate);
		std::vector<char> buf(SFTP_BUFSIZE);
		__int64 total = 0;
		while (!AbortRequested) {
			auto n = S->run([&]{ return api.p_libssh2_sftp_read(h, buf.data(), buf.size()); });
			if (n==0) break;
			if (n<0) S->fail(L"受信に失敗しました");
			fs->WriteBuffer(buf.data(), (int)n);
			total += n;
			if (OnProgress) OnProgress(total);
			if (OnIdle) OnIdle();
		}
	}
	catch (...) {
		S->close_handle(h);
		throw;
	}
	S->close_handle(h);
}

//---------------------------------------------------------------------------
void SftpClient::Put(const UnicodeString &local_fnam, const UnicodeString &fnam)
{
	S->check();
	AbortRequested = false;
	auto fs = std::make_unique<TFileStream>(local_fnam, fmOpenRead | fmShareDenyWrite);

	UTF8String p = FullPath(fnam);
	LIBSSH2_SFTP_HANDLE *h = S->open([&]{ return api.p_libssh2_sftp_open_ex(S->sftp, p.c_str(), p.Length(),
						LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT | LIBSSH2_FXF_TRUNC, 0644, LIBSSH2_SFTP_OPENFILE); });
	if (!h) S->fail(L"サーバーにファイルを作成できません");

	try {
		std::vector<char> buf(SFTP_BUFSIZE);
		__int64 total = 0;
		while (!AbortRequested) {
			int len = fs->Read(buf.data(), (int)buf.size());
			if (len<=0) break;
			const char *ptr = buf.data();
			while (len>0 && !AbortRequested) {
				auto n = S->run([&]{ return api.p_libssh2_sftp_write(h, ptr, (size_t)len); });
				if (n<0) S->fail(L"送信に失敗しました");
				ptr   += n;
				len   -= (int)n;
				total += n;
				if (OnProgress) OnProgress(total);
				if (OnIdle) OnIdle();
			}
		}
	}
	catch (...) {
		S->close_handle(h);
		throw;
	}
	S->close_handle(h);
}
//---------------------------------------------------------------------------
