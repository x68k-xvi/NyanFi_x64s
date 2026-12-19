//----------------------------------------------------------------------//
// NyanFi																//
//  RLogin の設定ファイル (RLogin.ini) の読み込み						//
//----------------------------------------------------------------------//
#include <vcl.h>
#pragma hdrstop
#include <windows.h>
#include <bcrypt.h>
#include <memory>
#include <string>
#include "usr_rlogin.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
namespace {

typedef std::vector<BYTE> ByteVec;

//---------------------------------------------------------------------------
//bcrypt.dll は実行時に読み込む (Win64 のインポートライブラリがない)
#define BCRYPT_FUNCS(X) \
	X(BCryptOpenAlgorithmProvider) \
	X(BCryptCloseAlgorithmProvider) \
	X(BCryptSetProperty) \
	X(BCryptGenerateSymmetricKey) \
	X(BCryptDestroyKey) \
	X(BCryptEncrypt) \
	X(BCryptDecrypt) \
	X(BCryptHash)

#define DECL_FUNC(f) decltype(&::f) p_##f = nullptr;
BCRYPT_FUNCS(DECL_FUNC)
#undef DECL_FUNC

//---------------------------------------------------------------------------
bool load_bcrypt()
{
	static HMODULE h = nullptr;
	if(h) return true;

	HMODULE mod = ::LoadLibraryExW(L"bcrypt.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if(!mod) return false;
	bool ok = true;
	#define LOAD_FUNC(f) \
		p_##f = reinterpret_cast<decltype(&::f)>(::GetProcAddress(mod, #f)); \
		if(!p_##f) ok = false;
	BCRYPT_FUNCS(LOAD_FUNC)
	#undef LOAD_FUNC
	if(ok) h = mod; else ::FreeLibrary(mod);
	return ok;
}

//---------------------------------------------------------------------------
//MFC のバイナリ値 (1 バイトを 'A'～'P' の 2 文字、下位が先) を戻す
ByteVec decode_ap(const std::string &s)
{
	ByteVec ret;
	ret.reserve(s.size()/2);
	for(size_t i=0; i+1<s.size(); i+=2) {
		const int lo = s[i] - 'A';
		const int hi = s[i + 1] - 'A';
		if(lo<0 || lo>15 || hi<0 || hi>15) return ByteVec();
		ret.push_back((BYTE)(lo | (hi << 4)));
	}
	return ret;
}

//---------------------------------------------------------------------------
UnicodeString mbs_to_str(const BYTE *p, int len)
{
	if(len<=0) return EmptyStr;
	const int n = ::MultiByteToWideChar(CP_ACP, 0, (const char*)p, len, nullptr, 0);
	UnicodeString ret;
	ret.SetLength(n);
	if(n>0) ::MultiByteToWideChar(CP_ACP, 0, (const char*)p, len, ret.c_str(), n);
	return ret;
}

//---------------------------------------------------------------------------
//文字列の配列 (件数、続けて長さと内容。数値はビッグエンディアン)
std::vector<UnicodeString> split_fields(const ByteVec &buf)
{
	std::vector<UnicodeString> ret;
	size_t pos = 0;
	auto get_len = [&](unsigned &v) -> bool {
		if(pos + 4>buf.size()) return false;
		v = ((unsigned)buf[pos] << 24) | ((unsigned)buf[pos + 1] << 16) | ((unsigned)buf[pos + 2] << 8) | buf[pos + 3];
		pos += 4;
		return true;
	};

	unsigned cnt = 0;
	if(!get_len(cnt) || cnt>1000) return ret;
	for(unsigned i=0; i<cnt; i++) {
		unsigned len = 0;
		if(!get_len(len) || len>buf.size() - pos) return std::vector<UnicodeString>();
		const BYTE *p = buf.data() + pos;
		//先頭が 0xFF00 なら UTF-16、そうでなければマルチバイト
		if(len>=2 && p[0]==0x00 && p[1]==0xFF) {
			const int n = (int)(len - 2)/2;
			UnicodeString s;
			s.SetLength(n);
			if(n>0) memcpy(s.c_str(), p + 2, n * 2);
			ret.push_back(s);
		}
		else ret.push_back(mbs_to_str(p, (int)len));
		pos += len;
	}
	return ret;
}

//---------------------------------------------------------------------------
ByteVec sha1(const ByteVec &src)
{
	ByteVec ret(20);
	BCRYPT_ALG_HANDLE alg = nullptr;
	if(!load_bcrypt() || p_BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA1_ALGORITHM, nullptr, 0)!=0) return ByteVec();
	const bool ok = p_BCryptHash(alg, nullptr, 0, const_cast<BYTE*>(src.data()), (ULONG)src.size(),
						ret.data(), (ULONG)ret.size())==0;
	p_BCryptCloseAlgorithmProvider(alg, 0);
	return ok? ret : ByteVec();
}

//---------------------------------------------------------------------------
//DES-CBC (IV はゼロ、詰め物なし) を buf 全体にかける
bool des_cbc(ByteVec &buf, const BYTE *key, bool enc)
{
	BCRYPT_ALG_HANDLE alg = nullptr;
	if(!load_bcrypt() || p_BCryptOpenAlgorithmProvider(&alg, BCRYPT_DES_ALGORITHM, nullptr, 0)!=0) return false;

	bool ok = false;
	BCRYPT_KEY_HANDLE h = nullptr;
	if(p_BCryptSetProperty(alg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_CBC,
			sizeof(BCRYPT_CHAIN_MODE_CBC), 0)==0
		&& p_BCryptGenerateSymmetricKey(alg, &h, nullptr, 0, const_cast<BYTE*>(key), 8, 0)==0)
	{
		BYTE iv[8] = {};
		ULONG len = 0;
		ByteVec out(buf.size());
		const NTSTATUS st = enc?
			p_BCryptEncrypt(h, buf.data(), (ULONG)buf.size(), nullptr, iv, sizeof(iv),
				out.data(), (ULONG)out.size(), &len, 0) :
			p_BCryptDecrypt(h, buf.data(), (ULONG)buf.size(), nullptr, iv, sizeof(iv),
				out.data(), (ULONG)out.size(), &len, 0);
		ok = (st==0 && len==out.size());
		if(ok) buf.swap(out);
		p_BCryptDestroyKey(h);
	}
	p_BCryptCloseAlgorithmProvider(alg, 0);
	return ok;
}

//---------------------------------------------------------------------------
//RLogin の暗号文 (Base64) を復号する。末尾の詰め物の 0 は除く
//3 段の CBC を順に全体へかける形式 (K1 復号、K2 暗号化、K1 復号)
bool decrypt_rlogin(const UnicodeString &src, const ByteVec &key, ByteVec &dst)
{
	static const wchar_t tbl[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	dst.clear();
	unsigned acc = 0;
	int bits = 0;
	for(int i=1; i<=src.Length(); i++) {
		const wchar_t *p = wcschr(tbl, src[i]);
		if(!p || !*p) break;			//'=' で終わり
		acc = (acc << 6) | (unsigned)(p - tbl);
		bits += 6;
		if(bits>=8) {
			bits -= 8;
			dst.push_back((BYTE)(acc >> bits));
		}
	}
	if(dst.empty() || dst.size()%8!=0) return false;

	if(!des_cbc(dst, key.data(), false) || !des_cbc(dst, key.data() + 8, true)
		|| !des_cbc(dst, key.data(), false)) return false;

	while(!dst.empty() && dst.back()==0) dst.pop_back();
	return true;
}

} // namespace

//---------------------------------------------------------------------------
bool RLoginIni::Load(const UnicodeString &fnam)
{
	Entries.clear();
	OtherKeyMode = false;

	//使う値は ASCII だけなので、文字コードの変換はしない
	auto ms = std::make_unique<TMemoryStream>();
	ms->LoadFromFile(fnam);
	const char *top = static_cast<const char*>(ms->Memory);
	const char *end = top + ms->Size;

	std::vector<std::string> new_lst, old_lst;
	std::string sct;
	for(const char *p=top; p<end; ) {
		const char *q = p;
		while(q<end && *q!='\r' && *q!='\n') q++;
		const std::string line(p, q);
		p = q;
		while(p<end && (*p=='\r' || *p=='\n')) p++;
		if(line.empty()) continue;

		if(line[0]=='[') {
			sct = line.substr(1, line.find(']') - 1);
			continue;
		}
		const size_t eq = line.find('=');
		if(eq==std::string::npos) continue;
		const std::string key = line.substr(0, eq);
		const std::string val = line.substr(eq + 1);

		if(sct=="RLoginApp") {
			if((key=="LocalPass" && !val.empty()) || (key=="MakeKeyMode" && val!="1")) OtherKeyMode = true;
		}
		else if(key.compare(0, 4, "List")==0 && key!="ListMax") {
			if		(sct=="ServerEntryTabW") new_lst.push_back(val);
			else if(sct=="ServerEntryTab")	 old_lst.push_back(val);
		}
	}

	//新しい形式があれば、そちらだけを使う (古い形式は変換前の控え)
	for(const std::string &val : (new_lst.empty()? old_lst : new_lst)) {
		const std::vector<UnicodeString> f = split_fields(decode_ap(val));
		if(f.size()<10) continue;
		RLoginEntry e;
		e.Name	  = f[0];
		e.Host	  = f[1];
		e.Port	  = f[2];
		e.User	  = f[3];
		e.EncPass = f[4];
		e.KeyFile = f[6];
		e.Proto   = StrToIntDef(f[8], 0);
		if(f.size()>16) e.EncMark = f[16];
		if(f.size()>18) e.Group	  = f[18];
		e.Locked  = !e.EncPass.IsEmpty();
		Entries.push_back(e);
	}
	return !Entries.empty();
}

//---------------------------------------------------------------------------
int RLoginIni::Unlock(const UnicodeString &user_host)
{
	if(OtherKeyMode) return 0;

	ByteVec seed;
	const int len = ::WideCharToMultiByte(CP_ACP, 0, user_host.c_str(), user_host.Length(), nullptr, 0, nullptr, nullptr);
	if(len<=0) return 0;
	seed.resize(len);
	::WideCharToMultiByte(CP_ACP, 0, user_host.c_str(), user_host.Length(), (char*)seed.data(), len, nullptr, nullptr);
	const ByteVec key = sha1(seed);
	if(key.empty()) return 0;

	static const char mark[] = "12345678";
	int cnt = 0;
	for(RLoginEntry &e : Entries) {
		if(!e.Locked) continue;
		//確認用の文字列がない項目は、鍵が正しいか分からないので復号しない
		ByteVec buf;
		if(!decrypt_rlogin(e.EncMark, key, buf) || std::string(buf.begin(), buf.end())!=mark) continue;
		if(!decrypt_rlogin(e.EncPass, key, buf)) continue;
		e.Passwd = mbs_to_str(buf.data(), (int)buf.size());
		e.Locked = false;
		cnt++;
	}
	return cnt;
}

//---------------------------------------------------------------------------
int RLoginIni::UnlockCurrent()
{
	wchar_t user[256] = {}, host[256] = {};
	DWORD u_len = 256, h_len = 256;
	if(!::GetUserNameW(user, &u_len) || !::GetComputerNameW(host, &h_len)) return 0;

	int cnt = Unlock(UnicodeString(user) + L"@" + host);
	//RLogin は長いユーザー名を取得できず、空にすることがある
	if(wcslen(user)>15) cnt += Unlock(UnicodeString(L"@") + host);
	return cnt;
}

//---------------------------------------------------------------------------
int RLoginIni::LockedCount() const
{
	int cnt = 0;
	for(const RLoginEntry &e : Entries) if(e.Locked) cnt++;
	return cnt;
}
//---------------------------------------------------------------------------
