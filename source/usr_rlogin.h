/**
 * @file usr_rlogin.h
 * @brief RLogin の設定ファイル (RLogin.ini) の読み込み
 */
//---------------------------------------------------------------------------
#ifndef usr_rloginH
#define usr_rloginH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <System.SysUtils.hpp>
#include <vector>

#define RLOGIN_PROTO_SSH	3

//---------------------------------------------------------------------------
/** @brief RLogin の接続先 */
struct RLoginEntry
{
	UnicodeString Name;
	UnicodeString Host;
	UnicodeString Port;			//番号かサービス名
	UnicodeString User;
	UnicodeString Passwd;		//復号できた場合だけ入る
	UnicodeString KeyFile;
	UnicodeString Group;		//階層は U+FFE5 区切り
	int  Proto = 0;
	bool Locked = false;		//保存されたパスワードを復号できていない

	UnicodeString EncPass;		//暗号化されたままのパスワード
	UnicodeString EncMark;		//鍵の確認用の文字列
};

//---------------------------------------------------------------------------
/**
 * @brief RLogin.ini の接続先の一覧
 * @details パスワードは「ユーザー名@PC名」から作る鍵で暗号化されている。
 */
class RLoginIni
{
public:
	std::vector<RLoginEntry> Entries;
	bool OtherKeyMode = false;		//パスワードロックや別の鍵方式が指定されている

	//読み込む。接続先がなければ false
	bool Load(const UnicodeString &fnam);
	//「ユーザー名@PC名」の鍵で開けるパスワードを復号し、開けた件数を返す
	int Unlock(const UnicodeString &user_host);
	//今の環境の名前で復号する
	int UnlockCurrent();
	//復号できていない件数
	int LockedCount() const;
};

//---------------------------------------------------------------------------
#endif
