//----------------------------------------------------------------------//
// NyanFi																//
//  FTP/SFTP の転送・削除タスク											//
//----------------------------------------------------------------------//
#include <wincrypt.h>
#include <atomic>
#include <deque>
#include <mutex>
#include <vector>
#include <System.StrUtils.hpp>
#include <System.RegularExpressions.hpp>
#include <IdFTPListParseBase.hpp>
#include <IdSSLOpenSSLHeaders.hpp>
#include <IdAllFTPListParsers.hpp>
#include "usr_file_ex.h"
#include "UserFunc.h"
#include "Global.h"
#include "task_thread.h"
#include "remote_task.h"
#include "scope_guard.h"
#include "spiunit.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
//FTPのアドレスを解析する。IPv6のポート指定は [アドレス]:ポート の形式とする。
void ParseFTPAddress(const UnicodeString &address, UnicodeString &host, int &port, bool &ipv6)
{
	UnicodeString value = Trim(address);
	UnicodeString port_text;
	bool has_port = false;
	host = EmptyStr;
	port = 0;
	ipv6 = false;
	if (value.IsEmpty()) throw Exception(L"FTPホストのアドレスが空です");
	if (value[1]==L'[') {
		int close = value.Pos(L']');
		if (close<=2) throw Exception(L"FTPホストのIPv6アドレスが不正です");
		host = value.SubString(2, close - 2);
		ipv6 = true;
		if (close<value.Length()) {
			if (value[close + 1]!=L':') throw Exception(L"IPv6のポートは [アドレス]:ポート の形式で指定してください");
			has_port = true;
			port_text = value.SubString(close + 2, value.Length());
		}
	}
	else {
		int colon = value.Pos(L':');
		if (colon>0 && value.LastDelimiter(L":")!=colon) {
			host = value;
			ipv6 = true;
		}
		else if (colon>0) {
			host = value.SubString(1, colon - 1);
			port_text = value.SubString(colon + 1, value.Length());
			has_port = true;
		}
		else host = value;
	}
	if (host.IsEmpty() || host.Pos(L'[')>0 || host.Pos(L']')>0 ||
		host.Pos(L'/')>0 || host.Pos(L'\\')>0 || host.Pos(L'@')>0)
		throw Exception(L"FTPホストのアドレスが不正です");
	for (int i=1; i<=host.Length(); ++i) {
		if (host[i]<=L' ') throw Exception(L"FTPホストのアドレスに空白や制御文字は指定できません");
	}
	if (ipv6 && MakeCanonicalIPv6Address(host).IsEmpty())
		throw Exception(L"FTPホストのIPv6アドレスが不正です");
	if (has_port) {
		if (port_text.IsEmpty()) throw Exception(L"FTPポート番号が空です");
		for (int i=1; i<=port_text.Length(); ++i) {
			if (port_text[i]<L'0' || port_text[i]>L'9') throw Exception(L"FTPポート番号は1～65535の整数で指定してください");
		}
		if (!TryStrToInt(port_text, port) || port<1 || port>65535)
			throw Exception(L"FTPポート番号は1～65535の整数で指定してください");
	}
}
//---------------------------------------------------------------------------
//TLSハンドシェイクで受信した証明書は、信頼済みルートではなく補助ストアに保持する。
void clear_cert_store(void *&store)
{
	if (store) ::CertCloseStore(store, 0);
	store = nullptr;
}
//---------------------------------------------------------------------------
bool verify_server_cert(TIdX509 *Certificate, int ADepth, const UnicodeString &host,
	void *&store, UnicodeString &error)
{
	//OpenSSL側のCA設定には依存せず、Windowsの信頼ストアで最終判定する。
	//中間証明書のコールバックでは収集のみ行い、深さ0でチェーン全体を検証する。
	PCCERT_CONTEXT cert = nullptr;
	PCCERT_CHAIN_CONTEXT chain = nullptr;
	bool accepted = false;
	{
		SCOPE_EXIT(
			if (chain) ::CertFreeCertificateChain(chain);
			if (cert) ::CertFreeCertificateContext(cert);
			if (ADepth==0 || !accepted) clear_cert_store(store);
			if (!accepted && error.IsEmpty()) error = L"TLS証明書を検証できませんでした";
		);
		try {
			if (!Certificate || !Certificate->Certificate || ADepth<0 || ADepth>16) return false;
			if (!store) {
				store = ::CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0,
					CERT_STORE_CREATE_NEW_FLAG, nullptr);
				if (!store) return false;
			}
			//IndyのC++ヘッダーはi2d_X509を公開しないため、使用中のDLLから取得する。
			typedef int (__cdecl *TEncodeCertificate)(Idsslopensslheaders::PX509, unsigned char **);
			auto encode = reinterpret_cast<TEncodeCertificate>(::GetProcAddress(
				reinterpret_cast<HMODULE>(Idsslopensslheaders::GetCryptLibHandle()), "i2d_X509"));
			if (!encode) return false;
			int size = encode(Certificate->Certificate, nullptr);
			if (size<=0) return false;
			std::vector<unsigned char> der(size);
			unsigned char *dst = der.data();
			if (encode(Certificate->Certificate, &dst)!=size) return false;
			if (!::CertAddEncodedCertificateToStore(store, X509_ASN_ENCODING,
				der.data(), size, CERT_STORE_ADD_USE_EXISTING, &cert)) return false;
			if (ADepth>0) {
				accepted = true;
				return true;
			}

			CERT_CHAIN_PARA chain_para = {};
			chain_para.cbSize = sizeof(chain_para);
			LPSTR usage = const_cast<LPSTR>(szOID_PKIX_KP_SERVER_AUTH);
			chain_para.RequestedUsage.dwType = USAGE_MATCH_TYPE_AND;
			chain_para.RequestedUsage.Usage.cUsageIdentifier = 1;
			chain_para.RequestedUsage.Usage.rgpszUsageIdentifier = &usage;
			if (!::CertGetCertificateChain(nullptr, cert, nullptr, store,
				&chain_para, CERT_CHAIN_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT |
				CERT_CHAIN_REVOCATION_ACCUMULATIVE_TIMEOUT, nullptr, &chain)) return false;

			if (host.IsEmpty()) return false;
			SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl_para = {};
			ssl_para.cbSize = sizeof(ssl_para);
			ssl_para.dwAuthType = AUTHTYPE_SERVER;
			ssl_para.pwszServerName = const_cast<wchar_t*>(host.c_str());
			CERT_CHAIN_POLICY_PARA policy = {};
			policy.cbSize = sizeof(policy);
			policy.pvExtraPolicyPara = &ssl_para;
			CERT_CHAIN_POLICY_STATUS status = {};
			status.cbSize = sizeof(status);
			if (!::CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &policy, &status)) return false;
			accepted = (status.dwError==0);
			if (!accepted) error = L"TLS証明書検証に失敗しました (0x" + IntToHex((int)status.dwError, 8) + L")";
			return accepted;
		}
		catch (...) {
			return false;
		}
	}
}

//---------------------------------------------------------------------------
UnicodeString make_RemoteTaskItem(const UnicodeString &cmd, const UnicodeString &path,
	bool is_dir, bool is_link, __int64 size, TDateTime time, const UnicodeString &dst)
{
	UnicodeString flg;
	if (is_dir)  flg += L"D";
	if (is_link) flg += L"L";
	return cmd + L"\t" + path + L"\t" + flg + L"\t" + IntToStr(size) + L"\t"
		+ FloatToStr((double)time) + L"\t" + dst;
}

