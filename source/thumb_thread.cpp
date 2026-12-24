//----------------------------------------------------------------------//
// NyanFi																//
//  サムネイル取得スレッド												//
//----------------------------------------------------------------------//
#include "usr_wic.h"
#include "usr_shell.h"
#include "UserFunc.h"
#include "Global.h"
#include "thumb_thread.h"

#pragma package(smart_init)

namespace
{
class ReadLockGuard
{
private:
	TMultiReadExclusiveWriteSynchronizer *Lock;

public:
	explicit ReadLockGuard(TMultiReadExclusiveWriteSynchronizer *lock) : Lock(lock)
	{
		Lock->BeginRead();
	}

	~ReadLockGuard()
	{
		Lock->EndRead();
	}

	ReadLockGuard(const ReadLockGuard&) = delete;
	ReadLockGuard& operator=(const ReadLockGuard&) = delete;
};

class WriteLockGuard
{
private:
	TMultiReadExclusiveWriteSynchronizer *Lock;

public:
	explicit WriteLockGuard(TMultiReadExclusiveWriteSynchronizer *lock) : Lock(lock)
	{
		Lock->BeginWrite();
	}

	~WriteLockGuard()
	{
		Lock->EndWrite();
	}

	WriteLockGuard(const WriteLockGuard&) = delete;
	WriteLockGuard& operator=(const WriteLockGuard&) = delete;
};

class CanvasLockGuard
{
private:
	TCanvas *Canvas;

public:
	explicit CanvasLockGuard(TCanvas *canvas) : Canvas(canvas)
	{
		Canvas->Lock();
	}

	~CanvasLockGuard()
	{
		Canvas->Unlock();
	}

	CanvasLockGuard(const CanvasLockGuard&) = delete;
	CanvasLockGuard& operator=(const CanvasLockGuard&) = delete;
};

class IconHandleGuard
{
private:
	HICON Handle;

public:
	explicit IconHandleGuard(HICON handle) : Handle(handle)
	{
	}

	~IconHandleGuard()
	{
		if (Handle) ::DestroyIcon(Handle);
	}

	HICON Get() const
	{
		return Handle;
	}

	IconHandleGuard(const IconHandleGuard&) = delete;
	IconHandleGuard& operator=(const IconHandleGuard&) = delete;
};

class ComInitializationGuard
{
private:
	HRESULT Result;

public:
	ComInitializationGuard() : Result(::CoInitialize(NULL))
	{
	}

	~ComInitializationGuard()
	{
		if (SUCCEEDED(Result)) ::CoUninitialize();
	}

	ComInitializationGuard(const ComInitializationGuard&) = delete;
	ComInitializationGuard& operator=(const ComInitializationGuard&) = delete;
};
}

void ThumbnailListDeleter::operator()(TStringList *list) const
{
	if (!list) return;
	for (int i=0; i<list->Count; i++) delete (Graphics::TBitmap*)list->Objects[i];
	delete list;
}

//---------------------------------------------------------------------------
//スレッドの初期化
//---------------------------------------------------------------------------
__fastcall TThumbnailThread::TThumbnailThread(bool CreateSuspended)
	: TThread(CreateSuspended),
	  TaskRWLock(std::make_unique<TMultiReadExclusiveWriteSynchronizer>()),
	  ThumbnailListOwner(new TStringList()),
	  ThumbnailList(ThumbnailListOwner.get())
{
	Priority		= tpLowest;
	FreeOnTerminate = false;

	CallbackWnd = NULL;
	FReqClear	= false;
	FReqStart	= false;
	FReqMake	= false;
	MakeIndex	= -1;
	StartIndex  = -1;
}

//---------------------------------------------------------------------------
bool __fastcall TThumbnailThread::GetReqClear()
{
	ReadLockGuard lock(TaskRWLock.get());
	return FReqClear;
}

//---------------------------------------------------------------------------
void __fastcall TThumbnailThread::SetReqClear(bool Value)
{
	WriteLockGuard lock(TaskRWLock.get());
	FReqClear = Value;
}

