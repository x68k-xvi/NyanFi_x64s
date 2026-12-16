//----------------------------------------------------------------------//
// NyanFi																//
//  管理者権限が必要な操作を、一時的に昇格して実行する					//
//----------------------------------------------------------------------//
#include <windows.h>
#include <objbase.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include "usr_elevate.h"
#include "usr_msg.h"
#include "Global.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

namespace {
//CLSID_FileOperation {3AD05575-8857-4850-9277-11B85BDB8E09}
const wchar_t *FILEOP_CLSID_STR = L"{3AD05575-8857-4850-9277-11B85BDB8E09}";

//---------------------------------------------------------------------------
DWORD attr_of(const UnicodeString &path)
{
	return ::GetFileAttributesW(path.c_str());
}
//---------------------------------------------------------------------------
bool exists_path(const UnicodeString &path)
{
	return (attr_of(path)!=INVALID_FILE_ATTRIBUTES);
}
//---------------------------------------------------------------------------
//末尾の \ を除く (ルートは除かない)
UnicodeString trim_tail(const UnicodeString &path)
{
	UnicodeString s = path;
	while(s.Length()>3 && s[s.Length()]==L'\\') s.SetLength(s.Length() - 1);
	return s;
}
//---------------------------------------------------------------------------
HRESULT create_item(const UnicodeString &path, IShellItem **ppsi)
{
	return ::SHCreateItemFromParsingName(trim_tail(path).c_str(), NULL, IID_IShellItem, (void**)ppsi);
}
}	//namespace

//---------------------------------------------------------------------------
bool elev_IsElevated()
{
	bool res = false;
	HANDLE hToken;
	if(::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
		TOKEN_ELEVATION te;
		DWORD len = 0;
		if(::GetTokenInformation(hToken, TokenElevation, &te, sizeof(te), &len)) res = (te.TokenIsElevated!=0);
		::CloseHandle(hToken);
	}
	return res;
}
//---------------------------------------------------------------------------
bool elev_IsDeniedError(DWORD err)
{
	return (err==ERROR_ACCESS_DENIED);
}
//---------------------------------------------------------------------------
bool elev_ProbeDeleteDenied(const UnicodeString &path)
{
	UnicodeString p = trim_tail(path);
	if(!exists_path(p)) return false;

	HANDLE h = ::CreateFileW(p.c_str(), DELETE, FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
				NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT, NULL);
	if(h!=INVALID_HANDLE_VALUE) {
		::CloseHandle(h);
		return false;
	}
	return (::GetLastError()==ERROR_ACCESS_DENIED);
}

//---------------------------------------------------------------------------
UnicodeString elev_AskMsg(const UnicodeString &op, const UnicodeString &path)
{
	UnicodeString msg = op + L"には管理者権限が必要です。\n\n" + path + L"\n\n";
	msg += L"一時的に管理者権限で実行しますか？\n";
	msg += L"(はい: 管理者として実行 / いいえ: スキップ / キャンセル: 中止)";
	return msg;
}
//---------------------------------------------------------------------------
int elev_Ask(const UnicodeString &op, const UnicodeString &path, bool &apply_all)
{
	apply_all = false;
	return msgbox_SureAll(elev_AskMsg(op, path), apply_all);
}

//---------------------------------------------------------------------------
//UI スレッドでの操作
//---------------------------------------------------------------------------
namespace {
std::unique_ptr<ElevatedOp> UiOp;
int  UiDepth	= 0;
bool UiAll		= false;
bool UiDeclined = false;

//---------------------------------------------------------------------------
//確認して、実行する準備をする
bool ui_prepare(const UnicodeString &op, const UnicodeString &path)
{
	if(::GetCurrentThreadId()!=MainThreadID) return false;
	if(!ElevateOnDenied || UiDeclined || elev_IsElevated()) return false;

	if(!UiAll) {
		bool all = false;
		int r = elev_Ask(op, path, all);
		if(r!=mrYes) {
			if(all || r==mrCancel) UiDeclined = true;
			return false;
		}
		if(all) UiAll = true;
	}
	if(!UiOp) UiOp.reset(new ElevatedOp(MainHandle));
	return true;
}
//---------------------------------------------------------------------------
bool ui_finish(bool res)
{
	if(!res) {
		DWORD err = UiOp->GetError();
		if(UiOp->IsCanceled()) UiDeclined = true;
		::SetLastError(err);
	}
	if(UiDepth==0) UiOp.reset();
	return res;
}
}
//---------------------------------------------------------------------------
void elev_UiBegin()
{
	if(UiDepth==0) {
		UiAll = UiDeclined = false;
	}
	UiDepth++;
}
//---------------------------------------------------------------------------
void elev_UiEnd()
{
	if(UiDepth>0) UiDepth--;
	if(UiDepth==0) {
		UiOp.reset();
		UiAll = UiDeclined = false;
	}
}
//---------------------------------------------------------------------------
bool elev_UiRename(const UnicodeString &old_nam, const UnicodeString &new_nam)
{
	if(!ui_prepare(L"名前の変更", old_nam + L"\n  → " + new_nam)) return false;
	return ui_finish(UiOp->Rename(old_nam, new_nam));
}
//---------------------------------------------------------------------------
bool elev_UiMove(const UnicodeString &old_nam, const UnicodeString &new_nam)
{
	bool same_dir = SameText(ExtractFilePath(trim_tail(old_nam)), ExtractFilePath(trim_tail(new_nam)));
	if(!ui_prepare((same_dir) ? L"名前の変更" : L"移動", old_nam + L"\n  → " + new_nam)) return false;
	return ui_finish((same_dir) ? UiOp->Rename(old_nam, new_nam) : UiOp->Move(old_nam, new_nam));
}
//---------------------------------------------------------------------------
bool elev_UiMakeDir(const UnicodeString &dnam)
{
	if(!ui_prepare(L"フォルダの作成", dnam)) return false;
	return ui_finish(UiOp->MakeDir(dnam));
}