//---------------------------------------------------------------------------
//RemoteClient
//---------------------------------------------------------------------------
RemoteClient::RemoteClient()
	: Ftp(nullptr), Ssl(nullptr), Sftp(nullptr), CertStore(nullptr), Transferring(false)
{
}
//---------------------------------------------------------------------------
RemoteClient::~RemoteClient()
{
	try {
		if (Ftp && Ftp->Connected()) Ftp->Disconnect();
	}
	catch (...) {
		try { Ftp->Disconnect(false); } catch (...) { ; }
	}
	delete Ftp;
	delete Ssl;
	delete Sftp;
	clear_cert_store(CertStore);
}
//---------------------------------------------------------------------------
bool __fastcall RemoteClient::VerifyPeer(TIdX509 *Certificate, bool AOk, int ADepth, int AError)
{
	return Ftp && verify_server_cert(Certificate, ADepth, Ftp->Host, CertStore, CertError);
}
//---------------------------------------------------------------------------
void __fastcall RemoteClient::FtpWork(TObject *ASender, TWorkMode AWorkMode, __int64 AWorkCount)
{
	if (!Transferring) return;
	if (Canceled && Canceled()) Abort();	//転送を打ち切る
	if (OnProgress) OnProgress(AWorkCount);
}
//---------------------------------------------------------------------------
void RemoteClient::Connect(const UnicodeString &host_item, const UnicodeString &host_key)
{
	TStringDynArray itm_buf = get_csv_array(host_item, 7 + 2, true);
	UnicodeString opt_str = itm_buf[6];
	UnicodeString host;
	int port_no;
	bool ipv6;
	ParseFTPAddress(itm_buf[1], host, port_no, ipv6);

	if (ContainsText(opt_str, L"SFTP")) {
		UnicodeString keyfile = itm_buf[7].IsEmpty()? EmptyStr : to_absolute_name(itm_buf[7]);
		Sftp = new SftpClient();
		Sftp->Connect(host, (port_no>0)? port_no : 22, ipv6);
		//ホスト鍵は画面の接続で確認して登録したものに限る
		if (host_key.IsEmpty() || !SameStr(Sftp->Fingerprint(), host_key))
			throw Exception(L"ホスト鍵が登録と一致しません");
		Sftp->Login(itm_buf[2], uncipher(itm_buf[3]), keyfile);
		return;
	}

	Ftp = new TIdFTP();
	Ssl = new TIdSSLIOHandlerSocketOpenSSL();
	Ssl->SSLOptions->SSLVersions = TIdSSLVersions() << sslvTLSv1_2;
	Ssl->SSLOptions->VerifyMode  = TIdSSLVerifyModeSet() << sslvrfPeer;
	Ssl->OnVerifyPeer = VerifyPeer;
	Ftp->IOHandler = Ssl;
	Ftp->OnWork    = FtpWork;
	Ftp->ConnectTimeout = 30000;
	Ftp->ReadTimeout    = 60000;

	Ftp->IPVersion = ipv6? Id_IPv6 : Id_IPv4;
	Ftp->Host	   = host;
	Ftp->Username  = itm_buf[2];
	Ftp->Password  = uncipher(itm_buf[3]);
	Ftp->Passive   = !ContainsText(opt_str, L"PORT");
	if (ContainsText(opt_str, L"IMPLICIT")) {
		Ftp->UseTLS = utUseImplicitTLS;
		Ftp->DataPortProtection = ftpdpsPrivate;
		Ftp->Port	= (port_no>0)? port_no : 990;
	}
	else if (ContainsText(opt_str, L"EXPLICIT")) {
		Ftp->UseTLS = utUseRequireTLS;
		Ftp->DataPortProtection = ftpdpsPrivate;
		Ftp->Port	= (port_no>0)? port_no : 21;
	}
	else {
		Ftp->UseTLS = utNoTLSSupport;
		Ftp->DataPortProtection = ftpdpsClear;
		Ftp->Port	= (port_no>0)? port_no : 21;
	}
	try {
		Ftp->Connect();
	}
	catch (Exception &e) {
		throw Exception(CertError.IsEmpty()? e.Message : e.Message + L" " + CertError);
	}
}
//---------------------------------------------------------------------------
bool RemoteClient::Connected()
{
	try {
		if (Sftp) return Sftp->Connected();
		return Ftp && Ftp->Connected();
	}
	catch (...) {
		return false;
	}
}
//---------------------------------------------------------------------------
//Indy は、ファイル名に「年」「日」があると中国語形式の日付と見なして解析に失敗する。
//英語形式の日付の行は、名前の部分のこれらの文字を一時的に置き換えてから解析する
//---------------------------------------------------------------------------
TIdFTPListItems *get_ftp_list(TIdFTP *ftp, std::unique_ptr<TIdFTPListItems> &own)
{
	own.reset();
	if (ftp->CanUseMLS) {
		ftp->List();
		return ftp->DirectoryListing;
	}

	auto lines = std::make_unique<TStringList>();
	try {
		ftp->List(lines.get(), L"-a", true);	//ドットで始まる名前も含める
	}
	catch (...) {
		lines->Clear();							//-a を受け付けないサーバー
		ftp->List(lines.get(), EmptyStr, true);
	}

	//Unix 形式の「月 日 時刻(または年)」までと、名前に分ける
	const UnicodeString ptn =
		L"^(.*?\\s(?:Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec)\\s+\\d{1,2}\\s+(?:\\d{1,2}:\\d{2}|\\d{4})\\s)(.*)$";
	//文字として使われないコードに置き換える
	const WideChar C_YEAR = 0xFDD0, C_DAY = 0xFDD1;

	for (int i=0; i<lines->Count; i++) {
		TMatch mt = TRegEx::Match(lines->Strings[i], ptn);
		if (!mt.Success) continue;
		UnicodeString name = mt.Groups.Item[2].Value;
		name = ReplaceStr(name, L"年", UnicodeString(C_YEAR));
		name = ReplaceStr(name, L"日", UnicodeString(C_DAY));
		lines->Strings[i] = mt.Groups.Item[1].Value + name;
	}

	own = std::make_unique<TIdFTPListItems>();
	if (lines->Count>0) {
		UnicodeString format;
		CheckListParse(lines.get(), own.get(), format, ftp->SystemDesc, true);
	}

	for (int i=0; i<own->Count; i++) {
		TIdFTPListItem *it = own->Items[i];
		UnicodeString name = ReplaceStr(it->FileName, UnicodeString(C_YEAR), L"年");
		it->FileName = ReplaceStr(name, UnicodeString(C_DAY), L"日");
	}
	return own.get();
}

//---------------------------------------------------------------------------
void RemoteClient::List(const UnicodeString &dnam, std::vector<RemoteEntry> &lst)
{
	lst.clear();
	auto add = [&](const RemoteEntry &e) {
		if (e.Name.IsEmpty() || e.Name==L"." || e.Name==L"..") return;
		//区切り文字やタブを含む名前は扱えない
		if (e.Name.Pos(L"/")>0 || e.Name.Pos(L"\t")>0) return;
		lst.push_back(e);
	};

	if (Sftp) {
		Sftp->ChangeDir(dnam);
		std::vector<SftpEntry> s_lst;
		Sftp->List(s_lst);
		for (const auto &s : s_lst) {
			RemoteEntry e;
			e.Name	 = s.Name;
			e.IsDir  = s.IsDir;
			e.IsLink = s.IsLink;
			e.Size	 = s.Size;
			e.Time	 = s.Time;
			add(e);
		}
		return;
	}

	Ftp->ChangeDir(dnam);
	std::unique_ptr<TIdFTPListItems> own;
	TIdFTPListItems *items = get_ftp_list(Ftp, own);
	for (int i=0; i<items->Count; i++) {
		TIdFTPListItem *it = items->Items[i];
		const TIdDirItemType typ = it->ItemType;
		if (typ!=ditDirectory && typ!=ditFile && typ!=ditSymbolicLink && typ!=ditSymbolicLinkDir) continue;
		RemoteEntry e;
		e.Name	 = it->FileName;
		//FTP はリンク先の種類が分からないので、リンクはディレクトリと同じ扱いにする
		e.IsLink = (typ==ditSymbolicLink || typ==ditSymbolicLinkDir);
		e.IsDir  = (typ==ditDirectory) || e.IsLink;
		e.Size	 = it->Size;
		e.Time	 = it->ModifiedDate;
		add(e);
	}
}
//---------------------------------------------------------------------------
void RemoteClient::MakeDir(const UnicodeString &dnam)
{
	if (Sftp) Sftp->MakeDir(dnam); else Ftp->MakeDir(dnam);
}
//---------------------------------------------------------------------------
void RemoteClient::RemoveDir(const UnicodeString &dnam)
{
	//削除するディレクトリから抜けておく
	const int p = dnam.LastDelimiter(L"/");
	const UnicodeString parent = (p>1)? dnam.SubString(1, p - 1) : UnicodeString(L"/");
	if (Sftp) {
		Sftp->ChangeDir(parent);
		Sftp->RemoveDir(dnam);
	}
	else {
		Ftp->ChangeDir(parent);
		Ftp->RemoveDir(dnam);
	}
}
//---------------------------------------------------------------------------
void RemoteClient::Delete(const UnicodeString &fnam)
{
	if (Sftp) Sftp->Delete(fnam); else Ftp->Delete(fnam);
}
//---------------------------------------------------------------------------
bool RemoteClient::Get(const UnicodeString &fnam, const UnicodeString &local_fnam, bool text)
{
	if (Canceled && Canceled()) return false;
	if (Sftp) {
		Sftp->OnProgress = [this](__int64 n) { if (OnProgress) OnProgress(n); };
		Sftp->OnIdle	 = [this]() { if (Canceled && Canceled()) Sftp->Abort(); };
		Sftp->Get(fnam, local_fnam);
		Sftp->OnIdle = nullptr;
		return !Sftp->Aborted();
	}

	try {
		Transferring = true;
		{
			SCOPE_EXIT( Transferring = false; );
			Ftp->TransferType = text? ftASCII : ftBinary;
			Ftp->Get(fnam, local_fnam, true);
		}
	}
	catch (...) {
		if (Canceled && Canceled()) return false;
		throw;
	}
	return !(Canceled && Canceled());
}
//---------------------------------------------------------------------------
bool RemoteClient::Put(const UnicodeString &local_fnam, const UnicodeString &fnam, bool text)
{
	if (Canceled && Canceled()) return false;
	if (Sftp) {
		Sftp->OnProgress = [this](__int64 n) { if (OnProgress) OnProgress(n); };
		Sftp->OnIdle	 = [this]() { if (Canceled && Canceled()) Sftp->Abort(); };
		Sftp->Put(local_fnam, fnam);
		Sftp->OnIdle = nullptr;
		return !Sftp->Aborted();
	}

	try {
		Transferring = true;
		{
			SCOPE_EXIT( Transferring = false; );
			Ftp->TransferType = text? ftASCII : ftBinary;
			Ftp->Put(local_fnam, fnam);
		}
	}
	catch (...) {
		if (Canceled && Canceled()) return false;
		throw;
	}
	return !(Canceled && Canceled());
}
//---------------------------------------------------------------------------
void RemoteClient::SetModTime(const UnicodeString &fnam, TDateTime dt)
{
	if (Sftp) {
		Sftp->SetModTime(fnam, dt);
		return;
	}
	try {
		Ftp->SetModTime(fnam, dt);
	}
	catch (...) {
		if (Ftp->IsExtSupported(L"MFMT")) return;
		//FEAT に出さなくても MFMT が通るサーバーがある
		try {
			Ftp->Capabilities->Add(L"MFMT");
			Ftp->SetModTime(fnam, dt);
		}
		catch (...) { ; }
	}
}

