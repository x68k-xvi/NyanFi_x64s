//----------------------------------------------------------------------//
// NyanFi																//
//  UNCパスの存在チェック・スレッド										//
//----------------------------------------------------------------------//
#include "check_thread.h"

#pragma package(smart_init)

namespace
{
class TaskReadLockGuard
{
private:
	TMultiReadExclusiveWriteSynchronizer *Lock;

public:
	explicit TaskReadLockGuard(TMultiReadExclusiveWriteSynchronizer *lock) : Lock(lock)
	{
		Lock->BeginRead();
	}

	~TaskReadLockGuard()
	{
		Lock->EndRead();
	}

	TaskReadLockGuard(const TaskReadLockGuard&) = delete;
	TaskReadLockGuard& operator=(const TaskReadLockGuard&) = delete;
};

class TaskWriteLockGuard
{
private:
	TMultiReadExclusiveWriteSynchronizer *Lock;

public:
	explicit TaskWriteLockGuard(TMultiReadExclusiveWriteSynchronizer *lock) : Lock(lock)
	{
		Lock->BeginWrite();
	}

	~TaskWriteLockGuard()
	{
		Lock->EndWrite();
	}

	TaskWriteLockGuard(const TaskWriteLockGuard&) = delete;
	TaskWriteLockGuard& operator=(const TaskWriteLockGuard&) = delete;
};
}

//---------------------------------------------------------------------------
__fastcall TCheckPathThread::TCheckPathThread(bool CreateSuspended)
	: TThread(CreateSuspended),
	  TaskRWLock(std::make_unique<TMultiReadExclusiveWriteSynchronizer>()),
	  FIsOk(false),
	  FErrCode(NO_ERROR)
{
	Priority		= tpLowest;
	FreeOnTerminate = false;

	FPathName = EmptyStr;
}

//---------------------------------------------------------------------------
UnicodeString __fastcall TCheckPathThread::GetPathName()
{
	TaskReadLockGuard lock(TaskRWLock.get());
	return FPathName;
}

//---------------------------------------------------------------------------
void __fastcall TCheckPathThread::SetPathName(UnicodeString Value)
{
	TaskWriteLockGuard lock(TaskRWLock.get());
	FPathName = Value;
	FIsOk = false;
	FErrMsg = EmptyStr;
	FErrCode = NO_ERROR;
}

//---------------------------------------------------------------------------
bool __fastcall TCheckPathThread::GetIsOk()
{
	TaskReadLockGuard lock(TaskRWLock.get());
	return FIsOk;
}

//---------------------------------------------------------------------------
UnicodeString __fastcall TCheckPathThread::GetErrMsg()
{
	TaskReadLockGuard lock(TaskRWLock.get());
	return FErrMsg;
}

//---------------------------------------------------------------------------
unsigned int __fastcall TCheckPathThread::GetErrCode()
{
	TaskReadLockGuard lock(TaskRWLock.get());
	return FErrCode;
}

//---------------------------------------------------------------------------
void __fastcall TCheckPathThread::Execute()
{
	while (!Terminated) {
		UnicodeString path_name = PathName;
		if (!path_name.IsEmpty()) {
			UnicodeString err_msg;
			unsigned int err_code = NO_ERROR;

			UnicodeString dstr = IncludeTrailingPathDelimiter(ExtractFileDrive(path_name));
			UINT old_mode = ::SetErrorMode(SEM_FAILCRITICALERRORS);
			DWORD MaxCompLen, Flags;
			bool is_ok = (::GetVolumeInformation(dstr.c_str(), NULL, 0, NULL, &MaxCompLen, &Flags, NULL, 0)!=0);
			::SetErrorMode(old_mode);
			if (is_ok) is_ok = ::PathIsDirectory(path_name.c_str());

			if (!is_ok) {
				err_code = GetLastError();
				err_msg = SysErrorMessage(err_code);
			}

			{
				TaskWriteLockGuard lock(TaskRWLock.get());
				// SetPathName() may have queued a newer path while the UNC
				// operation was in progress.  Do not publish this older result
				// for that new request.
				if (FPathName==path_name) {
					FIsOk = is_ok;
					FErrCode = err_code;
					FErrMsg = err_msg;
					FPathName = EmptyStr;
				}
			}
		}
		Sleep(50);
	}
}
//---------------------------------------------------------------------------
