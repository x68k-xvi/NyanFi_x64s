//----------------------------------------------------------------------//
// MIGEMO																//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "usr_migemo.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
namespace {

/** @brief エスケープされていない '+' を正規表現用にエスケープ */
UnicodeString escape_UnescapedPlus(const UnicodeString &src)
{
	UnicodeString ret;
	int backslash_count = 0;
	for (int i=1; i<=src.Length(); i++) {
		const wchar_t ch = src[i];
		if (ch==L'+' && (backslash_count % 2)==0) ret += L'\\';
		ret += ch;
		backslash_count = (ch==L'\\')? backslash_count + 1 : 0;
	}
	return ret;
}

/** @brief migemo_query の返却バッファを確実に解放 */
class MigemoResultGuard
{
private:
	migemo *Object;
	unsigned char *Data;
	FUNC_migemo_release Release;

	MigemoResultGuard(const MigemoResultGuard&) = delete;
	MigemoResultGuard& operator=(const MigemoResultGuard&) = delete;

public:
	MigemoResultGuard(migemo *obj, unsigned char *data, FUNC_migemo_release release)
		: Object(obj), Data(data), Release(release) {}

	~MigemoResultGuard()
	{
		if (Object && Data && Release) Release(Object, Data);
	}
};

} // namespace

//---------------------------------------------------------------------------
MigemoUnit::MigemoUnit(UnicodeString dnam)
	: hMigemo(nullptr), MigemoObj(nullptr),
	  f_migemo_open(NULL), f_migemo_close(NULL),
	  f_migemo_query(NULL), f_migemo_release(NULL),
	  Available(false), DictReady(false), MinLength(1)
{
	try {
		PathName = dnam;
		if (PathName.IsEmpty())
			PathName = ExtractFilePath(Application->ExeName);
		else
			PathName = IncludeTrailingPathDelimiter(PathName);

		FileName = PathName + L"migemo.dll";
		hMigemo  = ::LoadLibrary(FileName.c_str());
		if (!hMigemo) return;

		f_migemo_open	 = (FUNC_migemo_open)::GetProcAddress(hMigemo,		"migemo_open");
		f_migemo_close	 = (FUNC_migemo_close)::GetProcAddress(hMigemo,		"migemo_close");
		f_migemo_query	 = (FUNC_migemo_query)::GetProcAddress(hMigemo,		"migemo_query");
		f_migemo_release = (FUNC_migemo_release)::GetProcAddress(hMigemo,	"migemo_release");
		Available = f_migemo_open && f_migemo_close && f_migemo_query && f_migemo_release;
		if (!Available) {
			Reset();
			return;
		}

		//辞書を検索
		TSearchOption opt = TSearchOption::soAllDirectories;
		TStringDynArray f_list = TDirectory::GetFiles(PathName, L"migemo-dict", opt);
		UnicodeString dic_name;
		for (int i=0; i<f_list.Length; ++i) {
			const UnicodeString fnam = f_list[i];
			if (!ContainsText(fnam, L"utf-8")) {
				dic_name = fnam;
				break;
			}
		}
		//辞書を読み込む
		if (!dic_name.IsEmpty()) {
			const AnsiString dic_name_a(dic_name);
			MigemoObj = f_migemo_open(dic_name_a.c_str());
			DictReady = (MigemoObj!=nullptr);
		}
	}
	catch (...) {
		Reset();
	}
}

//---------------------------------------------------------------------------
void MigemoUnit::Reset()
{
	if (MigemoObj && f_migemo_close) f_migemo_close(MigemoObj);
	MigemoObj = NULL;
	if (hMigemo) ::FreeLibrary(hMigemo);
	hMigemo = NULL;
	f_migemo_open = NULL;
	f_migemo_close = NULL;
	f_migemo_query = NULL;
	f_migemo_release = NULL;
	Available = false;
	DictReady = false;
}

//---------------------------------------------------------------------------
MigemoUnit::~MigemoUnit()
{
	Reset();
}

//---------------------------------------------------------------------------
//サーチ用正規表現を取得
//---------------------------------------------------------------------------
UnicodeString MigemoUnit::Query(UnicodeString qstr)
{
	UnicodeString ret_str;
	if (!qstr.IsEmpty() && MigemoObj && f_migemo_query && f_migemo_release) {
		const AnsiString query_a(qstr);
		unsigned char *qp = f_migemo_query(MigemoObj,
			reinterpret_cast<const unsigned char*>(query_a.c_str()));
		if (qp) {
			MigemoResultGuard guard(MigemoObj, qp, f_migemo_release);
			ret_str = UnicodeString(reinterpret_cast<const char*>(qp));
			//※エスケープされていない "+" が含まれている場合に対する対処
			ret_str = escape_UnescapedPlus(ret_str);
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//正規表現パターンを取得
//---------------------------------------------------------------------------
UnicodeString MigemoUnit::GetRegExPtn(
	bool sw,			//migemo を利用
	UnicodeString w,	//検索語
	int  minlen)		//検索開始文字数	(default = 0: MinLength を適用)
{
	if (minlen<=0) minlen = MinLength;
	if (minlen<1) minlen = 1;
	if (w.IsEmpty() || (sw && w.Length()<minlen)) return EmptyStr;

	UnicodeString ptn = sw? Query(w) : TRegEx::Escape(w);
	return chk_RegExPtn(ptn)? ptn : EmptyStr;
}
//---------------------------------------------------------------------------