//---------------------------------------------------------------------------
//RemotePrefetcher (イメージビューアの先読み)
//---------------------------------------------------------------------------
struct RemotePrefetcher::Shared
{
	std::mutex Lock;
	std::deque<PrefetchItem> Queue;
	std::deque<PrefetchItem> Done;
	std::vector<UnicodeString> Failed;	//取得に失敗した項目は繰り返さない
	UnicodeString Loading;
	UnicodeString Error;
	std::atomic<bool> Stop{false};
};

namespace {

std::atomic<int> PrefetchThreadCount{0};
std::atomic<int> PrefetchDirSerial{0};

//---------------------------------------------------------------------------
class TPrefetchThread : public TThread
{
private:
	std::shared_ptr<RemotePrefetcher::Shared> Data;
	UnicodeString HostItem, HostKey, TmpDir;
	bool KeepTime;
	std::unique_ptr<RemoteClient> Client;

	bool Download(PrefetchItem &item);
	void __fastcall Execute();

public:
	__fastcall TPrefetchThread(std::shared_ptr<RemotePrefetcher::Shared> data,
		const UnicodeString &host_item, const UnicodeString &host_key,
		const UnicodeString &tmp_dir, bool keep_time)
		: TThread(true), Data(data), HostItem(host_item), HostKey(host_key),
		  TmpDir(tmp_dir), KeepTime(keep_time)
	{
		FreeOnTerminate = true;
		PrefetchThreadCount++;
	}
};
//---------------------------------------------------------------------------
//1 項目を取得する。接続できない場合は例外を送出する
bool TPrefetchThread::Download(PrefetchItem &item)
{
	//ファイルごとに別のフォルダに保存して、名前の衝突を避ける
	UnicodeString dnam;
	do {
		dnam = IncludeTrailingPathDelimiter(TmpDir) + L"pf" + IntToStr(++PrefetchDirSerial);
	} while (dir_exists(dnam));
	if (!create_ForceDirs(dnam)) return false;

	const UnicodeString local = IncludeTrailingPathDelimiter(dnam) + item.FileName;
	const UnicodeString part  = local + L".~ftp";

	//待機中にサーバーが接続を閉じていた場合のため、1 回だけ接続し直す
	for (int n=0; n<2 && !Data->Stop; n++) {
		if (!Client || !Client->Connected()) {
			std::unique_ptr<RemoteClient> client = std::make_unique<RemoteClient>();
			std::shared_ptr<RemotePrefetcher::Shared> data = Data;
			client->Canceled = [data]() -> bool { return data->Stop; };
			client->Connect(HostItem, HostKey);
			Client = std::move(client);
		}

		try {
			if (!Client->Get(item.Remote, part, false)) break;
			if (!::MoveFileW(cv_ex_filename(part).c_str(), cv_ex_filename(local).c_str())) break;
			if (KeepTime) set_file_age(local, item.Time);
			item.Local = local;
			return true;
		}
		catch (...) {
			::DeleteFileW(cv_ex_filename(part).c_str());
			Client.reset();
		}
	}

	::DeleteFileW(cv_ex_filename(part).c_str());
	return false;
}
//---------------------------------------------------------------------------
void __fastcall TPrefetchThread::Execute()
{
	try {
		while (!Data->Stop) {
			PrefetchItem item;
			bool has_item = false;
			{
				std::lock_guard<std::mutex> lock(Data->Lock);
				if (!Data->Queue.empty()) {
					item = Data->Queue.front();
					Data->Queue.pop_front();
					Data->Loading = item.Name;
					has_item = true;
				}
			}
			if (!has_item) {
				::Sleep(20);
				continue;
			}

			item.Ok = Download(item);

			std::lock_guard<std::mutex> lock(Data->Lock);
			if (!item.Ok) Data->Failed.push_back(item.Name);
			Data->Done.push_back(item);
			Data->Loading = EmptyStr;
		}
	}
	catch (Exception &e) {
		//接続できない (接続数の制限など) 場合は先読みをやめる
		std::lock_guard<std::mutex> lock(Data->Lock);
		Data->Error = e.Message;
		Data->Queue.clear();
		Data->Loading = EmptyStr;
		Data->Stop = true;
	}
	catch (...) {
		std::lock_guard<std::mutex> lock(Data->Lock);
		Data->Error = L"不明なエラー";
		Data->Queue.clear();
		Data->Loading = EmptyStr;
		Data->Stop = true;
	}

	Client.reset();
	PrefetchThreadCount--;
}
}

//---------------------------------------------------------------------------
//RemoteSizeCalc (サーバー上のディレクトリ容量の計算)
//---------------------------------------------------------------------------
struct RemoteSizeCalc::Shared
{
	std::mutex Lock;
	std::vector<RemoteDirSize> Results;
	std::vector<UnicodeString> Warnings;
	UnicodeString Current;
	UnicodeString Error;
	std::atomic<bool> Stop{false};
	std::atomic<bool> Finished{false};
};

namespace {

const int MAX_CALC_DEPTH = 100;		//サーバーが同じ階層を返し続ける場合の打ち切り

//---------------------------------------------------------------------------
class TSizeCalcThread : public TThread
{
private:
	std::shared_ptr<RemoteSizeCalc::Shared> Data;
	UnicodeString HostItem, HostKey;
	std::vector<RemoteDirSize> Targets;
	std::unique_ptr<RemoteClient> Client;
	int FailCount;						//連続して取得に失敗した回数

	void Connect();
	bool List(const UnicodeString &dnam, std::vector<RemoteEntry> &lst);
	void Warn(const UnicodeString &msg);
	void Calc(RemoteDirSize &item);
	void __fastcall Execute();

public:
	__fastcall TSizeCalcThread(std::shared_ptr<RemoteSizeCalc::Shared> data,
		const UnicodeString &host_item, const UnicodeString &host_key,
		const std::vector<RemoteDirSize> &targets)
		: TThread(true), Data(data), HostItem(host_item), HostKey(host_key),
		  Targets(targets), FailCount(0)
	{
		FreeOnTerminate = true;
		PrefetchThreadCount++;		//終了処理で待つ対象に含める
	}
};
//---------------------------------------------------------------------------
void TSizeCalcThread::Connect()
{
	Client.reset();
	std::unique_ptr<RemoteClient> client = std::make_unique<RemoteClient>();
	std::shared_ptr<RemoteSizeCalc::Shared> data = Data;
	client->Canceled = [data]() -> bool { return data->Stop; };
	client->Connect(HostItem, HostKey);
	Client = std::move(client);
}
//---------------------------------------------------------------------------
void TSizeCalcThread::Warn(const UnicodeString &msg)
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	Data->Warnings.push_back(msg);
}
//---------------------------------------------------------------------------
//一覧を取得する。そのディレクトリだけ読めない場合は false、接続できない場合は例外
bool TSizeCalcThread::List(const UnicodeString &dnam, std::vector<RemoteEntry> &lst)
{
	for (int n=0; n<2; n++) {
		if (!Client || !Client->Connected()) Connect();
		try {
			Client->List(dnam, lst);
			FailCount = 0;
			return true;
		}
		catch (Exception &e) {
			//切断された場合や失敗が続く場合は、接続し直して 1 回だけやり直す
			if (n==0 && (!Client->Connected() || ++FailCount>=3)) {
				FailCount = 0;
				Client.reset();
				continue;
			}
			Warn(dnam + L" : " + e.Message);
			break;
		}
	}
	return false;
}
//---------------------------------------------------------------------------
void TSizeCalcThread::Calc(RemoteDirSize &item)
{
	std::vector<std::pair<UnicodeString, int>> stack;
	stack.push_back(std::make_pair(item.Path, 0));

	bool top = true;
	while (!stack.empty() && !Data->Stop) {
		const UnicodeString dnam = stack.back().first;
		const int depth = stack.back().second;
		stack.pop_back();

		std::vector<RemoteEntry> lst;
		if (!List(dnam, lst)) {
			if (top) return;		//対象そのものが読めない場合は、結果にしない
			continue;
		}
		top = false;

		for (const auto &e : lst) {
			if (!e.IsDir) {
				item.Size += e.Size;
				item.FileCount++;
				continue;
			}
			item.DirCount++;
			if (e.IsLink) continue;
			const UnicodeString sub = (EndsStr(L"/", dnam)? dnam : dnam + L"/") + e.Name;
			if (depth<MAX_CALC_DEPTH) stack.push_back(std::make_pair(sub, depth + 1));
			else Warn(sub + L" : 階層が深すぎます");
		}
	}
	if (Data->Stop) return;

	std::lock_guard<std::mutex> lock(Data->Lock);
	Data->Results.push_back(item);
}
//---------------------------------------------------------------------------
void __fastcall TSizeCalcThread::Execute()
{
	try {
		for (auto &item : Targets) {
			if (Data->Stop) break;
			{
				std::lock_guard<std::mutex> lock(Data->Lock);
				Data->Current = item.Name;
			}
			Calc(item);
		}
	}
	catch (Exception &e) {
		std::lock_guard<std::mutex> lock(Data->Lock);
		Data->Error = e.Message;
	}
	catch (...) {
		std::lock_guard<std::mutex> lock(Data->Lock);
		Data->Error = L"不明なエラー";
	}

	Client.reset();
	Data->Finished = true;
	PrefetchThreadCount--;
}
}

