//----------------------------------------------------------------------//
// NyanFi																//
//  FTP/SFTP の接続設定 (フォルダ階層) の管理							//
//----------------------------------------------------------------------//
#include <vector>
#include "Global.h"
#include "UserFunc.h"
#include "usr_ftphost.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
FtpHostData::FtpHostData()
	: Hosts(std::make_unique<TStringList>()), Folders(std::make_unique<TStringList>())
{
}
//---------------------------------------------------------------------------
void FtpHostData::Load()
{
	IniFile->LoadListItems(L"FtpHostList", Hosts.get(), MAX_FTP_HOST, false);

	Folders->Clear();
	auto lst = std::make_unique<TStringList>();
	IniFile->LoadListItems(L"FtpFolderList", lst.get(), MAX_FTP_FOLDER, false);
	for(int i=0; i<lst->Count; i++) {
		TStringDynArray itm_buf = get_csv_array(lst->Strings[i], 2, true);
		if(itm_buf[0].IsEmpty() || IndexOfFolder(itm_buf[0])!=-1) continue;
		Folders->AddObject(itm_buf[0], (TObject*)(NativeInt)((SameStr(itm_buf[1], L"1"))? 1 : 0));
	}
	//接続設定だけにあるフォルダを補う
	for(int i=0; i<Hosts->Count; i++) AddFolder(FolderOf(Hosts->Strings[i]));
}
//---------------------------------------------------------------------------
void FtpHostData::Save()
{
	IniFile->SaveListItems(L"FtpHostList", Hosts.get(), MAX_FTP_HOST);

	auto lst = std::make_unique<TStringList>();
	for(int i=0; i<Folders->Count; i++)
		lst->Add(make_csv_rec_str({Folders->Strings[i], (Folders->Objects[i])? L"1" : L"0"}));
	IniFile->SaveListItems(L"FtpFolderList", lst.get(), MAX_FTP_FOLDER);
}
//---------------------------------------------------------------------------
UnicodeString FtpHostData::NameOf(const UnicodeString &item)
{
	return get_csv_item(item, FTPITM_NAME);
}
//---------------------------------------------------------------------------
UnicodeString FtpHostData::FolderOf(const UnicodeString &item)
{
	return get_csv_array(item, FTPITM_COUNT, true)[FTPITM_FOLDER];
}
//---------------------------------------------------------------------------
UnicodeString FtpHostData::SetFolderOf(const UnicodeString &item, const UnicodeString &folder)
{
	TStringDynArray itm_buf = get_csv_array(item, FTPITM_COUNT, true);
	itm_buf[FTPITM_FOLDER] = folder;
	return make_csv_rec_str(itm_buf);
}
//---------------------------------------------------------------------------
UnicodeString FtpHostData::ParentOf(const UnicodeString &path)
{
	int p = path.LastDelimiter(L"/");
	return (p>0)? path.SubString(1, p - 1) : EmptyStr;
}
//---------------------------------------------------------------------------
UnicodeString FtpHostData::LeafOf(const UnicodeString &path)
{
	int p = path.LastDelimiter(L"/");
	return (p>0)? path.SubString(p + 1, path.Length() - p) : path;
}
//---------------------------------------------------------------------------
UnicodeString FtpHostData::Join(const UnicodeString &folder, const UnicodeString &name)
{
	return (folder.IsEmpty())? name : folder + L"/" + name;
}
//---------------------------------------------------------------------------
UnicodeString FtpHostData::HostPath(int idx) const
{
	if(idx<0 || idx>=Hosts->Count) return EmptyStr;
	return Join(FolderOf(Hosts->Strings[idx]), NameOf(Hosts->Strings[idx]));
}
//---------------------------------------------------------------------------
int FtpHostData::IndexOfFolder(const UnicodeString &path) const
{
	for(int i=0; i<Folders->Count; i++)
		if(SameText(Folders->Strings[i], path)) return i;
	return -1;
}
//---------------------------------------------------------------------------
//親フォルダも含めて追加する (既にあれば何もしない)
//---------------------------------------------------------------------------
bool FtpHostData::AddFolder(const UnicodeString &path)
{
	if(path.IsEmpty() || IndexOfFolder(path)!=-1) return true;
	if(!AddFolder(ParentOf(path)) || Folders->Count>=MAX_FTP_FOLDER) return false;
	Folders->AddObject(path, (TObject*)(NativeInt)0);
	return true;
}
//---------------------------------------------------------------------------
//名前の変更と移動 (移動した場合は、移動先の末尾になる)
//---------------------------------------------------------------------------
bool FtpHostData::RenameFolder(const UnicodeString &path, const UnicodeString &new_path)
{
	int f_idx = IndexOfFolder(path);
	if(f_idx==-1 || new_path.IsEmpty()) return false;
	if(SameStr(path, new_path)) return true;

	const UnicodeString prefix = path + L"/";
	if(StartsText(prefix, new_path)) return false;		//自分の中には移動できない
	if(!SameText(path, new_path) && IndexOfFolder(new_path)!=-1) return false;

	const bool moved = !SameText(ParentOf(path), ParentOf(new_path));

	auto replace_path = [&](const UnicodeString &s) -> UnicodeString {
		if(SameText(s, path))	 return new_path;
		if(StartsText(prefix, s)) return new_path + L"/" + s.SubString(prefix.Length() + 1, s.Length());
		return s;
	};

	for(int i=0; i<Folders->Count; i++) Folders->Strings[i] = replace_path(Folders->Strings[i]);
	for(int i=0; i<Hosts->Count; i++) {
		UnicodeString folder = FolderOf(Hosts->Strings[i]);
		UnicodeString new_folder = replace_path(folder);
		if(!SameStr(folder, new_folder)) Hosts->Strings[i] = SetFolderOf(Hosts->Strings[i], new_folder);
	}

	if(moved) Folders->Move(f_idx, Folders->Count - 1);
	return true;
}
//---------------------------------------------------------------------------
//中のフォルダと接続設定も削除する
//---------------------------------------------------------------------------
void FtpHostData::DeleteFolder(const UnicodeString &path)
{
	const UnicodeString prefix = path + L"/";
	for(int i=Hosts->Count-1; i>=0; i--) {
		UnicodeString folder = FolderOf(Hosts->Strings[i]);
		if(SameText(folder, path) || StartsText(prefix, folder)) Hosts->Delete(i);
	}
	for(int i=Folders->Count-1; i>=0; i--) {
		if(SameText(Folders->Strings[i], path) || StartsText(prefix, Folders->Strings[i])) Folders->Delete(i);
	}
}
//---------------------------------------------------------------------------
void FtpHostData::CountUnder(const UnicodeString &path, int &hosts, int &folders) const
{
	const UnicodeString prefix = path + L"/";
	hosts = folders = 0;
	for(int i=0; i<Hosts->Count; i++) {
		UnicodeString folder = FolderOf(Hosts->Strings[i]);
		if(SameText(folder, path) || StartsText(prefix, folder)) hosts++;
	}
	for(int i=0; i<Folders->Count; i++)
		if(StartsText(prefix, Folders->Strings[i])) folders++;
}
//---------------------------------------------------------------------------
//同じ親を持つ前後のフォルダ (dir: -1=前, 1=後)
//---------------------------------------------------------------------------
int FtpHostData::SiblingFolder(int idx, int dir) const
{
	if(idx<0 || idx>=Folders->Count) return -1;
	const UnicodeString parent = ParentOf(Folders->Strings[idx]);
	for(int i=idx+dir; i>=0 && i<Folders->Count; i+=dir)
		if(SameText(ParentOf(Folders->Strings[i]), parent)) return i;
	return -1;
}
//---------------------------------------------------------------------------
int FtpHostData::FindHost(const UnicodeString &folder, const UnicodeString &name, int skip) const
{
	for(int i=0; i<Hosts->Count; i++) {
		if(i==skip) continue;
		if(SameText(NameOf(Hosts->Strings[i]), name) && SameText(FolderOf(Hosts->Strings[i]), folder)) return i;
	}
	return -1;
}
//---------------------------------------------------------------------------
//フォルダ、名前、アドレス、ユーザー名が同じ項目
//---------------------------------------------------------------------------
int FtpHostData::FindSame(const UnicodeString &item) const
{
	TStringDynArray key = get_csv_array(item, FTPITM_COUNT, true);
	for(int i=0; i<Hosts->Count; i++) {
		TStringDynArray itm_buf = get_csv_array(Hosts->Strings[i], FTPITM_COUNT, true);
		if(SameText(itm_buf[FTPITM_NAME], key[FTPITM_NAME]) && SameText(itm_buf[FTPITM_FOLDER], key[FTPITM_FOLDER])
			&& SameStr(itm_buf[FTPITM_ADDR], key[FTPITM_ADDR]) && SameStr(itm_buf[FTPITM_USER], key[FTPITM_USER]))
				return i;
	}
	return -1;
}
//---------------------------------------------------------------------------
//コマンドのパラメータ ("フォルダ/名前" か名前) に一致する項目
//---------------------------------------------------------------------------
int FtpHostData::FindByParam(const UnicodeString &param) const
{
	for(int i=0; i<Hosts->Count; i++)
		if(SameText(HostPath(i), param)) return i;
	for(int i=0; i<Hosts->Count; i++)
		if(SameText(NameOf(Hosts->Strings[i]), param)) return i;
	return -1;
}
//---------------------------------------------------------------------------
//同じフォルダの前後の接続設定 (dir: -1=前, 1=後)
//---------------------------------------------------------------------------
int FtpHostData::SiblingHost(int idx, int dir) const
{
	if(idx<0 || idx>=Hosts->Count) return -1;
	const UnicodeString folder = FolderOf(Hosts->Strings[idx]);
	for(int i=idx+dir; i>=0 && i<Hosts->Count; i+=dir)
		if(SameText(FolderOf(Hosts->Strings[i]), folder)) return i;
	return -1;
}
//---------------------------------------------------------------------------
//folder の before の前 (-1 なら末尾) へ移動し、移動後の番号を返す
//移動先に同じ名前がある場合は移動せず -1
//---------------------------------------------------------------------------
int FtpHostData::MoveHost(int idx, const UnicodeString &folder, int before)
{
	if(idx<0 || idx>=Hosts->Count) return -1;
	UnicodeString item = Hosts->Strings[idx];
	if(!SameText(FolderOf(item), folder) && FindHost(folder, NameOf(item))!=-1) return -1;
	if(before==idx) return idx;

	item = SetFolderOf(item, folder);
	Hosts->Delete(idx);
	if(before>idx) before--;
	if(before<0 || before>=Hosts->Count) return Hosts->Add(item);
	Hosts->Insert(before, item);
	return before;
}