//---------------------------------------------------------------------------
ElevatedOp::ElevatedOp(HWND owner) : Op(nullptr), Owner(owner), Err(NO_ERROR), UserCanceled(false)
{
}
//---------------------------------------------------------------------------
ElevatedOp::~ElevatedOp()
{
	Release();
}
//---------------------------------------------------------------------------
void ElevatedOp::Release()
{
	if(Op) {
		Op->Release();
		Op = nullptr;
	}
}
//---------------------------------------------------------------------------
//昇格した IFileOperation を用意して、フラグを設定する
//---------------------------------------------------------------------------
bool ElevatedOp::Prepare(DWORD flags)
{
	Err = NO_ERROR;
	UserCanceled = false;

	if(!Op) {
		wchar_t moniker[128];
		wsprintfW(moniker, L"Elevation:Administrator!new:%s", FILEOP_CLSID_STR);

		BIND_OPTS3 bo;
		::ZeroMemory(&bo, sizeof(bo));
		bo.cbStruct 	 = sizeof(bo);
		bo.hwnd 		 = Owner;
		bo.dwClassContext = CLSCTX_LOCAL_SERVER;

		HRESULT hr = ::CoGetObject(moniker, &bo, IID_IFileOperation, (void**)&Op);
		if(FAILED(hr)) {
			Op = nullptr;
			//UAC の拒否は ERROR_CANCELLED (HRESULT_FROM_WIN32) で返る
			UserCanceled = (hr==HRESULT_FROM_WIN32(ERROR_CANCELLED));
			Err = (UserCanceled) ? ERROR_CANCELLED : (DWORD)(hr & 0xFFFF);
			if(Err==NO_ERROR) Err = ERROR_ACCESS_DENIED;
			return false;
		}
	}

	if(Owner) Op->SetOwnerWindow(Owner);
	Op->SetOperationFlags(flags);
	return true;
}
//---------------------------------------------------------------------------
bool ElevatedOp::Perform()
{
	HRESULT hr = Op->PerformOperations();
	if(FAILED(hr)) {
		Err = (DWORD)(hr & 0xFFFF);
		if(Err==NO_ERROR) Err = ERROR_ACCESS_DENIED;
		Release();		//次の操作は作り直す (UAC が再度表示される)
		return false;
	}
	BOOL aborted = FALSE;
	Op->GetAnyOperationsAborted(&aborted);
	if(aborted) {
		Err = ERROR_CANCELLED;
		return false;
	}
	return true;
}

//---------------------------------------------------------------------------
//コピー / 移動 (dst_fnam はフルパス。同名があれば上書き)
//---------------------------------------------------------------------------
bool ElevatedOp::Copy(const UnicodeString &src, const UnicodeString &dst_fnam)
{
	if(!Prepare(FOF_NOCONFIRMATION|FOF_NOCONFIRMMKDIR|FOF_NOERRORUI|FOFX_NOCOPYHOOKS)) return false;

	UnicodeString dst_dir = ExtractFilePath(dst_fnam);
	IShellItem *psiSrc = nullptr, *psiDir = nullptr;
	bool ok = false;
	if(SUCCEEDED(create_item(src, &psiSrc)) && SUCCEEDED(create_item(dst_dir, &psiDir))) {
		if(SUCCEEDED(Op->CopyItem(psiSrc, psiDir, ExtractFileName(dst_fnam).c_str(), NULL))) {
			ok = Perform();
			if(ok && !exists_path(dst_fnam)) { ok = false; Err = ERROR_ACCESS_DENIED; }
		}
		else Err = ERROR_ACCESS_DENIED;
	}
	else Err = ERROR_PATH_NOT_FOUND;
	if(psiSrc) psiSrc->Release();
	if(psiDir) psiDir->Release();
	return ok;
}
//---------------------------------------------------------------------------
bool ElevatedOp::Move(const UnicodeString &src, const UnicodeString &dst_fnam)
{
	if(!Prepare(FOF_NOCONFIRMATION|FOF_NOCONFIRMMKDIR|FOF_NOERRORUI|FOFX_NOCOPYHOOKS)) return false;

	UnicodeString dst_dir = ExtractFilePath(dst_fnam);
	IShellItem *psiSrc = nullptr, *psiDir = nullptr;
	bool ok = false;
	if(SUCCEEDED(create_item(src, &psiSrc)) && SUCCEEDED(create_item(dst_dir, &psiDir))) {
		if(SUCCEEDED(Op->MoveItem(psiSrc, psiDir, ExtractFileName(dst_fnam).c_str(), NULL))) {
			ok = Perform();
			if(ok && (!exists_path(dst_fnam) || exists_path(trim_tail(src)))) { ok = false; Err = ERROR_ACCESS_DENIED; }
		}
		else Err = ERROR_ACCESS_DENIED;
	}
	else Err = ERROR_PATH_NOT_FOUND;
	if(psiSrc) psiSrc->Release();
	if(psiDir) psiDir->Release();
	return ok;
}