//---------------------------------------------------------------------------
RemoteSizeCalc::RemoteSizeCalc(const UnicodeString &host_item, const UnicodeString &host_key,
	const std::vector<RemoteDirSize> &targets)
	: Data(std::make_shared<Shared>())
{
	TSizeCalcThread *th = new TSizeCalcThread(Data, host_item, host_key, targets);
	th->Start();
}
//---------------------------------------------------------------------------
RemoteSizeCalc::~RemoteSizeCalc()
{
	Data->Stop = true;
}
//---------------------------------------------------------------------------
bool RemoteSizeCalc::IsFinished()
{
	return Data->Finished;
}
//---------------------------------------------------------------------------
UnicodeString RemoteSizeCalc::CurrentName()
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	return Data->Current;
}
//---------------------------------------------------------------------------
void RemoteSizeCalc::GetResults(std::vector<RemoteDirSize> &lst)
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	lst = Data->Results;
}
//---------------------------------------------------------------------------
void RemoteSizeCalc::GetWarnings(TStringList *lst)
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	for (const auto &s : Data->Warnings) lst->Add(s);
}
//---------------------------------------------------------------------------
UnicodeString RemoteSizeCalc::Error()
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	return Data->Error;
}

//---------------------------------------------------------------------------
RemotePrefetcher::RemotePrefetcher(const UnicodeString &host_item, const UnicodeString &host_key,
	const UnicodeString &tmp_dir, bool keep_time)
	: Data(std::make_shared<Shared>())
{
	TPrefetchThread *th = new TPrefetchThread(Data, host_item, host_key, tmp_dir, keep_time);
	th->Start();
}
//---------------------------------------------------------------------------
RemotePrefetcher::~RemotePrefetcher()
{
	Data->Stop = true;
}
//---------------------------------------------------------------------------
void RemotePrefetcher::SetQueue(const std::vector<PrefetchItem> &items)
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	Data->Queue.clear();
	if (Data->Stop) return;
	for (const auto &item : items) {
		if (SameStr(item.Name, Data->Loading)) continue;
		bool skip = false;
		for (const auto &s : Data->Failed) if (SameStr(s, item.Name)) { skip = true; break; }
		for (const auto &d : Data->Done)   if (SameStr(d.Name, item.Name)) { skip = true; break; }
		if (!skip) Data->Queue.push_back(item);
	}
}
//---------------------------------------------------------------------------
bool RemotePrefetcher::IsLoading(const UnicodeString &name)
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	return !Data->Stop && SameStr(Data->Loading, name);
}
//---------------------------------------------------------------------------
void RemotePrefetcher::Remove(const UnicodeString &name)
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	for (auto it=Data->Queue.begin(); it!=Data->Queue.end(); ) {
		if (SameStr(it->Name, name)) it = Data->Queue.erase(it); else ++it;
	}
}
//---------------------------------------------------------------------------
bool RemotePrefetcher::TakeDone(PrefetchItem &item)
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	if (Data->Done.empty()) return false;
	item = Data->Done.front();
	Data->Done.pop_front();
	return true;
}
//---------------------------------------------------------------------------
UnicodeString RemotePrefetcher::TakeError()
{
	std::lock_guard<std::mutex> lock(Data->Lock);
	UnicodeString ret = Data->Error;
	Data->Error = EmptyStr;
	return ret;
}
//---------------------------------------------------------------------------
void RemotePrefetcher::WaitAll(DWORD timeout)
{
	const DWORD start = ::GetTickCount();
	while (PrefetchThreadCount>0 && ::GetTickCount() - start<timeout) ::Sleep(10);
}

//---------------------------------------------------------------------------
//ここから TTaskThread の処理
//---------------------------------------------------------------------------
namespace {

//サーバー上の名前が、ローカルのファイル名として使えるか
bool is_valid_local_name(const UnicodeString &name)
{
	if (name.IsEmpty() || name==L"." || name==L"..") return false;
	for (int i=1; i<=name.Length(); i++) {
		const WideChar c = name[i];
		if (c<L' ' || wcschr(L"\\/:*?\"<>|", c)) return false;
	}
	const WideChar last = name[name.Length()];
	if (last==L'.' || last==L' ') return false;
	const int p = name.Pos(L".");
	const UnicodeString base = ((p>0)? name.SubString(1, p - 1) : name).UpperCase();
	if (base==L"CON" || base==L"PRN" || base==L"AUX" || base==L"NUL") return false;
	if (base.Length()==4 && (StartsStr(L"COM", base) || StartsStr(L"LPT", base))
		&& base[4]>=L'1' && base[4]<=L'9') return false;
	return true;
}
//---------------------------------------------------------------------------
//シンボリックリンクかジャンクションのディレクトリか
bool is_dir_link(const UnicodeString &dnam)
{
	WIN32_FIND_DATAW fd;
	HANDLE h = ::FindFirstFileW(cv_ex_filename(ExcludeTrailingPathDelimiter(dnam)).c_str(), &fd);
	if (h==INVALID_HANDLE_VALUE) return false;
	::FindClose(h);
	return (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
		&& (fd.dwReserved0==IO_REPARSE_TAG_SYMLINK || fd.dwReserved0==IO_REPARSE_TAG_MOUNT_POINT);
}
//---------------------------------------------------------------------------
UnicodeString join_remote(const UnicodeString &dnam, const UnicodeString &name)
{
	return EndsStr(L"/", dnam)? dnam + name : dnam + L"/" + name;
}
//---------------------------------------------------------------------------
//ログの名前表示は '\' 区切りで扱う
UnicodeString log_path(const UnicodeString &path)
{
	return ReplaceStr(path, L"/", L"\\");
}
}

//---------------------------------------------------------------------------
//RemoteEditor (サーバー上のファイルの編集)
//---------------------------------------------------------------------------
struct RemoteEditor::Shared
{
	struct Job
	{
		UnicodeString HostItem, HostKey, Remote, Local, Base, Work, Check;
		bool Force;
	};

	std::mutex Lock;
	std::deque<Job> Queue;
	std::deque<RemoteEditResult> Done;
	std::atomic<bool> Stop{false};
};

namespace {

//---------------------------------------------------------------------------
//ファイルの更新日時とサイズ。無い場合は false
bool get_file_state(const UnicodeString &fnam, __int64 &time, __int64 &size)
{
	WIN32_FILE_ATTRIBUTE_DATA d;
	if (!::GetFileAttributesExW(cv_ex_filename(fnam).c_str(), GetFileExInfoStandard, &d)) return false;
	if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false;
	time = ((__int64)d.ftLastWriteTime.dwHighDateTime<<32) | d.ftLastWriteTime.dwLowDateTime;
	size = ((__int64)d.nFileSizeHigh<<32) | d.nFileSizeLow;
	return true;
}
//---------------------------------------------------------------------------
//内容が同じか。読めない場合は false
bool is_same_content(const UnicodeString &fnam1, const UnicodeString &fnam2)
{
	try {
		auto fs1 = std::make_unique<TFileStream>(cv_ex_filename(fnam1), fmOpenRead | fmShareDenyNone);
		auto fs2 = std::make_unique<TFileStream>(cv_ex_filename(fnam2), fmOpenRead | fmShareDenyNone);
		__int64 size = fs1->Size;
		if (size!=fs2->Size) return false;
		std::vector<char> buf1(0x10000), buf2(0x10000);
		while (size>0) {
			const int n = (int)std::min<__int64>(size, (__int64)buf1.size());
			fs1->ReadBuffer(buf1.data(), n);
			fs2->ReadBuffer(buf2.data(), n);
			if (memcmp(buf1.data(), buf2.data(), n)!=0) return false;
			size -= n;
		}
		return true;
	}
	catch (...) {
		return false;
	}
}
//---------------------------------------------------------------------------
//上書きコピー (コピー先のディレクトリは作成する)
bool copy_over(const UnicodeString &src, const UnicodeString &dst)
{
	const UnicodeString dnam = ExtractFilePath(dst);
	if (!dir_exists(dnam) && !create_ForceDirs(dnam)) return false;
	const UnicodeString d = cv_ex_filename(dst);
	const DWORD attr = ::GetFileAttributesW(d.c_str());
	if (attr!=INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY))
		::SetFileAttributesW(d.c_str(), attr & ~FILE_ATTRIBUTE_READONLY);
	return ::CopyFileW(cv_ex_filename(src).c_str(), d.c_str(), FALSE);
}
//---------------------------------------------------------------------------
//編集用コピーに対応する作業ファイル (sub: .base / .work / .check)
UnicodeString edit_side_name(const UnicodeString &local, const UnicodeString &sub)
{
	const UnicodeString root = RemoteEditor::RootDir();
	return root + sub + L"\\" + local.SubString(root.Length() + 1, local.Length() - root.Length());
}
//---------------------------------------------------------------------------
//サーバー上の名前を、ローカルで使える名前にする
UnicodeString safe_local_name(const UnicodeString &name)
{
	UnicodeString ret = name;
	for (int i=1; i<=ret.Length(); i++) {
		if (ret[i]<L' ' || wcschr(L"\\/:*?\"<>|", ret[i])) ret[i] = L'_';
	}
	if (!ret.IsEmpty() && (ret[ret.Length()]==L'.' || ret[ret.Length()]==L' ')) ret[ret.Length()] = L'_';
	return is_valid_local_name(ret)? ret : L"_" + ret;
}
//---------------------------------------------------------------------------
class TUploadThread : public TThread
{
private:
	std::shared_ptr<RemoteEditor::Shared> Data;
	std::unique_ptr<RemoteClient> Client;
	UnicodeString ClientItem;

