//----------------------------------------------------------------------//
// Shell 関連															//
//																		//
//----------------------------------------------------------------------//
#include "usr_scale.h"
#include "usr_str.h"
#include "usr_key.h"
#include "usr_file_ex.h"
#include "usr_file_inf.h"
#include "UIniFile.h"
#include "usr_shell.h"
#include "style_hook.h"
#include <appxpackaging.h>

//---------------------------------------------------------------------------
#pragma package(smart_init)

namespace {
template<class TCleanup>
class ShellCleanupGuard
{
private:
	TCleanup &Cleanup;

public:
	explicit ShellCleanupGuard(TCleanup &cleanup) : Cleanup(cleanup) {}
	~ShellCleanupGuard() noexcept(false) { Cleanup(); }

	ShellCleanupGuard(const ShellCleanupGuard&) = delete;
	ShellCleanupGuard& operator=(const ShellCleanupGuard&) = delete;
};
}

//---------------------------------------------------------------------------
//指定ウィンドウのテキストを取得
//---------------------------------------------------------------------------
UnicodeString get_WndText(HWND hWnd)
{
	_TCHAR tbuf[1024];
	return ((::GetWindowText(hWnd, tbuf, 1023)>0)? UnicodeString(tbuf) : EmptyStr);
}
//---------------------------------------------------------------------------
//指定ウィンドウのクラス名を取得
//---------------------------------------------------------------------------
UnicodeString get_WndClassName(HWND hWnd)
{
	_TCHAR cbuf[256];
	return ((::GetClassName(hWnd, cbuf, 255)>0)? UnicodeString(cbuf) : EmptyStr);
}

