/**
 * @file check_thread.h
 * @brief UNCパスの存在チェック・スレッド
 */
//---------------------------------------------------------------------------
#ifndef TCheckPathThreadH
#define TCheckPathThreadH
//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <memory>

//---------------------------------------------------------------------------
/**
 * @brief UNCパスの存在チェック・スレッド
 */
class TCheckPathThread : public TThread
{
private:
	void __fastcall Execute();

	std::unique_ptr<TMultiReadExclusiveWriteSynchronizer> TaskRWLock;

	//スレッドセーフを考慮したプロパティ
	UnicodeString FPathName;
	bool FIsOk;
	UnicodeString FErrMsg;
	unsigned int FErrCode;

	UnicodeString __fastcall GetPathName();
	void __fastcall SetPathName(UnicodeString Value);
	bool __fastcall GetIsOk();
	UnicodeString __fastcall GetErrMsg();
	unsigned int __fastcall GetErrCode();

public:
	__property UnicodeString PathName = {read = GetPathName,  write = SetPathName};
	__property bool isOk = {read = GetIsOk};
	__property UnicodeString ErrMsg = {read = GetErrMsg};
	__property unsigned int ErrCode = {read = GetErrCode};

	__fastcall TCheckPathThread(bool CreateSuspended);
};
//---------------------------------------------------------------------------
#endif