	void Upload(const RemoteEditor::Shared::Job &job, RemoteEditResult &res);
	void __fastcall Execute();

public:
	__fastcall TUploadThread(std::shared_ptr<RemoteEditor::Shared> data) : TThread(true), Data(data)
	{
		FreeOnTerminate = true;
		PrefetchThreadCount++;
	}
};
//---------------------------------------------------------------------------
//サーバーの内容が原本と同じことを確かめてから、アップロードする
void TUploadThread::Upload(const RemoteEditor::Shared::Job &job, RemoteEditResult &res)
{
	if (!Client || !Client->Connected() || !SameStr(ClientItem, job.HostItem)) {
		Client.reset();
		std::unique_ptr<RemoteClient> client = std::make_unique<RemoteClient>();
		std::shared_ptr<RemoteEditor::Shared> data = Data;
		client->Canceled = [data]() -> bool { return data->Stop; };
		client->Connect(job.HostItem, job.HostKey);
		Client = std::move(client);
		ClientItem = job.HostItem;
	}

	if (!job.Force) {
		const int p = job.Remote.LastDelimiter(L"/");
		const UnicodeString dnam = (p>1)? job.Remote.SubString(1, p - 1) : UnicodeString(L"/");
		const UnicodeString name = job.Remote.SubString(p + 1, job.Remote.Length() - p);
		std::vector<RemoteEntry> lst;
		Client->List(dnam, lst);
		bool found = false;
		for (const auto &e : lst) if (SameStr(e.Name, name)) { found = true; break; }
		if (!found) {
			res.Kind = RemoteEditResult::MISSING;
			return;
		}

		const UnicodeString check_dir = ExtractFilePath(job.Check);
		if (!dir_exists(check_dir) && !create_ForceDirs(check_dir)) throw Exception(L"作業フォルダを作成できません");
		if (!Client->Get(job.Remote, job.Check, false)) throw Exception(L"中断しました");
		//送る内容と同じなら、そのまま送ってよい
		if (!is_same_content(job.Check, job.Base) && !is_same_content(job.Check, job.Work)) {
			res.Kind = RemoteEditResult::CONFLICT;
			return;
		}
	}

	res.PutFailed = true;
	if (!Client->Put(job.Work, job.Remote, false)) throw Exception(L"中断しました");
	res.PutFailed = false;
	if (!copy_over(job.Work, job.Base)) throw Exception(L"原本を更新できません");
	res.Kind = RemoteEditResult::OK;
}
//---------------------------------------------------------------------------
void __fastcall TUploadThread::Execute()
{
	while (!Data->Stop) {
		RemoteEditor::Shared::Job job;
		bool has_job = false;
		{
			std::lock_guard<std::mutex> lock(Data->Lock);
			if (!Data->Queue.empty()) {
				job = Data->Queue.front();
				Data->Queue.pop_front();
				has_job = true;
			}
		}
		if (!has_job) {
			Client.reset();		//接続は待機中に保持しない
			::Sleep(50);
			continue;
		}

		RemoteEditResult res;
		res.Kind	  = RemoteEditResult::ERR;
		res.HostItem  = job.HostItem;
		res.Remote	  = job.Remote;
		res.Local	  = job.Local;
		res.PutFailed = false;
		try {
			Upload(job, res);
		}
		catch (Exception &e) {
			res.Message = e.Message;
			Client.reset();
		}
		catch (...) {
			res.Message = L"不明なエラー";
			Client.reset();
		}
		::DeleteFileW(cv_ex_filename(job.Check).c_str());
		::DeleteFileW(cv_ex_filename(job.Work).c_str());

		std::lock_guard<std::mutex> lock(Data->Lock);
		Data->Done.push_back(res);
	}

	Client.reset();
	PrefetchThreadCount--;
}
}