//---------------------------------------------------------------------------
//削除 (use_trash なら、昇格した側でもごみ箱へ送る。ごみ箱に入らないものはシステムが確認する)
//---------------------------------------------------------------------------
bool ElevatedOp::Delete(const UnicodeString &path, bool use_trash)
{
	DWORD flags = FOF_NOERRORUI|FOFX_NOCOPYHOOKS;
	if(use_trash) flags |= (FOF_ALLOWUNDO|FOFX_RECYCLEONDELETE); else flags |= FOF_NOCONFIRMATION;
	if(!Prepare(flags)) return false;

	IShellItem *psi = nullptr;
	bool ok = false;
	if(SUCCEEDED(create_item(path, &psi))) {
		if(SUCCEEDED(Op->DeleteItem(psi, NULL))) {
			ok = Perform();
			if(ok && exists_path(trim_tail(path))) { ok = false; Err = ERROR_ACCESS_DENIED; }
		}
		else Err = ERROR_ACCESS_DENIED;
	}
	else Err = ERROR_PATH_NOT_FOUND;
	if(psi) psi->Release();
	return ok;
}

//---------------------------------------------------------------------------
//改名 (new_fnam は、同じフォルダ内のフルパス)
//---------------------------------------------------------------------------
bool ElevatedOp::Rename(const UnicodeString &path, const UnicodeString &new_fnam)
{
	if(!Prepare(FOF_NOCONFIRMATION|FOF_NOERRORUI|FOFX_NOCOPYHOOKS)) return false;

	IShellItem *psi = nullptr;
	bool ok = false;
	if(SUCCEEDED(create_item(path, &psi))) {
		if(SUCCEEDED(Op->RenameItem(psi, ExtractFileName(trim_tail(new_fnam)).c_str(), NULL))) {
			ok = Perform();
			if(ok && !exists_path(trim_tail(new_fnam))) { ok = false; Err = ERROR_ACCESS_DENIED; }
		}
		else Err = ERROR_ACCESS_DENIED;
	}
	else Err = ERROR_PATH_NOT_FOUND;
	if(psi) psi->Release();
	return ok;
}

//---------------------------------------------------------------------------
//フォルダの作成 (複数階層可。存在しない階層を上から作る)
//---------------------------------------------------------------------------
bool ElevatedOp::MakeDir(const UnicodeString &dnam)
{
	UnicodeString full = trim_tail(dnam);

	//存在する最も深い親を探す
	TStringList *lst = new TStringList();
	bool ok = true;
	try {
		UnicodeString p = full;
		while(!exists_path(p)) {
			lst->Insert(0, p);
			UnicodeString up = ExtractFileDir(p);
			if(up.IsEmpty() || SameText(up, p)) { ok = false; break; }
			p = up;
		}
		if(ok && lst->Count==0) {
			Err = NO_ERROR;
			return true;		//既にある
		}

		for(int i=0; i<lst->Count && ok; i++) {
			UnicodeString cur = lst->Strings[i];
			if(!Prepare(FOF_NOCONFIRMATION|FOF_NOCONFIRMMKDIR|FOF_NOERRORUI|FOFX_NOCOPYHOOKS)) { ok = false; break; }

			IShellItem *psiDir = nullptr;
			if(SUCCEEDED(create_item(ExtractFileDir(cur), &psiDir))) {
				if(SUCCEEDED(Op->NewItem(psiDir, FILE_ATTRIBUTE_DIRECTORY, ExtractFileName(cur).c_str(), NULL, NULL))) {
					ok = Perform();
					if(ok) {
						DWORD a = attr_of(cur);
						if(a==INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY)==0) { ok = false; Err = ERROR_ACCESS_DENIED; }
					}
				}
				else { ok = false; Err = ERROR_ACCESS_DENIED; }
				psiDir->Release();
			}
			else { ok = false; Err = ERROR_PATH_NOT_FOUND; }
		}
	}
	__finally {
		delete lst;
	}
	return ok;
}
//---------------------------------------------------------------------------