//---------------------------------------------------------------------------
//WinSCP の取り込み
//---------------------------------------------------------------------------
//WinSCP.ini の文字列を復元する (%XX。非 ASCII は BOM 付き UTF-8)
static UnicodeString unmunge_ini(const UnicodeString &s)
{
	if(s.Pos(L'%')==0) return s;

	std::vector<BYTE> buf;
	for(int i=1; i<=s.Length(); i++) {
		if(s[i]==L'%' && i+2<=s.Length()) {
			int v = StrToIntDef(L"0x" + s.SubString(i + 1, 2), -1);
			if(v>=0) {
				buf.push_back((BYTE)v);
				i += 2;
				continue;
			}
		}
		AnsiString a = AnsiString(UnicodeString(s[i]));
		for(int j=1; j<=a.Length(); j++) buf.push_back((BYTE)a[j]);
	}

	bool is_utf8 = false;
	for(size_t i=0; i+2<buf.size(); ) {
		if(buf[i]==0xEF && buf[i + 1]==0xBB && buf[i + 2]==0xBF) {
			buf.erase(buf.begin() + i, buf.begin() + i + 3);
			is_utf8 = true;
		}
		else i++;
	}
	if(buf.empty()) return EmptyStr;

	TBytes bytes;
	bytes.Length = (int)buf.size();
	for(size_t i=0; i<buf.size(); i++) bytes[(int)i] = buf[i];
	try {
		return ((is_utf8)? TEncoding::UTF8 : TEncoding::Default)->GetString(bytes);
	}
	catch (...) {
		return TEncoding::Default->GetString(bytes);
	}
}
//---------------------------------------------------------------------------
//WinSCP のパスワード (マスターパスワードなし) を復号する
//キーはユーザー名+ホスト名。失敗したら空文字列
static UnicodeString decrypt_winscp(const UnicodeString &src, const UnicodeString &key)
{
	int pos = 1;
	bool ok = true;
	auto next = [&]() -> int {
		if(pos + 1>src.Length()) { ok = false; return 0; }
		int v = StrToIntDef(L"0x" + src.SubString(pos, 2), -1);
		pos += 2;
		if(v<0) { ok = false; return 0; }
		return (~(v ^ 0xA3)) & 0xFF;
	};

	const int flag = next();
	int len = flag;
	if(flag==0xFF) {
		const int ver = next();
		if(ver==0x00) len = next();
		else if(ver==0x02) {
			const int hi = next();
			len = (hi << 8) + next();
		}
		else return EmptyStr;
	}
	pos += next() * 2;
	if(!ok || len<=0 || len>(src.Length() / 2)) return EmptyStr;

	TBytes bytes;
	bytes.Length = len;
	for(int i=0; i<len; i++) bytes[i] = (BYTE)next();
	if(!ok) return EmptyStr;

	UnicodeString ret;
	try {
		ret = TEncoding::UTF8->GetString(bytes);
	}
	catch (...) {
		return EmptyStr;
	}

	if(flag==0xFF) {
		if(!SameStr(ret.SubString(1, key.Length()), key)) return EmptyStr;
		ret.Delete(1, key.Length());
	}
	return ret;
}
//---------------------------------------------------------------------------
//該当する名前を先頭から数件だけ並べる
static UnicodeString name_report(const UnicodeString &title, TStringList *lst)
{
	if(lst->Count==0) return EmptyStr;

	const int max_cnt = 8;
	UnicodeString ret = UnicodeString().sprintf(L"\n\n%s: %d 件", title.c_str(), lst->Count);
	for(int i=0; i<lst->Count && i<max_cnt; i++) ret += L"\n  " + lst->Strings[i];
	if(lst->Count>max_cnt) ret += L"\n  …";
	return ret;
}
//---------------------------------------------------------------------------
UnicodeString import_WinScpIni(const UnicodeString &fnam, FtpHostData &data,
	const std::function<FtpDupAction(const UnicodeString &)> &ask)
{
	auto fbuf = std::make_unique<TStringList>();
	fbuf->LoadFromFile(fnam);

	//セクションごとに読み込む
	std::vector<UnicodeString> names;
	std::vector<std::unique_ptr<TStringList>> sections;
	TStringList *cur = nullptr;
	bool use_master = false;
	bool in_security = false;
	for(int i=0; i<fbuf->Count; i++) {
		const UnicodeString lbuf = Trim(fbuf->Strings[i]);
		if(lbuf.IsEmpty() || lbuf[1]==L';') continue;
		if(lbuf[1]==L'[') {
			cur = nullptr;
			const UnicodeString sct = lbuf.SubString(2, lbuf.Length() - 2);
			in_security = SameText(sct, L"Configuration\\Security");
			if(StartsText(L"Sessions\\", sct)) {
				names.push_back(unmunge_ini(sct.SubString(10, sct.Length())));
				sections.push_back(std::make_unique<TStringList>());
				cur = sections.back().get();
			}
		}
		else if(cur) cur->Add(lbuf);
		else if(in_security && SameText(lbuf, L"UseMasterPassword=1")) use_master = true;
	}
	if(sections.empty()) return L"WinSCP の接続設定が見つかりませんでした。";

	auto unsupported = std::make_unique<TStringList>();
	auto duplicated  = std::make_unique<TStringList>();
	auto no_passwd   = std::make_unique<TStringList>();
	auto ppk_keys	 = std::make_unique<TStringList>();
	auto overwritten = std::make_unique<TStringList>();
	int added = 0, over = 0;

	//0:SCP  1,2:SFTP (省略時)  5:FTP  6:WebDAV  7:S3
	auto get_proto = [](TStringList *lst) { return StrToIntDef(lst->Values[L"FSProtocol"], 1); };
	auto is_supported = [&](size_t n) {
		const int proto = get_proto(sections[n].get());
		return !FtpHostData::LeafOf(names[n]).IsEmpty() && !sections[n]->Values[L"HostName"].IsEmpty()
				&& (proto==1 || proto==2 || proto==5);
	};

	//今ある設定と同じ名前のものがあれば、扱いを確認する (この時点では何も変更しない)
	const int org_count = data.Hosts->Count;
	auto exists = std::make_unique<TStringList>();
	for(size_t n=0; n<sections.size(); n++) {
		if(SameText(names[n], L"Default Settings") || !is_supported(n)) continue;
		if(data.FindHost(FtpHostData::ParentOf(names[n]), FtpHostData::LeafOf(names[n]))!=-1) exists->Add(names[n]);
	}
	bool overwrite = false;
	if(exists->Count>0) {
		const FtpDupAction act = ask(name_report(L"同じ名前の接続設定", exists.get()).Trim());
		if(act==ftpDupCancel) return EmptyStr;
		overwrite = (act==ftpDupOverwrite);
	}
	std::vector<bool> done(org_count, false);		//上書きした項目

	for(size_t n=0; n<sections.size(); n++) {
		TStringList *lst = sections[n].get();
		const UnicodeString path = names[n];
		if(SameText(path, L"Default Settings")) continue;

		const UnicodeString folder = FtpHostData::ParentOf(path);
		const UnicodeString name   = FtpHostData::LeafOf(path);
		const UnicodeString host   = unmunge_ini(lst->Values[L"HostName"]);
		const UnicodeString raw_user = unmunge_ini(lst->Values[L"UserName"]);

		const int proto = get_proto(lst);
		const bool is_sftp = (proto==1 || proto==2);
		if(!is_supported(n) || host.IsEmpty()) {
			unsupported->Add(path);
			continue;
		}
		//上書きするのは、元からある項目に 1 回だけ
		const int idx = data.FindHost(folder, name);
		if(idx!=-1 && (!overwrite || idx>=org_count || done[idx])) {
			duplicated->Add(path);
			continue;
		}
		if(idx==-1 && (data.Hosts->Count>=MAX_FTP_HOST || !data.AddFolder(folder))) {
			over++;
			continue;
		}

		//0:なし  1:Implicit  2,3:Explicit
		const int ftps = (is_sftp)? 0 : StrToIntDef(lst->Values[L"Ftps"], 0);
		const int def_port = (is_sftp)? 22 : (ftps==1)? 990 : 21;
		const int port = StrToIntDef(lst->Values[L"PortNumber"], def_port);
		UnicodeString addr = (host.Pos(L':')>0 && host[1]!=L'[')? L"[" + host + L"]" : host;
		if(port!=def_port) addr.cat_sprintf(L":%d", port);

		const UnicodeString user = (raw_user.IsEmpty() && !is_sftp)? UnicodeString(L"anonymous") : raw_user;
		UnicodeString keyfile = (is_sftp)? unmunge_ini(lst->Values[L"PublicKeyFile"]) : EmptyStr;

		UnicodeString passwd = unmunge_ini(lst->Values[L"PasswordPlain"]);
		if(passwd.IsEmpty()) {
			const UnicodeString enc = lst->Values[L"Password"];
			if(!enc.IsEmpty()) {
				if(!use_master) passwd = decrypt_winscp(enc, raw_user + host);
				if(passwd.IsEmpty()) no_passwd->Add(path);
			}
		}

		//cipher() は 1 文字を 8 ビットで保存するので、それを超える文字は扱えない
		for(int i=1; i<=passwd.Length(); i++) {
			if(passwd[i]>0xFF) {
				no_passwd->Add(path);
				passwd = EmptyStr;
				break;
			}
		}

		UnicodeString optstr;
		if(!is_sftp && SameStr(lst->Values[L"FtpPasvMode"], L"0")) optstr += L"PORT;";
		if(ftps==1) optstr += L"IMPLICIT;";
		else if(ftps>=2) optstr += L"EXPLICIT;";
		if(is_sftp) optstr += L"SFTP;";

		UnicodeString host_dir	= unmunge_ini(lst->Values[L"RemoteDirectory"]);
		UnicodeString local_dir = unmunge_ini(lst->Values[L"LocalDirectory"]);
		UnicodeString enc_pass	= cipher(passwd);

		if(idx==-1) {
			if(SameText(ExtractFileExt(keyfile), L".ppk")) ppk_keys->Add(path);
			data.Hosts->Add(make_csv_rec_str({
				name, addr, user, enc_pass, host_dir, local_dir, optstr, keyfile, folder}));
			added++;
			continue;
		}

		//上書き。WinSCP 側にない内容は、今の値を残す
		TStringDynArray org = get_csv_array(data.Hosts->Strings[idx], FTPITM_COUNT, true);
		const UnicodeString org_opt = org[FTPITM_OPT];
		//パスワードは、接続先とユーザー名が同じ場合だけ残す
		if(passwd.IsEmpty() && SameText(addr, org[FTPITM_ADDR]) && SameStr(user, org[FTPITM_USER])) enc_pass = org[FTPITM_PASS];
		//「切断時のディレクトリ」を使う場合は、保存されたディレクトリを残す
		const bool last_dir = ContainsText(org_opt, L"LastDir");
		if(last_dir || host_dir.IsEmpty())  host_dir  = org[FTPITM_HOSTDIR];
		if(last_dir || local_dir.IsEmpty()) local_dir = org[FTPITM_LOCDIR];
		if(last_dir) optstr += L"LastDir;";
		if(ContainsText(org_opt, L"SyncLR")) optstr += L"SyncLR;";
		//変換済みの鍵を .ppk に戻さない
		const bool is_ppk = SameText(ExtractFileExt(keyfile), L".ppk");
		if(is_sftp && !org[FTPITM_KEY].IsEmpty()
			&& (keyfile.IsEmpty() || (is_ppk && !SameText(ExtractFileExt(org[FTPITM_KEY]), L".ppk")))) keyfile = org[FTPITM_KEY];
		if(SameText(ExtractFileExt(keyfile), L".ppk")) ppk_keys->Add(path);

		data.Hosts->Strings[idx] = make_csv_rec_str({
			org[FTPITM_NAME], addr, user, enc_pass, host_dir, local_dir, optstr, keyfile, org[FTPITM_FOLDER]});
		done[idx] = true;
		overwritten->Add(path);
	}

	UnicodeString ret = UnicodeString().sprintf(L"%d 件を取り込みました。", added);
	if(use_master) ret += L"\n\nマスターパスワードが使われているため、パスワードは取り込めません。";
	ret += name_report(L"上書きしたもの", overwritten.get());
	ret += name_report(L"対応していない接続方式 (SCP、WebDAV、S3 など)", unsupported.get());
	ret += name_report(L"同じ名前があるので取り込まなかったもの", duplicated.get());
	if(over>0) ret.cat_sprintf(L"\n\n上限を超えたため取り込まなかったもの: %d 件", over);
	ret += name_report(L"パスワードを取り込めなかったもの", no_passwd.get());
	ret += name_report(L".ppk の秘密鍵 (PuTTYgen で OpenSSH 形式に変換してください)", ppk_keys.get());
	ret += L"\n\nエクスポートした WinSCP.ini はパスワードを含むので、不要になったら削除してください。";
	return ret;
}
//---------------------------------------------------------------------------