//---------------------------------------------------------------------------
RemoteEditor::RemoteEditor()
	: Data(std::make_shared<Shared>())
{
	TUploadThread *th = new TUploadThread(Data);
	th->Start();
}
//---------------------------------------------------------------------------
RemoteEditor::~RemoteEditor()
{
	Data->Stop = true;
}
//---------------------------------------------------------------------------
//NyanFi の一時ディレクトリは接続や起動のたびに消すので、別の場所にする
UnicodeString RemoteEditor::RootDir()
{
	wchar_t buf[MAX_PATH + 1] = {};
	::GetTempPathW(MAX_PATH, buf);
	wchar_t long_buf[1024] = {};
	const DWORD n = ::GetLongPathNameW(buf, long_buf, 1024);
	const UnicodeString tmp = (n>0 && n<1024)? UnicodeString(long_buf) : UnicodeString(buf);
	return IncludeTrailingPathDelimiter(tmp) + L"NyanFiEdit\\";
}
//---------------------------------------------------------------------------
RemoteEditor::Item *RemoteEditor::Find(const UnicodeString &local)
{
	for (auto &item : Items) if (SameText(item.Local, local)) return &item;
	return nullptr;
}
//---------------------------------------------------------------------------
//編集用コピーのパス:  ルート\ユーザー@ホスト\サーバー上のパス
UnicodeString RemoteEditor::LocalName(const UnicodeString &host_item, const UnicodeString &remote)
{
	TStringDynArray itm_buf = get_csv_array(host_item, 7 + 2, true);
	UnicodeString host;
	int port_no;
	bool ipv6;
	ParseFTPAddress(itm_buf[1], host, port_no, ipv6);
	UnicodeString server = itm_buf[2] + L"@" + host;
	if (port_no>0) server.cat_sprintf(L"_%u", port_no);
	const UnicodeString top = RootDir() + safe_local_name(server) + L"\\";

	TStringDynArray parts = SplitString(remote, L"/");
	UnicodeString rel, name;
	for (int i=0; i<parts.Length; i++) {
		if (parts[i].IsEmpty()) continue;
		name = safe_local_name(parts[i]);
		cat_separator(rel, L"\\");
		rel += name;
	}

	//長すぎる場合は、パスから求めた値のフォルダにまとめる
	if (top.Length() + rel.Length()>240) {
		unsigned int hash = 2166136261u;
		for (int i=1; i<=remote.Length(); i++) hash = (hash ^ remote[i]) * 16777619u;
		rel = L"~long\\" + IntToHex((int)hash, 8) + L"\\" + name;
	}

	//大文字小文字だけ違うなど、別のファイルが同じ名前になる場合は分ける
	UnicodeString local = top + rel;
	for (int n=2; ; n++) {
		Item *item = Find(local);
		if (!item || SameStr(item->Remote, remote)) break;
		local = top + L"~" + IntToStr(n) + L"\\" + rel;
	}
	return local;
}
//---------------------------------------------------------------------------
UnicodeString RemoteEditor::FindUnsynced(const UnicodeString &host_item, const UnicodeString &host_key,
	const UnicodeString &remote)
{
	const UnicodeString local = LocalName(host_item, remote);
	const UnicodeString base  = edit_side_name(local, L".base");
	__int64 time, size;
	if (!get_file_state(local, time, size)) return EmptyStr;

	Item *item = Find(local);
	if (item) {
		item->HostItem = host_item;
		item->HostKey  = host_key;
		return (item->Busy || item->Unsynced || !is_same_content(local, base))? local : EmptyStr;
	}

	//前回の起動で残った未反映のコピー
	if (!file_exists(base) || is_same_content(local, base)) return EmptyStr;
	Item it = {host_item, host_key, remote, local, time, size, time, size, false, true};
	Items.push_back(it);
	return local;
}
//---------------------------------------------------------------------------
UnicodeString RemoteEditor::Add(const UnicodeString &host_item, const UnicodeString &host_key,
	const UnicodeString &remote, const UnicodeString &downloaded)
{
	const UnicodeString local = LocalName(host_item, remote);
	const UnicodeString base  = edit_side_name(local, L".base");
	if (!copy_over(downloaded, base) || !copy_over(downloaded, local))
		throw Exception(L"編集用のコピーを作成できません");
	set_file_age(base, Now());		//古いコピーの削除の判定に使う

	Item it = {host_item, host_key, remote, local, 0, 0, 0, 0, false, false};
	get_file_state(local, it.DoneTime, it.DoneSize);
	it.SeenTime = it.DoneTime;
	it.SeenSize = it.DoneSize;
	Item *item = Find(local);
	if (item) *item = it; else Items.push_back(it);
	return local;
}
//---------------------------------------------------------------------------
//現在の内容を写して、アップロードを予約する
void RemoteEditor::Upload(Item &item, bool force)
{
	Shared::Job job;
	job.HostItem = item.HostItem;
	job.HostKey  = item.HostKey;
	job.Remote	 = item.Remote;
	job.Local	 = item.Local;
	job.Base	 = edit_side_name(item.Local, L".base");
	job.Work	 = edit_side_name(item.Local, L".work");
	job.Check	 = edit_side_name(item.Local, L".check");
	job.Force	 = force;

	__int64 time, size;
	if (!get_file_state(item.Local, time, size) || !copy_over(item.Local, job.Work)) return;
	item.DoneTime = item.SeenTime = time;
	item.DoneSize = item.SeenSize = size;
	item.Busy = true;

	std::lock_guard<std::mutex> lock(Data->Lock);
	Data->Queue.push_back(job);
}
//---------------------------------------------------------------------------
void RemoteEditor::Poll()
{
	for (auto &item : Items) {
		if (item.Busy) continue;
		__int64 time, size;
		if (!get_file_state(item.Local, time, size)) continue;
		if (time==item.DoneTime && size==item.DoneSize) continue;
		//書き込みが落ち着くまで待つ
		if (time!=item.SeenTime || size!=item.SeenSize) {
			item.SeenTime = time;
			item.SeenSize = size;
			continue;
		}
		//書き込み中は読み取りを共有できない
		HANDLE h = ::CreateFileW(cv_ex_filename(item.Local).c_str(), GENERIC_READ,
			FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
		if (h==INVALID_HANDLE_VALUE) continue;
		::CloseHandle(h);

		if (is_same_content(item.Local, edit_side_name(item.Local, L".base"))) {
			item.DoneTime = time;
			item.DoneSize = size;
			item.Unsynced = false;
			continue;
		}
		Upload(item, false);
	}
}
//---------------------------------------------------------------------------
bool RemoteEditor::TakeResult(RemoteEditResult &res)
{
	{
		std::lock_guard<std::mutex> lock(Data->Lock);
		if (Data->Done.empty()) return false;
		res = Data->Done.front();
		Data->Done.pop_front();
	}
	Item *item = Find(res.Local);
	if (item) {
		item->Busy	   = false;
		item->Unsynced = (res.Kind!=RemoteEditResult::OK);
	}
	return true;
}
//---------------------------------------------------------------------------
void RemoteEditor::Retry(const UnicodeString &local, bool force)
{
	Item *item = Find(local);
	if (item && !item->Busy) Upload(*item, force);
}
//---------------------------------------------------------------------------
bool RemoteEditor::IsBusy()
{
	for (const auto &item : Items) if (item.Busy) return true;
	return false;
}
//---------------------------------------------------------------------------
void RemoteEditor::GetUnsynced(TStringList *lst)
{
	for (const auto &item : Items) {
		__int64 time, size;
		if (!get_file_state(item.Local, time, size)) continue;
		if (item.Busy || item.Unsynced || !is_same_content(item.Local, edit_side_name(item.Local, L".base")))
			lst->Add(item.Remote);
	}
}
//---------------------------------------------------------------------------
void RemoteEditor::CleanupOld(int days)
{
	const UnicodeString root = RootDir();
	if (!dir_exists(root)) return;

	auto f_lst = std::make_unique<TStringList>();
	get_files(ExcludeTrailingPathDelimiter(root), L"*.*", f_lst.get(), true);
	for (int i=0; i<f_lst->Count; i++) {
		const UnicodeString local = f_lst->Strings[i];
		const UnicodeString rel = local.SubString(root.Length() + 1, local.Length() - root.Length());
		if (StartsStr(L".", rel)) continue;
		const UnicodeString base = edit_side_name(local, L".base");
		if (!file_exists(base) || (double)(Now() - get_file_age(base))<days) continue;
		if (!is_same_content(local, base)) continue;	//未反映のものは残す
		delete_File(local);
		delete_File(base);
		//空になったフォルダを消す
		for (UnicodeString f : {local, base}) {
			for (;;) {
				f = ExtractFileDir(f);
				if (f.Length()<root.Length() || !::RemoveDirectoryW(cv_ex_filename(f).c_str())) break;
			}
		}
	}
}

//---------------------------------------------------------------------------
//ArcEditor (書庫内のファイルの編集)
//---------------------------------------------------------------------------
namespace {

//書庫内の name を dst に展開する。該当する項目が無い場合は found が false
bool extract_arc_item(SpiUnit *spi, const UnicodeString &arc, const UnicodeString &name,
	const UnicodeString &dst, bool &found)
{
	found = false;
	std::vector<spi_item> items;
	if (!spi->GetItems(arc, items)) return false;

	//大文字小文字まで一致する項目を優先する
	const spi_item *p = nullptr;
	for (const spi_item &item : items) {
		if (item.is_dir) continue;
		if (SameStr(item.name, name)) { p = &item; break; }
		if (!p && SameText(item.name, name)) p = &item;
	}
	if (!p) return true;
	found = true;

	const UnicodeString dnam = ExtractFilePath(dst);
	if (!dir_exists(dnam) && !create_ForceDirs(dnam)) return false;
	::DeleteFileW(cv_ex_filename(dst).c_str());
	return spi->SaveItem(arc, *p, dst);
}

}
//---------------------------------------------------------------------------
ArcEditor::Item *ArcEditor::Find(const UnicodeString &local)
{
	for (auto &item : Items) if (SameText(item.Local, local)) return &item;
	return nullptr;
}
//---------------------------------------------------------------------------
//編集用コピーのパス:  ルート\~arc\書庫名_パスから求めた値\書庫内のパス
UnicodeString ArcEditor::LocalName(const UnicodeString &arc, const UnicodeString &name)
{
	const UnicodeString key = arc.LowerCase();
	unsigned int hash = 2166136261u;
	for (int i=1; i<=key.Length(); i++) hash = (hash ^ key[i]) * 16777619u;
	const UnicodeString top = RemoteEditor::RootDir() + L"~arc\\"
		+ safe_local_name(ExtractFileName(arc)) + L"_" + IntToHex((int)hash, 8) + L"\\";

	TStringDynArray parts = SplitString(name, L"\\");
	UnicodeString rel, leaf;
	for (int i=0; i<parts.Length; i++) {
		if (parts[i].IsEmpty()) continue;
		leaf = safe_local_name(parts[i]);
		cat_separator(rel, L"\\");
		rel += leaf;
	}

	//長すぎる場合は、パスから求めた値のフォルダにまとめる
	if (top.Length() + rel.Length()>240) {
		unsigned int h = 2166136261u;
		for (int i=1; i<=name.Length(); i++) h = (h ^ name[i]) * 16777619u;
		rel = L"~long\\" + IntToHex((int)h, 8) + L"\\" + leaf;
	}

	//大文字小文字だけ違うなど、別のファイルが同じ名前になる場合は分ける
	UnicodeString local = top + rel;
	for (int n=2; ; n++) {
		Item *item = Find(local);
		if (!item || (SameText(item->Arc, arc) && SameStr(item->Name, name))) break;
		local = top + L"~" + IntToStr(n) + L"\\" + rel;
	}
	return local;
}
//---------------------------------------------------------------------------
UnicodeString ArcEditor::Prepare(SpiUnit *spi, const UnicodeString &arc, const UnicodeString &name,
	bool &unsynced)
{
	unsynced = false;
	const UnicodeString local = LocalName(arc, name);
	const UnicodeString base  = edit_side_name(local, L".base");

	//未反映の変更があるコピーは、そのまま使う (前回の起動で残ったものを含む)
	__int64 time, size;
	if (get_file_state(local, time, size) && file_exists(base)) {
		Item *item = Find(local);
		if ((item && item->Unsynced) || !is_same_content(local, base)) {
			if (!item) {
				//保存の検知では書き戻さず、次の保存を待つ
				Item it = {arc, name, local, time, size, time, size, true};
				Items.push_back(it);
			}
			unsynced = true;
			return local;
		}
	}

	const UnicodeString work = edit_side_name(local, L".work");
	bool found;
	const bool ok = extract_arc_item(spi, arc, name, work, found) && found
					&& copy_over(work, base) && copy_over(work, local);
	::DeleteFileW(cv_ex_filename(work).c_str());
	if (!ok) throw Exception(L"編集用のコピーを作成できません");
	set_file_age(base, Now());		//古いコピーの削除の判定に使う

	Item it = {arc, name, local, 0, 0, 0, 0, false};
	get_file_state(local, it.DoneTime, it.DoneSize);
	it.SeenTime = it.DoneTime;
	it.SeenSize = it.DoneSize;
	Item *item = Find(local);
	if (item) *item = it; else Items.push_back(it);
	return local;
}
//---------------------------------------------------------------------------
//書庫の内容が原本と同じことを確かめてから、書き戻す
void ArcEditor::WriteBack(SpiUnit *spi, Item &item, bool force, ArcEditResult &res)
{
	res.Kind	= ArcEditResult::ERR;
	res.Arc 	= item.Arc;
	res.Name	= item.Name;
	res.Local	= item.Local;
	res.Message = EmptyStr;

	const UnicodeString base  = edit_side_name(item.Local, L".base");
	const UnicodeString work  = edit_side_name(item.Local, L".work");
	const UnicodeString check = edit_side_name(item.Local, L".check");

	__int64 time, size;
	const bool has_state = get_file_state(item.Local, time, size);
	if (has_state) {
		item.DoneTime = item.SeenTime = time;
		item.DoneSize = item.SeenSize = size;
	}
	item.Unsynced = true;

	try {
		if (!has_state || !copy_over(item.Local, work)) throw Exception(L"編集用コピーを読み込めません");

		if (!force) {
			bool found;
			if (!extract_arc_item(spi, item.Arc, item.Name, check, found)) throw Exception(L"書庫を読み込めません");
			if (!found) {
				res.Kind = ArcEditResult::MISSING;
			}
			//書き込む内容と同じなら、そのまま書いてよい
			else if (!is_same_content(check, base) && !is_same_content(check, work)) {
				res.Kind = ArcEditResult::CONFLICT;
			}
		}

		if (res.Kind==ArcEditResult::ERR) {
			SpiWriter writer;
			if (!writer.Open(spi, item.Arc) || !writer.AddFile(item.Name, work, true) || !writer.Close())
				throw Exception(def_if_empty(writer.ErrMsg, UnicodeString(L"書庫に書き込めません")));
			if (!copy_over(work, base)) throw Exception(L"原本を更新できません");
			item.Unsynced = false;
			res.Kind = ArcEditResult::OK;
		}
	}
	catch (Exception &e) {
		res.Message = e.Message;
	}

	::DeleteFileW(cv_ex_filename(check).c_str());
	::DeleteFileW(cv_ex_filename(work).c_str());
}
//---------------------------------------------------------------------------
void ArcEditor::Poll(SpiUnit *spi, std::vector<ArcEditResult> &results, bool no_wait)
{
	for (auto &item : Items) {
		__int64 time, size;
		if (!get_file_state(item.Local, time, size)) continue;
		if (time==item.DoneTime && size==item.DoneSize) continue;
		//書き込みが落ち着くまで待つ
		if (!no_wait && (time!=item.SeenTime || size!=item.SeenSize)) {
			item.SeenTime = time;
			item.SeenSize = size;
			continue;
		}
		//書き込み中は読み取りを共有できない
		HANDLE h = ::CreateFileW(cv_ex_filename(item.Local).c_str(), GENERIC_READ,
			FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
		if (h==INVALID_HANDLE_VALUE) continue;
		::CloseHandle(h);

		if (is_same_content(item.Local, edit_side_name(item.Local, L".base"))) {
			item.DoneTime = time;
			item.DoneSize = size;
			item.Unsynced = false;
			continue;
		}
		ArcEditResult res;
		WriteBack(spi, item, false, res);
		results.push_back(res);
	}
}
//---------------------------------------------------------------------------
bool ArcEditor::Retry(SpiUnit *spi, const UnicodeString &local, bool force, ArcEditResult &res)
{
	Item *item = Find(local);
	if (!item) return false;
	WriteBack(spi, *item, force, res);
	return true;
}
//---------------------------------------------------------------------------
void ArcEditor::GetUnsynced(TStringList *lst)
{
	for (const auto &item : Items) {
		__int64 time, size;
		if (!get_file_state(item.Local, time, size)) continue;
		if (item.Unsynced || !is_same_content(item.Local, edit_side_name(item.Local, L".base")))
			lst->Add(ExtractFileName(item.Arc) + L"\\" + item.Name);
	}
}

//---------------------------------------------------------------------------
//FTPGET / FTPPUT / FTPDEL の 1 項目を処理する
//  項目: パス TAB フラグ(D:ディレクトリ L:リンク) TAB サイズ TAB 日時 TAB 先
//---------------------------------------------------------------------------
void __fastcall TTaskThread::Task_REMOTE(UnicodeString cmd, UnicodeString prm)
{
	if (RemoteFailed) return;

	TStringDynArray p = SplitString(prm, L"\t");
	if (p.Length<5) {
		ErrCount++;
		return;
	}
	const UnicodeString path = p[0];
	const bool is_dir  = ContainsStr(p[1], L"D");
	const bool is_link = ContainsStr(p[1], L"L");
	const __int64 size = StrToInt64Def(p[2], 0);
	const TDateTime time = TDateTime((double)StrToFloatDef(p[3], 0));
	const UnicodeString dst = p[4];

	CurFileName = path;
	CurProgress = -1;
	if (!Remote) {
		std::shared_ptr<RemoteClient> client = std::make_shared<RemoteClient>();
		client->Canceled = [this]() -> bool {
			WaitIfPause();
			return TaskCancel || Terminated;
		};
		client->OnProgress = [this](__int64 n) {
			if (CurTotalSize<=0) return;
			CurProgress = std::min(1.0, 1.0 * n / CurTotalSize);
			const DWORD elapsed = GetTickCount() - LastCount;
			if (elapsed>0) {
				Speed	 = (int)(n / elapsed);
				RemCount = (Speed>0 && CurTotalSize>n)? (int)((CurTotalSize - n) / Speed) : 0;
			}
		};
		try {
			client->Connect(Config->RmtHostItem, Config->RmtHostKey);
		}
		catch (Exception &e) {
			RemoteFailed = true;
			ErrCount++;
			AddLog(L"E 接続に失敗しました: " + e.Message);
			return;
		}
		Remote = client;
	}

	try {
		if (SameStr(cmd, L"FTPGET")) {
			RemoteEntry e;
			const int pos = path.LastDelimiter(L"/");
			e.Name	 = path.SubString(pos + 1, path.Length() - pos);
			e.IsDir  = is_dir;
			e.IsLink = is_link;
			e.Size	 = size;
			e.Time	 = time;
			RemoteGet(path, e, IncludeTrailingPathDelimiter(dst));
		}
		else if (SameStr(cmd, L"FTPPUT")) {
			RemotePut(ExcludeTrailingPathDelimiter(path), dst);
		}
		else {
			RemoteDel(path, is_dir, is_link);
		}
	}
	catch (Exception &e) {
		ErrCount++;
		AddLog(L"E " + e.Message + L"  " + path);
	}

	//接続が切れた場合は、残りを実行しない
	if (!TaskCancel && Remote && !Remote->Connected()) {
		RemoteFailed = true;
		ErrCount++;
		AddLog(L"E 接続が切れたため中止しました");
	}
	CurFileName  = EmptyStr;
	CurProgress  = -1;
	CurTotalSize = 0;
}

//---------------------------------------------------------------------------
//同名ファイルの確認を画面に依頼する。中断された場合は false
//---------------------------------------------------------------------------
bool __fastcall TTaskThread::AskRemoteSame(
	const UnicodeString &src, __int64 src_size, TDateTime src_time,
	const UnicodeString &dst, __int64 dst_size, TDateTime dst_time,
	const UnicodeString &name)
{
	CopyName = name;
	if (!Config->CopyAll) {
		AskRemote	= true;
		CurSrcName	= src;
		CurDstName	= dst;
		AskSrcSize	= src_size;
		AskSrcTime	= src_time;
		AskDstSize	= dst_size;
		AskDstTime	= dst_time;
		IsSamePath	= false;
		TaskAskSame = true;
		while (TaskAskSame && !TaskCancel && !Terminated) Sleep(250);
	}
	return !TaskCancel && !Terminated;
}

//---------------------------------------------------------------------------
//ダウンロード (ディレクトリは中身ごと)
//---------------------------------------------------------------------------
void __fastcall TTaskThread::RemoteGet(
	const UnicodeString &path, const RemoteEntry &e, const UnicodeString &dst_dir)
{
	WaitIfPause();
	if (TaskCancel || Terminated) return;

	UnicodeString msg = make_LogHdr(L"FTPGET", log_path(path), e.IsDir);
	if (!is_valid_local_name(e.Name)) {
		ErrCount++;
		set_LogErrMsg(msg, L"ローカルで使えない名前です");
		AddLog(msg);
		return;
	}
	UnicodeString dst = dst_dir + e.Name;
	const int attr = file_GetAttr(dst);

	//ディレクトリ
	if (e.IsDir) {
		//リンク先をたどると繰り返す恐れがあるので対象外
		if (e.IsLink) {
			SkipCount++;
			AddLog(msg + L"  (シンボリックリンクのため対象外)", true);
			return;
		}
		if ((attr!=faInvalid && !(attr & faDirectory)) || (attr==faInvalid && !create_ForceDirs(dst))) {
			ErrCount++;
			set_LogErrMsg(msg, L"ディレクトリを作成できません");
			AddLog(msg);
			return;
		}
		std::vector<RemoteEntry> lst;
		try {
			Remote->List(path, lst);
		}
		catch (Exception &ex) {
			ErrCount++;
			set_LogErrMsg(msg, ex.Message);
			AddLog(msg);
			return;
		}
		for (const auto &c : lst) {
			if (TaskCancel || Terminated || !Remote->Connected()) break;
			RemoteGet(join_remote(path, c.Name), c, IncludeTrailingPathDelimiter(dst));
		}
		return;
	}

	//ファイル
	if (attr!=faInvalid && (attr & faDirectory)) {
		ErrCount++;
		set_LogErrMsg(msg, LoadUsrMsg(USTR_NgSameName));
		AddLog(msg);
		return;
	}
	if (attr!=faInvalid) {
		if (!AskRemoteSame(path, e.Size, e.Time, dst, get_file_size(dst), get_file_age(dst), e.Name)) return;
		bool skip = false;
		switch (Config->CopyMode) {
		case CPYMD_OW:
			msg[1] = L'O';
			break;
		case CPYMD_NEW:
			if (is_NewerTime(e.Time, get_file_age(dst))) msg[1] = L'N'; else skip = true;
			break;
		case CPYMD_SKIP:
			skip = true;
			break;
		case CPYMD_AUT_REN:
			{
				TDateTime ts = e.Time;
				dst = format_CloneName(Config->CopyFmt, e.Name, dst_dir, false, &ts);
				set_RenameLog(msg, dst);
			}
			break;
		case CPYMD_MAN_REN:
			dst = dst_dir + CopyName;
			if (!is_valid_local_name(CopyName) || file_exists(dst)) {
				ErrCount++;
				set_LogErrMsg(msg, LoadUsrMsg(USTR_DuplicateName));
				AddLog(msg);
				return;
			}
			set_RenameLog(msg, CopyName);
			break;
		default:
			skip = true;
		}
		if (skip) {
			SkipCount++;
			if (!LogHideSkip) {
				msg[1] = L'S';
				AddLog(msg);
			}
			return;
		}
	}

	//一時ファイルに受信して、完了してから置き換える
	UnicodeString tmp = dst + L".~ftp";
	for (int i=1; file_exists(tmp); i++) tmp = dst + L".~ftp" + IntToStr(i);

	CurFileName  = path;
	CurTotalSize = e.Size;
	CurProgress  = (e.Size>0)? 0 : -1;
	LastCount	 = GetTickCount();
	try {
		const bool text = test_FileExt(get_extension(e.Name), Config->RmtAsciiExt);
		if (!Remote->Get(path, tmp, text)) {
			delete_File(tmp);
			msg[1] = L'C';
			AddLog(msg);
			return;
		}
		if (file_exists(dst)) {
			const int d_attr = file_GetAttr(dst);
			if (d_attr & faReadOnly) file_SetAttr(dst, d_attr & ~faReadOnly);
			if (!delete_File(dst)) throw Exception(L"上書き先を削除できません");
		}
		if (!move_File(tmp, dst)) throw Exception(L"保存できません");
		if (Config->RmtKeepTime) set_file_age(dst, e.Time);
		OkCount++;
		AddLog(msg);
	}
	catch (Exception &ex) {
		if (file_exists(tmp)) delete_File(tmp);
		ErrCount++;
		set_LogErrMsg(msg, ex.Message);
		AddLog(msg);
	}
}

//---------------------------------------------------------------------------
//アップロード (ディレクトリは中身ごと)
//---------------------------------------------------------------------------
void __fastcall TTaskThread::RemotePut(const UnicodeString &local, const UnicodeString &rmt_dir)
{
	WaitIfPause();
	if (TaskCancel || Terminated) return;

	const int attr = file_GetAttr(local);
	const bool is_dir = (attr!=faInvalid) && (attr & faDirectory);
	UnicodeString name = ExtractFileName(local);
	UnicodeString msg  = make_LogHdr(L"FTPPUT", local, is_dir);
	if (attr==faInvalid) {
		ErrCount++;
		set_LogErrMsg(msg, L"ファイルがありません");
		AddLog(msg);
		return;
	}
	if (is_dir && is_dir_link(local)) {
		SkipCount++;
		AddLog(msg + L"  (シンボリックリンクのため対象外)", true);
		return;
	}
	if (!is_dir && Config->RmtToLower) name = name.LowerCase();

	//送り先の一覧は、同じディレクトリなら使い回す
	if (!SameStr(RemoteListDir, rmt_dir)) {
		RemoteListDir = EmptyStr;
		Remote->List(rmt_dir, RemoteList);
		RemoteListDir = rmt_dir;
	}
	bool found = false;
	RemoteEntry old;
	for (const auto &e : RemoteList) {
		if (SameStr(e.Name, name)) { old = e; found = true; break; }
		if (!is_dir && !e.IsDir && SameText(e.Name, name)) { old = e; found = true; }
	}
	const UnicodeString dst_path = join_remote(rmt_dir, name);

	//ディレクトリ
	if (is_dir) {
		if (found && !old.IsDir) {
			ErrCount++;
			set_LogErrMsg(msg, LoadUsrMsg(USTR_NgSameName));
			AddLog(msg);
			return;
		}
		if (!found) {
			try {
				Remote->MakeDir(dst_path);
			}
			catch (Exception &ex) {
				ErrCount++;
				set_LogErrMsg(msg, ex.Message);
				AddLog(msg);
				return;
			}
			RemoteEntry e;
			e.Name  = name;
			e.IsDir = true;
			RemoteList.push_back(e);
		}
		TSearchRec sr;
		if (FindFirst(cv_ex_filename(IncludeTrailingPathDelimiter(local) + L"*"), faAnyFile, sr)==0) {
			{
				SCOPE_EXIT( FindClose(sr); );
				do {
					if (TaskCancel || Terminated || !Remote->Connected()) break;
					if (sr.Name==L"." || sr.Name==L"..") continue;
					RemotePut(IncludeTrailingPathDelimiter(local) + sr.Name, dst_path);
				} while (FindNext(sr)==0);
			}
		}
		return;
	}

	//ファイル
	if (found && old.IsDir) {
		ErrCount++;
		set_LogErrMsg(msg, LoadUsrMsg(USTR_NgSameName));
		AddLog(msg);
		return;
	}
	const __int64 size = get_file_size(local);
	TDateTime time = get_file_age(local);
	UnicodeString put_path = dst_path;
	if (found) {
		if (!AskRemoteSame(local, size, time,
			join_remote(rmt_dir, old.Name), old.Size, old.Time, name)) return;
		bool skip = false;
		switch (Config->CopyMode) {
		case CPYMD_OW:
			msg[1] = L'O';
			break;
		case CPYMD_NEW:
			if (is_NewerTime(time, old.Time)) msg[1] = L'N'; else skip = true;
			break;
		case CPYMD_SKIP:
			skip = true;
			break;
		case CPYMD_AUT_REN:
			{
				auto o_lst = std::make_unique<TStringList>();
				for (const auto &e : RemoteList) {
					file_rec *fp = cre_new_file_rec();
					fp->n_name = e.Name;
					o_lst->AddObject(e.Name, (TObject*)fp);
				}
				name = format_CloneName(Config->CopyFmt, name, EmptyStr, false, &time, o_lst.get());
				for (int i=0; i<o_lst->Count; i++) del_file_rec((file_rec*)o_lst->Objects[i]);
				put_path = join_remote(rmt_dir, name);
				set_RenameLog(msg, name);
			}
			break;
		case CPYMD_MAN_REN:
			{
				name = CopyName;
				bool dup = name.IsEmpty() || name.Pos(L"/")>0 || name.Pos(L"\\")>0;
				for (const auto &e : RemoteList) if (SameText(e.Name, name)) dup = true;
				if (dup) {
					ErrCount++;
					set_LogErrMsg(msg, LoadUsrMsg(USTR_DuplicateName));
					AddLog(msg);
					return;
				}
				put_path = join_remote(rmt_dir, name);
				set_RenameLog(msg, name);
			}
			break;
		default:
			skip = true;
		}
		if (skip) {
			SkipCount++;
			if (!LogHideSkip) {
				msg[1] = L'S';
				AddLog(msg);
			}
			return;
		}
	}

	CurFileName  = local;
	CurTotalSize = size;
	CurProgress  = (size>0)? 0 : -1;
	LastCount	 = GetTickCount();
	try {
		const bool text = test_FileExt(get_extension(name), Config->RmtAsciiExt);
		if (!Remote->Put(local, put_path, text)) {
			msg[1] = L'C';
			AddLog(msg + L"  (中断。サーバーに途中のファイルが残っている可能性があります)", true);
			return;
		}
		if (Config->RmtKeepTime) {
			try {
				Remote->SetModTime(put_path, time);
			}
			catch (Exception &ex) { AddLog(L"     " + ex.Message); }
		}
		OkCount++;
		AddLog(msg);
		if (!found) {
			RemoteEntry e;
			e.Name = name;
			e.Size = size;
			e.Time = time;
			RemoteList.push_back(e);
		}
	}
	catch (Exception &ex) {
		ErrCount++;
		set_LogErrMsg(msg, ex.Message);
		AddLog(msg);
	}
}

//---------------------------------------------------------------------------
//削除 (ディレクトリは中身ごと。リンクはリンクだけを消す)
//---------------------------------------------------------------------------
void __fastcall TTaskThread::RemoteDel(const UnicodeString &path, bool is_dir, bool is_link)
{
	WaitIfPause();
	if (TaskCancel || Terminated) return;

	const bool recurse = is_dir && !is_link;
	UnicodeString msg = make_LogHdr(L"DELETE", log_path(path), recurse);
	CurFileName = path;
	try {
		if (path.IsEmpty() || path==L"/") throw Exception(L"削除できない場所です");
		if (recurse) {
			std::vector<RemoteEntry> lst;
			Remote->List(path, lst);
			const int err_cnt = ErrCount;
			for (const auto &c : lst) {
				if (TaskCancel || Terminated || !Remote->Connected()) return;
				RemoteDel(join_remote(path, c.Name), c.IsDir, c.IsLink);
			}
			if (TaskCancel || Terminated) return;
			if (ErrCount>err_cnt) throw Exception(L"削除できない項目があります");
			Remote->RemoveDir(path);
		}
		else {
			Remote->Delete(path);
		}
		OkCount++;
	}
	catch (Exception &ex) {
		ErrCount++;
		set_LogErrMsg(msg, ex.Message);
	}
	AddLog(msg);
}
//---------------------------------------------------------------------------