//---------------------------------------------------------------------------
bool __fastcall TThumbnailThread::GetReqStart()
{
	ReadLockGuard lock(TaskRWLock.get());
	return FReqStart;
}

//---------------------------------------------------------------------------
void __fastcall TThumbnailThread::SetReqStart(bool Value)
{
	WriteLockGuard lock(TaskRWLock.get());
	FReqStart = Value;
}

//---------------------------------------------------------------------------
bool __fastcall TThumbnailThread::GetReqMake()
{
	ReadLockGuard lock(TaskRWLock.get());
	return FReqMake;
}

//---------------------------------------------------------------------------
void __fastcall TThumbnailThread::SetReqMake(bool Value)
{
	WriteLockGuard lock(TaskRWLock.get());
	FReqMake = Value;
}

//---------------------------------------------------------------------------
bool __fastcall TThumbnailThread::GetIsEmpty()
{
	ReadLockGuard lock(TaskRWLock.get());
	// クリア要求直後は旧リストが残っていても、呼び出し側で再構築が必要
	return FReqClear || ThumbnailList->Count==0;
}

//---------------------------------------------------------------------------
int __fastcall TThumbnailThread::GetCount()
{
	ReadLockGuard lock(TaskRWLock.get());
	return ThumbnailList->Count;
}

