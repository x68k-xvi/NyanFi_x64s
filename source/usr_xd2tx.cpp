//----------------------------------------------------------------------//
// xdoc2txt2															//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "usr_file_ex.h"
#include "usr_shell.h"
#include "usr_xd2tx.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

namespace {
class ModuleGuard
{
private:
	HMODULE Handle;

public:
	explicit ModuleGuard(HMODULE handle) : Handle(handle)
	{
	}

	~ModuleGuard()
	{
		if (Handle) ::FreeLibrary(Handle);
	}

	HMODULE Get() const
	{
		return Handle;
	}

	ModuleGuard(const ModuleGuard&) = delete;
	ModuleGuard& operator=(const ModuleGuard&) = delete;
};
}

//---------------------------------------------------------------------------
bool xd2tx_Available;			//利用可能
UnicodeString xd2tx_FileName;	//dllのパス付きファイル名

//---------------------------------------------------------------------------
//初期化
// 戻り値 : true = xd2txlib.dll が利用可能
//---------------------------------------------------------------------------
bool xd2tx_Initialize()
{
	xd2tx_Available = false;
	xd2tx_FileName	= EmptyStr;

	ModuleGuard module(::LoadLibrary(L"xd2txlib.dll"));
	if (module.Get()) {
		xd2tx_Available = ((FUNC_ExtractText)::GetProcAddress(module.Get(), "ExtractText")!=nullptr);

		_TCHAR szFname[MAX_PATH];
		DWORD len = ::GetModuleFileName(module.Get(), szFname, MAX_PATH);
		if (len>0 && len<MAX_PATH) xd2tx_FileName = szFname;
	}
	xd2tx_Available = (xd2tx_Available && !xd2tx_FileName.IsEmpty());

	return xd2tx_Available;
}

//---------------------------------------------------------------------------
//対応拡張子か?
//---------------------------------------------------------------------------
bool xd2tx_TestExt(UnicodeString fext,
	bool inc_rtf)	//.rtf .wri を含む	(default = false)
{
	return (xd2tx_Available
				&& (test_FileExt(fext, FEXT_XD2TX) || (inc_rtf && test_FileExt(fext, L".rtf.wri"))));
}

//---------------------------------------------------------------------------
//プロパティ取得可能か?
//---------------------------------------------------------------------------
bool xd2tx_PropExt(UnicodeString fext)
{
	return (xd2tx_Available && test_FileExt(fext, FEXT_XD2T_PRP));
}

//---------------------------------------------------------------------------
//テキストの抽出
//---------------------------------------------------------------------------
bool xd2tx_Extract(UnicodeString fnam, TStringList *lst, bool prop)
{
	if (!lst || fnam.IsEmpty() || !xd2tx_Available || xd2tx_FileName.IsEmpty() || !file_exists_x(fnam)) return false;

	bool ok = false;

	try {
		ModuleGuard module(::LoadLibrary(xd2tx_FileName.c_str()));
		if (module.Get()) {
			FUNC_ExtractText f_ExtractText = (FUNC_ExtractText)::GetProcAddress(module.Get(), "ExtractText");
			if (f_ExtractText) {
				BSTR fileText = nullptr;
				{
					struct TExtractedTextCleanup {
						BSTR &Text;
						~TExtractedTextCleanup() { ::SysFreeString(Text); }
					} extractedTextCleanup = { fileText };
					if (f_ExtractText(fnam.c_str(), prop, &fileText)>0 && fileText) {
						lst->Text = UnicodeString(fileText);
						ok = true;
					}
				}
			}
		}
	}
	catch (...) {
		ok = false;
	}

	return ok;
}

//---------------------------------------------------------------------------
//プロパティ取得
//---------------------------------------------------------------------------
bool xd2tx_GetInfo(UnicodeString fnam, TStringList *lst)
{
	if (!lst) return false;

	bool ok = false;

	auto i_lst = std::make_unique<TStringList>();
	if (xd2tx_Extract(fnam, i_lst.get(), true)) {
		for (int i=0; i<i_lst->Count; i++) {
			UnicodeString lbuf = i_lst->Strings[i];
			if (remove_top_s(lbuf, L'<')) {
				UnicodeString vnam = split_tkn(lbuf, L'>');
				add_PropLine(vnam, get_tkn(lbuf, L"</"), lst);
				ok = true;
			}
		}
	}

	return ok;
}
//---------------------------------------------------------------------------