//---------------------------------------------------------------------------
//フォルダの表示名を desktop.ini から取得 (属性は無視)
//---------------------------------------------------------------------------
UnicodeString get_LocalFlderName(UnicodeString pnam)
{
	UnicodeString ret_str;
	UnicodeString dt_nam = IncludeTrailingPathDelimiter(pnam) + L"\\desktop.ini";
	if (file_exists(dt_nam)) {
		auto dt_ini = std::make_unique<UsrIniFile>(dt_nam);
		ret_str = dt_ini->ReadString(L".ShellClassInfo", L"LocalizedResourceName", EmptyStr);
		if (StartsStr(L"@", ret_str)) {
			_TCHAR sbuf[MAX_PATH];
			if (SUCCEEDED(SHLoadIndirectString(ret_str.c_str(), sbuf, ARRAYSIZE(sbuf), NULL))) ret_str = sbuf;
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//プロパティ名の右揃え表示文字列の取得
//---------------------------------------------------------------------------
UnicodeString get_PropTitle(UnicodeString s)
{
	return align_r_str(s, FPRP_NAM_WD, L": ");
}
//---------------------------------------------------------------------------
UnicodeString get_PropTitle(const _TCHAR *s)
{
	return align_r_str(s? s : L"", FPRP_NAM_WD, L": ");
}

//---------------------------------------------------------------------------
//プロパティ項目の作成("プロパティ名: 値文字列");
//---------------------------------------------------------------------------
UnicodeString make_PropLine(UnicodeString tit, UnicodeString str)
{
	return align_r_str(tit, FPRP_NAM_WD, L": ") + str;
}
//---------------------------------------------------------------------------
UnicodeString make_PropLine(const _TCHAR *tit, UnicodeString str)
{
	return align_r_str(tit? tit : L"", FPRP_NAM_WD, L": ") + str;
}
//---------------------------------------------------------------------------
UnicodeString make_PropLine(UnicodeString tit, int n)
{
	return align_r_str(tit, FPRP_NAM_WD, L": ").cat_sprintf(L"%d", n);
}
//---------------------------------------------------------------------------
UnicodeString make_PropLine(const _TCHAR *tit, int n)
{
	return align_r_str(tit? tit : L"", FPRP_NAM_WD, L": ").cat_sprintf(L"%d", n);
}

//---------------------------------------------------------------------------
void add_PropLine(UnicodeString tit, UnicodeString str, TStrings *lst, int flag)
{
	if (!lst) return;
	UnicodeString lbuf = make_PropLine(tit, str);
	if (flag!=0) lst->AddObject(lbuf, (TObject*)(NativeInt)flag); else lst->Add(lbuf);
}
//---------------------------------------------------------------------------
void add_PropLine(const _TCHAR *tit, UnicodeString str, TStrings *lst, int flag)
{
	if (!lst) return;
	UnicodeString lbuf = make_PropLine(tit, str);
	if (flag!=0) lst->AddObject(lbuf, (TObject*)(NativeInt)flag); else lst->Add(lbuf);
}
//---------------------------------------------------------------------------
void add_PropLine(UnicodeString tit, int n, TStrings *lst, int flag)
{
	if (!lst) return;
	UnicodeString lbuf = make_PropLine(tit, n);
	if (flag!=0) lst->AddObject(lbuf, (TObject*)(NativeInt)flag); else lst->Add(lbuf);
}
//---------------------------------------------------------------------------
void add_PropLine(const _TCHAR *tit, int n, TStrings *lst, int flag)
{
	if (!lst) return;
	UnicodeString lbuf = make_PropLine(tit, n);
	if (flag!=0) lst->AddObject(lbuf, (TObject*)(NativeInt)flag); else lst->Add(lbuf);
}

//---------------------------------------------------------------------------
void add_PropLine_if(const _TCHAR *tit, UnicodeString str, TStrings *lst, int flag)
{
	if (!str.IsEmpty()) add_PropLine(tit, str, lst, flag);
}

//---------------------------------------------------------------------------
//警告を追加
//---------------------------------------------------------------------------
void add_WarnLine(UnicodeString str, TStrings *lst)
{
	if (!lst) return;
	lst->AddObject(make_PropLine(L"警告", str), (TObject*)LBFLG_ERR_FIF);
}

//---------------------------------------------------------------------------
UserShell *usr_SH = nullptr;

HWND TargetHandle = nullptr;
int  DragStartTag = -1;				//ドラッグが開始されたリストタグ
int  DroppedTag	  = -1;				//ドロップされたリストタグ
int  DroppedMode  = 0;				//ドロップのモード
int  DefDropMode  = 0;				//デフォルトのドロップ動作 (0: エクスプローラ互換/ 1:コピー/ 2:移動)

UnicodeString DragDrive;			//ドラッグ元のドライブ
bool DropRefused = false;			//対応外の対象を拒否

TStringList *DroppedList = nullptr;	//ドロップされたファイルリスト
TListBox *L_FileListBox  = nullptr;	//左ファイルリスト
TListBox *R_FileListBox  = nullptr;	//右ファイルリスト

TDropTargetList *TargetList;
int TargetIndex;

//コンテキストメニュー
IContextMenu2 *ContextMenu2 = nullptr;
IContextMenu3 *ContextMenu3 = nullptr;
#define USR_NENUID_BASE	1000

namespace {
void free_PidlArray(LPITEMIDLIST *items, int count)
{
	if (!items) return;
	for (int i=0; i<count; i++) ::ILFree(items[i]);
	::CoTaskMemFree(items);
}
}

//---------------------------------------------------------------------------
//ドロップのモードを取得
//---------------------------------------------------------------------------
DWORD get_DropMode(IDataObject *pDataObj, DWORD grfKeyState, POINTL pt)
{
	if (pDataObj) {	//DragEnter 時のチェック
		FORMATETC formatetc;
		formatetc.cfFormat = CF_HDROP;
		formatetc.ptd	   = NULL;
		formatetc.dwAspect = DVASPECT_CONTENT;
		formatetc.lindex   = -1;
		formatetc.tymed	   = TYMED_HGLOBAL;

		try {
			//ドラッグ元のドライブを取得
			UnicodeString dnam;
			HRESULT hr = pDataObj->QueryGetData(&formatetc);	if (FAILED(hr)) Abort();
			STGMEDIUM medium;
			hr = pDataObj->GetData(&formatetc, &medium);		if (FAILED(hr)) Abort();
			HDROP dp = (HDROP)::GlobalLock(medium.hGlobal);
			if (!dp) {
				ReleaseStgMedium(&medium);
				Abort();
			}
			UINT f_cnt = ::DragQueryFile(dp, 0xFFFFFFFF, NULL, 0);
			if (f_cnt>0) {
				UINT len = ::DragQueryFile(dp, 0, NULL, 0);
				if (len>0 && len<0x7fffffff) {
					dnam.SetLength((int)len);
					UINT read_len = ::DragQueryFile(dp, 0, dnam.c_str(), len + 1);
					dnam.SetLength((int)read_len);
				}
			}
			::GlobalUnlock(medium.hGlobal);
			ReleaseStgMedium(&medium);
			DragDrive = ExtractFileDrive(dnam);
		}
		catch (...) {
			DragDrive = EmptyStr;
			//リンク項目か？
			formatetc.cfFormat = ::RegisterClipboardFormat(CFSTR_FILEDESCRIPTORW);	//タイトル用
			DropRefused = FAILED(pDataObj->QueryGetData(&formatetc));
			if (!DropRefused) {
				formatetc.cfFormat = ::RegisterClipboardFormat(CFSTR_INETURL);		//URL
				DropRefused = FAILED(pDataObj->QueryGetData(&formatetc));
				if (!DropRefused) {
					STGMEDIUM medium;
					DropRefused = FAILED(pDataObj->GetData(&formatetc, &medium));
					if (!DropRefused) ReleaseStgMedium(&medium);
				}
			}
		}
	}

	if (DropRefused) return DROPEFFECT_NONE;

	//モードの設定
	DWORD d_mode = DROPEFFECT_NONE;
	const POINT p = {pt.x, pt.y};
	HWND hWnd = ::WindowFromPoint(p);
	TargetIndex = -1;

	//ファイルリスト
	if ((L_FileListBox && hWnd==L_FileListBox->Handle) ||
		(R_FileListBox && hWnd==R_FileListBox->Handle)) {
		DWORD kstt = (grfKeyState & (MK_CONTROL|MK_SHIFT|MK_ALT));
		if		(kstt==MK_CONTROL)			  d_mode = DROPEFFECT_COPY;	//コピー
		else if	(kstt==MK_SHIFT)			  d_mode = DROPEFFECT_MOVE;	//移動
		else if (kstt==(MK_CONTROL|MK_SHIFT)) d_mode = DROPEFFECT_LINK;	//ショートカット
		//デフォルトの操作
		else if (kstt==0) {
			//ドロップ先のドライブと比較して動作を決める
			if (DefDropMode==0) {
				TListBox *lp = (L_FileListBox && hWnd==L_FileListBox->Handle)? L_FileListBox : R_FileListBox;
				UnicodeString drv = (lp->Count>0)? ExtractFileDrive(lp->Items->Strings[0]) : EmptyStr;
				if (!DragDrive.IsEmpty() && !drv.IsEmpty() && SameText(DragDrive, drv))
					d_mode = DROPEFFECT_MOVE;	//移動
				else
					d_mode = DROPEFFECT_COPY;	//コピー
			}
			else if (DefDropMode==2) {
				d_mode = DROPEFFECT_MOVE;	//移動
			}
			else {
				d_mode = DROPEFFECT_COPY;	//コピー
			}
		}

		if ((grfKeyState & (MK_LBUTTON|MK_RBUTTON)) == MK_RBUTTON)
			DroppedMode = DROPEFFECT_COPY| DROPEFFECT_MOVE| DROPEFFECT_LINK;
		else if ((grfKeyState & (MK_LBUTTON|MK_RBUTTON)) == (MK_LBUTTON|MK_RBUTTON))
			DroppedMode = DROPEFFECT_NONE;
		else
			DroppedMode = d_mode;
	}
	//その他
	else if (hWnd && TargetList) {
		if (SameText(get_WndClassName(hWnd), L"EDIT")) hWnd = ::GetParent(hWnd);	//コンボボックス対策

		for (int i=0; i<TargetList->Count; i++) {
			drop_target_rec *dp = TargetList->Items[i];
			if (!dp || !dp->TargetForm || !dp->TargetWinCtrl) continue;
			if (!dp->TargetForm->Visible || !dp->TargetForm->Enabled) continue;
			if (dp->TargetWinCtrl->Handle==hWnd) {
				TargetIndex = i;
				DroppedMode = d_mode = DROPEFFECT_COPY;
				break;
			}
		}
	}

	return d_mode;
}

//---------------------------------------------------------------------------
HRESULT __stdcall TDropSource::QueryInterface(REFIID riid, void **ppv)
{
	if (!ppv) return E_POINTER;

	IUnknown *punk = nullptr;
	if		(riid == IID_IUnknown)		punk = static_cast<IUnknown*>(this);
	else if (riid == IID_IDropSource)	punk = static_cast<IDropSource*>(this);

	*ppv = punk;
	if (punk) {
		punk->AddRef();
		return S_OK;
	}

	return E_NOINTERFACE;
}
//---------------------------------------------------------------------------
ULONG __stdcall TDropSource::AddRef()
{
	return (ULONG)::InterlockedIncrement(&FRefCount);
}
//---------------------------------------------------------------------------
ULONG __stdcall TDropSource::Release()
{
	ULONG ret = (ULONG)InterlockedDecrement(&FRefCount);
	if (ret==0) delete this;
	return ret;
}
//---------------------------------------------------------------------------
HRESULT __stdcall TDropSource::QueryContinueDrag(BOOL fEsc, DWORD grfKeyState)
{
	//ESC、または両方のボタンが押されたら中止
	if (fEsc || (grfKeyState & (MK_LBUTTON|MK_RBUTTON))==(MK_LBUTTON|MK_RBUTTON))
		return DRAGDROP_S_CANCEL;
	//マウスボタンが離された場合はドロップ処理へ
	if ((grfKeyState & (MK_LBUTTON|MK_RBUTTON))==0)
		return DRAGDROP_S_DROP;
	return S_OK;
}
//---------------------------------------------------------------------------
HRESULT __stdcall TDropSource::GiveFeedback(DWORD dwEffect)
{
	return DRAGDROP_S_USEDEFAULTCURSORS;
}

//---------------------------------------------------------------------------
// TDropTarget クラス
//---------------------------------------------------------------------------
TDropTargetBase::TDropTargetBase()
{
	refCount = 0;
}
//---------------------------------------------------------------------------
HRESULT __stdcall TDropTargetBase::QueryInterface(const IID& iid, void **ppv)
{
	if (!ppv) return E_POINTER;

	if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IDropTarget)) {
		*ppv = static_cast<IDropTarget *>(this);
	}
	else {
		*ppv = nullptr;
		return E_NOINTERFACE;
	}

	AddRef();
	return S_OK;
}
//---------------------------------------------------------------------------
ULONG __stdcall TDropTargetBase::AddRef()
{
	return (ULONG)::InterlockedIncrement(&refCount);
}
//---------------------------------------------------------------------------
ULONG __stdcall TDropTargetBase::Release()
{
	ULONG ret = (ULONG)::InterlockedDecrement(&refCount);
	if (ret==0) delete this;
	return ret;
}

//---------------------------------------------------------------------------
// TDropTarget クラス
//---------------------------------------------------------------------------
void TDropTarget::CreateInstance(IDropTarget **pp)
{
	if (pp) {
		*pp = nullptr;
		TDropTarget *p = new TDropTarget();
		if (FAILED(p->QueryInterface(IID_IDropTarget, (void **)pp))) delete p;
	}
}
//---------------------------------------------------------------------------
HRESULT __stdcall TDropTarget::DragEnter(IDataObject *pDataObj, DWORD grfKeyState, POINTL pt, DWORD *pdwEffect)
{
	if (!pdwEffect) return E_POINTER;
	DragDrive	= EmptyStr;
	DropRefused = false;
	*pdwEffect	= get_DropMode(pDataObj, grfKeyState, pt);
	return S_OK;
}
//---------------------------------------------------------------------------
HRESULT __stdcall TDropTarget::DragOver(DWORD grfKeyState, POINTL pt, DWORD *pdwEffect)
{
	if (!pdwEffect) return E_POINTER;
	*pdwEffect = get_DropMode(NULL, grfKeyState, pt);
	return (*pdwEffect==DROPEFFECT_NONE)? DRAGDROP_S_CANCEL : S_OK;
}
//---------------------------------------------------------------------------
HRESULT __stdcall TDropTarget::DragLeave()
{
	return S_OK;
}
//---------------------------------------------------------------------------
HRESULT __stdcall TDropTarget::Drop(IDataObject *pDataObj, DWORD grfKeyState, POINTL pt, DWORD *pdwEffect)
{
	if (!pDataObj || !pdwEffect) return E_POINTER;
	DragDrive	= EmptyStr;
	DropRefused = false;
	if (!DroppedList) return E_FAIL;
	DroppedList->Clear();
	if (DropRefused)  return E_FAIL;

	FORMATETC formatetc;
	formatetc.cfFormat = CF_HDROP;
	formatetc.ptd	   = NULL;
	formatetc.dwAspect = DVASPECT_CONTENT;
	formatetc.lindex   = -1;
	formatetc.tymed    = TYMED_HGLOBAL;
	STGMEDIUM medium;

	//ドロップされたファイルのリストを作成
	if (pDataObj->QueryGetData(&formatetc)==S_OK) {
		HRESULT hr = pDataObj->GetData(&formatetc, &medium);	if (FAILED(hr)) return hr;
		HDROP dp = (HDROP)::GlobalLock(medium.hGlobal);
		if (!dp) {
			ReleaseStgMedium(&medium);
			return E_FAIL;
		}
		UINT f_cnt = ::DragQueryFile(dp, 0xFFFFFFFF, NULL, 0);
		UnicodeString fnam;
		for (UINT i=0; i<f_cnt; i++) {
			UINT len = ::DragQueryFile(dp, i, NULL, 0);
			if (len==0 || len>=0x7fffffff) continue;
			fnam.SetLength((int)len);
			UINT read_len = ::DragQueryFile(dp, i, fnam.c_str(), len + 1);
			fnam.SetLength((int)read_len);
			if (read_len==0) continue;
			if (faDirectory & FileGetAttr(fnam)) fnam = IncludeTrailingPathDelimiter(fnam);
			DroppedList->Add(fnam);
		}
		::GlobalUnlock(medium.hGlobal);
		ReleaseStgMedium(&medium);
	}
	//リンク項目
	else {
		//タイトル
		UnicodeString fnam;
		formatetc.cfFormat = ::RegisterClipboardFormat(CFSTR_FILEDESCRIPTORW);
		HRESULT hr = pDataObj->QueryGetData(&formatetc);	if (FAILED(hr)) return hr;
		hr = pDataObj->GetData(&formatetc, &medium);		if (FAILED(hr)) return hr;
		FILEGROUPDESCRIPTOR *fg = (FILEGROUPDESCRIPTOR*)::GlobalLock(medium.hGlobal);
		if (!fg) {
			ReleaseStgMedium(&medium);
			return E_FAIL;
		}
		SIZE_T fg_size = ::GlobalSize(medium.hGlobal);
		if (fg_size>=sizeof(FILEGROUPDESCRIPTOR) && fg->cItems>0) fnam = fg->fgd[0].cFileName;
		::GlobalUnlock(medium.hGlobal);
		ReleaseStgMedium(&medium);
		//URL
		UnicodeString url;
		formatetc.cfFormat = ::RegisterClipboardFormat(CFSTR_INETURL);
		hr = pDataObj->QueryGetData(&formatetc);			if (FAILED(hr)) return hr;
		hr = pDataObj->GetData(&formatetc, &medium);		if (FAILED(hr)) return hr;
		LPTSTR url_ptr = (LPTSTR)::GlobalLock(medium.hGlobal);
		if (!url_ptr) {
			ReleaseStgMedium(&medium);
			return E_FAIL;
		}
		SIZE_T url_chars = ::GlobalSize(medium.hGlobal) / sizeof(_TCHAR);
		SIZE_T url_len = 0;
		while (url_len<url_chars && url_ptr[url_len]!=0) url_len++;
		if (url_len==url_chars || url_len>0x7fffffff) {
			::GlobalUnlock(medium.hGlobal);
			ReleaseStgMedium(&medium);
			return E_FAIL;
		}
		for (SIZE_T i=0; i<url_len; i++) url += url_ptr[i];
		::GlobalUnlock(medium.hGlobal);
		ReleaseStgMedium(&medium);

		if (!fnam.IsEmpty() && !url.IsEmpty()) {
			fnam = System::Netencoding::TURLEncoding::URL->Decode(fnam);	//パーセントデコード
			//画像はそのまま、それ以外はインターネットショートカット
			if (!test_FileExt(get_extension(get_tkn(url, L'?')), FEXT_WEBIMG)) fnam = ChangeFileExt(fnam, L".url");
			DroppedList->Add(UnicodeString().sprintf(L"%s\t%s", fnam.c_str(), url.c_str()));
			DroppedMode = DROPEFFECT_LINK;
		}
	}

	//ドロップ処理を要求
	if (DroppedList && DroppedList->Count>0) {
		//ファイルリスト
		if (TargetIndex==-1) {
			::SendMessage(TargetHandle, WM_FORM_DROPPED, 0, 0);
		}
		//その他
		else if (TargetList && TargetIndex>=0 && TargetIndex<TargetList->Count) {
			drop_target_rec *dp = TargetList->Items[TargetIndex];
			if (dp && dp->TargetWinCtrl)
				::SendMessage(dp->hTargetWnd, WM_FORM_DROPPED, (WPARAM)dp->TargetWinCtrl, 0);
		}
	}
	return S_OK;
}

//---------------------------------------------------------------------------
//ドロップターゲット・リスト (TList から継承)
//---------------------------------------------------------------------------
__fastcall TDropTargetList::TDropTargetList(): TList()
{
}
//---------------------------------------------------------------------------
__fastcall TDropTargetList::~TDropTargetList()
{
	Clear();
}
//---------------------------------------------------------------------------
void __fastcall TDropTargetList::Notify(void *Ptr, TListNotification Action)
{
	if (Action==lnDeleted) delete (drop_target_rec*)Ptr;
}

//---------------------------------------------------------------------------
//登録項目の新規追加
//---------------------------------------------------------------------------
void __fastcall TDropTargetList::AddNew(TForm *form, TWinControl *ctrl)
{
	if (!form || !ctrl) return;

	auto dp = std::make_unique<drop_target_rec>();
	dp->TargetForm	  = form;
	dp->TargetWinCtrl = ctrl;
	dp->hTargetWnd	  = form->Handle;

	Add(dp.get());
	dp.release();
}

//---------------------------------------------------------------------------
//UserShell クラス
//---------------------------------------------------------------------------
UserShell::UserShell(HWND hWnd)
	: PropertyList(nullptr), OleInitialized(false), DropTargetRegistered(false)
{
	OleInitialized = SUCCEEDED(::OleInitialize(NULL));

	TargetHandle = hWnd;

	//浮動小数点例外の抑止マスク
	FpuTmpMask<<exInvalidOp<<exDenormalized<<exZeroDivide<<exOverflow<<exUnderflow<<exPrecision;

	//プロパティの項目リストを作成
	PropertyList  = new TStringList();
	PropNameWidth = 15;

	TComInterface<IShellFolder>  desktop;
	TComInterface<IShellFolder2> desktop2;
	_TCHAR szBuf[256];
	SHELLDETAILS details;
	try {
		if (FAILED(SHGetDesktopFolder(&desktop))) Abort();
		if (FAILED(desktop->QueryInterface(IID_IShellFolder2, (void **)&desktop2))) Abort();
		for (int i=0; i<400; i++) {
			if (FAILED(desktop2->GetDetailsOf(NULL, i, &details))) continue;
			szBuf[0] = 0;
			if (FAILED(StrRetToBuf(&details.str, NULL, szBuf, sizeof(szBuf)/sizeof(_TCHAR)))) continue;
			UnicodeString tstr = szBuf;
			if (!tstr.IsEmpty()) PropertyList->Add(UnicodeString().sprintf(L"%s=%u", tstr.c_str(), i));
		}
	}
	catch (...) {
		PropertyList->Clear();
	}

	DragStartTag = -1;
	DroppedList  = new TStringList();

	TargetIndex  = -1;
	TargetList	 = new TDropTargetList();

	//ドロップターゲットを登録
	IDropTarget *pDropTarget = nullptr;
	TDropTarget::CreateInstance(&pDropTarget);
	if (pDropTarget) {
		DropTargetRegistered = SUCCEEDED(::RegisterDragDrop(TargetHandle, pDropTarget));
		pDropTarget->Release();
	}
}
//---------------------------------------------------------------------------
UserShell::~UserShell()
{
	if (DropTargetRegistered) ::RevokeDragDrop(TargetHandle);

	delete PropertyList;
	delete DroppedList;
	delete TargetList;

	PropertyList = NULL;
	DroppedList = NULL;
	TargetList = NULL;
	TargetHandle = NULL;
	if (OleInitialized) ::OleUninitialize();
}

//---------------------------------------------------------------------------
//ドロップターゲットを追加
//---------------------------------------------------------------------------
void UserShell::AddTargetList(TForm *form, TWinControl *ctrl)
{
	if (TargetList) TargetList->AddNew(form, ctrl);
}
//---------------------------------------------------------------------------
//指定フォームのドロップターゲットを削除
//---------------------------------------------------------------------------
void UserShell::DelTargetItem(TForm *form)
{
	if (!TargetList || !form) return;

	int i = 0;
	while(i < TargetList->Count) {
		drop_target_rec *dp = TargetList->Items[i];
		if (dp->TargetForm==form)
			TargetList->Delete(i);
		else
			i++;
	}
}

//---------------------------------------------------------------------------
// ファイルリストからIDataObjectインターフェイスを取得
//---------------------------------------------------------------------------
IDataObject* UserShell::GetFilePathDataObject(UnicodeString dnam, TStringList *flist)
{
	if (!flist || flist->Count<=0) return nullptr;

	IDataObject *dataObject = nullptr;
	ITEMIDLIST *dir_pidl = nullptr;
	LPITEMIDLIST *p_pIDL = nullptr;
	int pidl_count = flist->Count;
	{
		auto filePathCleanup = [&]() {
			free_PidlArray(p_pIDL, pidl_count);
			::ILFree(dir_pidl);
		};
		ShellCleanupGuard<decltype(filePathCleanup)> filePathCleanupGuard(filePathCleanup);
		try {
			//デスクトップの IShellFolder インターフェイスを取得
			TComInterface<IShellFolder> desktop;
			if (FAILED(SHGetDesktopFolder(&desktop))) Abort();

			//対象フォルダのアイテムID
			if (FAILED(desktop->ParseDisplayName(NULL, NULL, dnam.c_str(), NULL, &dir_pidl, NULL))) Abort();

			//フォルダのIShellFolder インターフェイスを取得
			TComInterface<IShellFolder> targetFolder;
			if (FAILED(desktop->BindToObject(dir_pidl, NULL, IID_IShellFolder, (void**)&targetFolder))) Abort();

			//対象ファイルのアイテムIDリストを作成
			p_pIDL = (LPITEMIDLIST*)::CoTaskMemAlloc(sizeof(LPITEMIDLIST) * pidl_count);
			if (!p_pIDL) Abort();
			::ZeroMemory(p_pIDL, sizeof(LPITEMIDLIST) * pidl_count);
			for (int i=0; i<pidl_count; i++) {
				if (FAILED(targetFolder->ParseDisplayName(NULL, NULL,
					flist->Strings[i].c_str(), NULL, &p_pIDL[i], NULL))) Abort();
			}

			if (FAILED(targetFolder->GetUIObjectOf(NULL, pidl_count,
				(LPCITEMIDLIST*)p_pIDL, IID_IDataObject, NULL, (void**)&dataObject))) Abort();
		}
		catch (...) {
			if (dataObject) {
				dataObject->Release();
				dataObject = NULL;
			}
		}
	}
	return dataObject;
}

//---------------------------------------------------------------------------
//ドラッグ＆ドロップの開始
//---------------------------------------------------------------------------
DWORD UserShell::DoFilesDragDrop(UnicodeString dnam, TStringList *flist, int tag)
{
	if (!flist) return DROPEFFECT_NONE;
	IDataObject *dataObject = GetFilePathDataObject(dnam, flist);
	if (!dataObject) return DROPEFFECT_NONE;

	DragStartTag = tag;

	DWORD dropEffect = DROPEFFECT_NONE;
	TDropSource *dropSource = new TDropSource();
	dropSource->AddRef();
	::DoDragDrop(dataObject, dropSource, DROPEFFECT_COPY|DROPEFFECT_MOVE|DROPEFFECT_LINK, &dropEffect);

	dataObject->Release();
	dropSource->Release();

	return dropEffect;
}
//---------------------------------------------------------------------------
DWORD UserShell::DoClipDragDrop()
{
	IDataObject *dataObject = nullptr;
	if (FAILED(::OleGetClipboard(&dataObject))) return DROPEFFECT_NONE;
	if (!dataObject) return 0;

	DWORD dropEffect = DROPEFFECT_NONE;
	TDropSource *dropSource = new TDropSource();
	dropSource->AddRef();
	::DoDragDrop(dataObject, dropSource, DROPEFFECT_COPY, &dropEffect);

	dataObject->Release();
	dropSource->Release();

	return dropEffect;
}

//---------------------------------------------------------------------------
//コンテキストメニューを表示
//  戻り値: 失敗の場合 "ERROR"、追加項目ならその文字列、それ以外は EmptyStr
//！メイン側で WM_INITMENUPOPUP,WM_DRAWITEM,WM_MEASUREITEM,WM_MENUCHAR を処理すること
//---------------------------------------------------------------------------
UnicodeString UserShell::ShowContextMenu(
	HWND hWnd,
	UnicodeString dnam,		//ディレクトリ名
	TStringList *flist,		//対象リスト
	TStringList *ex_item)	//追加メニュー項目リスト
							//  書式: キャプション \t コマンド \t アイコン
{
	UnicodeString ret_str;
	ITEMIDLIST *dir_pidl = nullptr;
	LPITEMIDLIST *p_pIDL = nullptr;
	int pidl_count = 0;
	HMENU hMenu = nullptr;
	auto bmp_lst = std::make_unique<TList>();

	//浮動小数点例外を一時的にマスク
	TFPUExceptionMask orgMask = GetExceptionMask();
	SetExceptionMask(FpuTmpMask);

	{
		auto contextMenuCleanup = [&]() {
			SetExceptionMask(orgMask);
			if (ContextMenu2) { ContextMenu2->Release(); ContextMenu2 = NULL; }
			if (ContextMenu3) { ContextMenu3->Release(); ContextMenu3 = NULL; }
			if (hMenu) ::DestroyMenu(hMenu);
			for (int i=0; i<bmp_lst->Count; i++) ::DeleteObject((HBITMAP)bmp_lst->Items[i]);
			free_PidlArray(p_pIDL, pidl_count);
			::ILFree(dir_pidl);
		};
		ShellCleanupGuard<decltype(contextMenuCleanup)> contextMenuCleanupGuard(contextMenuCleanup);
		try {
			if (!flist || flist->Count==0) Abort();

			//デスクトップの IShellFolder インターフェイスを取得
			TComInterface<IShellFolder> desktop;
			if (FAILED(SHGetDesktopFolder(&desktop))) Abort();

			//対象フォルダのアイテムID
			if (FAILED(desktop->ParseDisplayName(NULL, NULL, dnam.c_str(), NULL, &dir_pidl, NULL))) Abort();

			//フォルダのIShellFolder インターフェイスを取得
			TComInterface<IShellFolder> targetFolder;
			if (FAILED(desktop->BindToObject(dir_pidl, NULL, IID_IShellFolder, (void**)&targetFolder))) Abort();

			//対象ファイルのアイテムIDリストを作成
			pidl_count = flist->Count;
			p_pIDL = (LPITEMIDLIST*)CoTaskMemAlloc(sizeof(LPITEMIDLIST) * pidl_count);
			if (!p_pIDL) Abort();
			::ZeroMemory(p_pIDL, sizeof(LPITEMIDLIST) * pidl_count);
			for (int i=0; i<pidl_count; i++) {
				if (FAILED(targetFolder->ParseDisplayName(NULL, NULL,
					flist->Strings[i].c_str(), NULL, &p_pIDL[i], NULL)))
						Abort();
			}

			//コンテキストメニューを取得
			TComInterface<IContextMenu> contextMenu;
			if (FAILED(targetFolder->GetUIObjectOf(hWnd, pidl_count,
				(LPCITEMIDLIST*)p_pIDL, IID_IContextMenu, NULL, (void **)&contextMenu)))
					Abort();

			contextMenu->QueryInterface(IID_PPV_ARGS(&ContextMenu2));
			contextMenu->QueryInterface(IID_PPV_ARGS(&ContextMenu3));

			LPCONTEXTMENU pCM;
			if		(ContextMenu3) pCM = ContextMenu3;
			else if (ContextMenu2) pCM = ContextMenu2;
			else				   pCM = contextMenu;

			auto s_lst = std::make_unique<TList>();	//サブメニューの階層リスト
			hMenu = ::CreatePopupMenu();
			if (!hMenu) Abort();
			s_lst->Add(hMenu);

			if (SUCCEEDED(pCM->QueryContextMenu(hMenu, 0, 1, USR_NENUID_BASE - 1, CMF_EXPLORE))) {
				//追加項目の挿入
				if (ex_item && ex_item->Count>0) {
					//対応拡張子のリストを作成
					auto xlst = std::make_unique<TStringList>();
					for (int i=0; i<flist->Count; i++) {
						if (dir_exists(dnam + flist->Strings[i])) {
							if (xlst->IndexOf(L"\\")==-1) xlst->Add(L"\\");
						}
						else {
							UnicodeString fext = get_extension(flist->Strings[i]);
							if		(fext.IsEmpty()) { xlst->Clear(); break; }
							else if (xlst->IndexOf(fext)==-1) xlst->Add(fext);
						}
					}

					MENUITEMINFO mii = {sizeof(MENUITEMINFO)};
					HMENU hMP = hMenu;
					bool ins_top = false;
					int  pos_top = 0;
					for (int i=0; i<ex_item->Count; i++) {
						UnicodeString lbuf = Trim(ex_item->Strings[i]);
						if (lbuf.IsEmpty() || StartsStr(L';', lbuf)) continue;

						if (SameStr(lbuf, L"!")) {
							ins_top = true;
							pos_top = 0;
							continue;
						}

						int pos_last = std::max(::GetMenuItemCount(hMP) - ((s_lst->Count==1)? 2 : 0), 0);
						int pos = (!ins_top || (i==0 && SameText(lbuf, L"名前の変更(&M)\tRenameDlg")))? pos_last : pos_top;

						//サブメニュー
						if (remove_top_s(lbuf, L'>')) {
							HMENU hSub = ::CreatePopupMenu();
							if (!hSub) continue;
							mii.fMask	   = MIIM_TYPE|MIIM_SUBMENU|MIIM_ID;
							mii.fType	   = MFT_STRING;
							mii.wID 	   = USR_NENUID_BASE + i;
							mii.hSubMenu   = hSub;
							mii.dwTypeData = lbuf.c_str();
							mii.cch 	   = _tcslen(mii.dwTypeData);
							if (!::InsertMenuItem(hMP, pos, TRUE, &mii)) {
								::DestroyMenu(hSub);
								continue;
							}
							pos_top++;
							hMP = hSub;
							s_lst->Add(hSub);
						}
						else if (StartsStr(L'<', lbuf)) {
							if (s_lst->Count>1) {
								s_lst->Delete(s_lst->Count - 1);
								hMP = (HMENU)s_lst->Items[s_lst->Count - 1];
							}
							else hMP = hMenu;
						}
						//項目
						else {
							TStringDynArray m_buf = split_strings_tab(lbuf);
							UnicodeString mext = Trim(m_buf[0]);
							UnicodeString cap  = split_tkn(mext, L'|');

							//対応拡張子のチェック
							if (!mext.IsEmpty()) {
								bool ok = true;
								for (int j=0; j<xlst->Count && ok; j++) {
									if (!test_FileExt(xlst->Strings[j], mext)) ok = false;
								}
								if (!ok) continue;
							}

							mii.fMask	   = MIIM_TYPE|MIIM_ID;
							mii.fType	   = is_separator(cap)? MFT_SEPARATOR : MFT_STRING;
							mii.wID 	   = USR_NENUID_BASE + i;
							mii.hSubMenu   = NULL;
							mii.dwTypeData = cap.c_str();
							mii.cch 	   = _tcslen(mii.dwTypeData);
							::InsertMenuItem(hMP, pos, TRUE, &mii);
							pos_top++;
							//アイコンの設定
							if (m_buf.Length==3) {
								SHFILEINFO sif;
								if (::SHGetFileInfo(m_buf[2].c_str(), 0, &sif, sizeof(SHFILEINFO), SHGFI_ICON|SHGFI_SMALLICON)) {
									int s_16 = ScaledInt(16);
									BITMAPINFOHEADER bmihdr = {sizeof(BITMAPINFOHEADER)};
									BITMAPINFO bmi;
									bmihdr.biWidth	  = s_16;
									bmihdr.biHeight   = s_16;
									bmihdr.biPlanes   = 1;
									bmihdr.biBitCount = 32;
									bmi.bmiHeader = bmihdr;
									LPVOID  lpBits;
									HBITMAP hBmp = ::CreateDIBSection(NULL, (LPBITMAPINFO)&bmi, DIB_RGB_COLORS, &lpBits, NULL, 0);
									HDC hdcMem = ::CreateCompatibleDC(NULL);
									if (hBmp && hdcMem) {
										HBITMAP hBmpPrev = (HBITMAP)::SelectObject(hdcMem, hBmp);
										::DrawIconEx(hdcMem, 0, 0, sif.hIcon, s_16, s_16, 0, NULL, DI_NORMAL);
										::SelectObject(hdcMem, hBmpPrev);
										mii.fMask = MIIM_BITMAP;
										mii.hbmpItem = hBmp;
										if (::SetMenuItemInfo(hMP, mii.wID, FALSE, &mii)) bmp_lst->Add(hBmp);
										else ::DeleteObject(hBmp);
									}
									else if (hBmp) ::DeleteObject(hBmp);
									if (hdcMem) ::DeleteDC(hdcMem);
									::DestroyIcon(sif.hIcon);
								}
							}
						}
					}
				}

				//表示
				POINT pt;
				::GetCursorPos(&pt);
				int nId = TrackStyledShellPopupMenu(hMenu, TPM_LEFTALIGN|TPM_RETURNCMD|TPM_RIGHTBUTTON, pt.x, pt.y, hWnd);
				//追加項目
				if (nId>=USR_NENUID_BASE && ex_item &&
					(nId - USR_NENUID_BASE)<ex_item->Count) {
					ret_str = Trim(ex_item->Strings[nId - USR_NENUID_BASE]);
				}
				//通常項目
				else if (nId!=0) {
					CMINVOKECOMMANDINFO ici = {sizeof(CMINVOKECOMMANDINFO)};
					ici.hwnd   = hWnd;
					ici.lpVerb = (LPCSTR)MAKEINTRESOURCE(nId - 1);
					ici.nShow  = SW_SHOW;
					if (FAILED(pCM->InvokeCommand(&ici))) ret_str = L"ERROR";
				}
			}

		}
		catch (...) {
			ret_str = L"ERROR";
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//ドライブのコンテキストメニューを表示/指定IDを実行
//  戻り値: 失敗の場合 "ERROR"、追加項目ならその文字列、それ以外は EmptyStr
//！メイン側で WM_INITMENUPOPUP,WM_DRAWITEM,WM_MEASUREITEM,WM_MENUCHAR を処理すること
//---------------------------------------------------------------------------
UnicodeString UserShell::DriveContextMenu(
	HWND hWnd,
	UnicodeString drvnam,	//ドライブ名
	TStringList *ex_item,	//追加メニュー項目リスト
							// 書式: キャプション \t コマンド (サブメニューは非対応)
	int ex_ID)				//コマンドID:
							// >0 の場合メニューを表示せずに ID を実行 (default = 0)
{
	drvnam = ExtractFileDrive(drvnam);
	if (drvnam.IsEmpty()) return EmptyStr;
	drvnam = IncludeTrailingPathDelimiter(drvnam);

	UnicodeString ret_str;

	ITEMIDLIST  *pidlComputer = nullptr;
	ITEMIDLIST  *pidlEnum	  = nullptr;
	HMENU hMenu = nullptr;

	{
		auto driveMenuCleanup = [&]() {
			if (ContextMenu2) { ContextMenu2->Release(); ContextMenu2 = NULL; }
			if (ContextMenu3) { ContextMenu3->Release(); ContextMenu3 = NULL; }
			if (hMenu) ::DestroyMenu(hMenu);
			::ILFree(pidlComputer);
			::ILFree(pidlEnum);
		};
		ShellCleanupGuard<decltype(driveMenuCleanup)> driveMenuCleanupGuard(driveMenuCleanup);
		try {
			//デスクトップの IShellFolder インターフェイスを取得
			TComInterface<IShellFolder> desktop;
			if (FAILED(SHGetDesktopFolder(&desktop))) Abort();

			TComInterface<IShellFolder> computer;
			if (FAILED(SHGetSpecialFolderLocation(NULL, CSIDL_DRIVES, &pidlComputer))) Abort();
			if (FAILED(desktop->BindToObject(pidlComputer, NULL, IID_IShellFolder, (void**)&computer))) Abort();

			TComInterface<IEnumIDList> pEnum;
			if (FAILED(computer->EnumObjects(NULL, SHCONTF_FOLDERS, &pEnum))) Abort();
			_TCHAR szName[256];
			STRRET stFileName;
			ULONG ulFetched = 0;
			while (pEnum->Next(1, &pidlEnum, &ulFetched)==NOERROR) {
				szName[0] = 0;
				if (FAILED(computer->GetDisplayNameOf(pidlEnum, SHGDN_FORPARSING, &stFileName)) ||
					FAILED(StrRetToBuf(&stFileName, pidlEnum, szName, sizeof(szName) / sizeof(_TCHAR))))
				{
					::ILFree(pidlEnum);
					pidlEnum = NULL;
					continue;
				}
				if (SameText(szName, drvnam)) break;
				::ILFree(pidlEnum);
				pidlEnum = NULL;
			}
			if (!pidlEnum) Abort();

			//コンテキストメニューを取得
			TComInterface<IContextMenu> contextMenu;
			if (FAILED(computer->GetUIObjectOf(NULL, 1,
				(LPCITEMIDLIST *)&pidlEnum, IID_IContextMenu, NULL, (void **)&contextMenu)))
					Abort();

			contextMenu->QueryInterface(IID_PPV_ARGS(&ContextMenu2));
			contextMenu->QueryInterface(IID_PPV_ARGS(&ContextMenu3));

			LPCONTEXTMENU pCM;
			if		(ContextMenu3) pCM = ContextMenu3;
			else if (ContextMenu2) pCM = ContextMenu2;
			else				   pCM = contextMenu;

			hMenu = ::CreatePopupMenu();
			if (!hMenu) Abort();
			if (SUCCEEDED(pCM->QueryContextMenu(hMenu, 0, 1, USR_NENUID_BASE - 1, CMF_EXPLORE))) {
				//追加項目の挿入
				if (ex_item && ex_item->Count>0) {
					MENUITEMINFO mii = {sizeof(MENUITEMINFO)};
					for (int i=0; i<ex_item->Count; i++) {
						UnicodeString lbuf = Trim(ex_item->Strings[i]);
						if (lbuf.IsEmpty() || StartsStr(L';', lbuf)) continue;
						TStringDynArray m_buf = split_strings_tab(lbuf);
						UnicodeString cap = Trim(m_buf[0]);
						mii.fMask	   = MIIM_TYPE|MIIM_ID;
						mii.fType	   = is_separator(cap)? MFT_SEPARATOR : MFT_STRING;
						mii.wID 	   = USR_NENUID_BASE + i;
						mii.hSubMenu   = NULL;
						mii.dwTypeData = cap.c_str();
						mii.cch 	   = _tcslen(mii.dwTypeData);
						int pos = ::GetMenuItemCount(hMenu) - 2;
						::InsertMenuItem(hMenu, (pos>0)? pos : 0, TRUE, &mii);
					}
				}

				if (ex_ID>=USR_NENUID_BASE - 1) Abort();
				int nId = (ex_ID>0)? ex_ID + 1 : 0;
				if (nId==0) {
					//メニューを表示
					POINT pt;
					::GetCursorPos(&pt);
					nId = TrackStyledShellPopupMenu(hMenu, TPM_LEFTALIGN|TPM_RETURNCMD|TPM_RIGHTBUTTON,
											pt.x, pt.y, hWnd);
				}

				//追加項目
				if (nId>=USR_NENUID_BASE && ex_item &&
					(nId - USR_NENUID_BASE)<ex_item->Count) {
					ret_str = Trim(ex_item->Strings[nId - USR_NENUID_BASE]);
				}
				//通常項目
				else if (nId!=0) {
					CMINVOKECOMMANDINFO ici = {sizeof(CMINVOKECOMMANDINFO)};
					ici.hwnd   = hWnd;
					ici.lpVerb = (LPCSTR)MAKEINTRESOURCE(nId - 1);
					ici.nShow  = SW_SHOW;
					if (FAILED(pCM->InvokeCommand(&ici))) ret_str = L"ERROR";
				}
			}

		}
		catch (...) {
			ret_str = L"ERROR";
		}
	}

	return ret_str;
}

//---------------------------------------------------------------------------
//Copy/ Cut などを実行
//---------------------------------------------------------------------------
bool UserShell::InvokeMenuCmd(HWND hWnd, UnicodeString dnam, TStringList *flist, LPCSTR cmd)
{
	bool ok = false;
	ITEMIDLIST *dir_pidl = nullptr;
	LPITEMIDLIST *p_pIDL = nullptr;
	int pidl_count = 0;
	HMENU hMenu = nullptr;

	{
		auto menuCommandCleanup = [&]() {
			if (hMenu) ::DestroyMenu(hMenu);
			free_PidlArray(p_pIDL, pidl_count);
			::ILFree(dir_pidl);
		};
		ShellCleanupGuard<decltype(menuCommandCleanup)> menuCommandCleanupGuard(menuCommandCleanup);
		try {
			if (!flist || flist->Count==0 || !cmd) Abort();

			//デスクトップの IShellFolder インターフェイスを取得
			TComInterface<IShellFolder> desktop;
			if (FAILED(SHGetDesktopFolder(&desktop))) Abort();

			//対象フォルダのアイテムID
			if (FAILED(desktop->ParseDisplayName(NULL, NULL, dnam.c_str(), NULL, &dir_pidl, NULL))) Abort();

			//フォルダのIShellFolder インターフェイスを取得
			TComInterface<IShellFolder> targetFolder;
			if (FAILED(desktop->BindToObject(dir_pidl, NULL, IID_IShellFolder, (void**)&targetFolder))) Abort();

			//対象ファイルのアイテムIDリストを作成
			pidl_count = flist->Count;
			p_pIDL = (LPITEMIDLIST*)CoTaskMemAlloc(sizeof(LPITEMIDLIST) * pidl_count);
			if (!p_pIDL) Abort();
			::ZeroMemory(p_pIDL, sizeof(LPITEMIDLIST) * pidl_count);
			for (int i=0; i<pidl_count; i++) {
				if (FAILED(targetFolder->ParseDisplayName(NULL, NULL,
					flist->Strings[i].c_str(), NULL, &p_pIDL[i], NULL)))
						Abort();
			}

			//コンテキストメニューを取得
			TComInterface<IContextMenu> contextMenu;
			if (FAILED(targetFolder->GetUIObjectOf(hWnd, pidl_count,
				(LPCITEMIDLIST*)p_pIDL, IID_IContextMenu, NULL, (void **)&contextMenu)))
					Abort();

			hMenu = ::CreatePopupMenu();
			if (!hMenu) Abort();
			if (SUCCEEDED(contextMenu->QueryContextMenu(hMenu, 0, 1, 0x7fff, CMF_EXPLORE))) {
				CMINVOKECOMMANDINFO ici = {sizeof(CMINVOKECOMMANDINFO)};
				ici.hwnd   = hWnd;
				ici.lpVerb = cmd;
				ici.nShow  = SW_SHOW;
				ok = SUCCEEDED(contextMenu->InvokeCommand(&ici));
			}
		}
		catch (...) {
			;
		}
	}
	return ok;
}

//---------------------------------------------------------------------------
// ファイル名を指定して実行
//---------------------------------------------------------------------------
bool UserShell::ShowFileRun()
{
	bool res = false;
	TComInterface<IShellDispatch> dispatch;
	if (::CoCreateInstance(CLSID_Shell, NULL, CLSCTX_INPROC, IID_IShellDispatch, (void **)&dispatch)==S_OK) {
		dispatch->FileRun();
		res = true;
	}
	return res;
}

//---------------------------------------------------------------------------
//ショートカットの作成
//---------------------------------------------------------------------------
//通常ファイルではshell_nameを空にする。判定済みパッケージでは、解決失敗を
//通常のEXEリンクにフォールバックさせない。
static bool GetPackagedShortcutTarget(const UnicodeString &target,
	UnicodeString &shell_name, UnicodeString &error)
{
	shell_name = EmptyStr;
	if (!SameText(ExtractFileExt(target), L".exe")) return true;
	typedef LONG (WINAPI *TGetPackagePath)(PCWSTR, UINT32*, PWSTR);
	HMODULE kernel = ::GetModuleHandleW(L"kernel32.dll");
	//未登録ユーザーからもパッケージを検出し、後段で起動不可を報告する。
	TGetPackagePath get_package_path = kernel? reinterpret_cast<TGetPackagePath>(
		::GetProcAddress(kernel, "GetStagedPackagePathByFullName")) : nullptr;
	if (!get_package_path && kernel) get_package_path = reinterpret_cast<TGetPackagePath>(
		::GetProcAddress(kernel, "GetPackagePathByFullName"));
	if (!get_package_path) return true;

	UnicodeString full_target = ExpandFileName(target);
	UnicodeString root = ExcludeTrailingPathDelimiter(ExtractFilePath(full_target));
	bool is_package = false;
	while (!root.IsEmpty()) {
		UINT32 length = 0;
		UnicodeString package_name = ExtractFileName(root);
		LONG status = get_package_path(package_name.c_str(), &length, nullptr);
		if (status==ERROR_INSUFFICIENT_BUFFER && length>0) {
			std::unique_ptr<WCHAR[]> path(new WCHAR[length]);
			if (get_package_path(package_name.c_str(), &length, path.get())==ERROR_SUCCESS
				&& SameText(root, ExcludeTrailingPathDelimiter(UnicodeString(path.get())))) {
				is_package = true;
				break;
			}
		}
		UnicodeString parent = ExtractFileDir(root);
		if (SameText(parent, root)) break;
		root = parent;
	}
	if (!is_package) return true;

	error = L"パッケージアプリのマニフェストを読み取れません。";
	TComInterface<IStream> stream;
	UnicodeString manifest = IncludeTrailingPathDelimiter(root) + L"AppxManifest.xml";
	if (FAILED(::SHCreateStreamOnFileEx(manifest.c_str(), STGM_READ | STGM_SHARE_DENY_NONE,
		FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream))) return false;
	TComInterface<IAppxFactory> factory;
	if (FAILED(::CoCreateInstance(__uuidof(AppxFactory), nullptr, CLSCTX_INPROC_SERVER,
		__uuidof(IAppxFactory), (void**)&factory))) return false;
	TComInterface<IAppxManifestReader> reader;
	if (FAILED(factory->CreateManifestReader(stream, &reader))) return false;
	TComInterface<IAppxManifestApplicationsEnumerator> apps;
	if (FAILED(reader->GetApplications(&apps))) return false;
	BOOL has_current = FALSE;
	if (FAILED(apps->GetHasCurrent(&has_current))) return false;

	int matches = 0;
	UnicodeString aumid;
	while (has_current) {
		TComInterface<IAppxManifestApplication> app;
		if (FAILED(apps->GetCurrent(&app))) return false;
		LPWSTR executable = nullptr;
		HRESULT hr = app->GetStringValue(L"Executable", &executable);
		UnicodeString app_exe;
		{
			auto executableCleanup = [&]() {
				::CoTaskMemFree(executable);
			};
			ShellCleanupGuard<decltype(executableCleanup)> executableCleanupGuard(executableCleanup);
			if (SUCCEEDED(hr) && executable) app_exe = executable;
		}
		if (FAILED(hr)) return false;
		if (!app_exe.IsEmpty() && SameText(full_target,
			ExpandFileName(IncludeTrailingPathDelimiter(root) + app_exe))) {
			matches++;
			LPWSTR id = nullptr;
			hr = app->GetAppUserModelId(&id);
			{
				auto appIdCleanup = [&]() {
					::CoTaskMemFree(id);
				};
				ShellCleanupGuard<decltype(appIdCleanup)> appIdCleanupGuard(appIdCleanup);
				if (SUCCEEDED(hr) && id) aumid = id;
			}
			if (FAILED(hr)) return false;
		}
		if (FAILED(apps->MoveNext(&has_current))) return false;
	}
	if (matches!=1 || aumid.IsEmpty()) {
		error = (matches>1)? L"同じEXEに複数のパッケージアプリが対応しています。"
			: L"選択したEXEに対応するパッケージアプリの起動項目がありません。";
		return false;
	}
	//Shell名で解決する。パッケージのバージョン番号には依存しない。
	shell_name = L"shell:AppsFolder\\" + aumid;
	error = EmptyStr;
	return true;
}

//---------------------------------------------------------------------------
bool UserShell::CreateShortCut(UnicodeString fnam, UnicodeString target, UnicodeString cmdprm,
	UnicodeString wdir, UnicodeString desc, UnicodeString *error)
{
	bool res;
	if (error) *error = EmptyStr;

	try {
		UnicodeString shell_name, package_error;
		if (!GetPackagedShortcutTarget(target, shell_name, package_error)) {
			if (error) *error = package_error;
			return false;
		}
		if (!shell_name.IsEmpty() && (!cmdprm.IsEmpty() || !wdir.IsEmpty())) {
			if (error) *error = L"パッケージアプリのリンクには引数・作業場所を指定できません。";
			return false;
		}
		if (shell_name.IsEmpty() && wdir.IsEmpty() && !::PathIsDirectory(target.c_str()))
			wdir = ExtractFilePath(target);
		if (desc.IsEmpty()) desc = ExtractFileName(target) + L"へのショートカット";

		TComInterface<IShellLink>   psl;
		TComInterface<IPersistFile> ppf;
		if (FAILED(::CoCreateInstance(CLSID_ShellLink, NULL,
			CLSCTX_INPROC_SERVER, IID_IShellLink, (void **)&psl)))
				Abort();
		if (FAILED(psl->QueryInterface(IID_IPersistFile, (void **)&ppf))) Abort();

		if (shell_name.IsEmpty()) {
			if (FAILED(psl->SetPath(target.c_str()))) Abort();
		}
		else {
			PIDLIST_ABSOLUTE pidl = nullptr;
			HRESULT hr = ::SHParseDisplayName(shell_name.c_str(), nullptr, &pidl, 0, nullptr);
			{
				auto shortcutPidlCleanup = [&]() {
					::CoTaskMemFree(pidl);
				};
				ShellCleanupGuard<decltype(shortcutPidlCleanup)> shortcutPidlCleanupGuard(shortcutPidlCleanup);
				if (SUCCEEDED(hr)) hr = psl->SetIDList(pidl);
			}
			if (FAILED(hr)) {
				if (error) *error = L"現在のユーザーのAppsFolderでアプリのリンク先を設定できません。";
				return false;
			}
		}
		if (FAILED(psl->SetArguments(cmdprm.c_str()))) Abort();
		if (!wdir.IsEmpty() && FAILED(psl->SetWorkingDirectory(wdir.c_str()))) Abort();
		if (FAILED(psl->SetDescription(desc.c_str()))) Abort();
		res = SUCCEEDED(ppf->Save(fnam.c_str(), TRUE));
	}
	catch (...) {
		res = false;
	}

	return res;
}

//---------------------------------------------------------------------------
//プロパティ情報を取得
//  戻り値: 認識された種類
//---------------------------------------------------------------------------
UnicodeString UserShell::get_PropInf(
	UnicodeString fnam,		//ファイル名
	TStringList  *lst,		//情報リスト (default = NULL)
	UnicodeString idx_str,	//プロパティ名 (, 区切りで複数指定可 default = EmptyStr)
	bool lst_sw)			//名前=値形式で取得 (default = false);
{
	UnicodeString typ_str;
	ITEMIDLIST *dir_pidl = nullptr;
	ITEMIDLIST *object	 = nullptr;

	//浮動小数点例外を一時的にマスク
	TFPUExceptionMask orgMask = GetExceptionMask();
	SetExceptionMask(FpuTmpMask);

	{
		auto propertyCleanup = [&]() {
			SetExceptionMask(orgMask);
			::ILFree(dir_pidl);
			::ILFree(object);
		};
		ShellCleanupGuard<decltype(propertyCleanup)> propertyCleanupGuard(propertyCleanup);
		try {
			TComInterface<IShellFolder> desktop;
			if (FAILED(SHGetDesktopFolder(&desktop))) Abort();

			//対象フォルダのアイテムID
			if (FAILED(desktop->ParseDisplayName(NULL, NULL,
				ExtractFileDir(fnam).c_str(), NULL, &dir_pidl, NULL)))
					Abort();
			//フォルダのIShellFolder2 インターフェイスを取得
			TComInterface<IShellFolder2> targetFolder;
			if (FAILED(desktop->BindToObject(dir_pidl, NULL, IID_IShellFolder2, (void**)&targetFolder))) Abort();
			//対象ファイルのアイテムID
			if (FAILED(targetFolder->ParseDisplayName(NULL, NULL,
				ExtractFileName(fnam).c_str(), NULL, &object, NULL)))
					Abort();

			//「認識された種類」を取得
			SHELLDETAILS details;
			_TCHAR szBuf[256];
			int idx = get_ListIntVal(PropertyList, L"認識された種類", -1);
			if (idx!=-1) {
				if (SUCCEEDED(targetFolder->GetDetailsOf(object, idx, &details))) {
					szBuf[0] = 0;
					if (FAILED(StrRetToBuf(&details.str, NULL, szBuf, sizeof(szBuf)/sizeof(_TCHAR)))) Abort();
					typ_str = szBuf;
					if (SameText(typ_str, L"未指定")) {
						if (SameText(ExtractFileExt(fnam), L".ts")) typ_str = L"ビデオ";
					}
				}
			}

			if (idx_str.IsEmpty()) {
				//「認識された種類」にしたがって取得項目を選択
				switch (idx_of_word_i(L"ビデオ|オーディオ|イメージ|アプリケーション|ドキュメント|未指定", typ_str)) {
				case 0:
					idx_str = L"タイトル,長さ,フレーム幅,フレーム高,$R,データ速度,総ビット レート,フレーム率,$A,著作権";
					break;
				case 1:
					idx_str = L"長さ,ビット レート,著作権";
					break;
				case 2:
					idx_str = L"ビットの深さ";
					if (!SameText(ExtractFileExt(fnam), L".png")) idx_str += L",水平方向の解像度,垂直方向の解像度";
					idx_str += L",プログラム名";
					break;
				case 3:
					idx_str = L"ファイルの説明,ファイル バージョン,製品名,製品バージョン,著作権,ファイル名";
					break;
				case 4:
					idx_str = L"タイトル,作成者,会社,プログラム名";
					break;
				case 5:
					idx_str = L"タイトル,作成者,会社,著作権,商標,ファイル バージョン";
					break;
				}
			}

			//項目内容を取得
			if (lst && !idx_str.IsEmpty()) {
				TStringDynArray i_lst = SplitString(idx_str, L",");
				UnicodeString tmp;
				int f_wd=0, f_hi=0;
				for (int i=0; i<i_lst.Length; i++) {
					UnicodeString inam = i_lst[i];
					if (starts_Dollar(inam)) { lst->Add(inam); continue; }
					UnicodeString istr = PropertyList->Values[inam];	if (istr.IsEmpty()) continue;
					int idx = istr.ToIntDef(-1);	if (idx==-1) continue;
					if (FAILED(targetFolder->GetDetailsOf(object, idx, &details))) continue;
					szBuf[0] = 0;
					if (FAILED(StrRetToBuf(&details.str, NULL, szBuf, sizeof(szBuf)/sizeof(_TCHAR)))) continue;
					UnicodeString vstr = szBuf;	if (vstr.IsEmpty()) continue;

					if		(SameStr(inam, L"フレーム幅")) f_wd = extract_int(vstr);
					else if (SameStr(inam, L"フレーム高")) f_hi = extract_int(vstr);

					if (lst_sw)
						lst->Add(tmp.sprintf(L"%s=%s", inam.c_str(), vstr.c_str()));
					else {
						tmp = ReplaceStr(inam, L" ", L"");
						tmp = ReplaceStr(tmp,  L"バージョン", L"Ver.");
						tmp = ReplaceStr(tmp, L"ファイルの説明", L"説明");
						if (EndsStr(L"解像度", tmp) && extract_int(vstr)>0x10000) continue;	//*** 異常値
						if (tmp.Length()>(PropNameWidth/2)) remove_text(tmp, L"の");
						add_PropLine(tmp, vstr, lst);
					}
				}

				//アスペクト比
				int idx = lst->IndexOf(L"$R");
				if (idx!=-1) {
					if (f_wd>0 && f_hi>0) lst->Strings[idx] = make_PropLine(L"アスペクト比", get_AspectStr(f_wd, f_hi));
					else lst->Delete(idx);
				}

				//オーディオ
				idx = lst->IndexOf(L"$A");
				if (idx!=-1) {
					UnicodeString vstr, ustr;
					VARIANT varValue;	VariantInit(&varValue);
					SHCOLUMNID psid;
					{
						auto variantCleanup = [&]() {
							::VariantClear(&varValue);
						};
						ShellCleanupGuard<decltype(variantCleanup)> variantCleanupGuard(variantCleanup);
						//ビットレート
						psid.fmtid = Sysutils::StringToGUID(L"{64440490-4c8b-11d1-8b70-080036b11a03}");
						psid.pid = 4;
						if (FAILED(targetFolder->GetDetailsEx(object, &psid, &varValue))) Abort();
						int v = varValue.lVal;
						if (v>0) {
							ustr = L"bps";
							if (v>1000) { v /= 1000; ustr.Insert(L"k" ,1); }
							cat_separator(vstr, L" ");
							vstr.cat_sprintf(L"%u%s", v, ustr.c_str());
						}
						::VariantClear(&varValue); VariantInit(&varValue);
						//サンプルレート
						psid.pid = 5;
						if (FAILED(targetFolder->GetDetailsEx(object, &psid, &varValue))) Abort();
						v = varValue.lVal;
						if (v>0) {
							ustr = L"Hz";
							if (v>1000) { v /= 1000; ustr.Insert(L"k" ,1); }
							vstr.cat_sprintf(L" %u%s", v, ustr.c_str());
						}
						::VariantClear(&varValue); VariantInit(&varValue);
						//チャンネル
						psid.pid = 7;
						if (FAILED(targetFolder->GetDetailsEx(object, &psid, &varValue))) Abort();
						switch (varValue.lVal) {
						case 1:  vstr += L" モノ";		break;
						case 2:  vstr += L" ステレオ";	break;
						default: vstr.cat_sprintf(L" %uch", varValue.lVal);
						}
					}

					if (!vstr.IsEmpty()) lst->Strings[idx] = make_PropLine(L"オーディオ", vstr);
					else lst->Delete(idx);
				}
			}
		}
		catch (...) {
			typ_str = EmptyStr;
		}
	}

	return typ_str;
}

//---------------------------------------------------------------------------
//指定プロパティ名の情報文字列を取得
//---------------------------------------------------------------------------
UnicodeString UserShell::get_PropStr(UnicodeString fnam, UnicodeString prp_nam)
{
	UnicodeString ret_str;
	ITEMIDLIST *dir_pidl = nullptr;
	ITEMIDLIST *object	 = nullptr;

	//浮動小数点例外を一時的にマスク
	TFPUExceptionMask orgMask = GetExceptionMask();
	SetExceptionMask(FpuTmpMask);

	{
		auto propertyStringCleanup = [&]() {
			SetExceptionMask(orgMask);
			::ILFree(dir_pidl);
			::ILFree(object);
		};
		ShellCleanupGuard<decltype(propertyStringCleanup)> propertyStringCleanupGuard(propertyStringCleanup);
		try {
			TComInterface<IShellFolder> desktop;
			if (FAILED(SHGetDesktopFolder(&desktop))) Abort();

			//対象フォルダのアイテムID
			if (FAILED(desktop->ParseDisplayName(NULL, NULL,
				ExtractFileDir(fnam).c_str(), NULL, &dir_pidl, NULL)))
					Abort();
			//フォルダのIShellFolder2 インターフェイスを取得
			TComInterface<IShellFolder2> targetFolder;
			if (FAILED(desktop->BindToObject(dir_pidl, NULL, IID_IShellFolder2, (void**)&targetFolder))) Abort();
			//対象ファイルのアイテムID
			if (FAILED(targetFolder->ParseDisplayName(NULL, NULL,
				ExtractFileName(fnam).c_str(), NULL, &object, NULL)))
					Abort();

			_TCHAR szBuf[256];
			SHELLDETAILS details;
			int idx = get_ListIntVal(PropertyList, prp_nam, -1); if (idx<0) Abort();
			if (FAILED(targetFolder->GetDetailsOf(object, idx, &details))) Abort();
			szBuf[0] = 0;
			if (FAILED(StrRetToBuf(&details.str, NULL, szBuf, sizeof(szBuf)/sizeof(_TCHAR)))) Abort();
			ret_str = szBuf;
		}
		catch (...) {
			ret_str = EmptyStr;
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//製品バージョン文字列を取得
//---------------------------------------------------------------------------
UnicodeString UserShell::get_VerStr(UnicodeString fnam)
{
	UnicodeString vstr = get_PropStr(fnam, L"製品バージョン");
	vstr = ReplaceStr(vstr, L",", L".");
	vstr = ReplaceStr(vstr, L" ", L"");
	return vstr;
}

//---------------------------------------------------------------------------
//リストから指定プロパティの値を取得
//---------------------------------------------------------------------------
UnicodeString UserShell::get_PropValue(TStringList *lst, UnicodeString name)
{
	UnicodeString ret_str;
	if (!lst) return ret_str;
	UnicodeString nam_str = get_PropTitle(name);
	for (int i=0; i<lst->Count; i++) {
		UnicodeString lbuf = lst->Strings[i];
		if (remove_top_s(lbuf, nam_str)) {
			ret_str = lbuf; break;
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//ファイル再生時間(秒)を取得
//---------------------------------------------------------------------------
int UserShell::get_Duration(UnicodeString fnam)
{
	int t = -1;
	UnicodeString lnstr = get_PropStr(fnam, L"長さ");
	if (lnstr.Length()==8 && lnstr[3]==L':' && lnstr[6]==L':') {
		int h = lnstr.SubString(1, 2).ToIntDef(0);
		int m = lnstr.SubString(4, 2).ToIntDef(0);
		int s = lnstr.SubString(7, 2).ToIntDef(0);
		if (m<60 && s<60) t = h*3600 + m*60 + s;
	}
	return t;
}

//---------------------------------------------------------------------------
unsigned int UserShell::msRead_uint(TMemoryStream *ms, int ofs)
{
	if (!ms || !ms->Memory || ofs<0 || ms->Size<4 || ofs>ms->Size - 4) Abort();
	BYTE *bp = (BYTE*)ms->Memory + ofs;
	return (unsigned int)bp[0] | ((unsigned int)bp[1] << 8) |
		((unsigned int)bp[2] << 16) | ((unsigned int)bp[3] << 24);
}
//---------------------------------------------------------------------------
unsigned short UserShell::msRead_ushort(TMemoryStream *ms, int ofs)
{
	if (!ms || !ms->Memory || ofs<0 || ms->Size<2 || ofs>ms->Size - 2) Abort();
	BYTE *bp = (BYTE*)ms->Memory + ofs;
	return (unsigned short)((unsigned int)bp[0] | ((unsigned int)bp[1] << 8));
}
//---------------------------------------------------------------------------
UnicodeString UserShell::msRead_strdat(TMemoryStream *ms, int &ptr, bool is_uc)
{
	UnicodeString ret_str;
	int ch_len = msRead_ushort(ms, ptr);
	ptr += 2;
	if (ch_len>0) {
		int unit_size = is_uc? 2 : 1;
		if (ch_len>(0x7fffffff / unit_size)) Abort();
		int byte_len = ch_len * unit_size;
		if (ptr<0 || ptr>ms->Size || byte_len>ms->Size - ptr) Abort();
		BYTE *bp = (BYTE*)ms->Memory + ptr;
		if (is_uc) {
			for (int i=0; i<ch_len; i++, bp+=2) {
				WideChar c = (WideChar)((unsigned int)bp[0] | ((unsigned int)bp[1] << 8));
				ret_str += c;
			}
		}
		else {
			for (int i=0; i<ch_len; i++,bp++)   ret_str.cat_sprintf(L"%c", *(char*)bp);
		}
		ptr += byte_len;
	}
	return ret_str;
}
//---------------------------------------------------------------------------
UnicodeString UserShell::msRead_zstr(TMemoryStream *ms, int ofs, int limit, bool is_uc)
{
	if (!ms || !ms->Memory || ofs<0 || limit<ofs || limit>ms->Size) Abort();

	UnicodeString ret_str;
	BYTE *bp = (BYTE*)ms->Memory;
	if (is_uc) {
		for (int p=ofs; p<=limit - 2; p+=2) {
			WideChar c = (WideChar)((unsigned int)bp[p] | ((unsigned int)bp[p + 1] << 8));
			if (c==0) return ret_str;
			ret_str += c;
		}
	}
	else {
		for (int p=ofs; p<limit; p++) {
			if (bp[p]==0) return ret_str;
			ret_str.cat_sprintf(L"%c", (char)bp[p]);
		}
	}
	Abort();
	return EmptyStr;
}

//---------------------------------------------------------------------------
//ファイルの種類を取得
//---------------------------------------------------------------------------
UnicodeString UserShell::get_FileTypeStr(UnicodeString fnam)
{
	auto typ_lst = std::make_unique<TStringList>();
	typ_lst->Text =
		L".exe=アプリケーション\n"
		L".lnk=ショートカット\n"
		L".url=インターネット ショートカット\n"
		L".wmf=Windowsメタファイル\n"
		L".emf=拡張メタファイル\n"
		L".mp3=MP3 形式サウンド\n"
		L".wav=Wave サウンド\n"
		L".ttf=TrueType フォント ファイル\n"
		L".ttc=TrueType コレクション フォント ファイル\n"
		L".otf=OpenType フォント ファイル\n"
		L".fon=フォント ファイル\n"
		L".nwl=NyanFi ワークリスト\n"
		L".nbt=NyanFi コマンドファイル\n";

	UnicodeString typ_str;
	UnicodeString fext = get_extension(fnam).LowerCase();
	if (!fext.IsEmpty()) {
		typ_str = typ_lst->Values[fext];
		if (typ_str.IsEmpty()) {
			auto lst = std::make_unique<TStringList>();
			get_PropInf(fnam, lst.get(), L"種類", true);
			if (lst->Count>0) typ_str = lst->ValueFromIndex[0];
			if (typ_str.IsEmpty() && remove_top_s(fext, L'.')) typ_str.sprintf(L"%s ファイル", fext.UpperCase().c_str());
		}
	}
	else if (SameText(get_tkn(ExtractFileName(fnam), L'_'), L".nyanfi")) {
		typ_str = L".nyanfi ファイル";
	}
	else {
		UnicodeString nnam = ExtractFileName(fnam);
		typ_str = nnam + L" ファイル";
		if (is_ADS_name(fnam) && SameText(nnam, L"favicon")) {
			if 		(test_Icon(fnam)) typ_str += L" (.ico)";
			else if (test_Png(fnam))  typ_str += L" (.png)";
		}
	}

	return typ_str;
}

//---------------------------------------------------------------------------
//ショートカット情報の取得
//---------------------------------------------------------------------------
bool UserShell::get_LnkInf(UnicodeString fnam, TStringList *lst,
	UnicodeString *nam,		//リンク先
	UnicodeString *prm,		//パラメータ
	UnicodeString *fld,		//作業場所
	int *shw, 				//実行時の大きさ
	UnicodeString *rem, 	//コメント
	bool *rau)				//管理者として実行
{
	if (nam) *nam = EmptyStr;
	if (prm) *prm = EmptyStr;
	if (fld) *fld = EmptyStr;
	if (shw) *shw = SW_SHOWNORMAL;
	if (rem) *rem = EmptyStr;
	if (rau) *rau = false;

	try {
		auto fs = std::make_unique<TFileStream>(fnam, fmOpenRead | fmShareDenyNone);
		const int sh_ofs = 0x4c;
		if (fs->Size<sh_ofs || fs->Size>0x7fffffffLL) Abort();
		auto ms = std::make_unique<TMemoryStream>();
		TMemoryStream *msp = ms.get();
		msp->CopyFrom(fs.get(), fs->Size);

		//SHELL_LINK_HEADER
		//HeaderSize
		if (msRead_uint(msp, 0)!=sh_ofs) Abort();

		//LinkCLSID
		std::unique_ptr<BYTE[]> xbuf(new BYTE[32]);
		msp->Position = 4;
		if (msp->Read(xbuf.get(), 16)!=16) Abort();
		const BYTE clsid[] = {0x01,0x14,0x02,0x00,0x00,0x00,0x00,0x00,0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46};
		if (memcmp(xbuf.get(), clsid, sizeof(clsid))!=0) Abort();

		//LinkFlags
		unsigned int flags = msRead_uint(msp, 20);
		bool has_id_list  = (flags & 0x0001);
		bool has_link_inf = (flags & 0x0002);
		bool has_name	  = (flags & 0x0004);
		bool has_rel_path = (flags & 0x0008);
		bool has_workdir  = (flags & 0x0010);
		bool has_argument = (flags & 0x0020);
		bool has_icon_loc = (flags & 0x0040);
		bool is_unicode   = (flags & 0x0080);
		bool is_rau		  = (flags & 0x2000);
		if (flags & 0x0100) has_link_inf = false;
		bool has_exstr	  = (flags & 0x0200);

		//ShowCommand
		unsigned int show_cmd = msRead_uint(msp, 60);

		//HotKey
		BYTE *bp = (BYTE*)msp->Memory + 64;
		UnicodeString l_key = get_KeyStr(*bp);
		bp++;
		if (*bp & 0x04) l_key = KeyStr_Alt   + l_key;
		if (*bp & 0x02) l_key = KeyStr_Ctrl  + l_key;
		if (*bp & 0x01) l_key = KeyStr_Shift + l_key;

		UnicodeString pnam, l_nam;
		bool is_app_link = false;
		//LinkTargetIDList
		int id_len = 0;
		if (has_id_list) {
			unsigned int raw_id_len = msRead_ushort(msp, sh_ofs);
			if (raw_id_len<2) Abort();
			if (raw_id_len>(unsigned int)(msp->Size - sh_ofs - 2)) Abort();
			id_len = (int)raw_id_len + 2;
			int id_p = sh_ofs + 2;
			int id_end = sh_ofs + id_len;
			int verify_p = id_p;
			for (;;) {
				if (verify_p>id_end - 2) Abort();
				int len = msRead_ushort(msp, verify_p);
				if (len==0) {
					if (verify_p + 2!=id_end) Abort();
					break;
				}
				if (len<2 || len>id_end - verify_p) Abort();
				verify_p += len;
			}
			//AppsFolderの子かをShellで確認する。解析名がAUMIDだけで返る
			//場合もあるため、ファイルパスと区別して絶対Shell名にする。
			PIDLIST_ABSOLUTE apps_folder = nullptr;
			PWSTR parsing_name = nullptr;
			HRESULT parse_hr = ::SHParseDisplayName(L"shell:AppsFolder", nullptr,
				&apps_folder, 0, nullptr);
			{
				auto appLinkCleanup = [&]() {
					::CoTaskMemFree(parsing_name);
					::CoTaskMemFree(apps_folder);
				};
				ShellCleanupGuard<decltype(appLinkCleanup)> appLinkCleanupGuard(appLinkCleanup);
				PCIDLIST_ABSOLUTE full_pidl = (PCIDLIST_ABSOLUTE)((BYTE*)msp->Memory + id_p);
				if (SUCCEEDED(parse_hr) && ::ILIsParent(apps_folder, full_pidl, TRUE)) {
					parse_hr = ::SHGetNameFromIDList(full_pidl, SIGDN_PARENTRELATIVEPARSING, &parsing_name);
					if (SUCCEEDED(parse_hr) && parsing_name && *parsing_name) {
						pnam = L"::{4234D49B-0245-4DF3-B780-3893943456E1}\\" + UnicodeString(parsing_name);
						is_app_link = true;
					}
				}
			}
			for (int i=0; pnam.IsEmpty() && id_p<id_end; i++) {
				int len = msRead_ushort(msp, id_p);
				if (len==0) break;
				if (len<2 || len>id_end - id_p) Abort();
				BYTE *bp = (BYTE*)msp->Memory + id_p;
				//パス名
				_TCHAR pstr[MAX_PATH + 1];
				if (i==0 && SHGetPathFromIDList((LPCITEMIDLIST)bp, pstr)) {
					pnam = pstr;
				}
				//GUID (※ここは不確か)
				else if (len==30 && bp[2]==0x71 && bp[3]==0x80) {
					GUID guid;
					::CopyMemory(&guid, &bp[14], sizeof(guid));
					RPC_WSTR ws = NULL;
					if (::UuidToString(&guid, &ws)==RPC_S_OK) {
						{
							auto rpcStringCleanup = [&]() {
								::RpcStringFree(&ws);
							};
							ShellCleanupGuard<decltype(rpcStringCleanup)> rpcStringCleanupGuard(rpcStringCleanup);
							pnam = (WCHAR*)ws;
							if (!pnam.IsEmpty()) pnam = L"::{" + pnam.UpperCase() + L"}";
						}
					}
				}

				if (!pnam.IsEmpty()) break;
				id_p += len;
			}
		}

		//LINKINFO
		int li_len = 0;
		if (has_link_inf) {
			int li_top = sh_ofs + id_len;
			unsigned int raw_li_len = msRead_uint(msp, li_top);
			if (raw_li_len<0x1c || raw_li_len>(unsigned int)(msp->Size - li_top)) Abort();
			li_len = (int)raw_li_len;
			int li_end = li_top + li_len;
			unsigned int li_hdr_size = msRead_uint(msp, li_top + 0x04);
			if (li_hdr_size<0x1c || li_hdr_size>raw_li_len) Abort();
			int li_flags	= msRead_uint(msp, li_top + 0x08);
			UnicodeString lbuf;
			//Local
			if (li_flags & 0x01) {
				//Unicode
				if (li_hdr_size>=0x24) {
					unsigned int ofs = msRead_uint(msp, li_top + 0x1c);
					if (ofs>=raw_li_len) Abort();
					l_nam = msRead_zstr(msp, li_top + (int)ofs, li_end, true);
				}
				//Default
				else {
					unsigned int ofs = msRead_uint(msp, li_top + 0x10);
					if (ofs>=raw_li_len) Abort();
					l_nam = msRead_zstr(msp, li_top + (int)ofs, li_end, false);
				}
			}
			//Remote
			else if (li_flags & 0x02) {
				//CommonNetworkRelativeLink
				unsigned int net_ofs = msRead_uint(msp, li_top + 0x14);
				if (net_ofs>=raw_li_len) Abort();
				int net_vtbl_ofs = li_top + (int)net_ofs;
				if (net_vtbl_ofs>li_end - 12) Abort();
				unsigned int name_ofs = msRead_uint(msp, net_vtbl_ofs + 0x08);
				if (name_ofs>=(unsigned int)(li_end - net_vtbl_ofs)) Abort();
				l_nam = msRead_zstr(msp, net_vtbl_ofs + (int)name_ofs, li_end, false);
				//CommonPathSuffix
				//Unicode
				if (li_hdr_size>=0x24) {
					unsigned int ofs = msRead_uint(msp, li_top + 0x20);
					if (ofs>=raw_li_len) Abort();
					l_nam += L"\\" + msRead_zstr(msp, li_top + (int)ofs, li_end, true);
				}
				//Default
				else {
					unsigned int ofs = msRead_uint(msp, li_top + 0x18);
					if (ofs>=raw_li_len) Abort();
					l_nam += L"\\" + msRead_zstr(msp, li_top + (int)ofs, li_end, false);
				}
			}
		}

		if (ExtractFileDrive(pnam).Pos(L':') && StartsStr(L"\\\\", l_nam))
			l_nam = pnam;
		else if (!l_nam.IsEmpty() && StartsText(l_nam, pnam) && l_nam.Length() < pnam.Length())
			l_nam = pnam;
		else if (l_nam.IsEmpty() && StartsStr(L"::", pnam))
			l_nam = pnam;

		//STRING_DATA
		int str_top = sh_ofs + id_len + li_len;
		UnicodeString l_rem, l_fld, l_prm;
		int p = str_top;
		if (p<msp->Size) {
			if (has_name)	  l_rem = msRead_strdat(msp, p, is_unicode);
			if (has_rel_path) msRead_strdat(msp, p, is_unicode);
			if (has_workdir)  l_fld = msRead_strdat(msp, p, is_unicode);
			if (has_argument) l_prm = msRead_strdat(msp, p, is_unicode);
			if (has_icon_loc) msRead_strdat(msp, p, is_unicode);
		}
		//EXTRA_DATA
		if (has_exstr && p<=msp->Size - 4) {
			for (int i=0; i<11; i++) {
				int blk_top = p;
				unsigned int blk_size = msRead_uint(msp, p); p += 4;
				if (blk_size==0) break;
				if (blk_size<8 || blk_size>(unsigned int)(msp->Size - blk_top)) Abort();
				int blk_end = blk_top + (int)blk_size;
				unsigned int blk_sign = msRead_uint(msp, p); p += 4;
				if (blk_sign==0xa0000001) {
					if (p>blk_end - 260) Abort();
					l_nam = msRead_zstr(msp, p + 260, blk_end, true);
					break;
				}
				else {
					p = blk_end;
				}
			}
		}

		//古いEXEパスが併記されていても、アプリの起動情報を優先する。
		if (is_app_link) l_nam = pnam;
		UnicodeString l_fnam = cv_env_var(l_nam);

		if (lst) {
			add_PropLine_if(L"リンク先",		l_nam, lst, LBFLG_PATH_FIF);
			add_PropLine_if(L"パラメータ",	l_prm, lst);
			add_PropLine_if(L"作業場所",		l_fld, lst, LBFLG_PATH_FIF);
			add_PropLine_if(L"キー",			l_key, lst);

			switch (show_cmd) {
			case SW_SHOWNORMAL:		add_PropLine(L"大きさ", L"通常",   lst); 	break;
			case SW_SHOWMINIMIZED:	add_PropLine(L"大きさ", L"最小化", lst);	break;
			case SW_SHOWMAXIMIZED:	add_PropLine(L"大きさ", L"最大化", lst);	break;
			}

			add_PropLine_if(L"コメント",		l_rem, lst);
			if (is_rau) add_PropLine(L"詳細設定", L"管理者として実行", lst);

			//リンク先チェック
			if (!l_fnam.IsEmpty() && !StartsStr(L"::", l_fnam)) {
				if (file_exists(l_fnam)) {
					if (dir_exists(l_fnam))
						add_PropLine(L"リンク先の種類", L"ディレクトリ", lst);
					else
						add_PropLine(L"リンク先の種類", get_FileTypeStr(l_fnam), lst);
				}
				else {
					add_PropLine_if(L"エラー", L"リンク先が見つかりません。", lst, LBFLG_ERR_FIF);
				}
			}
		}

		if (nam) *nam = l_fnam;
		if (prm) *prm = l_prm;
		if (fld) *fld = l_fld;
		if (shw) *shw = show_cmd;
		if (rem) *rem = l_rem;
		if (rau) *rau = is_rau;

		return (!l_nam.IsEmpty());
	}
	catch (...) {
		if (lst) lst->Clear();
		return false;
	}
}

//---------------------------------------------------------------------------
//ショートカットのリンク先を取得
//---------------------------------------------------------------------------
UnicodeString UserShell::get_LnkName(UnicodeString fnam)
{
	UnicodeString lnam;
	if (!get_LnkInf(fnam, NULL, &lnam)) return EmptyStr;
	return lnam;
}

//---------------------------------------------------------------------------
//.ico (:favicon も可)ファイルから指定サイズのアイコンを取得
//---------------------------------------------------------------------------
HICON UserShell::get_ico_f(
	UnicodeString fnam,
	int  size,			//確認サイズ
	bool force)			//指定サイズで強制取得	(default = false)
{
	if (size<=0) return nullptr;

	HICON hIcon = nullptr;
	try {
		if (!file_exists(fnam)) Abort();
		UnicodeString fext = get_extension(fnam);
		if (!fext.IsEmpty()) {
			if (!test_IcoExt(fext)) Abort();
		}
		else {
			if (!EndsText(FAVICON_ADS, fnam)) Abort();
		}

		if (!test_Icon(fnam, force? 0 : size)) Abort();

		auto icon = std::make_unique<TIcon>();
		icon->SetSize(size, size);
		icon->LoadFromFile(fnam);
		if (icon->Handle) hIcon = icon->ReleaseHandle();
	}
	catch (...) {
		hIcon = NULL;
	}
	return hIcon;
}

//---------------------------------------------------------------------------
//ファイルから指定サイズのアイコンを取得
//---------------------------------------------------------------------------
HICON UserShell::get_Icon(
	UnicodeString fnam,	//ファイル名
	int &size,			//[i/o] 指定サイズ (取得サイズが返る)
	bool chk_sz)		//サイズチェックを行う	(default = true)
{
	if (size<=0) return nullptr;

	HICON hIcon = nullptr;
	UnicodeString fext = get_extension(fnam);

	//インデックス指定
	int idx = get_tkn_r(fnam, L',').ToIntDef(-1);
	if (idx!=-1) {
		HICON icons[1];
		bool get_small = (size<=16);
		if (::ExtractIconEx(get_tkn(fnam, L",").c_str(), idx,
			(get_small? nullptr : icons), (get_small? icons : nullptr), 1)==1)
		{
			hIcon = icons[0];
		}
		return hIcon;
	}

	//代替データストリーム(.ico/favicon のみ)
	if (is_ADS_name(fnam)) {
		return get_ico_f(fnam, size);
	}

	//インターネットショートカット(:favicon)
	if (SameText(fext, L".url")) {
		hIcon = get_ico_f(fnam + FAVICON_ADS, 16);
		if (hIcon) return hIcon;
	}

	//マウスポインタ
	if (SameText(fext, L".cur")) {
		if (size>32) return nullptr;
		//ラージまたはスモールアイコンを取得
		SHFILEINFO sif;
		if (::SHGetFileInfo(fnam.c_str(), 0, &sif, sizeof(SHFILEINFO),
			SHGFI_ICON | ((size==32)? SHGFI_LARGEICON : SHGFI_SMALLICON)))
				hIcon = sif.hIcon;
		return hIcon;
	}

	//その他一般
	bool res = true;
	ITEMIDLIST *dir_pidl = nullptr;
	ITEMIDLIST *object	 = nullptr;
	{
		auto iconCleanup = [&]() {
			::ILFree(dir_pidl);
			::ILFree(object);
		};
		ShellCleanupGuard<decltype(iconCleanup)> iconCleanupGuard(iconCleanup);
		try {
			//デスクトップの IShellFolder インターフェイスを取得
			TComInterface<IShellFolder> desktop;
			if (FAILED(::SHGetDesktopFolder(&desktop))) Abort();

			//対象フォルダのアイテムID
			if (FAILED(desktop->ParseDisplayName(NULL, NULL,
				ExtractFileDir(fnam).c_str(), NULL, &dir_pidl, NULL)))
					Abort();
			//フォルダのIShellFolder インターフェイスを取得
			TComInterface<IShellFolder> targetFolder;
			if (FAILED(desktop->BindToObject(dir_pidl, NULL, IID_IShellFolder, (void**)&targetFolder))) Abort();
			//対象ファイルのアイテムID
			if (FAILED(targetFolder->ParseDisplayName(NULL, NULL,
				ExtractFileName(fnam).c_str(), NULL, &object, NULL)))
					Abort();

			TComInterface<IExtractIcon> pExtractIcon;
			if (FAILED(targetFolder->GetUIObjectOf(NULL, 1, (LPCITEMIDLIST*)&object,
				IID_IExtractIcon, NULL, (void **)&pExtractIcon)))
					Abort();
			//Location取得
			_TCHAR path[MAX_PATH] = L"";
			int  idx   = 0;
			UINT flags = 0;
			if (pExtractIcon->GetIconLocation(GIL_FORSHELL, path, MAX_PATH, &idx, &flags)==S_OK) {
				// アイコン取得
				if (pExtractIcon->Extract(path, idx, &hIcon, NULL, MAKELONG(size, 0))!=S_OK) Abort();
			}
		}
		catch (...) {
			if (size>32) {
				res = false;
			}
			else {
				SHFILEINFO sif;
				if (::SHGetFileInfo(fnam.c_str(), 0, &sif, sizeof(SHFILEINFO),
					SHGFI_ICON | ((size==32)? SHGFI_LARGEICON : SHGFI_SMALLICON)))
						hIcon = sif.hIcon;
				res = (hIcon!=nullptr);
			}
		}
	}
	if (!res) return nullptr;

	//サイズ確認
	if (hIcon && chk_sz) {
		bool ok = false;
		ICONINFO ii = {};
		::GetIconInfo(hIcon, &ii);
		if (ii.hbmMask) ::DeleteObject(ii.hbmMask);
		if (ii.hbmColor) {
			BITMAP bm;
			if (::GetObject(ii.hbmColor, sizeof(BITMAP), &bm)!=0) {
				if (size>bm.bmWidth) size = bm.bmWidth;
				ok = true;
			}
			::DeleteObject(ii.hbmColor);
		}
		if (!ok) {
			::DestroyIcon(hIcon);
			hIcon = NULL;
		}
	}

	return hIcon;
}
//---------------------------------------------------------------------------
//スモールアイコンを取得
//---------------------------------------------------------------------------
HICON UserShell::get_SmallIcon(UnicodeString fnam)
{
	int size = 16;
	return get_Icon(fnam, size, false);
}
//---------------------------------------------------------------------------
//スモールアイコンを描画
//---------------------------------------------------------------------------
bool UserShell::draw_SmallIcon(UnicodeString fnam, TCanvas *cv, int x, int y, TControl *cp)
{
	if (fnam.IsEmpty() || !cv) return false;

	HICON hIcon = get_SmallIcon(fnam);
	if (hIcon) {
		int s_16 = ScaledInt(16, cp);
		bool res = ::DrawIconEx(cv->Handle, x, y, hIcon, s_16, s_16, 0, NULL, DI_NORMAL);
		::DestroyIcon(hIcon);
		return res;
	}

	return false;
}
//---------------------------------------------------------------------------
bool UserShell::draw_SmallIcon(UnicodeString fnam, TImage *ip, TColor bg, TControl *cp)
{
	if (!ip || ip->ClientWidth<=0 || ip->ClientHeight<=0) return false;

	ip->Picture->Bitmap->SetSize(ip->ClientWidth, ip->ClientHeight);
	TCanvas *cv = ip->Picture->Bitmap->Canvas;
	cv->Brush->Color = bg;
	cv->FillRect(ip->ClientRect);
	int s_16 = ScaledInt(16, cp);
	return draw_SmallIcon(fnam, cv, (ip->ClientWidth - s_16) / 2, (ip->ClientHeight - s_16) / 2, cp);
}

//---------------------------------------------------------------------------
//ファイルからサムネイルを取得
//---------------------------------------------------------------------------
bool UserShell::get_Thumbnail(UnicodeString fnam, Graphics::TBitmap *o_bmp, int o_size)
{
	if (!o_bmp || o_size<=0 || is_ADS_name(fnam)) return false;

	bool res = true;
	ITEMIDLIST *dir_pidl = nullptr;
	ITEMIDLIST *object	 = nullptr;
	HBITMAP hBmp = nullptr;

	{
		auto thumbnailCleanup = [&]() {
			if (hBmp) ::DeleteObject(hBmp);
			::ILFree(dir_pidl);
			::ILFree(object);
		};
		ShellCleanupGuard<decltype(thumbnailCleanup)> thumbnailCleanupGuard(thumbnailCleanup);
		try {
			//デスクトップの IShellFolder インターフェイスを取得
			TComInterface<IShellFolder> desktop;
			if (FAILED(SHGetDesktopFolder(&desktop))) Abort();

			//対象フォルダのアイテムID
			if (FAILED(desktop->ParseDisplayName(NULL, NULL,
				ExtractFileDir(fnam).c_str(), NULL, &dir_pidl, NULL)))
					Abort();
			//フォルダのIShellFolder インターフェイスを取得
			TComInterface<IShellFolder> targetFolder;
			if (FAILED(desktop->BindToObject(dir_pidl, NULL, IID_IShellFolder, (void**)&targetFolder))) Abort();
			//対象ファイルのアイテムID
			if (FAILED(targetFolder->ParseDisplayName(NULL, NULL,
				ExtractFileName(fnam).c_str(), NULL, &object, NULL)))
	 				Abort();

			TComInterface<IExtractImage> pExtractImage;
			if (FAILED(targetFolder->GetUIObjectOf(NULL, 1, (LPCITEMIDLIST*)&object,
				IID_IExtractImage, NULL, (void **)&pExtractImage)))
					Abort();

			_TCHAR path[MAX_PATH] = L"";
			SIZE size;
			size.cx = o_size;
			size.cy = o_size;
			DWORD dwPriority = 0;
			DWORD dwFlags    = IEIFLAG_ORIGSIZE | IEIFLAG_ASPECT;
			if (FAILED(pExtractImage->GetLocation(path, MAX_PATH, &dwPriority, &size, 32, &dwFlags))) Abort();
			if (FAILED(pExtractImage->Extract(&hBmp))) Abort();
			if (!hBmp) Abort();
			o_bmp->Handle = hBmp;
			hBmp = NULL;
		}
		catch (...) {
			res = false;
		}
	}
	return res;
}

//---------------------------------------------------------------------------
//既知パスのGUID文字列をパス名に変換
//---------------------------------------------------------------------------
UnicodeString UserShell::KnownGuidStrToPath(UnicodeString s)
{
	UnicodeString ret_str = s;
	PWSTR pbuf = nullptr;
	{
		auto knownPathCleanup = [&]() {
			::CoTaskMemFree(pbuf);
		};
		ShellCleanupGuard<decltype(knownPathCleanup)> knownPathCleanupGuard(knownPathCleanup);
		try {
			TGUID guid = StringToGUID(s);
			if (FAILED(::SHGetKnownFolderPath(guid, 0, NULL, &pbuf)) || !pbuf) Abort();
			ret_str = pbuf;
		}
		catch (...) {
			ret_str = EmptyStr;
		}
	}
	return ret_str;
}
//---------------------------------------------------------------------------
//既知パスIDをパス名に変換
//---------------------------------------------------------------------------
UnicodeString UserShell::KnownGuidToPath(REFKNOWNFOLDERID id)
{
	UnicodeString ret_str;
	PWSTR pbuf = nullptr;
	{
		auto knownFolderCleanup = [&]() {
			::CoTaskMemFree(pbuf);
		};
		ShellCleanupGuard<decltype(knownFolderCleanup)> knownFolderCleanupGuard(knownFolderCleanup);
		if (SUCCEEDED(::SHGetKnownFolderPath(id, 0, NULL, &pbuf)) && pbuf) {
			ret_str = pbuf;
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//特殊フォルダ一覧に追加(ワークリスト形式)
//---------------------------------------------------------------------------
void UserShell::AddKnownPath(
	REFKNOWNFOLDERID id,	//ID
	TStringList *lst,		//[o] リスト
	bool brk_sw)			//上端に区切り線を表示	(default = false)
{
	if (!lst) return;

	UnicodeString dnam = KnownGuidToPath(id);
	if (!dnam.IsEmpty()) {
		UnicodeString rnam = get_LocalFlderName(dnam);
		if (rnam.IsEmpty()) rnam = ExtractFileName(ExcludeTrailingPathDelimiter(dnam));
		if (brk_sw) rnam.Insert(L"|", 1);
		lst->Add(UnicodeString().sprintf(L"%s\t%s", IncludeTrailingPathDelimiter(dnam).c_str(), rnam.c_str()));
	}
}
//---------------------------------------------------------------------------
void UserShell::AddEnvPath(
	UnicodeString enam,
	TStringList *lst,
	bool brk_sw)			//上端に区切り線を表示	(default = false)
{
	if (!lst) return;

	UnicodeString dnam = cv_env_str(enam);
	if (!dnam.IsEmpty() && dnam.Pos(L'%')==0) {
		UnicodeString rnam = (SameText(enam, L"%TEMP%") || SameText(enam, L"%TMP%"))?
								exclude_top_end(enam) : ExtractFileName(ExcludeTrailingPathDelimiter(dnam));
		if (brk_sw) rnam.Insert(L"|", 1);
		lst->Add(UnicodeString().sprintf(L"%s\t%s", IncludeTrailingPathDelimiter(dnam).c_str(), rnam.c_str()));
	}
}

//---------------------------------------------------------------------------
//特殊フォルダ一覧を取得(ワークリスト形式)
//---------------------------------------------------------------------------
void UserShell::get_SpecialFolderList(TStringList *lst)
{
	if (!lst) return;

	AddKnownPath(FOLDERID_Profile,			lst);
	AddKnownPath(FOLDERID_Desktop,			lst);
	AddKnownPath(FOLDERID_Favorites,		lst);
	AddKnownPath(FOLDERID_Documents,		lst);
	AddKnownPath(FOLDERID_Downloads,		lst);
	AddKnownPath(FOLDERID_Pictures,			lst);
	AddKnownPath(FOLDERID_Videos,			lst);
	AddKnownPath(FOLDERID_Music,			lst);
	AddEnvPath(L"%OneDrive%",				lst);
	AddKnownPath(FOLDERID_RoamingAppData,	lst, true);
	AddEnvPath(L"%APPDATA%\\Microsoft\\Windows\\Libraries", lst);
	AddKnownPath(FOLDERID_StartMenu,		lst);
	AddKnownPath(FOLDERID_Programs,			lst);
	AddKnownPath(FOLDERID_Startup,			lst);
	AddKnownPath(FOLDERID_AdminTools,		lst);
	AddKnownPath(FOLDERID_QuickLaunch,		lst);
	AddKnownPath(FOLDERID_Recent,			lst);
	AddKnownPath(FOLDERID_SendTo,			lst);
	AddKnownPath(FOLDERID_Templates,		lst);
	AddKnownPath(FOLDERID_PrintHood,		lst);
	AddKnownPath(FOLDERID_NetHood,			lst);
	AddKnownPath(FOLDERID_CDBurning,		lst);
	AddKnownPath(FOLDERID_Cookies,			lst);
	AddKnownPath(FOLDERID_History,			lst);
	AddKnownPath(FOLDERID_InternetCache,	lst);

	lst->Add(L"\t-");	//セパレータ
	AddKnownPath(FOLDERID_PublicDesktop,	lst);
	AddKnownPath(FOLDERID_PublicDocuments,	lst);
	AddKnownPath(FOLDERID_PublicPictures,	lst);
	AddKnownPath(FOLDERID_PublicVideos,		lst);
	AddKnownPath(FOLDERID_PublicMusic,		lst);
	AddKnownPath(FOLDERID_ProgramData,		lst, true);
	AddKnownPath(FOLDERID_CommonStartMenu,	lst);
	AddKnownPath(FOLDERID_CommonPrograms,	lst);
	AddKnownPath(FOLDERID_CommonStartup,	lst);
	AddKnownPath(FOLDERID_CommonAdminTools,	lst);
	AddKnownPath(FOLDERID_CommonTemplates,	lst);

	AddEnvPath(L"%ProgramW6432%",			lst, true);
	AddKnownPath(FOLDERID_ProgramFilesX86,	lst);
	AddKnownPath(FOLDERID_Windows,			lst);
	AddKnownPath(FOLDERID_System,			lst);
	AddKnownPath(FOLDERID_SystemX86,		lst);
	AddKnownPath(FOLDERID_Fonts,			lst);
	AddEnvPath(L"%TEMP%",					lst);
	AddEnvPath(L"%TMP%",						lst);

	lst->Add(L"\t-");	//セパレータ
	lst->Add(L"shell:::{20D04FE0-3AEA-1069-A2D8-08002B30309D}\tPC/コンピュータ");
	lst->Add(L"shell:::{F02C1A0D-BE21-4350-88B0-7367FC96EF3C}\tネットワーク");
	lst->Add(L"shell:::{208D2C60-3AEA-1069-A2D7-08002B30309D}\tネットワーク(ワークグループ)");
	lst->Add(L"shell:::{ED7BA470-8E54-465E-825C-99712043E01C}\tGodMode");
	lst->Add(L"shell:ControlPanelFolder\tコントロールパネル");
	lst->Add(L"shell:ConnectionsFolder\tネットワーク接続");
	lst->Add(L"shell:PrintersFolder\tプリンター");
	lst->Add(L"shell:RecycleBinFolder\tごみ箱");
	lst->Add(L"shell:AppsFolder\tApplications");
}
//---------------------------------------------------------------------------