//---------------------------------------------------------------------------
UnicodeString __fastcall TThumbnailThread::GetListItem(int idx)
{
	ReadLockGuard lock(TaskRWLock.get());
	return (idx>=0 && idx<ThumbnailList->Count)? ThumbnailList->Strings[idx] : EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TThumbnailThread::SetListItem(int idx, UnicodeString s)
{
	WriteLockGuard lock(TaskRWLock.get());
	if (idx>=0 && idx<ThumbnailList->Count) ThumbnailList->Strings[idx] = s;
}
//---------------------------------------------------------------------------
Graphics::TBitmap* __fastcall TThumbnailThread::GetListBitmap(int idx)
{
	ReadLockGuard lock(TaskRWLock.get());
	return (idx>=0 && idx<ThumbnailList->Count)? (Graphics::TBitmap*)ThumbnailList->Objects[idx] : nullptr;
}
//---------------------------------------------------------------------------
Graphics::TBitmap* __fastcall TThumbnailThread::GetListBitmap(UnicodeString fnam)
{
	Graphics::TBitmap *vp = nullptr;
	ReadLockGuard lock(TaskRWLock.get());
	for (int i=0; i<ThumbnailList->Count; i++) {
		if (SameText(fnam, get_pre_tab(ThumbnailList->Strings[i]))) {
			vp = (Graphics::TBitmap*)ThumbnailList->Objects[i];
			break;
		}
	}
	return vp;
}

//---------------------------------------------------------------------------
bool __fastcall TThumbnailThread::FitSize(int *wd, int *hi)
{
	if (!wd || !hi || *wd<=0 || *hi<=0 || ThumbnailSize<=0) return false;

	if (*wd>ThumbnailSize || *hi>ThumbnailSize) {
		//横の方が長い
		if (*wd>*hi) {
			double r = 1.0 * *hi / *wd;
			*wd = ThumbnailSize;
			*hi = std::max(1, (int)(*wd * r));
		}
		//縦の方が長い
		else {
			double r = 1.0 * *wd / *hi;
			*hi = ThumbnailSize;
			*wd = std::max(1, (int)(*hi * r));
		}
		return true;
	}

	return false;
}

//---------------------------------------------------------------------------
void __fastcall TThumbnailThread::MakeThumbnail(int idx)
{
	if (idx>=0) {
		UnicodeString fnam;
		Graphics::TBitmap *bp = nullptr;
		{
			ReadLockGuard lock(TaskRWLock.get());
			if (idx>=ThumbnailList->Count) return;
			fnam = get_pre_tab(ThumbnailList->Strings[idx]);
			bp = (Graphics::TBitmap*)ThumbnailList->Objects[idx];
		}
		if (fnam.IsEmpty() || !bp || !bp->Empty) return;

		try {
			if (!file_exists(fnam)) throw Exception(EmptyStr);

			UnicodeString fext = get_extension(fnam);
			UnicodeString tmp;
			UnicodeString list_item = fnam;

			while (!Terminated && !ReqClear && ImgViewThread && !ImgViewThread->IsReady()) Sleep(50);
			if (Terminated || ReqClear || !ImgViewThread) return;

			//サムネイルキャッシュ
			auto cache_bp = std::make_unique<Graphics::TBitmap>();
			UnicodeString ibuf = load_ImageThumbCache(fnam, cache_bp.get());
			if (!ibuf.IsEmpty()) {
				if (cache_bp->Empty) throw Exception(EmptyStr);
				list_item = ibuf;
				bp->Handle = cache_bp->ReleaseHandle();
			}
			else {
				auto i_bp = std::make_unique<Graphics::TBitmap>();
				bool to_resize;

				//メタファイル
				if (test_MetaExt(fext)) {
					auto mf = std::make_unique<TMetafile>();
					mf->LoadFromFile(fnam);
					int i_wd = mf->Width;
					int i_hi = mf->Height;
					if (i_wd<=0 || i_hi<=0) throw Exception(EmptyStr);
					to_resize = FitSize(&i_wd, &i_hi);
					i_bp->SetSize(i_wd, i_hi);
					CanvasLockGuard lock(i_bp->Canvas);
					i_bp->Canvas->Brush->Color = col_bgWMF;
					TRect rc = Rect(0, 0, i_wd, i_hi);
					i_bp->Canvas->FillRect(rc);
					i_bp->Canvas->StretchDraw(rc, mf.get());
					list_item = tmp.sprintf(L"%s\t%s", fnam.c_str(), get_wd_x_hi_str(mf->Width, mf->Height).c_str());
				}
				//ビットマップ
				else {
					int img_ori = 0;
					//アイコン
					if (test_FileExt(fext, FEXT_ICONVIEW)) {
						int size = 256;
						for (int i=0; i<3; i++) {
							IconHandleGuard icon(usr_SH->get_Icon(fnam, size));
							if (icon.Get()) {
								CanvasLockGuard lock(i_bp->Canvas);
								i_bp->SetSize(size, size);
								i_bp->Canvas->Brush->Color = col_bgImage;
								i_bp->Canvas->FillRect(Rect(0, 0, size, size));
								::DrawIconEx(i_bp->Canvas->Handle, 0, 0, icon.Get(), size, size, 0, NULL, DI_NORMAL);
								i_bp->PixelFormat = pf24bit;
								break;
							}
							if (size==256) size = 48; else if (size==48) size = 32;
						}
						int ixn = (int)(NativeUInt)::ExtractIcon(HInstance, fnam.c_str(), -1);
						if (ixn>0) list_item = tmp.sprintf(L"%s\t%u Icons", fnam.c_str(), ixn);
					}
					//画像
					else {
						int res = load_ImageFile(fnam, i_bp.get(), WICIMG_THUMBNAIL, col_bgImage);
						if (res==0) throw Exception(EmptyStr);
						//Exif情報の取得
						UnicodeString exif_inf;
						//Exifを取得できる場合はそれを設定
						if (test_ExifExt(fext)) exif_inf = get_ExifInfThumb(fnam, &img_ori);
						//取得できない場合はサイズ情報を設定
						if (exif_inf.IsEmpty() && !i_bp->Empty) exif_inf = get_wd_x_hi_str(i_bp->Width, i_bp->Height);
						if (!exif_inf.IsEmpty()) list_item = tmp.sprintf(L"%s\t%s", fnam.c_str(), exif_inf.c_str());
						if (res==LOADED_BY_WIC) img_ori = 0;
					}

					//リサイズ
					int i_wd = i_bp->Width;
					int i_hi = i_bp->Height;
					if (i_wd<=0 || i_hi<=0) throw Exception(EmptyStr);
					to_resize = FitSize(&i_wd, &i_hi);
					if (to_resize) {
						auto r_bp = std::make_unique<Graphics::TBitmap>();
						if (!WIC_resize_image(i_bp.get(), r_bp.get(), 0.0, i_wd, i_hi, ThumbScaleOpt)) throw Exception(EmptyStr);
						i_bp->Handle = r_bp->ReleaseHandle();
					}

					//回転
					if (RotViewImg && img_ori>0) {
						if		(img_ori==6) WIC_rotate_image(i_bp.get(), 1);
						else if (img_ori==3) WIC_rotate_image(i_bp.get(), 2);
						else if (img_ori==8) WIC_rotate_image(i_bp.get(), 3);
					}
				}

				bp->Handle = i_bp->ReleaseHandle();

				//ADSにキャッシュ
				UnicodeString pnam = ExtractFilePath(fnam);
				bool is_dxf = test_FileExt(fext, FEXT_DXF);
				if (CacheThumbADS && (to_resize || is_dxf) && is_NTFS_Drive(pnam)
					&& !is_drive_protected(pnam) && !is_NoInfPath(pnam, NoCachePath))
				{
					int atr = file_GetAttr(fnam);
					if (atr!=faInvalid && (atr & faReadOnly)==0) {
						TDateTime ft = get_file_age(fnam);
						UnicodeString fnam_t = fnam + THUMB_JPG_ADS;
						UnicodeString fnam_x = fnam + THUMB_TXT_ADS;
						if (WIC_save_image(fnam_t, bp, 80, 0)) {
							//表示情報 [TAB] タイムスタンプ [TAB] サムネイルサイズ [TAB] アルゴリズム
							UnicodeString lbuf = get_post_tab(list_item);
							lbuf.cat_sprintf(L"\t%s\t%u\t%u",
									FormatDateTime(L"yyyymmddhhnnss", ft).c_str(), ThumbnailSize, ThumbScaleOpt);
							if (is_dxf) lbuf += L"\t" + get_DxfThumbCacheKey();
							saveto_TextUTF8(fnam_x, lbuf);
						}
						else {
							delete_FileIf(fnam_t);
							delete_FileIf(fnam_x);
						}
						set_file_age(fnam, ft);
					}
				}
			}

			// 生成中の中間状態を公開せず、一覧への書き込みは1回にまとめる。
			SetListItem(idx, list_item);
		}
		catch (...) {
			SetListItem(idx, EmptyStr);
		}

		if (CallbackWnd && ::IsWindow(CallbackWnd))
			::PostMessage(CallbackWnd, WM_NYANFI_THUMBNAIL, (WPARAM)0, (LPARAM)idx);
	}
}

//---------------------------------------------------------------------------
void __fastcall TThumbnailThread::Execute()
{
	ComInitializationGuard com;

	while (!Terminated) {
		//サムネイルリストの作成
		if (ReqStart) {
			//現在位置から前後交互に順次取得
			int idx = StartIndex;
			int cnt = Count;
			if (cnt>0 && (idx<0 || idx>=cnt)) idx = 0;
			int tag = 0, n = idx, p = idx;
			for (int i=0; !ReqClear && i<cnt; i++) {
				switch (tag) {
				case 0:
					tag = 1; break;
				case 1:
					tag = (++n<cnt)? 2 : 4;
					idx = (tag==2)? n : (--p>=0)? p : -1;
					break;
				case 2:
					tag = (--p>=0)? 1 : 3;
					idx = (tag==1)? p : (++n<cnt)? n : -1;
					break;
				case 3:
					idx = (++n<cnt)? n : -1;
					break;
				case 4:
					idx = (--p>=0)? p : -1;
					break;
				}

				if (idx==-1) break;
				MakeThumbnail(idx);
			}
			ReqStart = false;
		}
		//個別作成
		else if (ReqMake) {
			MakeThumbnail(MakeIndex);
			ReqMake = false;
		}

		//リストをクリア
		if (ReqClear) {
			{
				WriteLockGuard lock(TaskRWLock.get());
				for (int i=0; i<ThumbnailList->Count; i++) delete (Graphics::TBitmap*)ThumbnailList->Objects[i];
				ThumbnailList->Clear();
			}

			ReqStart = false;
			ReqClear = false;
		}

		Sleep(50);
	}

}
//---------------------------------------------------------------------------
