//----------------------------------------------------------------------//
// NyanFi																//
//  アイコン取得スレッド												//
//----------------------------------------------------------------------//
#include "Global.h"
#include "AppDlg.h"
#include "EditHistDlg.h"
#include "DirDlg.h"
#include "OptDlg.h"
#include "BtnDlg.h"
#include "icon_thread.h"
#include <memory>

#pragma package(smart_init)

namespace
{
class IconReadLockGuard
{
private:
	TMultiReadExclusiveWriteSynchronizer *Lock;

public:
	explicit IconReadLockGuard(TMultiReadExclusiveWriteSynchronizer *lock) : Lock(lock)
	{
		Lock->BeginRead();
	}

	~IconReadLockGuard()
	{
		Lock->EndRead();
	}

	IconReadLockGuard(const IconReadLockGuard&) = delete;
	IconReadLockGuard& operator=(const IconReadLockGuard&) = delete;
};

class IconWriteLockGuard
{
private:
	TMultiReadExclusiveWriteSynchronizer *Lock;

public:
	explicit IconWriteLockGuard(TMultiReadExclusiveWriteSynchronizer *lock) : Lock(lock)
	{
		Lock->BeginWrite();
	}

	~IconWriteLockGuard()
	{
		Lock->EndWrite();
	}

	IconWriteLockGuard(const IconWriteLockGuard&) = delete;
	IconWriteLockGuard& operator=(const IconWriteLockGuard&) = delete;
};
}

//---------------------------------------------------------------------------
//スレッドの初期化
//---------------------------------------------------------------------------
__fastcall TGetIconThread::TGetIconThread(bool CreateSuspended) : TThread(CreateSuspended)
{
	Priority		= tpLowest;
	FreeOnTerminate = false;
	CallbackWnd 	= NULL;
}

//---------------------------------------------------------------------------
//取得の通知
//---------------------------------------------------------------------------
void __fastcall TGetIconThread::IconNotify()
{
	if (!CallbackWnd) return;

	::PostMessage(CallbackWnd, WM_NYANFI_FLICON, 0, 0);

	TForm *forms[] = {AppListDlg, EditHistoryDlg, RegDirDlg, OptionDlg, ToolBtnDlg};
	int cnt = sizeof(forms)/sizeof(forms[0]);
	for (int i=0; i<cnt; i++) {
		if (forms[i] && forms[i]->Visible) ::PostMessage(forms[i]->Handle, WM_NYANFI_FLICON, 0, 0);
	}
}

//---------------------------------------------------------------------------
void __fastcall TGetIconThread::Execute()
{
	while (!Terminated) {
		//キャシュ数制限
		{
			IconWriteLockGuard lock(IconRWLock);
			while (CachedIcoList->Count > IconCache) {
				TIcon *icon = (TIcon*)CachedIcoList->Objects[0];
				CachedIcoList->Delete(0);
				delete icon;
			}
		}

		//取得
		DWORD last_notify = ::GetTickCount();
		int i = 0, cnt = 0;
		bool quit = false;

		while (!quit && !Terminated) {
			UnicodeString fnam;
			int source_index = -1;
			{
				IconReadLockGuard lock(IconRWLock);
				if (i<CachedIcoList->Count) {
					if (!CachedIcoList->Objects[i]) {
						source_index = i;
						fnam = CachedIcoList->Strings[i];
					}
					i++;
				}
				else {
					quit = true;
				}
			}
			if (fnam.IsEmpty()) continue;

			//アイコンを取得
			auto icon = std::make_unique<TIcon>();
			icon->Handle = get_file_SmallIcon(fnam);

			//キャッシュに設定
			{
				IconWriteLockGuard lock(IconRWLock);
				int idx = (source_index>=0 && source_index<CachedIcoList->Count
						&& SameText(CachedIcoList->Strings[source_index], fnam))? source_index : CachedIcoList->IndexOf(fnam);
				if (idx!=-1 && !CachedIcoList->Objects[idx]) {
					CachedIcoList->Objects[idx] = (TObject*)icon.get();
					icon.release();
					cnt++;
				}
			}

			//200ms毎に通知
			DWORD now = ::GetTickCount();
			if ((now - last_notify)>200 && cnt>0) {	//***
				IconNotify();
				last_notify = now;
				cnt = 0;
			}
		}

		//残りがあれば通知
		if (cnt>0 && !Terminated) IconNotify();

		Sleep(50);
	}
}
//---------------------------------------------------------------------------
