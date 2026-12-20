/**
 * @file usr_ftphost.h
 * @brief FTP/SFTP の接続設定 (フォルダ階層) の管理
 */
//---------------------------------------------------------------------------
#ifndef usr_ftphostH
#define usr_ftphostH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <functional>
#include <memory>

//---------------------------------------------------------------------------
#define MAX_FTP_HOST	1000	//接続設定の上限
#define MAX_FTP_FOLDER	1000	//フォルダの上限

//接続設定項目 (CSV) の列
#define FTPITM_NAME		0
#define FTPITM_ADDR		1
#define FTPITM_USER		2
#define FTPITM_PASS		3
#define FTPITM_HOSTDIR	4
#define FTPITM_LOCDIR	5
#define FTPITM_OPT		6
#define FTPITM_KEY		7
#define FTPITM_FOLDER	8		//所属フォルダ ("親/子"、空なら一番上)
#define FTPITM_COUNT	9

//---------------------------------------------------------------------------
/**
 * @brief 接続設定の一覧
 * @details
 * Hosts は INI の [FtpHostList] の各行。同じフォルダ内の順番は行の順。
 * Folders はフォルダのパス ([FtpFolderList])。同じ親を持つフォルダの順番は行の順。
 * Folders の Objects は、ツリーで開いていれば 1。
 */
class FtpHostData
{
public:
	std::unique_ptr<TStringList> Hosts;
	std::unique_ptr<TStringList> Folders;

	FtpHostData();

	void Load();
	void Save();
	void SaveFolders();	//フォルダの構成と開閉状態だけを保存する

	static UnicodeString NameOf(const UnicodeString &item);
	static UnicodeString FolderOf(const UnicodeString &item);
	static UnicodeString SetFolderOf(const UnicodeString &item, const UnicodeString &folder);
	static UnicodeString ParentOf(const UnicodeString &path);
	static UnicodeString LeafOf(const UnicodeString &path);
	static UnicodeString Join(const UnicodeString &folder, const UnicodeString &name);

	UnicodeString HostPath(int idx) const;

	int  IndexOfFolder(const UnicodeString &path) const;
	bool AddFolder(const UnicodeString &path);
	bool RenameFolder(const UnicodeString &path, const UnicodeString &new_path);
	void DeleteFolder(const UnicodeString &path);
	void CountUnder(const UnicodeString &path, int &hosts, int &folders) const;
	int  SiblingFolder(int idx, int dir) const;

	int  FindHost(const UnicodeString &folder, const UnicodeString &name, int skip = -1) const;
	int  FindSame(const UnicodeString &item) const;
	int  FindByParam(const UnicodeString &param) const;
	int  SiblingHost(int idx, int dir) const;
	int  MoveHost(int idx, const UnicodeString &folder, int before = -1);
};

//---------------------------------------------------------------------------
//同じ名前の接続設定がある場合の扱い
enum FtpDupAction { ftpDupOverwrite, ftpDupSkip, ftpDupCancel };

//WinSCP の設定ファイル (WinSCP.ini) を取り込み、結果の説明を返す
//base は取り込み先のフォルダ (空ならルート)。取り込み元の階層はその下に作る
//同じ名前がある場合は、その一覧を ask に渡して扱いを決める。中止した場合は空を返す
UnicodeString import_WinScpIni(const UnicodeString &fnam, FtpHostData &data, const UnicodeString &base,
	const std::function<FtpDupAction(const UnicodeString &)> &ask);

//RLogin の設定ファイル (RLogin.ini) を取り込み、結果の説明を返す。中止した場合は空を返す
//今の環境の名前でパスワードを復号できないものがあれば、残りの件数を ask_names に渡して
//以前の「ユーザー名@PC名」(カンマ区切り) を尋ねる。false か空なら、そのまま取り込む
UnicodeString import_RLoginIni(const UnicodeString &fnam, FtpHostData &data, const UnicodeString &base,
	const std::function<FtpDupAction(const UnicodeString &)> &ask,
	const std::function<bool(int, UnicodeString &)> &ask_names);

//---------------------------------------------------------------------------
#endif
