//----------------------------------------------------------------------//
// 文字列操作															//
//																		//
//----------------------------------------------------------------------//
#include <vector>
#include <map>
#include <string>
#include "usr_str.h"

//---------------------------------------------------------------------------
bool DebugOut = false;

//---------------------------------------------------------------------------
//デバッグ文字列送信
//---------------------------------------------------------------------------
void OutDebugStr(UnicodeString s)
{
	if (DebugOut) OutputDebugString(s.c_str());
}

//---------------------------------------------------------------------------
const _TCHAR *null_TCHAR = L"";

namespace {
int compare_ObjectValues(TObject *obj1, TObject *obj2)
{
	NativeInt val1 = reinterpret_cast<NativeInt>(obj1);
	NativeInt val2 = reinterpret_cast<NativeInt>(obj2);
	return (val1<val2)? -1 : ((val1>val2)? 1 : 0);
}
}

//---------------------------------------------------------------------------
//自然順ソートに対応した比較
//---------------------------------------------------------------------------
int __fastcall comp_NaturalOrder(TStringList *List, int Index1, int Index2)
{
	return StrCmpLogicalW(List->Strings[Index1].c_str(), List->Strings[Index2].c_str());
}

//---------------------------------------------------------------------------
//自然昇順 文字列 (カンマ対応/ 同じ場合は Objects で比較)
//---------------------------------------------------------------------------
int __fastcall comp_AscendOrder(TStringList *List, int Index1, int Index2)
{
	UnicodeString s1  = List->Strings[Index1];
	UnicodeString s2  = List->Strings[Index2];
	UnicodeString ns1 = extract_top_num_str(s1);
	UnicodeString ns2 = extract_top_num_str(s2);

	int res = (!ns1.IsEmpty() && !ns2.IsEmpty())? StrCmpLogicalW(ns1.c_str(), ns2.c_str()) : 0;
	if (res==0) res = StrCmpLogicalW(s1.c_str(), s2.c_str());
	if (res==0) res = compare_ObjectValues(List->Objects[Index1], List->Objects[Index2]);
	return res;
}
//---------------------------------------------------------------------------
//自然降順 文字列 (カンマ対応/ 同じ場合は Objects で比較)
//---------------------------------------------------------------------------
int __fastcall comp_DescendOrder(TStringList *List, int Index1, int Index2)
{
	UnicodeString s1  = List->Strings[Index1];
	UnicodeString s2  = List->Strings[Index2];
	UnicodeString ns1 = extract_top_num_str(s1);
	UnicodeString ns2 = extract_top_num_str(s2);

	int res = (!ns1.IsEmpty() && !ns2.IsEmpty())? StrCmpLogicalW(ns2.c_str(), ns1.c_str()) : 0;
	if (res==0) res = StrCmpLogicalW(s2.c_str(), s1.c_str());
	if (res==0) res = compare_ObjectValues(List->Objects[Index2], List->Objects[Index1]);
	return res;
}
//---------------------------------------------------------------------------
//昇順 Objects
//---------------------------------------------------------------------------
int __fastcall comp_ObjectsOrder(TStringList *List, int Index1, int Index2)
{
	return compare_ObjectValues(List->Objects[Index1], List->Objects[Index2]);
}

//---------------------------------------------------------------------------
//CSV用比較関数
//---------------------------------------------------------------------------
int  USR_CsvCol 	 = 0;
int  USR_CsvSortMode = 1;
bool USR_CsvTopIsHdr = false;

//---------------------------------------------------------------------------
//文字列を数値として比較
//---------------------------------------------------------------------------
int comp_NumStr(UnicodeString s1, UnicodeString s2)
{
	int res = 0;
	s1 = extract_top_num_str(s1);
	s2 = extract_top_num_str(s2);
	if (!s1.IsEmpty() && !s2.IsEmpty()) {
		try {
			double r1 = s1.ToDouble();
			double r2 = s2.ToDouble();
			res = (r1==r2)? 0 : (r1>r2)? 1 : -1;
		}
		catch (...) {
			res = 0;
		}
	}
	return res;
}

//---------------------------------------------------------------------------
//CSV 自然順 (同じ場合は Objects で比較)
//  数値として比較できなければ文字列順、同じならば行番号順
//---------------------------------------------------------------------------
int __fastcall comp_CsvNaturalOrder(TStringList *List, int Index1, int Index2)
{
	if (USR_CsvTopIsHdr) {	//先頭行は項目名
		if (reinterpret_cast<NativeInt>(List->Objects[Index1])==0) return -1;
		if (reinterpret_cast<NativeInt>(List->Objects[Index2])==0) return  1;
	}

	UnicodeString s1 = List->Strings[Index1];
	UnicodeString s2 = List->Strings[Index2];
	if (SameStr(s1, TXLIMIT_MARK)) return 1;
	if (SameStr(s2, TXLIMIT_MARK)) return -1;

	s1 = get_csv_item(s1, USR_CsvCol);
	s2 = get_csv_item(s2, USR_CsvCol);
	int res = comp_NumStr(s1, s2);
	if (res==0) res = StrCmpLogicalW(s1.c_str(), s2.c_str());
	if (res==0) res = compare_ObjectValues(List->Objects[Index1], List->Objects[Index2]);
	res *= USR_CsvSortMode;
	return res;
}
//---------------------------------------------------------------------------
//TSV 自然順 (同じ場合は Objects で比較)
//  数値として比較できなければ文字列順、同じならば行番号順
//---------------------------------------------------------------------------
int __fastcall comp_TsvNaturalOrder(TStringList *List, int Index1, int Index2)
{
	if (USR_CsvTopIsHdr) {	//先頭行は項目名
		if (reinterpret_cast<NativeInt>(List->Objects[Index1])==0) return -1;
		if (reinterpret_cast<NativeInt>(List->Objects[Index2])==0) return  1;
	}

	UnicodeString s1 = List->Strings[Index1];
	UnicodeString s2 = List->Strings[Index2];
	if (SameStr(s1, TXLIMIT_MARK)) return 1;
	if (SameStr(s2, TXLIMIT_MARK)) return -1;

	TStringDynArray itm1 = SplitString(s1, L"\t");
	TStringDynArray itm2 = SplitString(s2, L"\t");
	s1  = (USR_CsvCol>=0 && USR_CsvCol<itm1.Length)? itm1[USR_CsvCol] : EmptyStr;
	s2  = (USR_CsvCol>=0 && USR_CsvCol<itm2.Length)? itm2[USR_CsvCol] : EmptyStr;
	int res = comp_NumStr(s1, s2);
	if (res==0) res = StrCmpLogicalW(s1.c_str(), s2.c_str());
	if (res==0) res = compare_ObjectValues(List->Objects[Index1], List->Objects[Index2]);
	res *= USR_CsvSortMode;
	return res;
}
//---------------------------------------------------------------------------
//TSV 文字列順
//---------------------------------------------------------------------------
int __fastcall comp_TsvTextOrder(TStringList *List, int Index1, int Index2)
{
	if (USR_CsvTopIsHdr) {	//先頭行は項目名
		if (reinterpret_cast<NativeInt>(List->Objects[Index1])==0) return -1;
		if (reinterpret_cast<NativeInt>(List->Objects[Index2])==0) return  1;
	}

	UnicodeString s1 = List->Strings[Index1];
	UnicodeString s2 = List->Strings[Index2];
	if (SameStr(s1, TXLIMIT_MARK)) return 1;
	if (SameStr(s2, TXLIMIT_MARK)) return -1;

	TStringDynArray itm1 = SplitString(s1, L"\t");
	TStringDynArray itm2 = SplitString(s2, L"\t");
	s1  = (USR_CsvCol>=0 && USR_CsvCol<itm1.Length)? itm1[USR_CsvCol] : EmptyStr;
	s2  = (USR_CsvCol>=0 && USR_CsvCol<itm2.Length)? itm2[USR_CsvCol] : EmptyStr;
	return (CompareText(s1, s2) * USR_CsvSortMode);
}

//---------------------------------------------------------------------------
//指定セパレータの前の文字列を取得
//  セパレータが見つからない場合は、文字列をそのまま返す
//---------------------------------------------------------------------------
UnicodeString get_tkn(UnicodeString s, UnicodeString sp)
{
	int p = s.Pos(sp);
	return (p==0)? s : s.SubString(1, p - 1);
}
//---------------------------------------------------------------------------
//指定セパレータの後の文字列を取得
//  セパレータが見つからない場合は、EmptyStr を返す
//---------------------------------------------------------------------------
UnicodeString get_tkn_r(UnicodeString s, UnicodeString sp)
{
	int p = s.Pos(sp);
	return (p==0)? EmptyStr : s.SubString(p + sp.Length(),  s.Length() - (p - sp.Length() + 1));
}

//---------------------------------------------------------------------------
//指定セパレータ間の文字列を取得
//  後セパレータが見つからない場合は、前セパレータ以降の文字列を返す
//---------------------------------------------------------------------------
UnicodeString get_tkn_m(UnicodeString s, UnicodeString sp1, UnicodeString sp2)
{
	return get_tkn(get_tkn_r(s, sp1), sp2);
}

//---------------------------------------------------------------------------
//タブの前の文字列を取得
//  タブがない場合は、文字列をそのまま返す
//---------------------------------------------------------------------------
UnicodeString get_pre_tab(UnicodeString s)
{
	return get_tkn(s, L'\t');
}
//---------------------------------------------------------------------------
//タブの後の文字列を取得
//  タブがない場合は、EmptyStr を返す
//---------------------------------------------------------------------------
UnicodeString get_post_tab(UnicodeString s)
{
	return get_tkn_r(s, L'\t');
}

//---------------------------------------------------------------------------
//複数行文字列の1行目の内容を取得
//---------------------------------------------------------------------------
UnicodeString get_first_line(UnicodeString s)
{
	int p = s.Pos(L'\r');
	int p_lf = s.Pos(L'\n');
	if (p==0 || (p_lf>0 && p_lf<p)) p = p_lf;
	return (p>0)? s.SubString(1, p - 1) : s;
}

//---------------------------------------------------------------------------
//文字列中の (～) 内を取得
//---------------------------------------------------------------------------
UnicodeString get_in_paren(UnicodeString s)
{
	int p1 = s.Pos(L'(');
	int p2 = s.Pos(L')');
	if (p1==0 || p2==0 || p1>=p2) return EmptyStr;
	return s.SubString(p1 + 1,  p2 - p1 - 1);
}
//---------------------------------------------------------------------------
//文字列中の (～) 内を取得、元文字列は (～) の後続文字列に
//---------------------------------------------------------------------------
UnicodeString split_in_paren(UnicodeString &s)
{
	return get_tkn_r(split_tkn(s, L')'), L'(');
}

//---------------------------------------------------------------------------
//前後にタブを含まない文字列を取得
//  複数行の場合、空でない最初の文字列
//---------------------------------------------------------------------------
UnicodeString get_norm_str(UnicodeString s,
	bool trim_sw)		//前後の空白や制御文字を削除	(default = false)
{
	UnicodeString ret_str;
	auto lst = std::make_unique<TStringList>();
	lst->Text = s;
	for (int i=0; i<lst->Count; i++) {
		ret_str = lst->Strings[i];
		if (trim_sw) {
			ret_str = Trim(ret_str);
		}
		else {
			ret_str = TRegEx::Replace(ret_str, L"^\\t+", EmptyStr);
			ret_str = TRegEx::Replace(ret_str, L"\\t+$", EmptyStr);
		}
		if (!ret_str.IsEmpty()) break;
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//指定セパレータ前の文字列を分離して取得
//  セパレータが見つからない場合は、文字列をそのまま返し、元文字列は空に
//---------------------------------------------------------------------------
UnicodeString split_tkn(UnicodeString &s, UnicodeString sp)
{
	if (sp.IsEmpty()) return EmptyStr;

	UnicodeString r;
	int p = s.Pos(sp);
	if (p==0) {
		r = s;
		s = EmptyStr;
	}
	else {
		r = s.SubString(1, p - 1);
		s = s.SubString(p + sp.Length(), s.Length() - (p - sp.Length() + 1));
	}
	return r;
}
//---------------------------------------------------------------------------
//空白区切り前の文字列を分離して取得(先頭部分の空白を考慮)
//---------------------------------------------------------------------------
UnicodeString split_tkn_spc(UnicodeString &s)
{
	UnicodeString r;
	for (int i=1; i<=s.Length(); i++) {
		if (s[i]!=' ') break;
		r += L" ";
	}
	if (!r.IsEmpty()) s.Delete(1, r.Length());
	return (r + split_tkn(s, ' '));
}
//---------------------------------------------------------------------------
//タブ前の文字列を分離して取得
//  タブがない場合は、文字列をそのまま返し、元文字列は空に
//---------------------------------------------------------------------------
UnicodeString split_pre_tab(UnicodeString &s)
{
	return split_tkn(s, L'\t');
}
//---------------------------------------------------------------------------
//文字列から説明部分(^:～:)を分離し取得
//---------------------------------------------------------------------------
UnicodeString split_dsc(UnicodeString &s)
{
	UnicodeString dsc;
	if (!StartsStr(L"::{", s) && StartsStr(L":", s)) {
		s.Delete(1, 1);
		dsc = split_tkn(s, ':');
		s = Trim(s);
	}
	return dsc;
}

//---------------------------------------------------------------------------
//文字列から先頭文字を分離し取得
//---------------------------------------------------------------------------
UnicodeString split_top_ch(UnicodeString &s)
{
	UnicodeString c;
	if (!s.IsEmpty()) {
		c = s.SubString(1, 1);
		s.Delete(1, 1);
	}
	return c;
}
//---------------------------------------------------------------------------
WideChar split_top_wch(UnicodeString &s)
{
	WideChar c = '\0';
	if (!s.IsEmpty()) {
		c = s[1];
		s.Delete(1, 1);
	}
	return c;
}

//---------------------------------------------------------------------------
//コマンドラインをパラメータに分解
//---------------------------------------------------------------------------
int split_cmd_line(UnicodeString s, TStringList *lst)
{
	if (!lst) return 0;

	bool in_qut = false;
	UnicodeString lbuf;
	for (int i=1; i<=s.Length(); i++) {
		WideChar c = s[i];
		//引用符外
		if (!in_qut) {
			if (c==L'\"') {
				in_qut = true;
			}
			else if (c==L' ') {
				if (!lbuf.IsEmpty()) {
					lst->Add(lbuf);
					lbuf = EmptyStr;
				}
				continue;
			}
		}
		//引用符内
		else if (c==L'\"') {
			in_qut = false;
		}

		lbuf.cat_sprintf(L"%c", c);
	}

	if (!lbuf.IsEmpty()) lst->Add(lbuf);

	return lst->Count;
}

//---------------------------------------------------------------------------
//コマンドラインからファイル名を分離
//---------------------------------------------------------------------------
UnicodeString split_file_param(UnicodeString &s)
{
	UnicodeString ret_str;
	s = Trim(s);
	if (remove_top_s(s, L'\"')) {
		ret_str = split_tkn(s, L'\"');
		s = Trim(s);
	}
	else {
		ret_str = split_tkn(s, L' ');
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//文字列を指定区切りで分割
//---------------------------------------------------------------------------
TStringDynArray split_strings_tab(UnicodeString s)
{
	return SplitString(s, L"\t");
}
//---------------------------------------------------------------------------
TStringDynArray split_strings_semicolon(UnicodeString s,
	bool del_empty)		//EmptyStr を除外	(default = false)
{
	if (del_empty) {
		remove_top_s(s, L";");
		remove_end_s(s, L";");
		s = ReplaceStr(s, L";;", L";");
	}
	return SplitString(s, L";");
}

//---------------------------------------------------------------------------
//文字列から指定語を削除
//  戻り値: ture=削除した/ false=語が含まれていない
//---------------------------------------------------------------------------
bool remove_text(UnicodeString &s, UnicodeString w)
{
	if (w.IsEmpty()) return false;

	if (ContainsText(s, w)) {
		s = ReplaceText(s, w, EmptyStr);
		return true;
	}
	else {
		return false;
	}
}

//---------------------------------------------------------------------------
//文字列の先頭に指定語があったら削除 (大小文字を無視)
//  戻り値: ture=削除した/ false=先頭に語がない
//---------------------------------------------------------------------------
bool remove_top_text(UnicodeString &s, UnicodeString w)
{
	if (w.IsEmpty() || !StartsText(w, s)) return false;
	s.Delete(1, w.Length());
	return true;
}

//---------------------------------------------------------------------------
//文字列の先頭に指定語があったら削除 (大小文字を区別)
//  戻り値:  ture=削除した/ false=先頭に語がない
//---------------------------------------------------------------------------
bool remove_top_s(UnicodeString &s, UnicodeString w)
{
	if (w.IsEmpty() || !StartsStr(w, s)) return false;
	s.Delete(1, w.Length());
	return true;
}

//---------------------------------------------------------------------------
//文字列の先頭に @ があったら削除
//  戻り値: ture=先頭の @ を削除した
//---------------------------------------------------------------------------
bool remove_top_AT(UnicodeString &s)
{
	return remove_top_s(s, L'@');
}
//---------------------------------------------------------------------------
//文字列の先頭に $ があったら削除
//  戻り値: ture=先頭の $ を削除した
//---------------------------------------------------------------------------
bool remove_top_Dollar(UnicodeString &s)
{
	return remove_top_s(s, L'$');
}

//---------------------------------------------------------------------------
//文字列の末尾に指定語があったら削除 (大小文字を無視)
//  戻り値: ture=末尾語を削除した
//---------------------------------------------------------------------------
bool remove_end_text(UnicodeString &s, UnicodeString w)
{
	if (w.IsEmpty() || !EndsText(w, s)) return false;
	s.Delete(s.Length() - w.Length() + 1, w.Length());
	return true;
}
//---------------------------------------------------------------------------
//文字列の末尾に指定語があったら削除 (大小文字を区別)
//  戻り値: ture=末尾語を削除した
//---------------------------------------------------------------------------
bool remove_end_s(UnicodeString &s, UnicodeString w)
{
	if (w.IsEmpty() || !EndsStr(w, s)) return false;
	s.Delete(s.Length() - w.Length() + 1, w.Length());
	return true;
}

//---------------------------------------------------------------------------
void delete_end(UnicodeString &s)
{
	s.Delete(s.Length(), 1);
}

//---------------------------------------------------------------------------
//先頭を除外した文字列を取得
//---------------------------------------------------------------------------
UnicodeString exclude_top(UnicodeString s)
{
	return s.SubString(2, s.Length() - 1);
}
//---------------------------------------------------------------------------
//先頭と末尾を除外した文字列を取得
//---------------------------------------------------------------------------
UnicodeString exclude_top_end(UnicodeString s)
{
	return s.SubString(2, s.Length() - 2);
}

//---------------------------------------------------------------------------
//全角スペースも考慮したトリミング
//---------------------------------------------------------------------------
UnicodeString trim_ex(UnicodeString s)
{
	//先頭
	for (;;) {
		if (remove_top_s(s, L"　")) continue;
		if (remove_top_s(s, L' '))  continue;
		if (remove_top_s(s, L'\t')) continue;
		break;
	}
	//末尾
	for (;;) {
		if (remove_end_s(s, L"　")) continue;
		if (remove_end_s(s, L' '))  continue;
		if (remove_end_s(s, L'\t')) continue;
		break;
	}

	return Trim(s);
}

//---------------------------------------------------------------------------
//※ ^ による先頭の連続削除を回避した置換
//---------------------------------------------------------------------------
UnicodeString replace_regex_2(UnicodeString s, UnicodeString ptn, UnicodeString rep, TRegExOptions opt)
{
	UnicodeString ret_str;

	TMatchCollection mts = TRegEx::Matches(s, ptn, opt);
	int p = 1;
	if (mts.Count>0) {
		for (int i=0; i<mts.Count; i++) {
			if (mts.Item[i].Success) {
				int idx = mts.Item[i].Index;
				if (idx>p) ret_str += s.SubString(p, idx - p);
				ret_str += TRegEx::Replace(mts.Item[i].Value, ptn, rep, opt);
				p = idx + mts.Item[i].Length;
			}
		}
	}

	if ((p - 1)<s.Length()) ret_str += s.SubString(p, s.Length() - p + 1);

	return ret_str;
}

//---------------------------------------------------------------------------
//リストにしたがって文字列を置換
//  リスト書式: 検索文字列 TAB 置換文字列
//---------------------------------------------------------------------------
UnicodeString replace_str_by_list(UnicodeString s, TStringList *lst)
{
	for (int i=0; i<lst->Count; i++) {
		UnicodeString t_s = lst->Strings[i];
		UnicodeString f_s = split_pre_tab(t_s);
		if (!f_s.IsEmpty()) s = ReplaceStr(s, f_s, t_s);
	}
	return s;
}

//---------------------------------------------------------------------------
//; 区切りで文字列を追加
//---------------------------------------------------------------------------
void cat_str_semicolon(UnicodeString &s, UnicodeString t)
{
	if (EndsStr(L";", t)) t.Delete(t.Length(), 1);
	if (t.IsEmpty()) return;

	if (!s.IsEmpty() && !EndsStr(L";", s)) s += L";";
	s += t;
}

//---------------------------------------------------------------------------
//指定長になるまで先頭に空白を挿入
//---------------------------------------------------------------------------
UnicodeString ins_spc_length(UnicodeString s, int len)
{
	int n = len - s.Length();
	if (n>0) s.Insert(StringOfChar(L' ', n), 1);
	return s;
}

//---------------------------------------------------------------------------
//文字列が空ならデフォルト文字列を取得
//---------------------------------------------------------------------------
UnicodeString def_if_empty(UnicodeString s, UnicodeString def)
{
	return s.IsEmpty()? def : s;
}

//---------------------------------------------------------------------------
//文字列が空でないなら区切り文字列を追加
//---------------------------------------------------------------------------
void cat_separator(UnicodeString &s, UnicodeString sep)
{
	if (!s.IsEmpty()) s += sep;
}
//---------------------------------------------------------------------------
//文字列が空でないなら区切り文字列を挿入して、指定文字列を追加
//---------------------------------------------------------------------------
void ins_sep_cat(UnicodeString &s, UnicodeString sep, UnicodeString s2)
{
	if (!s.IsEmpty()) s += sep;
	s += s2;
}

//---------------------------------------------------------------------------
//文字列を NativeInt 値に変換
//---------------------------------------------------------------------------
NativeInt str_to_NativeInt(UnicodeString s)
{
	return (NativeInt)StrToInt64Def(s, 0);
}

//---------------------------------------------------------------------------
//文字列から整数値を抽出
//！失敗したら例外を送出
//---------------------------------------------------------------------------
int extract_int(UnicodeString s)
{
	int i = 1;
	while (i<=s.Length()) if (!iswdigit(s[i])) s.Delete(i, 1); else i++;
	return s.ToInt();
}
//---------------------------------------------------------------------------
//文字列から整数値を抽出
//無効の場合はデフォルト値を返す
//---------------------------------------------------------------------------
int extract_int_def(UnicodeString s, int def)
{
	int i = 1;
	while (i<=s.Length()) if (!iswdigit(s[i])) s.Delete(i, 1); else i++;
	return s.ToIntDef(def);
}

//---------------------------------------------------------------------------
//文字列の先頭から数値部分を取得(カンマは無視、+/-、コンマに対応)
//---------------------------------------------------------------------------
UnicodeString extract_top_num_str(UnicodeString s)
{
	UnicodeString ret_str;

	s = Trim(s);
	if (s.Pos('/')==0 && s.Pos(':')==0) {
		for (int i=1; i<=s.Length(); i++) {
			WideChar c = s[i];
			if (i==1) {
				if (c==',') break;
				if (c=='+' || c=='-' || c=='.' || iswdigit(c)) ret_str = c;
			}
			else if (c==',') continue;
			else if (iswdigit(c) || c=='.') ret_str.cat_sprintf(L"%c", c);
			else break;
		}
	}

	return ret_str;
}

//---------------------------------------------------------------------------
//long double 値を文字列に変換
//---------------------------------------------------------------------------
UnicodeString ldouble_to_str(
	long double v,
	int f_w)		//double の小数部桁数	(default = 3)
{
	UnicodeString ret_str;

	long double ip;
	//整数
	if (modfl(v, &ip)==0 && ip>=_I64_MIN && ip<-static_cast<long double>(_I64_MIN)) {
		ret_str.sprintf(L"%lld", (__int64)ip);
	}
	//実数
	else {
		ret_str.sprintf(L"%.*LG", 16, v);
		long double abs_v = fabsl(v);
		if ((v==0 || (abs_v>=DBL_MIN && abs_v<=DBL_MAX)) && ret_str.Pos(L'.') && f_w>0)
			ret_str.sprintf(L"%.*f", f_w, (double)v);
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//サイズの数値を文字列に(TBまで)
//---------------------------------------------------------------------------
UnicodeString get_size_str_T(__int64 sz, int dg)
{
	UnicodeString szstr;
	float sz_k = sz/1024.0;
	float sz_m = sz_k/1024.0;
	float sz_g = sz_m/1024.0;

	if		(sz_g>1024) szstr.sprintf(L"%.*f TB", dg, sz_g/1024.0);
	else if (sz_m>1024) szstr.sprintf(L"%.*f GB", dg, sz_m/1024.0);
	else if (sz_k>1024) szstr.sprintf(L"%.*f MB", dg, sz_k/1024.0);
	else				szstr.sprintf(L"%.*f KB", dg, sz_k);

	return szstr;
}
//---------------------------------------------------------------------------
//サイズの数値を文字列に(GBまで)
//---------------------------------------------------------------------------
UnicodeString get_size_str_G(
	__int64 sz,
	int wd,		//桁指定	(default = 10)
	int dg)		//小数桁	(default = 1)
{
	UnicodeString szstr;
	if (sz>=0) {
		if		(sz>=1073741824ull)	szstr.sprintf(L"%5.*f GB", dg, 1.0*sz/1073741824ull);
		else if (sz>=1048576ul)		szstr.sprintf(L"%5.*f MB", dg, 1.0*sz/1048576ul);
		else						szstr = FormatFloat(L",0", (double)sz);
	}

	return ins_spc_length(szstr, wd);
}
//---------------------------------------------------------------------------
UnicodeString get_size_str_G(__int64 sz, int wd, int dg, int fmt_mode)
{
	UnicodeString szstr;
	if (sz>=0) {
		if		(sz>=1073741824ull)	szstr.sprintf(L"%5.*f GB", dg, 1.0*sz/1073741824ull);
		else if (sz>=1048576ul)		szstr.sprintf(L"%5.*f MB", dg, 1.0*sz/1048576ul);
		else {
			if ((fmt_mode==1 && sz>=1024) || fmt_mode==2)
				szstr.sprintf(L"%5.*f KB", dg, 1.0*sz/1024);
			else
				szstr = FormatFloat(L",0", (double)sz);
		}
	}

	return ins_spc_length(szstr, wd);
}

//---------------------------------------------------------------------------
UnicodeString get_size_str_B(
	__int64 sz,
	int wd)		//桁指定 default = 14
{
	return ins_spc_length(((sz>=0)? FormatFloat(L",0", (double)sz) : EmptyStr), wd);
}
//---------------------------------------------------------------------------
UnicodeString get_size_str_C(int sz)
{
	return FormatFloat(L",0", (double)sz);
}
//---------------------------------------------------------------------------
UnicodeString get_size_str_K(SIZE_T sz)
{
	UnicodeString szstr;
	if (sz>0) {
		int sz_k = sz/1024;
		szstr.sprintf(L"%u KB", (int) sz_k);
		if (sz_k>=1000)    szstr.Insert(L",", szstr.Length() - 5);
		if (sz_k>=1000000) szstr.Insert(L",", szstr.Length() - 9);
	}
	else {
		szstr = L"???? KB";
	}
	return szstr;
}

//---------------------------------------------------------------------------
//RRGGBB形式の文字列を TColor に変換
//---------------------------------------------------------------------------
TColor xRRGGBB_to_col(UnicodeString s)
{
	return (s.Length()==6)?
			TColor(RGB((L"0x" + s.SubString(1,2)).ToIntDef(0),
					   (L"0x" + s.SubString(3,2)).ToIntDef(0),
					   (L"0x" + s.SubString(5,2)).ToIntDef(0))) :
			Graphics::clNone;
}
//---------------------------------------------------------------------------
//TColor をRRGGBB形式の文字列に変換
//---------------------------------------------------------------------------
UnicodeString col_to_xRRGGBB(TColor col)
{
	int cref = ColorToRGB(col);
	return UnicodeString().sprintf(L"%02X%02X%02X", GetRValue(cref), GetGValue(cref), GetBValue(cref));
}

//---------------------------------------------------------------------------
//大小文字を区別せずに文字列を検索
//---------------------------------------------------------------------------
int pos_i(
	UnicodeString wd,	//検索語
	UnicodeString s)	//対象文字列
{
	if (wd.IsEmpty()) return 0;
	return s.UpperCase().Pos(wd.UpperCase());
}

//---------------------------------------------------------------------------
//文字列が最後に現れる位置を取得
//---------------------------------------------------------------------------
int pos_r(
	UnicodeString wd,	//検索語
	UnicodeString s)	//対象文字列
{
	if (wd.IsEmpty()) return 0;

	int p  = 0;
	int p0 = 1;
	for (;;) {
		int p1 = PosEx(wd, s, p0);
		if (p1==0) break;
		p  = p1;
		p0 = p + 1;
	}

	return p;
}

//---------------------------------------------------------------------------
//大小文字を区別せずに文字列が最後に現れる位置を取得
//---------------------------------------------------------------------------
int pos_r_i(
	UnicodeString wd,	//検索語
	UnicodeString s)	//対象文字列
{
	if (wd.IsEmpty()) return 0;

	wd = wd.UpperCase();
	s  = s.UpperCase();
	int p = 0, p0 = 1;
	for (;;) {
		int p1 = PosEx(wd, s, p0);
		if (p1==0) break;
		p = p1;
		p0 = p + 1;
	}

	return p;
}

//---------------------------------------------------------------------------
//引用符外で、文字列が最後に現れる位置を取得
//---------------------------------------------------------------------------
int pos_r_q(
	UnicodeString wd,	//検索語( \v は除く)
	UnicodeString s)	//対象文字列
{
	if (wd.IsEmpty()) return 0;
	UnicodeString ss;
	bool q_flag = false;
	for (int i=1; i<=s.Length(); i++) {
		WideChar c = s[i];
		//引用符外
		if (!q_flag) {
			if (c=='\"') q_flag = true;
		}
		//引用符内
		else {
			if (c=='\"')
				q_flag = false;
			else
				c = '\v';
		}
		ss += c;
	}
	return pos_r(wd, ss);
}

//---------------------------------------------------------------------------
//引用符外で、: が最後に現れる位置を取得 (:\\ は除く)
//---------------------------------------------------------------------------
int pos_r_q_colon(UnicodeString s)
{
	return pos_r_q(L":", ReplaceStr(s, L":\\", L"\f\f"));
}

//---------------------------------------------------------------------------
//文字列に大文字が含まれているか?
//---------------------------------------------------------------------------
bool contains_upper(UnicodeString s)
{
	return (s.LowerCase()!=s);
}

//---------------------------------------------------------------------------
//文字列に検索語が含まれているか?
//  AND(' ') / OR('|') 検索対応
//---------------------------------------------------------------------------
bool contains_word_and_or(
	UnicodeString s,
	UnicodeString kwd,	//検索語
	bool case_sw)		//大小文字区別
{
	auto ptn_lst = std::make_unique<TStringList>();
	TStringDynArray wd_lst = SplitString(Trim(kwd), L" ");
	for (int i=0; i<wd_lst.Length; i++) if (!wd_lst[i].IsEmpty()) ptn_lst->Add(wd_lst[i]);

	if (ptn_lst->Count==0) return false;

	bool ok = true;
	for (int i=0; i<ptn_lst->Count && ok; i++) {
		UnicodeString wds = ptn_lst->Strings[i];
		bool or_ok = false;
		do {
			UnicodeString wd = split_tkn(wds, '|');
			if (!wd.IsEmpty()) {
				if		(case_sw && ContainsStr(s, wd))	or_ok = true;
				else if (!case_sw && ContainsText(s, wd))	or_ok = true;
			}
		} while (!or_ok && !wds.IsEmpty());
		ok = or_ok;
	}

	return ok;
}

//---------------------------------------------------------------------------
//文字列にあいまい語が含まれているか?
//---------------------------------------------------------------------------
bool contains_fuzzy_word(
	UnicodeString s,
	UnicodeString kwd,	//検索語
	bool case_sw,		//大小文字区別		(default = false)
	UnicodeString sp)	//リストセパレータ	(default = EmptyStr)
{
	if (kwd.IsEmpty()) return false;

	if (!case_sw) {
		s   = s.UpperCase();
		kwd = kwd.UpperCase();
	}

	bool ok;
	if (!sp.IsEmpty()) {
		ok = false;
		TStringDynArray lst = SplitString(s, sp);
		for (int i=0; i<lst.Length && !ok; i++) {
			ok = contains_fuzzy_word(lst[i], kwd, case_sw);
		}
	}
	else {
		ok = true;
		int p = 0;
		for (int i=1; i<=kwd.Length() && ok; i++) {
			int p1 = Pos(kwd[i], s, p + 1);
			if (p1>=(p + 1)) p = p1; else ok = false;
		}
	}
	return ok;
}

//---------------------------------------------------------------------------
// | 区切りリストに指定語が含まれているか？
//---------------------------------------------------------------------------
bool contained_wd_i(UnicodeString lst, UnicodeString wd)
{
	if (wd.IsEmpty()) return false;

	if (!StartsStr(L"|", lst)) lst.Insert(L"|" ,1);
	if (!EndsStr(L"|", lst))   lst += L"|";
	return ContainsText(lst, L"|" + wd + L"|");
}

//---------------------------------------------------------------------------
// | 区切りリストの語を含んでいるか？
//---------------------------------------------------------------------------
bool contains_wd_i(UnicodeString s, UnicodeString lst)
{
	TStringDynArray w_lst = SplitString(lst, L"|");
	for (int i=0; i<w_lst.Length; i++) if (ContainsText(s, w_lst[i])) return true;
	return false;
}

//---------------------------------------------------------------------------
// | 区切りリストから指定インデックスの語を取得
//---------------------------------------------------------------------------
UnicodeString get_word_i_idx(UnicodeString lst, int idx)
{
	TStringDynArray w_lst = SplitString(lst, L"|");
	return (idx>=0 && idx<w_lst.Length)? w_lst[idx] : EmptyStr;
}
//---------------------------------------------------------------------------
// | 区切りリストから指定語のインデックスを取得
//---------------------------------------------------------------------------
int idx_of_word_i(UnicodeString lst, UnicodeString wd)
{
	TStringDynArray w_lst = SplitString(lst, L"|");
	int idx = -1;
	for (int i=0; i<w_lst.Length && idx==-1; i++) if (SameText(w_lst[i], wd)) idx = i;
	return idx;
}
//---------------------------------------------------------------------------
// | 区切りリストにある項目か?
//---------------------------------------------------------------------------
bool test_word_i(UnicodeString w, UnicodeString list)
{
	if (list.IsEmpty() || w.IsEmpty()) return false;
	if (!StartsStr('|', w))		w.Insert(L"|", 1);
	if (!EndsStr('|', w)) 		w += L"|";
	if (!StartsStr('|', list))	list.Insert(L"|", 1);
	if (!EndsStr('|', list)) 	list += L"|";
	return ContainsText(list, w);
}

//---------------------------------------------------------------------------
//ワイルドカードを含むパターンによる文字列一致
//---------------------------------------------------------------------------
bool str_match(UnicodeString ptn, UnicodeString s)
{
	//大量のファイル名を照合するため、再帰や部分文字列の生成をしない
	const wchar_t *p = ptn.c_str();
	const wchar_t *t = s.c_str();
	const int p_len = ptn.Length();
	const int t_len = s.Length();
	int pi = 0, ti = 0;
	int star_pi = -1, star_ti = 0;	//直前の * の位置と、そこで照合を再開する位置

	while(ti<t_len) {
		if(pi<p_len && p[pi]==L'*') {
			star_pi = pi++;
			star_ti = ti;
			continue;
		}
		if(pi<p_len) {
			wchar_t c0 = p[pi];
			wchar_t c1 = t[ti];
			//大小文字の同一視は英字のみ (CompareText と同じ)
			if(c0>=L'a' && c0<=L'z') c0 -= 0x20;
			if(c1>=L'a' && c1<=L'z') c1 -= 0x20;
			if(p[pi]==L'?' || c0==c1) {
				pi++; ti++;
				continue;
			}
		}
		if(star_pi<0) return false;
		//直前の * に 1 文字多く割り当てて再試行
		pi = star_pi + 1;
		ti = ++star_ti;
	}

	while(pi<p_len && p[pi]==L'*') pi++;
	return (pi==p_len);
}

//---------------------------------------------------------------------------
//正規表現パターンのチェック
//---------------------------------------------------------------------------
bool chk_RegExPtn(UnicodeString ptn)
{
	if (ptn.IsEmpty()) return false;

	try {
		TRegEx x(ptn, TRegExOptions() << roCompiled);
		return true;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
// ; 区切り文字列から正規表現パターン(/～/)を抽出
//---------------------------------------------------------------------------
UnicodeString extract_prm_RegExPtn(UnicodeString &s)
{
	UnicodeString ret_str;

	TStringDynArray lst = split_strings_semicolon(s);
	int idx = -1;
	for (int i=0; i<lst.Length && idx==-1; i++) {
		if (is_regex_slash(lst[i])) {
			ret_str = lst[i];
			idx = i;
		}
	}

	//該当パラメータがあったら削除
	if (idx!=-1) {
		UnicodeString lbuf;
		for (int i=0; i<lst.Length; i++) {
			if (i==idx) continue;
			ins_sep_cat(lbuf, L";", lst[i]);
		}
		s = lbuf;
	}

	return ret_str;
}

//---------------------------------------------------------------------------
//文字列に指定語(またはパターン)が含まれているか？
//  戻り値: マッチした部分の文字列
//---------------------------------------------------------------------------
UnicodeString ptn_match_str(
	UnicodeString ptn,	//キーワード (;で区切って複数指定可)
						//  /～/ なら正規表現パターン
	UnicodeString s)	//対象文字列
{
	if (ptn.IsEmpty() || s.IsEmpty()) return EmptyStr;

	TStringDynArray p_lst = SplitString(ptn, L";");
	TRegExOptions opt; opt << roIgnoreCase;
	try {
		UnicodeString ret_str;
		for (int i=0; i<p_lst.Length && ret_str.IsEmpty(); i++) {
			UnicodeString kwd = p_lst[i];	if (kwd.IsEmpty()) continue;
			//正規表現
			if (is_regex_slash(kwd)) {
				TMatch mt = TRegEx::Match(s, exclude_top_end(kwd), opt);
				ret_str = mt.Success? mt.Value : EmptyStr;
			}
			//通常
			else {
				int p = pos_i(kwd, s);
				ret_str = (p>0)? s.SubString(p, kwd.Length()) : EmptyStr;
			}
		}
		return ret_str;
	}
	catch (...) {
		return EmptyStr;
	}
}
//---------------------------------------------------------------------------
//文字列に指定語(またはパターン)で始まるか？
//---------------------------------------------------------------------------
bool starts_ptn(
	UnicodeString ptn,	//開始文字列 (/～/ なら正規表現パターン)
	UnicodeString s)	//対象文字列
{
	try {
		bool res;
		//正規表現
		if (is_regex_slash(ptn)) {
			TRegExOptions opt; opt << roIgnoreCase;
			TMatch mt = TRegEx::Match(s, exclude_top_end(ptn), opt);
			res = mt.Success && (mt.Index==1);
		}
		//通常
		else {
			res = StartsText(ptn, s);
		}
		return res;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//あいまい検索パターンを取得
//---------------------------------------------------------------------------
UnicodeString get_fuzzy_ptn(UnicodeString kwd,
	bool sep_sw)	//\s,\\,/ 区切りをまたがない	(default = false)
{
	UnicodeString ptn;
	for (int i=1; i<=kwd.Length(); i++) {
		if (i>1) ptn += sep_sw? L"[^\\s\\\\/]*?" : L".*?";
		ptn += TRegEx::Escape(kwd[i]);
	}
	return ptn;
}

//---------------------------------------------------------------------------
//検索語リスト作成
//---------------------------------------------------------------------------
void get_find_wd_list(UnicodeString wd, TStringList *lst)
{
	for (;;) {
		if (wd.IsEmpty()) break;
		int ph = wd.Pos(L' ');
		int pw = wd.Pos(L"　");
		int p = (ph && !pw)? ph : (!ph && pw)? pw : (ph && pw)? std::min(ph, pw) : 0;
		if (p==1) {
			wd.Delete(1, 1);
		}
		else if (p>1) {
			lst->Add(wd.SubString(1, p - 1));
			wd.Delete(1, p);
		}
		else {
			lst->Add(wd); break;
		}
	}

	//空白やタブを変換
	for (int i=0; i<lst->Count; i++) lst->Strings[i] = conv_esc_char(lst->Strings[i]);
}

//---------------------------------------------------------------------------
//複数の文字列を OR/AND 検索
//---------------------------------------------------------------------------
bool find_mlt(
	UnicodeString wd,	//検索語 (複数の場合は半角または全角空白で区切る）
	UnicodeString s,	//対象文字列
	bool and_sw,		//AND検索			(default = false)
	bool not_sw,		//NOT検索			(default = false)
	bool case_sw,		//大小文字を区別	(default = false)
	bool word_sw)		//単語単位			(default = false)
{
	if (wd.IsEmpty()) return false;

	//検索語リスト作成
	auto wlst = std::make_unique<TStringList>();
	get_find_wd_list(wd, wlst.get());

	//検索
	bool ret = and_sw;
	for (int i=0; i<wlst->Count; i++) {
		int p = case_sw? s.Pos(wlst->Strings[i]) : pos_i(wlst->Strings[i], s);

		//単語
		if (p>0 && word_sw) {
			if (!is_word(s, p, wlst->Strings[i].Length())) p = 0;
		}

		if (!not_sw) {
			//含む
			if (p>0) {
				//いずれかを
				if (!and_sw) { ret = true; break; }
			}
			else {
				//全てを
				if (and_sw) { ret = false; break; }
			}
		}
		else {
			//含まない
			if (p==0) {
				//いずれかを
				if (!and_sw) { ret = true; break; }
			}
			else {
				//全てを
				if (and_sw) { ret = false; break; }
			}
		}
	}

	return ret;
}

//---------------------------------------------------------------------------
//複数の文字列を検索し、マッチした語のリストを取得する
//---------------------------------------------------------------------------
bool find_mlt_str(
	UnicodeString wd,	//検索語 (複数の場合は半角または全角空白で区切る）
	UnicodeString s,	//対象文字列
	TStringList *lst,	//[o] 実際にマッチした語のリスト
	bool case_sw)		//大小文字を区別	(default = false)
{
	lst->Clear();
	if (wd.IsEmpty()) return false;

	//検索語リスト作成
	auto wlst = std::make_unique<TStringList>();
	get_find_wd_list(wd, wlst.get());

	//検索
	for (int i=0; i<wlst->Count; i++) {
		UnicodeString wd = wlst->Strings[i];
		int p = case_sw? s.Pos(wd) : pos_i(wd, s);
		if (p>0) {
			UnicodeString fwd = s.SubString(p, wd.Length());
			if (lst->IndexOf(fwd)==-1) lst->Add(fwd);
		}
	}

	return (lst->Count>0);
}

//---------------------------------------------------------------------------
//行数を取得
//---------------------------------------------------------------------------
int get_line_count(UnicodeString s)
{
	auto lst = std::make_unique<TStringList>();
	lst->Text = s;
	return lst->Count;
}

//---------------------------------------------------------------------------
//TStringDynArray に文字列を追加
//---------------------------------------------------------------------------
void add_dyn_array(TStringDynArray &lst, UnicodeString s,
	bool no_dupl)	//既存の場合は追加しない	(default = false)
{
	if (no_dupl) {
		for (int i=0; i<lst.Length; i++) if (SameText(s, lst[i])) return;
	}

	int len    = lst.Length;
	lst.Length = len + 1;
	lst[len]   = s;
}
//---------------------------------------------------------------------------
//TStringDynArray の項目内容取得
//---------------------------------------------------------------------------
UnicodeString get_array_item(TStringDynArray items, int idx)
{
	return ((idx>=0 && idx<items.Length)? items[idx] : EmptyStr);
}

//---------------------------------------------------------------------------
//CSV項目内容取得
//---------------------------------------------------------------------------
TStringDynArray get_csv_array(UnicodeString src, int size,
	bool force_size)	//サイズを強制的に設定  (default = false)
{
	TStringDynArray ret_array;
	if (size<0) size = 0;
	ret_array.Length = size;
	auto rec = std::make_unique<TStringList>();
	rec->Delimiter		 = L',';
	rec->QuoteChar		 = L'\"';
	rec->StrictDelimiter = true;
	rec->DelimitedText	 = src;
	for (int i=0; i<rec->Count && i<size; i++) ret_array[i] = rec->Strings[i];
	if (!force_size) ret_array.Length = rec->Count;
	return ret_array;
}
//---------------------------------------------------------------------------
UnicodeString get_csv_item(UnicodeString src, int idx)
{
	if (src.IsEmpty()) return EmptyStr;

	auto rec = std::make_unique<TStringList>();
	rec->Delimiter		 = L',';
	rec->QuoteChar		 = L'\"';
	rec->StrictDelimiter = true;
	rec->DelimitedText	 = src;
	return (idx>=0 && idx<rec->Count)? rec->Strings[idx] : EmptyStr;
}
//---------------------------------------------------------------------------
UnicodeString get_tsv_item(UnicodeString src, int idx)
{
	if (src.IsEmpty()) return EmptyStr;

	TStringDynArray rec = SplitString(src, L"\t");
	return (idx>=0 && idx<rec.Length)? rec[idx] : EmptyStr;
}

//---------------------------------------------------------------------------
//CSV項目を作成
//---------------------------------------------------------------------------
UnicodeString make_csv_str(UnicodeString s)
{
	return UnicodeString().sprintf(L"\"%s\"", ReplaceStr(s, L"\"", L"\"\"").c_str());
}
//---------------------------------------------------------------------------
UnicodeString make_csv_str(bool sw)
{
	return UnicodeString().sprintf(L"\"%u\"", sw? 1 : 0);
}

//---------------------------------------------------------------------------
UnicodeString make_csv_rec_str(TStringDynArray lst)
{
	UnicodeString lbuf;
	for (int i=0; i<lst.Length; i++) {
		if (i>0) lbuf += L",";
		lbuf += make_csv_str(lst[i]);
	}
	return lbuf;
}

//---------------------------------------------------------------------------
UnicodeString make_csv_rec_str(std::initializer_list<UnicodeString> lst)
{
	UnicodeString lbuf;
    for (UnicodeString value : lst) ins_sep_cat(lbuf, L",", make_csv_str(value));
	return lbuf;
}
//---------------------------------------------------------------------------
//CSVのリストから p 番目の項目が s のインデックスを取得
//---------------------------------------------------------------------------
int indexof_csv_list(TStringList *lst, UnicodeString s, int p)
{
	int idx = -1;
	for (int i=0; i<lst->Count && idx==-1; i++) {
		if (SameText(s, get_csv_item(lst->Strings[i], p))) idx = i;
	}
	return idx;
}
//---------------------------------------------------------------------------
//CSVのリストから p 番目の項目が s のレコードを取得
//---------------------------------------------------------------------------
TStringDynArray record_of_csv_list(TStringList *lst, UnicodeString s, int p, int size)
{
	TStringDynArray ret_array;
	if (lst) {
		int idx = indexof_csv_list(lst, s, p);
		if (idx!=-1) ret_array = get_csv_array(lst->Strings[idx], size, true);
	}
	return ret_array;
}

//---------------------------------------------------------------------------
//エスケープシーケンス文字の変換
//---------------------------------------------------------------------------
UnicodeString conv_esc_char(UnicodeString s)
{
	if (s.IsEmpty()) return EmptyStr;

	s = ReplaceStr(s, L"\\\\", L"\f");		//\\ を一時的に \f に変えておいて
	s = ReplaceStr(s, L"\\t",  L"\t");		//タブ
	s = ReplaceStr(s, L"\\n",  L"\r\n");	//改行
	s = ReplaceStr(s, L"\\s",  L" ");		//NyanFi 固有
	s = ReplaceStr(s, L"\\0",  L"");		//ヌル
	s = ReplaceStr(s, L"\f",   L"\\");		//\\(\f) を \ に変換
	return s;
}

//---------------------------------------------------------------------------
//置換 \\ → /
//---------------------------------------------------------------------------
UnicodeString yen_to_slash(UnicodeString s)
{
	return ReplaceStr(s, L"\\", L"/");
}
//---------------------------------------------------------------------------
//置換 / → \\
//---------------------------------------------------------------------------
UnicodeString slash_to_yen(UnicodeString s)
{
	return ReplaceStr(s, L"/", L"\\");
}

//---------------------------------------------------------------------------
//SHA-1 を7桁の短縮形に変換
//---------------------------------------------------------------------------
UnicodeString sha1_to_short(UnicodeString s)
{
	return TRegEx::Replace(s, L"\\b([0-9a-f]{7})[0-9a-f]{33}\\b", L"\\1");
}

//---------------------------------------------------------------------------
//文字列判定
//---------------------------------------------------------------------------
bool equal_1(UnicodeString s)
{
	return (_tcscmp(s.c_str(), L"1")==0);
}
//---------------------------------------------------------------------------
bool equal_0(UnicodeString s)
{
	return (_tcscmp(s.c_str(), L"0")==0);
}
//---------------------------------------------------------------------------
bool equal_ENTER(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"ENTER")==0);
}
//---------------------------------------------------------------------------
bool equal_ESC(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"ESC")==0);
}
//---------------------------------------------------------------------------
bool equal_TAB(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"TAB")==0);
}
//---------------------------------------------------------------------------
bool equal_DEL(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"DEL")==0);
}
//---------------------------------------------------------------------------
bool equal_LEFT(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"LEFT")==0);
}
//---------------------------------------------------------------------------
bool equal_RIGHT(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"RIGHT")==0);
}
//---------------------------------------------------------------------------
bool equal_UP(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"UP")==0);
}
//---------------------------------------------------------------------------
bool equal_DOWN(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"DOWN")==0);
}
//---------------------------------------------------------------------------
bool equal_HOME(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"HOME")==0);
}
//---------------------------------------------------------------------------
bool equal_END(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"END")==0);
}
//---------------------------------------------------------------------------
bool equal_F1(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"F1")==0);
}
//---------------------------------------------------------------------------
bool equal_F5(UnicodeString s)
{
	return (_tcsicmp(s.c_str(), L"F5")==0);
}

//---------------------------------------------------------------------------
//英数文字列か?
//---------------------------------------------------------------------------
bool is_alnum_str(UnicodeString s)
{
	if (s.IsEmpty()) return false;

	for (int i=1; i<=s.Length(); i++) {
		if (!_istalnum(s[i])) return false;
	}

	return true;
}
//---------------------------------------------------------------------------
//英単語か?
//---------------------------------------------------------------------------
bool is_word(UnicodeString s, int p, int len)
{
    int flag = 0;
	if (p>0 && len>0 && p<=s.Length() && len<=s.Length() - p + 1) {
		WideChar c = (p>1)? s[p - 1] : ' ';
		if (!_istalnum(c) && c!='_') flag++;
		int p2 = p + len - 1;
		c = (p2<s.Length())? s[p2 + 1] : ' ';
		if (!_istalnum(c) && c!='_') flag++;
	}
    return (flag==2);
}

//---------------------------------------------------------------------------
//セパレータ(=="-") ?
//---------------------------------------------------------------------------
bool is_separator(UnicodeString s)
{
	return (_tcscmp(s.c_str(), L"-")==0);
}

//---------------------------------------------------------------------------
bool starts_tchs(UnicodeString lst, UnicodeString s)
{
	return !s.IsEmpty() && s.IsDelimiter(lst, 1);
}
//---------------------------------------------------------------------------
bool ends_tchs(UnicodeString lst, UnicodeString s)
{
	return !s.IsEmpty() && s.IsDelimiter(lst, s.Length());
}

//---------------------------------------------------------------------------
// @ で始まるか ?
//---------------------------------------------------------------------------
bool starts_AT(UnicodeString s)
{
	return StartsStr(L'@', s);
}
//---------------------------------------------------------------------------
// $ で始まるか ?
//---------------------------------------------------------------------------
bool starts_Dollar(UnicodeString s)
{
	return StartsStr(L'$', s);
}

//---------------------------------------------------------------------------
// \ で終わる ?
//---------------------------------------------------------------------------
bool ends_PathDlmtr(UnicodeString s)
{
	return EndsStr(L'\\', s);
}
//---------------------------------------------------------------------------
// \ を含む ?
//---------------------------------------------------------------------------
bool contains_PathDlmtr(UnicodeString s)
{
	return ContainsStr(s, L"\\");
}
//---------------------------------------------------------------------------
// / を含む ?
//---------------------------------------------------------------------------
bool contains_Slash(UnicodeString s)
{
	return ContainsStr(s, L"/");
}

//---------------------------------------------------------------------------
//含まれている \ の個数を取得
//---------------------------------------------------------------------------
int count_PathDlmtr(UnicodeString s)
{
	int cnt = 0;
	for (int i=1; i<=s.Length(); i++) if (s[i]==L'\\') cnt++;
	return cnt;
}

//---------------------------------------------------------------------------
// /～/ (正規表現) ?
//---------------------------------------------------------------------------
bool is_regex_slash(UnicodeString s)
{
	return (s.Length()>=2 && StartsStr(L'/', s) && EndsStr(L'/', s));
}

//---------------------------------------------------------------------------
//引用符で囲まれているか?
//---------------------------------------------------------------------------
bool is_quot(UnicodeString s)
{
	return (s.Length()>=2 && ((StartsStr(L'\"', s) && EndsStr(L'\"', s)) || ((StartsStr(L'\'', s) && EndsStr(L'\'', s)))));
}
//---------------------------------------------------------------------------
//空白を含んでいる場合、引用符で囲む
//---------------------------------------------------------------------------
UnicodeString add_quot_if_spc(UnicodeString s)
{
	if (!is_quot(s) && (ContainsStr(s, L" ") || ContainsStr(s, L"　"))) s = L"\"" + s + L"\"";
	return s;
}

//---------------------------------------------------------------------------
//引用符を外す
//---------------------------------------------------------------------------
UnicodeString exclude_quot(UnicodeString s)
{
	if (is_quot(s)) s = exclude_top_end(s);
	return s;
}

//---------------------------------------------------------------------------
//TStringList Vlues[name] の整数値を取得
//---------------------------------------------------------------------------
int get_ListIntVal(TStringList *lst, UnicodeString name, int def)
{
	return lst? lst->Values[name].ToIntDef(def) : def;
}
//---------------------------------------------------------------------------
//TStringList Vlues[name] が空か?
//---------------------------------------------------------------------------
bool ListVal_is_empty(TStringList *lst, UnicodeString name)
{
	return lst->Values[name].IsEmpty();
}
//---------------------------------------------------------------------------
//TStringList Vlues[name]=="1"?
//---------------------------------------------------------------------------
bool ListVal_equal_1(TStringList *lst, UnicodeString name)
{
	return SameStr(lst->Values[name], L"1");
}

//---------------------------------------------------------------------------
//文字列を履歴として重複なしで追加
//---------------------------------------------------------------------------
void add_as_history(TStrings *lst, UnicodeString s)
{
	if (!s.IsEmpty()) {
		int i=0;
		while (i < lst->Count) if (SameText(lst->Strings[i], s)) lst->Delete(i); else i++;
		lst->Insert(0, s);
	}
}

//---------------------------------------------------------------------------
//m秒から時間文字列へ
//---------------------------------------------------------------------------
UnicodeString __fastcall mSecToTStr(
	unsigned int ms,
	bool cs)			//1/100秒を表示 (default = true)
{
	int scnt = ms/1000;	//秒
	int c = (int)(ms/10.0 + 0.5) % 100;
	int s = scnt % 60;	scnt /= 60;
	int m = scnt % 60;
	int h = scnt / 60;

	UnicodeString ret_str;
	if (cs) {
		ret_str.sprintf(L"%02u:%02u:%02u.%02u", h, m, s, c);
	}
	else {
		if (c>50) s++;
		ret_str.sprintf(L"%02u:%02u:%02u", h, m, s);
	}
	return ret_str;
}
//---------------------------------------------------------------------------
//パラメータをm秒に変換
//---------------------------------------------------------------------------
int param_to_mSec(UnicodeString prm)
{
	int k;
	if		(remove_end_text(prm, L"S")) k = 1000;
	else if (remove_end_text(prm, L"M")) k = (60*1000);
	else if (remove_end_text(prm, L"H")) k = (60*60*1000);
	else								 k = 1;
	return prm.ToIntDef(0) * k;
}

//---------------------------------------------------------------------------
//文字列の表示幅を取得
//---------------------------------------------------------------------------
int get_TextWidth(
	TCanvas *cv,
	UnicodeString s,	//文字列
	bool spc_sw)		//半/全角空白の代替文字を考慮	(default = false)
{
	int wd = 0;

	if (spc_sw) {
		int hs_wd = cv->TextWidth(L">");
		int zs_wd = std::min(abs(cv->Font->Height), hs_wd * 2);
		for (int i=1; i<=s.Length(); i++) {
			WideChar c = s[i];
			switch (c) {
			case L'>': wd += hs_wd; break;
			case L'<': wd += zs_wd; break;
			default:
				wd += cv->TextWidth(c);
			}
		}
	}
	else {
		wd = cv->TextWidth(s);
	}

	return wd;
}

//---------------------------------------------------------------------------
//指定文字数の表示幅を取得
//---------------------------------------------------------------------------
int get_CharWidth(
	TCanvas *cv,
	int n,			//文字数	(半角単位)
	int mgn)		//余裕		(default = 0);
{
	TEXTMETRIC tm;
	::GetTextMetrics(cv->Handle , &tm);
	return (tm.tmAveCharWidth * n + mgn);
}

//---------------------------------------------------------------------------
//TPanel 内での文字列幅を取得
//---------------------------------------------------------------------------
int get_WidthInPanel(
	UnicodeString s,
	TPanel *pp,
	bool d2d_sw)	//Direct2D で取得	(default = false)
{
	int wd = 0;
	HDC hDc = ::GetDC(pp->Handle);
	if (hDc) {
		if (d2d_sw && TDirect2DCanvas::Supported()) {
			auto dcv = std::make_unique<TDirect2DCanvas>(hDc, pp->ClientRect);
			dcv->Font->Assign(pp->Font);
			wd = dcv->TextWidth(s);
		}
		else {
			auto cv = std::make_unique<TCanvas>();
			cv->Handle = hDc;
			cv->Font->Assign(pp->Font);
			wd = cv->TextWidth(s);
		}
		::ReleaseDC(pp->Handle, hDc);
	}
	return wd;
}

//---------------------------------------------------------------------------
//半角換算の文字列長を取得
//---------------------------------------------------------------------------
int str_len_half(UnicodeString s)
{
	AnsiString    s_a = s;
	UnicodeString s_u = s_a;
	if (s!=s_u && s.Length()==s_u.Length()) {
		UnicodeString r_u;
		for (int i=1; i<=s.Length(); i++) {
			if (!s.IsTrailSurrogate(i)) {
				if (s[i]!=s_u[i] && s_u[i]=='?')
					r_u += L"？";
				else
					r_u += s_u[i];
			}
		}
		s_a = r_u;
	}
	return s_a.Length();
}

//---------------------------------------------------------------------------
//サロゲートペアを考慮して文字長を取得
//---------------------------------------------------------------------------
int str_len_unicode(UnicodeString s)
{
	int n = 0;
	for (int i=1; i<=s.Length(); i++) if (!s.IsTrailSurrogate(i)) n++;
	return n;
}

//---------------------------------------------------------------------------
//半角換算の最大幅を更新
//---------------------------------------------------------------------------
void max_len_half(
	int &w,				//[o] 最大幅
	UnicodeString s)
{
	w = std::max(w, str_len_half(s));
}

//---------------------------------------------------------------------------
//指定幅(半角単位)内で文字列が右詰になるように空白を挿入
//---------------------------------------------------------------------------
UnicodeString align_r_str(UnicodeString s, int wd, UnicodeString post_s)
{
	int n = str_len_half(s);
	if (n<wd) s.Insert(StringOfChar(L' ', wd - n), 1);
	return s + post_s;
}
//---------------------------------------------------------------------------
//指定幅(半角単位)内で文字列が左詰になるように空白を挿入
//---------------------------------------------------------------------------
UnicodeString align_l_str(UnicodeString s, int wd, UnicodeString post_s)
{
	int n = str_len_half(s);
	if (n<wd) s += StringOfChar(L' ', wd - n);
	return s + post_s;
}

//---------------------------------------------------------------------------
//文字列が指定幅に収まるように調整
//---------------------------------------------------------------------------
UnicodeString minimize_str(
	UnicodeString s,	//対象文字列
	TCanvas *cv,
	int  wd,			//制限幅
	bool omit_end,		//末尾を省略 (default = false : 中間を省略)
	bool spc_sw)		//半/全角空白の代替文字を考慮	(default = false)
{
	if (s.IsEmpty()) return EmptyStr;

	int ww = get_TextWidth(cv, s, spc_sw);
	if (wd<=0) {
		s = EmptyStr;
	}
	else if (ww > wd) {
		int wz = std::max(ww/s.Length() * 12 / 10, 1);	//***

		if (omit_end) {
			for (int i=0; i<3; i++) {
				int n = std::max((ww - wd)/wz, 1);  if (n<=1) break;
				s = s.SubString(1, s.Length() - n);
				ww = get_TextWidth(cv, s, spc_sw);
			}
			s += L"…";

			int p = s.Length() - 1;
			while (p>0) {
				s.Delete(p--, 1);
				if (get_TextWidth(cv, s, spc_sw) <= wd) break;
			}
		}
		else {
			int p = 0;
			for (int i=1; i<s.Length(); i++) {
				if (get_TextWidth(cv, s.SubString(1, i), spc_sw) > wd/2) {
					p = i - 1; break;
				}
			}
			if (p==0) p = 1;
			s.Insert(L"…", p);	p += 1;

			for (int i=0; i<3; i++) {
				int n = std::max((ww - wd)/wz, 1);  if (n<=1) break;
				s.Delete(p, n);
				ww = get_TextWidth(cv, s, spc_sw);
			}
	
			while (s.Length()>=p) {
				s.Delete(p, 1);
				if (get_TextWidth(cv, s, spc_sw) <= wd) break;
			}
		}
	}
	return s;
}

//---------------------------------------------------------------------------
UnicodeString fit_str(
	UnicodeString s,	//対象文字列
	TCanvas *cv,
	int  wd,			//制限幅
	bool omit_end)		//末尾を省略 (default = false : 中間を省略)
{
	if (cv->TextWidth(s) > wd) {
		s = minimize_str(s, cv, wd, omit_end);
	}
	else {
		for (;;) {
			if (cv->TextWidth(s + L" ")>wd) break;
			s += L" ";
		}
	}
	return s;
}

//---------------------------------------------------------------------------
//全角/半角変換
//---------------------------------------------------------------------------
UnicodeString to_Full_or_Half(UnicodeString s, bool to_w)
{
	if (s.IsEmpty()) return s;

	const int size_s = s.Length() + 1;
	int size_d = ::LCMapString(::GetUserDefaultLCID(), (to_w? LCMAP_FULLWIDTH : LCMAP_HALFWIDTH), s.c_str(), size_s, NULL, 0);
	if (size_d<=0) return s;
	std::unique_ptr<_TCHAR[]> sbuf(new _TCHAR[size_d]);
	::ZeroMemory(sbuf.get(), size_d * sizeof(_TCHAR));
	if (::LCMapString(::GetUserDefaultLCID(), (to_w? LCMAP_FULLWIDTH : LCMAP_HALFWIDTH), s.c_str(), size_s, sbuf.get(), size_d)<=0) return s;
	return UnicodeString(sbuf.get());
}
//---------------------------------------------------------------------------
//全角に変換
//---------------------------------------------------------------------------
UnicodeString to_FullWidth(UnicodeString s)
{
	return to_Full_or_Half(s, true);
}
//---------------------------------------------------------------------------
//半角に変換
//---------------------------------------------------------------------------
UnicodeString to_HalfWidth(UnicodeString s)
{
	return to_Full_or_Half(s, false);
}

//---------------------------------------------------------------------------
//罫線行か？
//---------------------------------------------------------------------------
int is_RuledLine(UnicodeString s)
{
	return SameStr(s, StringOfChar(L'\u2500', s.Length())) ? 1 :
			(SameStr(s, StringOfChar(L'\u2501', s.Length()))? 2 : 0);
}

//---------------------------------------------------------------------------
//罫線行文字列を取得 (---- -------- ...)
//---------------------------------------------------------------------------
UnicodeString make_RuledLine(int cnt, ...)
{
	UnicodeString ret_str;

	va_list ap;
	va_start(ap, cnt);
	for (int i=0; i<cnt; i++) {
		int w = va_arg(ap, int);
		if (w>0) ins_sep_cat(ret_str, L" ", StringOfChar(L'-', w));
	}
	va_end(ap);

	return ret_str;
}

//---------------------------------------------------------------------------
//アドレス文字列を取得
//---------------------------------------------------------------------------
UnicodeString get_AddrStr(__int64 adr,
	int w)		//表示桁 (default = 0)
{
	UnicodeString ret_str;
	if (adr>=0) {
		unsigned int adr_l = adr & 0xffffffffLL;
		int adr_h = adr >> 32;
		ret_str.sprintf(L"%08X", adr_l);
		ret_str.Insert(L":", 5);
		if (adr_h>0) ret_str = IntToHex(adr_h, 1) + L":" + ret_str;
		ret_str = align_r_str(ret_str, w);
	}
	else {
		ret_str = L"____:____";
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//アスペクト比文字列を取得
//---------------------------------------------------------------------------
UnicodeString get_AspectStr(int w, int h)
{
	if (w<=0 || h<=0) return EmptyStr;

	int w1 = w;
	int h1 = h;
	if (h1>w1) std::swap(w1, h1);
	for (;;) {
		int r = w1%h1;
		if (r==0) break;
		w1 = h1; h1 = r;
	}
	w /= h1;
	h /= h1;

	UnicodeString ret_str;
	if (w<20) {
		ret_str.cat_sprintf(L"%u : %u", w, h);
	}
	else {
		if (w>h)
			ret_str.cat_sprintf(L"%5.4g : 1", 1.0 * w/h);
		else
			ret_str.cat_sprintf(L"1 : %5.4g", 1.0 * h/w);
	}
	return Trim(ret_str);
}

//---------------------------------------------------------------------------
//文字セット名を取得
//---------------------------------------------------------------------------
UnicodeString get_NameOfCharSet(int charset)
{
	auto lst = std::make_unique<TStringList>();
	lst->Text =
		L"ANSI=0\n"
		L"DEFAULT=1\n"
		L"SYMBOL=2\n"
		L"MAC=77\n"
		L"SHIFTJIS=128\n"
		L"HANGUL=129\n"
		L"JOHAB=130\n"
		L"GB2312=134\n"
		L"CHINESEBIG5=136\n"
		L"GREEK=161\n"
		L"TURKISH=162\n"
		L"VIETNAMESE=163\n"
		L"HEBREW=177\n"
		L"ARABIC=178\n"
		L"BALTIC=186\n"
		L"RUSSIAN=204\n"
		L"THAI=222\n"
		L"EASTEUROPE=238\n"
		L"OEM=255\n";

	UnicodeString ret_str;
	for (int i=0; i<lst->Count; i++) {
		if (lst->ValueFromIndex[i].ToIntDef(0)==charset) {
			ret_str.sprintf(L"%s (%u)", lst->Names[i].c_str(), charset);
			break;
		}
	}
	if (ret_str.IsEmpty()) ret_str.sprintf(L"??? (%u)", charset);
	return ret_str;
}
//---------------------------------------------------------------------------
//文字のウエイト名を取得
//---------------------------------------------------------------------------
UnicodeString get_NameOfWeight(int w)
{
	UnicodeString ret_str =
		(w==0)?   L"DONTCARE (0)" :
		(w==100)? L"THIN (100)" :
		(w==200)? L"EXTRALIGHT (200)" :
		(w==300)? L"LIGHT (300)" :
		(w==400)? L"NORMAL (400)" :
		(w==500)? L"MEDIUM (500)" :
		(w==600)? L"SEMIBOLD (600)" :
		(w==700)? L"BOLD (700)" :
		(w==800)? L"EXTRABOLD (800)" :
		(w==900)? L"HEAVY (900" : L"";

	if (ret_str.IsEmpty()) ret_str.sprintf(L"??? (%u)", w);
	return ret_str;
}

//---------------------------------------------------------------------------
//コードページリスト
//---------------------------------------------------------------------------
const UnicodeString CodePageList =
	L"Shift_JIS=932\n"
	L"ISO-8859-1=1252\n"
	L"UTF-16=1200\n"
	L"UTF-16(BE)=1201\n"		//UTF-16 (Big Endian)
	L"US-ASCII=20127\n"
	L"EUC-JP=20932\n"
	L"ISO-2022-JP=50220\n"
	L"UTF-7=65000\n"
	L"UTF-8=65001\n";

const UnicodeString CodePageListX =
	L"Shift_JIS=932\n"
	L"Shift-JIS=932\n"
	L"X-SJIS=932\n"
	L"ISO-8859-1=1252\n"
	L"UTF-16=1200\n"
	L"UTF-16(BE)=1201\n"
	L"US-ASCII=20127\n"
	L"EUC-JP=20932\n"
	L"X-EUC-JP=20932\n"
	L"ISO-2022-JP=50220\n"
	L"UTF-7=65000\n"
	L"UTF-8=65001\n";

//---------------------------------------------------------------------------
//コードページの名前を取得
//---------------------------------------------------------------------------
UnicodeString get_NameOfCodePage(
	int code_page,
	bool long_sw,		//true = 長い表示	(default = false)
	bool has_bom)		//true = BOM付き	(default = false)
{
	UnicodeString ret_str;
	if (code_page>0) {
		auto lst = std::make_unique<TStringList>();
		lst->Text = CodePageList;
		for (int i=0; i<lst->Count; i++) {
			if (lst->ValueFromIndex[i].ToIntDef(0)==code_page) {
				ret_str = lst->Names[i];
				if (long_sw) ret_str = ReplaceText(ret_str, L"(BE)", L" (Big Endian)");
				break;
			}
		}

		if (ret_str.IsEmpty()) ret_str.sprintf(L"%u", code_page);
		if (code_page==1200 || code_page==1201 || code_page==65001) {
			if (long_sw)
				ret_str += (has_bom? L" BOM付き" : L" BOM無し");
			else
				ret_str += (has_bom? L" BOM付" : L" BOM無");
		}
	}
	return ret_str;
}
//---------------------------------------------------------------------------
//名前のコードページを取得
//---------------------------------------------------------------------------
int get_CodePageOfName(UnicodeString code_name)
{
	auto lst = std::make_unique<TStringList>();
	lst->Text = CodePageListX;
	return lst->Values[code_name].ToIntDef(0);
}

//---------------------------------------------------------------------------
//Unicodeブロック名を取得
//---------------------------------------------------------------------------
UnicodeString get_UnicodeBlockName(int code)
{
	struct {
		int bgn_cd;
		int end_cd;
		const _TCHAR *name;
	} blk_list[] = {
		{0x000000, 0x00007f, L"基本ラテン文字"},
		{0x000080, 0x0000ff, L"ラテン1補助"},
		{0x000100, 0x00017f, L"ラテン文字拡張A"},
		{0x000180, 0x00024f, L"ラテン文字拡張B"},
		{0x000250, 0x0002af, L"IPA拡張"},
		{0x0002b0, 0x0002ff, L"前進を伴う修飾文字"},
		{0x000300, 0x00036f, L"合成可能なダイアクリティカルマーク"},
		{0x000370, 0x0003ff, L"ギリシア文字及びコプト文字"},
		{0x000400, 0x0004ff, L"キリル文字"},
		{0x000500, 0x00052f, L"キリル文字補助"},
		{0x000530, 0x00058f, L"アルメニア文字"},
		{0x000590, 0x0005ff, L"ヘブライ文字"},
		{0x000600, 0x0006ff, L"アラビア文字"},
		{0x000700, 0x00074f, L"シリア文字"},
		{0x000750, 0x00077f, L"アラビア文字補助"},
		{0x000780, 0x0007bf, L"ターナ文字"},
		{0x0007c0, 0x0007ff, L"ンコ文字"},
		{0x000800, 0x00083f, L"サマリア文字"},
		{0x000840, 0x00085f, L"マンダ文字"},
		{0x000860, 0x00086f, L"シリア文字拡張"},
		{0x0008a0, 0x0008ff, L"アラビア文字拡張A"},
		{0x000900, 0x00097f, L"デーヴァナーガリー文字"},
		{0x000980, 0x0009ff, L"ベンガル文字"},
		{0x000a00, 0x000a7f, L"グルムキー文字"},
		{0x000a80, 0x000aff, L"グジャラート文字"},
		{0x000b00, 0x000b7f, L"オリヤー文字"},
		{0x000b80, 0x000bff, L"タミル文字"},
		{0x000c00, 0x000c7f, L"テルグ文字"},
		{0x000c80, 0x000cff, L"カンナダ文字"},
		{0x000d00, 0x000d7f, L"マラヤーラム文字"},
		{0x000d80, 0x000dff, L"シンハラ文字"},
		{0x000e00, 0x000e7f, L"タイ文字"},
		{0x000e80, 0x000eff, L"ラオス文字"},
		{0x000f00, 0x000fff, L"チベット文字"},
		{0x001000, 0x00109f, L"ビルマ文字"},
		{0x0010a0, 0x0010ff, L"グルジア文字"},
		{0x001100, 0x0011ff, L"ハングル字母"},
		{0x001200, 0x00137f, L"エチオピア文字"},
		{0x001380, 0x00139f, L"エチオピア文字補助"},
		{0x0013a0, 0x0013ff, L"チェロキー文字"},
		{0x001400, 0x00167f, L"統合カナダ先住民文字"},
		{0x001680, 0x00169f, L"オガム文字"},
		{0x0016a0, 0x0016ff, L"ルーン文字"},
		{0x001700, 0x00171f, L"タガログ文字"},
		{0x001720, 0x00173f, L"ハヌノオ文字"},
		{0x001740, 0x00175f, L"ブヒッド文字"},
		{0x001760, 0x00177f, L"タグバヌア文字"},
		{0x001780, 0x0017ff, L"クメール文字"},
		{0x001800, 0x0018af, L"モンゴル文字"},
		{0x0018b0, 0x0018ff, L"統合カナダ先住民文字拡張"},
		{0x001900, 0x00194f, L"リンブ文字"},
		{0x001950, 0x00197f, L"タイ・ナ文字"},
		{0x001980, 0x0019df, L"新タイロ文字"},
		{0x0019e0, 0x0019ff, L"クメール文字用記号"},
		{0x001a00, 0x001a1f, L"ブギス文字"},
		{0x001a20, 0x001aaf, L"タイタム文字"},
		{0x001ab0, 0x001aff, L"合成可能なダイアクリティカルマーク拡張"},
		{0x001b00, 0x001b7f, L"バリ文字"},
		{0x001b80, 0x001bbf, L"スンダ文字"},
		{0x001bc0, 0x001bff, L"バタク文字"},
		{0x001c00, 0x001c4f, L"レプチャ文字"},
		{0x001c50, 0x001c7f, L"オルチキ文字"},
		{0x001c80, 0x001c8f, L"キリル文字拡張C"},
		{0x001c90, 0x001cbf, L"グルジア文字拡張"},
		{0x001cc0, 0x001ccf, L"スンダ文字補助"},
		{0x001cd0, 0x001cff, L"ヴェーダ用拡張"},
		{0x001d00, 0x001d7f, L"音声記号拡張"},
		{0x001d80, 0x001dbf, L"音声記号拡張補助"},
		{0x001dc0, 0x001dff, L"合成可能なダイアクリティカルマーク補助"},
		{0x001e00, 0x001eff, L"ラテン文字拡張追加"},
		{0x001f00, 0x001fff, L"ギリシア文字拡張"},
		{0x002000, 0x00206f, L"一般句読点"},
		{0x002070, 0x00209f, L"上付き・下付き"},
		{0x0020a0, 0x0020cf, L"通貨記号"},
		{0x0020d0, 0x0020ff, L"合成可能な記号用ダイアクリティカルマーク"},
		{0x002100, 0x00214f, L"文字様記号"},
		{0x002150, 0x00218f, L"数字に準ずるもの"},
		{0x002190, 0x0021ff, L"矢印"},
		{0x002200, 0x0022ff, L"数学記号"},
		{0x002300, 0x0023ff, L"その他の技術用記号"},
		{0x002400, 0x00243f, L"制御機能用記号"},
		{0x002440, 0x00245f, L"光学的文字認識"},
		{0x002460, 0x0024ff, L"囲み英数字"},
		{0x002500, 0x00257f, L"罫線素片"},
		{0x002580, 0x00259f, L"ブロック要素"},
		{0x0025a0, 0x0025ff, L"幾何学模様"},
		{0x002600, 0x0026ff, L"その他の記号"},
		{0x002700, 0x0027bf, L"装飾記号"},
		{0x0027c0, 0x0027ef, L"その他の数学記号A"},
		{0x0027f0, 0x0027ff, L"補助矢印A"},
		{0x002800, 0x0028ff, L"点字図形"},
		{0x002900, 0x00297f, L"補助矢印B"},
		{0x002980, 0x0029ff, L"その他の数学記号B"},
		{0x002a00, 0x002aff, L"補助数学記号"},
		{0x002b00, 0x002bff, L"その他の記号及び矢印"},
		{0x002c00, 0x002c5f, L"グラゴル文字"},
		{0x002c60, 0x002c7f, L"ラテン文字拡張C"},
		{0x002c80, 0x002cff, L"コプト文字"},
		{0x002d00, 0x002d2f, L"グルジア文字補助"},
		{0x002d30, 0x002d7f, L"ティフィナグ文字"},
		{0x002d80, 0x002ddf, L"エチオピア文字拡張"},
		{0x002de0, 0x002dff, L"キリル文字拡張A"},
		{0x002e00, 0x002e7f, L"補助句読点"},
		{0x002e80, 0x002eff, L"CJK部首補助"},
		{0x002f00, 0x002fdf, L"康煕部首"},
		{0x002ff0, 0x002fff, L"漢字構成記述文字"},
		{0x003000, 0x00303f, L"CJKの記号及び句読点"},
		{0x003040, 0x00309f, L"平仮名"},
		{0x0030a0, 0x0030ff, L"片仮名"},
		{0x003100, 0x00312f, L"注音字母"},
		{0x003130, 0x00318f, L"ハングル互換字母"},
		{0x003190, 0x00319f, L"漢文用記号"},
		{0x0031a0, 0x0031bf, L"注音字母拡張"},
		{0x0031c0, 0x0031ef, L"CJKの筆画"},
		{0x0031f0, 0x0031ff, L"片仮名拡張"},
		{0x003200, 0x0032ff, L"囲みCJK文字・月"},
		{0x003300, 0x0033ff, L"CJK互換用文字"},
		{0x003400, 0x004dbf, L"CJK統合漢字拡張A"},
		{0x004dc0, 0x004dff, L"易経記号"},
		{0x004e00, 0x009fff, L"CJK統合漢字"},
		{0x00a000, 0x00a48f, L"イ文字"},
		{0x00a490, 0x00a4cf, L"イ文字部首"},
		{0x00a4d0, 0x00a4ff, L"リス文字"},
		{0x00a500, 0x00a63f, L"ヴァイ文字"},
		{0x00a640, 0x00a69f, L"キリル文字拡張B"},
		{0x00a6a0, 0x00a6ff, L"バムン文字"},
		{0x00a700, 0x00a71f, L"声調修飾文字"},
		{0x00a720, 0x00a7ff, L"ラテン文字拡張D"},
		{0x00a800, 0x00a82f, L"シロティ・ナグリ文字"},
		{0x00a830, 0x00a83f, L"インド慣用数量記号"},
		{0x00a840, 0x00a87f, L"パスパ文字"},
		{0x00a880, 0x00a8df, L"サウラーシュトラ文字"},
		{0x00a8e0, 0x00a8ff, L"デーヴァナーガリー文字拡張"},
		{0x00a900, 0x00a92f, L"カヤー文字"},
		{0x00a930, 0x00a95f, L"ルジャン文字"},
		{0x00a960, 0x00a97f, L"ハングル字母拡張A"},
		{0x00a980, 0x00a9df, L"ジャワ文字"},
		{0x00a9e0, 0x00a9ff, L"ビルマ文字拡張B"},
		{0x00aa00, 0x00aa5f, L"チャム文字"},
		{0x00aa60, 0x00aa7f, L"ビルマ文字拡張A"},
		{0x00aa80, 0x00aadf, L"タイ・ヴィエト文字"},
		{0x00aae0, 0x00aaff, L"メイテイ文字拡張"},
		{0x00ab00, 0x00ab2f, L"エチオピア文字拡張A"},
		{0x00ab30, 0x00ab6f, L"ラテン文字拡張E"},
		{0x00ab70, 0x00abbf, L"チェロキー文字補助"},
		{0x00abc0, 0x00abff, L"メイテイ文字"},
		{0x00ac00, 0x00d7af, L"ハングル音節文字"},
		{0x00d7b0, 0x00d7ff, L"ハングル字母拡張B"},
		{0x00d800, 0x00db7f, L"サロゲート"},
		{0x00db80, 0x00dbff, L"サロゲート"},
		{0x00dc00, 0x00dfff, L"サロゲート"},
		{0x00e000, 0x00f8ff, L"私用領域"},
		{0x00f900, 0x00faff, L"CJK互換漢字"},
		{0x00fb00, 0x00fb4f, L"アルファベット表示形"},
		{0x00fb50, 0x00fdff, L"アラビア表示形A"},
		{0x00fe00, 0x00fe0f, L"字形選択子"},
		{0x00fe10, 0x00fe1f, L"縦書き形"},
		{0x00fe20, 0x00fe2f, L"合成可能な半記号"},
		{0x00fe30, 0x00fe4f, L"CJK互換形"},
		{0x00fe50, 0x00fe6f, L"小字形"},
		{0x00fe70, 0x00feff, L"アラビア表示形B"},
		{0x00ff00, 0x00ffef, L"半角・全角形"},
		{0x00fff0, 0x00ffff, L"特殊用途文字"},
		{0x010000, 0x01007f, L"線文字B音節文字"},
		{0x010080, 0x0100ff, L"線文字B表意文字"},
		{0x010100, 0x01013f, L"エーゲ数字"},
		{0x010140, 0x01018f, L"古代ギリシア数字"},
		{0x010190, 0x0101cf, L"古代記号"},
		{0x0101d0, 0x0101ff, L"ファイストスの円盤文字"},
		{0x010280, 0x01029f, L"リュキア文字"},
		{0x0102a0, 0x0102df, L"カリア文字"},
		{0x0102e0, 0x0102ff, L"コプト・エパクト数字"},
		{0x010300, 0x01032f, L"古代イタリア文字"},
		{0x010330, 0x01034f, L"ゴート文字"},
		{0x010350, 0x01037f, L"古ペルム文字"},
		{0x010380, 0x01039f, L"ウガリト文字"},
		{0x0103a0, 0x0103df, L"古代ペルシャ文字"},
		{0x010400, 0x01044f, L"デザレット文字"},
		{0x010450, 0x01047f, L"ショー文字"},
		{0x010480, 0x0104af, L"オスマニア文字"},
		{0x0104b0, 0x0104ff, L"オセージ文字"},
		{0x010500, 0x01052f, L"エルバサン文字"},
		{0x010530, 0x01056f, L"カフカス・アルバニア文字"},
		{0x010600, 0x01077f, L"線文字A"},
		{0x010800, 0x01083f, L"キプロス音節文字"},
		{0x010840, 0x01085f, L"帝国アラム文字"},
		{0x010860, 0x01087f, L"パルミラ文字"},
		{0x010880, 0x0108af, L"ナバテア文字"},
		{0x0108e0, 0x0108ff, L"ハトラ文字"},
		{0x010900, 0x01091f, L"フェニキア文字"},
		{0x010920, 0x01093f, L"リュディア文字"},
		{0x010980, 0x01099f, L"メロエ文字楷書体"},
		{0x0109a0, 0x0109ff, L"メロエ文字草書体"},
		{0x010a00, 0x010a5f, L"カローシュティー文字"},
		{0x010a60, 0x010a7f, L"古代南アラビア文字"},
		{0x010a80, 0x010a9f, L"古代北アラビア文字"},
		{0x010ac0, 0x010aff, L"マニ文字"},
		{0x010b00, 0x010b3f, L"アヴェスタ文字"},
		{0x010b40, 0x010b5f, L"碑文パルティア文字"},
		{0x010b60, 0x010b7f, L"碑文パフラヴィ文字"},
		{0x010b80, 0x010baf, L"詩編パフラヴィ文字"},
		{0x010c00, 0x010c4f, L"突厥文字"},
		{0x010c80, 0x010cff, L"古ハンガリー文字"},
		{0x010d00, 0x010d3f, L"ハニーフィー・ロヒンギャ文字"},
		{0x010e60, 0x010e7f, L"ルミ数字記号"},
		{0x010f00, 0x010f2f, L"古ソグド文字"},
		{0x010f30, 0x010f6f, L"ソグド文字"},
		{0x010fe0, 0x010fff, L"エリマイス文字"},
		{0x011000, 0x01107f, L"ブラーフミー文字"},
		{0x011080, 0x0110cf, L"カイティー文字"},
		{0x0110d0, 0x0110ff, L"ソラングソンペング文字"},
		{0x011100, 0x01114f, L"チャクマ文字"},
		{0x011150, 0x01117f, L"マハージャニー文字"},
		{0x011180, 0x0111df, L"シャーラダー文字"},
		{0x0111e0, 0x0111ff, L"旧シンハラ数字"},
		{0x011200, 0x01124f, L"ホジャ文字"},
		{0x011280, 0x0112af, L"ムルターニー文字"},
		{0x0112b0, 0x0112ff, L"フダーワーディー文字"},
		{0x011300, 0x01137f, L"グランタ文字"},
		{0x011400, 0x01147f, L"ネワ文字"},
		{0x011480, 0x0114df, L"ティルフータ文字"},
		{0x011580, 0x0115ff, L"悉曇文字"},
		{0x011600, 0x01165f, L"モーディー文字"},
		{0x011660, 0x01167f, L"モンゴル文字補助"},
		{0x011680, 0x0116cf, L"タークリー文字"},
		{0x011700, 0x01173f, L"アーホム文字"},
		{0x011800, 0x01184f, L"ドーグリー文字"},
		{0x0118a0, 0x0118ff, L"ワラング・クシティ文字"},
		{0x0119a0, 0x0119ff, L"ナンディナーガリー文字"},
		{0x011a00, 0x011a4f, L"ザナバザル方形文字"},
		{0x011a50, 0x011aaf, L"ソヨンボ文字"},
		{0x011ac0, 0x011aff, L"パウ・チン・ハウ文字"},
		{0x011c00, 0x011c6f, L"バイクシュキー文字"},
		{0x011c70, 0x011cbf, L"マルチェン文字"},
		{0x011d00, 0x011d5f, L"マサラム・ゴーンディー文字"},
		{0x011d60, 0x011daf, L"グンジャラ・ゴーンディー文字"},
		{0x011ee0, 0x011eff, L"マカッサル文字"},
		{0x011fc0, 0x011fff, L"タミル文字補助"},
		{0x012000, 0x0123ff, L"楔形文字"},
		{0x012400, 0x01247f, L"楔形文字の数字及び句読点"},
		{0x012480, 0x01254f, L"シュメール楔形文字"},
		{0x013000, 0x01342f, L"エジプト聖刻文字"},
		{0x013430, 0x01343f, L"エジプト聖刻文字書式制御記号"},
		{0x014400, 0x01467f, L"アナトリア聖刻文字"},
		{0x016800, 0x016a3f, L"バムン文字補助"},
		{0x016a40, 0x016a6f, L"ムロ文字"},
		{0x016ad0, 0x016aff, L"バサ文字"},
		{0x016b00, 0x016b8f, L"パハウ・フモン文字"},
		{0x016e40, 0x016e9f, L"メデファイドリン文字"},
		{0x016f00, 0x016f9f, L"ミャオ文字"},
		{0x016fe0, 0x016fff, L"漢字の記号及び句読点"},
		{0x017000, 0x0187ff, L"西夏文字"},
		{0x018800, 0x018aff, L"西夏文字の構成要素"},
		{0x01b000, 0x01b0ff, L"仮名補助"},
		{0x01b100, 0x01b12f, L"仮名拡張A"},
		{0x01b130, 0x01b16f, L"小書き仮名拡張"},
		{0x01b170, 0x01b2ff, L"女書"},
		{0x01bc00, 0x01bc9f, L"デュプロワイエ式速記"},
		{0x01bca0, 0x01bcaf, L"速記書式制御記号"},
		{0x01d000, 0x01d0ff, L"ビザンチン音楽記号"},
		{0x01d100, 0x01d1ff, L"音楽記号"},
		{0x01d200, 0x01d24f, L"古代ギリシア音符記号"},
		{0x01d2e0, 0x01d2ff, L"マヤ数字"},
		{0x01d300, 0x01d35f, L"太玄経記号"},
		{0x01d360, 0x01d37f, L"算木用数字"},
		{0x01d400, 0x01d7ff, L"数学用英数字記号"},
		{0x01d800, 0x01daaf, L"サットン手話表記法"},
		{0x01e000, 0x01e02f, L"グラゴル文字補助"},
		{0x01e100, 0x01e14f, L"Nyiakeng文字"},
		{0x01e2c0, 0x01e2ff, L"ワンチョ文字"},
		{0x01e800, 0x01e8df, L"メンデ文字"},
		{0x01e900, 0x01e95f, L"アドラム文字"},
		{0x01ec70, 0x01ecbf, L"インド・シヤク数字"},
		{0x01ed00, 0x01ed4f, L"オスマン・シヤク数字"},
		{0x01ee00, 0x01eeff, L"アラビア数字記号"},
		{0x01f000, 0x01f02f, L"マージャン記号"},
		{0x01f030, 0x01f09f, L"ドミノ記号"},
		{0x01f0a0, 0x01f0ff, L"トランプ記号"},
		{0x01f100, 0x01f1ff, L"囲み英数字補助"},
		{0x01f200, 0x01f2ff, L"囲み漢字補助"},
		{0x01f300, 0x01f5ff, L"その他の記号及び絵記号"},
		{0x01f600, 0x01f64f, L"顔文字"},
		{0x01f650, 0x01f67f, L"装飾用絵記号"},
		{0x01f680, 0x01f6ff, L"交通及び地図記号"},
		{0x01f700, 0x01f77f, L"錬金術記号"},
		{0x01f780, 0x01f7ff, L"幾何学模様拡張"},
		{0x01f800, 0x01f8ff, L"補助矢印C"},
		{0x01f900, 0x01f9ff, L"補助記号及び絵記号"},
		{0x01fa00, 0x01fa6f, L"チェス記号"},
		{0x01fa70, 0x01faff, L"記号及び絵記号拡張A"},
		{0x020000, 0x02a6df, L"CJK統合漢字拡張B"},
		{0x02a700, 0x02b73f, L"CJK統合漢字拡張C"},
		{0x02b740, 0x02b81f, L"CJK統合漢字拡張D"},
		{0x02b820, 0x02ceaf, L"CJK統合漢字拡張E"},
		{0x02ceb0, 0x02ebef, L"CJK統合漢字拡張F"},
		{0x02f800, 0x02fa1f, L"CJK互換漢字補助"},
		{0x0e0000, 0x0e007f, L"タグ"},
		{0x0e0100, 0x0e01ef, L"字形選択子補助"},
		{0x0f0000, 0x0fffff, L"補助私用領域A"},
		{0x100000, 0x10ffff, L"補助私用領域B"}
	};

	UnicodeString ret_str;
	int cnt = sizeof(blk_list)/sizeof(blk_list[0]);
	for (int i=0; i<cnt; i++) {
		if (code>=blk_list[i].bgn_cd && code<=blk_list[i].end_cd) {
			ret_str = blk_list[i].name;
			break;
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//文字列から正規表現パターンに基づいてユニコードポイントを抽出
//---------------------------------------------------------------------------
int extract_UnicodePoint(UnicodeString &s, UnicodeString ptn, bool dec_sw)
{
	UnicodeString v = L"0";
	TMatch mt = TRegEx::Match(s, ptn);
	if (mt.Success && mt.Groups.Count>1 && mt.Groups.Item[1].Success) {
		v = mt.Groups.Item[1].Value;  if (!dec_sw) v.Insert(L"0x", 1);
		s = mt.Value;
	}
	return v.ToIntDef(0);
}
//---------------------------------------------------------------------------
//ユニコードポイントを文字に変換
//---------------------------------------------------------------------------
UnicodeString UnicodePointToStr(int uc)
{
	if (uc<0 || uc>0x10ffff || (uc>=0xd800 && uc<=0xdfff)) return EmptyStr;

	UnicodeString c;
	if (uc>0xffff) {
		int value = uc - 0x10000;
		int ld2 = 0xd800 + (value >> 10);
		int tl2 = 0xdc00 + (value & 0x3ff);
		c.sprintf(L"%c%c", ld2, tl2);
	}
	else {
		c.sprintf(L"%c", uc);
	}
	return c;
}
//---------------------------------------------------------------------------
//サロゲートペアをユニコードポイントに変換
//---------------------------------------------------------------------------
int SurrogateToUnicodePoint(UnicodeString c)
{
	if (c.Length()<2 || !c.IsLeadSurrogate(1) || !c.IsTrailSurrogate(2)) return 0;
	unsigned int ld = (unsigned int)c[1];
	unsigned int tl = (unsigned int)c[2];
	return 0x10000 + ((ld - 0xd800) << 10) + (tl - 0xdc00);
}

//---------------------------------------------------------------------------
//文字実体参照から数値文字参照へ
//---------------------------------------------------------------------------
int CharEntityCodePoint(const UnicodeString &entity)
{
	static const std::map<UnicodeString, int> entities = []() {
		auto ent_lst = std::make_unique<TStringList>();
		ent_lst->Text =
			L"&quot;\t&#34;\n"
			L"&apos;\t&#39;\n"
			L"&lt;\t&#60;\n"
			L"&gt;\t&#62;\n"
			L"&nbsp;\t&#160;\n"
			L"&iexcl;\t&#161;\n"
			L"&cent;\t&#162;\n"
			L"&pound;\t&#163;\n"
			L"&curren;\t&#164;\n"
			L"&yen;\t&#165;\n"
			L"&brvbar;\t&#166;\n"
			L"&sect;\t&#167;\n"
			L"&uml;\t&#168;\n"
			L"&copy;\t&#169;\n"
			L"&ordf;\t&#170;\n"
			L"&laquo;\t&#171;\n"
			L"&not;\t&#172;\n"
			L"&shy;\t&#173;\n"
			L"&reg;\t&#174;\n"
			L"&macr;\t&#175;\n"
			L"&deg;\t&#176;\n"
			L"&plusmn;\t&#177;\n"
			L"&sup2;\t&#178;\n"
			L"&sup3;\t&#179;\n"
			L"&acute;\t&#180;\n"
			L"&micro;\t&#181;\n"
			L"&para;\t&#182;\n"
			L"&middot;\t&#183;\n"
			L"&cedil;\t&#184;\n"
			L"&sup1;\t&#185;\n"
			L"&ordm;\t&#186;\n"
			L"&raquo;\t&#187;\n"
			L"&frac14;\t&#188;\n"
			L"&frac12;\t&#189;\n"
			L"&frac34;\t&#190;\n"
			L"&iquest;\t&#191;\n"
			L"&Agrave;\t&#192;\n"
			L"&Aacute;\t&#193;\n"
			L"&Acirc;\t&#194;\n"
			L"&Atilde;\t&#195;\n"
			L"&Auml;\t&#196;\n"
			L"&Aring;\t&#197;\n"
			L"&AElig;\t&#198;\n"
			L"&Ccedil;\t&#199;\n"
			L"&Egrave;\t&#200;\n"
			L"&Eacute;\t&#201;\n"
			L"&Ecirc;\t&#202;\n"
			L"&Euml;\t&#203;\n"
			L"&Igrave;\t&#204;\n"
			L"&Iacute;\t&#205;\n"
			L"&Icirc;\t&#206;\n"
			L"&Iuml;\t&#207;\n"
			L"&ETH;\t&#208;\n"
			L"&Ntilde;\t&#209;\n"
			L"&Ograve;\t&#210;\n"
			L"&Oacute;\t&#211;\n"
			L"&Ocirc;\t&#212;\n"
			L"&Otilde;\t&#213;\n"
			L"&Ouml;\t&#214;\n"
			L"&times;\t&#215;\n"
			L"&Oslash;\t&#216;\n"
			L"&Ugrave;\t&#217;\n"
			L"&Uacute;\t&#218;\n"
			L"&Ucirc;\t&#219;\n"
			L"&Uuml;\t&#220;\n"
			L"&Yacute;\t&#221;\n"
			L"&THORN;\t&#222;\n"
			L"&szlig;\t&#223;\n"
			L"&agrave;\t&#224;\n"
			L"&aacute;\t&#225;\n"
			L"&acirc;\t&#226;\n"
			L"&atilde;\t&#227;\n"
			L"&auml;\t&#228;\n"
			L"&aring;\t&#229;\n"
			L"&aelig;\t&#230;\n"
			L"&ccedil;\t&#231;\n"
			L"&egrave;\t&#232;\n"
			L"&eacute;\t&#233;\n"
			L"&ecirc;\t&#234;\n"
			L"&euml;\t&#235;\n"
			L"&igrave;\t&#236;\n"
			L"&iacute;\t&#237;\n"
			L"&icirc;\t&#238;\n"
			L"&iuml;\t&#239;\n"
			L"&eth;\t&#240;\n"
			L"&ntilde;\t&#241;\n"
			L"&ograve;\t&#242;\n"
			L"&oacute;\t&#243;\n"
			L"&ocirc;\t&#244;\n"
			L"&otilde;\t&#245;\n"
			L"&ouml;\t&#246;\n"
			L"&divide;\t&#247;\n"
			L"&oslash;\t&#248;\n"
			L"&ugrave;\t&#249;\n"
			L"&uacute;\t&#250;\n"
			L"&ucirc;\t&#251;\n"
			L"&uuml;\t&#252;\n"
			L"&yacute;\t&#253;\n"
			L"&thorn;\t&#254;\n"
			L"&yuml;\t&#255;\n"
			L"&OElig;\t&#338;\n"
			L"&oelig;\t&#339;\n"
			L"&Scaron;\t&#352;\n"
			L"&scaron;\t&#353;\n"
			L"&Yuml;\t&#376;\n"
			L"&fnof;\t&#402;\n"
			L"&circ;\t&#710;\n"
			L"&tilde;\t&#732;\n"
			L"&Alpha;\t&#913;\n"
			L"&Beta;\t&#914;\n"
			L"&Gamma;\t&#915;\n"
			L"&Delta;\t&#916;\n"
			L"&Epsilon;\t&#917;\n"
			L"&Zeta;\t&#918;\n"
			L"&Eta;\t&#919;\n"
			L"&Theta;\t&#920;\n"
			L"&Iota;\t&#921;\n"
			L"&Kappa;\t&#922;\n"
			L"&Lambda;\t&#923;\n"
			L"&Mu;\t&#924;\n"
			L"&Nu;\t&#925;\n"
			L"&Xi;\t&#926;\n"
			L"&Omicron;\t&#927;\n"
			L"&Pi;\t&#928;\n"
			L"&Rho;\t&#929;\n"
			L"&Sigma;\t&#931;\n"
			L"&Tau;\t&#932;\n"
			L"&Upsilon;\t&#933;\n"
			L"&Phi;\t&#934;\n"
			L"&Chi;\t&#935;\n"
			L"&Psi;\t&#936;\n"
			L"&Omega;\t&#937;\n"
			L"&alpha;\t&#945;\n"
			L"&beta;\t&#946;\n"
			L"&gamma;\t&#947;\n"
			L"&delta;\t&#948;\n"
			L"&epsilon;\t&#949;\n"
			L"&zeta;\t&#950;\n"
			L"&eta;\t&#951;\n"
			L"&theta;\t&#952;\n"
			L"&iota;\t&#953;\n"
			L"&kappa;\t&#954;\n"
			L"&lambda;\t&#955;\n"
			L"&mu;\t&#956;\n"
			L"&nu;\t&#957;\n"
			L"&xi;\t&#958;\n"
			L"&omicron;\t&#959;\n"
			L"&pi;\t&#960;\n"
			L"&rho;\t&#961;\n"
			L"&sigmaf;\t&#962;\n"
			L"&sigma;\t&#963;\n"
			L"&tau;\t&#964;\n"
			L"&upsilon;\t&#965;\n"
			L"&phi;\t&#966;\n"
			L"&chi;\t&#967;\n"
			L"&psi;\t&#968;\n"
			L"&omega;\t&#969;\n"
			L"&thetasym;\t&#977;\n"
			L"&upsih;\t&#978;\n"
			L"&piv;\t&#982;\n"
			L"&bull;\t&#8226;\n"
			L"&hellip;\t&#8230;\n"
			L"&prime;\t&#8242;\n"
			L"&Prime;\t&#8243;\n"
			L"&oline;\t&#8254;\n"
			L"&frasl;\t&#8260;\n"
			L"&weierp;\t&#8472;\n"
			L"&image;\t&#8465;\n"
			L"&real;\t&#8476;\n"
			L"&trade;\t&#8482;\n"
			L"&alefsym;\t&#8501;\n"
			L"&larr;\t&#8592;\n"
			L"&uarr;\t&#8593;\n"
			L"&rarr;\t&#8594;\n"
			L"&darr;\t&#8595;\n"
			L"&harr;\t&#8596;\n"
			L"&crarr;\t&#8629;\n"
			L"&lArr;\t&#8656;\n"
			L"&uArr;\t&#8657;\n"
			L"&rArr;\t&#8658;\n"
			L"&dArr;\t&#8659;\n"
			L"&hArr;\t&#8660;\n"
			L"&forall;\t&#8704;\n"
			L"&part;\t&#8706;\n"
			L"&exist;\t&#8707;\n"
			L"&empty;\t&#8709;\n"
			L"&nabla;\t&#8711;\n"
			L"&isin;\t&#8712;\n"
			L"&notin;\t&#8713;\n"
			L"&ni;\t&#8715;\n"
			L"&prod;\t&#8719;\n"
			L"&sum;\t&#8721;\n"
			L"&minus;\t&#8722;\n"
			L"&lowast;\t&#8727;\n"
			L"&radic;\t&#8730;\n"
			L"&prop;\t&#8733;\n"
			L"&infin;\t&#8734;\n"
			L"&ang;\t&#8736;\n"
			L"&and;\t&#8743;\n"
			L"&or;\t&#8744;\n"
			L"&cap;\t&#8745;\n"
			L"&cup;\t&#8746;\n"
			L"&int;\t&#8747;\n"
			L"&there4;\t&#8756;\n"
			L"&sim;\t&#8764;\n"
			L"&cong;\t&#8773;\n"
			L"&asymp;\t&#8776;\n"
			L"&ne;\t&#8800;\n"
			L"&equiv;\t&#8801;\n"
			L"&le;\t&#8804;\n"
			L"&ge;\t&#8805;\n"
			L"&sub;\t&#8834;\n"
			L"&sup;\t&#8835;\n"
			L"&nsub;\t&#8836;\n"
			L"&sube;\t&#8838;\n"
			L"&supe;\t&#8839;\n"
			L"&oplus;\t&#8853;\n"
			L"&otimes;\t&#8855;\n"
			L"&perp;\t&#8869;\n"
			L"&sdot;\t&#8901;\n"
			L"&lceil;\t&#8968;\n"
			L"&rceil;\t&#8969;\n"
			L"&lfloor;\t&#8970;\n"
			L"&rfloor;\t&#8971;\n"
			L"&lang;\t&#9001;\n"
			L"&rang;\t&#9002;\n"
			L"&loz;\t&#9674;\n"
			L"&spades;\t&#9824;\n"
			L"&clubs;\t&#9827;\n"
			L"&hearts;\t&#9829;\n"
			L"&diams;\t&#9830;\n"
			L"&ensp;\t&#8194;\n"
			L"&emsp;\t&#8195;\n"
			L"&thinsp;\t&#8201;\n"
			L"&zwnj;\t&#8204;\n"
			L"&zwj;\t&#8205;\n"
			L"&lrm;\t&#8206;\n"
			L"&rlm;\t&#8207;\n"
			L"&ndash;\t&#8211;\n"
			L"&mdash;\t&#8212;\n"
			L"&lsquo;\t&#8216;\n"
			L"&rsquo;\t&#8217;\n"
			L"&sbquo;\t&#8218;\n"
			L"&ldquo;\t&#8220;\n"
			L"&rdquo;\t&#8221;\n"
			L"&bdquo;\t&#8222;\n"
			L"&dagger;\t&#8224;\n"
			L"&Dagger;\t&#8225;\n"
			L"&permil;\t&#8240;\n"
			L"&lsaquo;\t&#8249;\n"
			L"&rsaquo;\t&#8250;\n"
			L"&euro;\t&#8364;\n";
		std::map<UnicodeString, int> result;
		for (int i=0; i<ent_lst->Count; i++) {
			UnicodeString row = ent_lst->Strings[i];
			int tab = row.Pos(L'\t');
			UnicodeString value = row.SubString(tab + 3, row.Length() - tab - 3);
			result.emplace(row.SubString(1, tab - 1), value.ToIntDef(0));
		}
		return result;
	}();
	auto it = entities.find(entity);
	return it==entities.end()? 0 : it->second;
}

UnicodeString ChEntRef_to_NumChRef(UnicodeString s)
{
	if (s.Pos(L'&')==0) return s;
	std::wstring result;
	result.reserve(s.Length());
	for (int i=1; i<=s.Length();) {
		int end = i + 1;
		if (s[i]==L'&') {
			while (end<=s.Length() && ((s[end]>=L'a' && s[end]<=L'z') ||
				(s[end]>=L'A' && s[end]<=L'Z') || (s[end]>=L'0' && s[end]<=L'9'))) end++;
			if (end<=s.Length() && s[end]==L';') {
				int code = CharEntityCodePoint(s.SubString(i, end - i + 1));
				if (code!=0) {
					result += L"&#" + std::to_wstring(code) + L";";
					i = end + 1;
					continue;
				}
			}
		}
		result += s[i++];
	}
	return UnicodeString(result.c_str(), static_cast<int>(result.length()));
}

//---------------------------------------------------------------------------
//UTF8チェック
//---------------------------------------------------------------------------
int check_UTF8(BYTE *bp, int size, bool allow_incomplete_tail)
{
	if (!bp || size<=0) return 0;

	int cnt = 0;
	int i = 0;
	while (i<size) {
		BYTE lead = bp[i];
		if (lead<0x80) {
			i++;
			continue;
		}

		int bn;
		if		(lead>=0xc2 && lead<=0xdf) bn = 1;
		else if (lead>=0xe0 && lead<=0xef) bn = 2;
		else if (lead>=0xf0 && lead<=0xf4) bn = 3;
		else return 0;
		// A sampled prefix may end in the middle of a UTF-8 character.
		if (i + 1>=size) return allow_incomplete_tail? cnt : 0;

		BYTE next = bp[i + 1];
		if ((lead==0xe0 && next<0xa0) || (lead==0xed && next>0x9f) ||
			(lead==0xf0 && next<0x90) || (lead==0xf4 && next>0x8f)) return 0;
		for (int j=1; j<=bn && i + j<size; j++) {
			if (bp[i + j]<0x80 || bp[i + j]>0xbf) return 0;
		}
		if (i + bn>=size) return allow_incomplete_tail? cnt : 0;
		i += bn + 1;
		cnt++;
	}
	return cnt;
}

//---------------------------------------------------------------------------
//メモリストリームのコードページを取得
//  戻り値: コードページ (0:不明/ -1:バイナリ)
//---------------------------------------------------------------------------
int get_MemoryCodePage(
	TMemoryStream *ms,
	bool *has_bom,		//[o] BOM有り	(default = NULL)
	bool is_partial)	// true: stream contains only a prefix of the source
{
	int code_page = 0;
	if (has_bom) *has_bom = false;
	if (!ms || ms->Size<0 || ms->Size>0x7fffffffLL) return -1;

	int src_size = static_cast<int>(ms->Size);
	if (src_size==0) return 932;

	//予備判定
	BYTE *bp = (BYTE*)ms->Memory;
	if (!bp) return -1;
	int x00_cnt	= 0;	//0x00 の個数
	int z_rpt	= 0;	//0x00 の連続数
	int z_max	= 0;	//0x00 の最大連続数
	int esc_cnt = 0;	//ESC の個数
	int asc_cnt = 0;	//ASCII の個数
	int ltn_cnt = 0;	//ISO8859(Latin-1を想定) の個数
	int b7_cnt	= 0;	//b7==1 の個数

	for (int i=0; i<src_size; i++) {
		BYTE b0 = bp[i];
		if (b0==0x00) {
			x00_cnt++; z_rpt++;
		}
		else {
			if (z_rpt>z_max) z_max = z_rpt;
			z_rpt = 0;
			if		(b0==0x1b) 			 esc_cnt++;
			else if (0x06<b0 && b0<0x7f) asc_cnt++;
			else if (0xa0<=b0)			 ltn_cnt++;
			if (b0 & 0x80)				 b7_cnt++;
		}
	}
	if (z_rpt>z_max) z_max = z_rpt;

	if (z_max>3 || (src_size<3 && x00_cnt>0)) return -1;	//バイナリー

	//BOMの有無をチェック
	if		(src_size>=2 && bp[0]==0xfe && bp[1]==0xff)				code_page = 1201;		//UTF-16BE BOM付
	else if (src_size>=2 && bp[0]==0xff && bp[1]==0xfe)				code_page = 1200;		//UTF-16 (LE) BOM付
	else if (src_size>=3 && bp[0]==0xef && bp[1]==0xbb && bp[2]==0xbf)	code_page = CP_UTF8;	//UTF-8 BOM付

	if (code_page>0) {
		if (has_bom) *has_bom = true;
		return code_page;
	}

	//BOM無し
	if (check_UTF8(bp, src_size, is_partial)>0) code_page = CP_UTF8;	//UTF-8 BOM無し
	if (code_page>0) return code_page;

	if (x00_cnt==0) {
		if (esc_cnt>0) {
			//ISO-2022-JP?
			try {
				int jis_cnt = 0;
				int flag = 0;
				for (int i=0; i<src_size-1; i++) {
					BYTE b = bp[i];
					switch (flag) {
					case 0:
						if (b==0x1b) flag = 1;
						else if ((b>=0x80 && b<=0x8d) || (b>=0x90 && b<=0xa0) || b==0xfe) Abort();
						break;
					case 1:	//ESC
						flag = (b=='$')? 2 : (b=='(')? 5 : 0;
						break;
					case 2:	//ESC$
						flag = (b=='B' || b=='@')? 3 : 0;
						break;
					case 3:	//ESC$B/@
						if (b==0x1b) flag = 1; else jis_cnt++;
						break;
					case 5:	//ESC(
						flag = (b=='B' || b=='J')? 6 : 0;
						break;
					case 6:	//ESC(B/J
						if (b==0x1b) flag = 1; else jis_cnt++;
						break;
					}
				}
				if (jis_cnt > 0) code_page = 50220;
			}
			catch (...) {
				;
			}
		}
		else {
			//ShiftJIS?
			int sj_cnt	= 0;
			for (int i=0; i<src_size-1; i++) {
				BYTE b0 = bp[i];
				BYTE b1 = bp[i + 1];
				if (((0x81<=b0 && b0<=0x9f) || (0xe0<=b0 && b0<=0xfc))
					&& ((0x40<=b1 && b1<=0x7e) || (0x80<=b1 && b1<=0xfc)))
				{
					sj_cnt += 2;  i++;
				}
			}
			//EUC-JP?
			int euc_cnt = 0;
			for (int i=0; i<src_size-1; i++) {
				BYTE b0 = bp[i];
				BYTE b1 = bp[i + 1];
				if (((0xa1<=b0 && b0<=0xfe) && (0xa1<=b1 && b1<=0xfe)) || (b0==0x8e && (0xa1<=b1 && b1<=0xdf))) {
					euc_cnt += 2;  i++;
				}
				else if (i < src_size-2) {
					BYTE b2 = bp[i + 2];
					if (b0==0x8f && (0xa1<=b1 && b1<=0xfe) && (0xa1<=b2 && b2<=0xfe)) {
						 euc_cnt += 3;  i += 2;
					}
				}
			}
			//UTF-7?
			int utf7_cnt = 0;
			if (b7_cnt==0) {
				int  b64cnt = 0;
				bool is_b64 = false;
				for (int i=0; i<src_size; i++) {
					BYTE b0 = bp[i];
					if (!is_b64) {
						if (b0=='+') {
							b64cnt = 0; is_b64 = true;
						}
					}
					else {
						if (b0=='-') {
							utf7_cnt += b64cnt;
							is_b64 = false;
						}
						else if (!isalnum(b0) && b0!='+' && b0!='/') {
							utf7_cnt = 0; break;
						}
						else {
							b64cnt++;
						}
					}
				}
			}
			if ((euc_cnt + sj_cnt + asc_cnt) > src_size/2) {
				if		(euc_cnt>sj_cnt)	code_page = 20932;
				else if (utf7_cnt>sj_cnt)	code_page = 65000;
				else if (sj_cnt>0)			code_page = 932;
				else if (ltn_cnt>0)			code_page = 1252;
				else if (asc_cnt==src_size)	code_page = 20127;
			}
		}
		if (code_page>0) return code_page;
	}

	//UTF-16か?
	int be_asc = 1, le_asc = 1;
	int be_hk  = 1, le_hk  = 1;		//ひらがな、カタカナ
	src_size -= (src_size%2);
	for (int i=0; i<src_size-1; i+=2) {
		BYTE b0 = bp[i];
		BYTE b1 = bp[i + 1];
		if		(b0==0x00 && 0x1f<b1 && b1<0x7f) be_asc++;
		else if (b1==0x00 && 0x1f<b0 && b0<0x7f) le_asc++;
		else if (b0==0x30 && 0x00<b1 && b1<0xf7) be_hk++;
		else if (b1==0x30 && 0x00<b0 && b0<0xf7) le_hk++;
	}

	int be_point = 0, le_point = 0;
	if		(be_asc/le_asc>10) be_point++;
	else if (le_asc/be_asc>10) le_point++;

	if		(be_hk/le_hk>10)   be_point++;
	else if (le_hk/be_hk>10)   le_point++;

	if		(be_point>le_point) code_page = 1201;	//BE
	else if	(le_point>be_point) code_page = 1200;	//LE

	return code_page;
}

//---------------------------------------------------------------------------
//メモリストリームのコードページを判定し、文字列として取得
//---------------------------------------------------------------------------
UnicodeString get_MemoryStrins(TMemoryStream *ms)
{
	if (!ms || ms->Size<=0 || ms->Size>0x7fffffffLL) return EmptyStr;
	int src_size = static_cast<int>(ms->Size);

	//コードページ取得
	ms->Position = 0;
	int code_page = get_MemoryCodePage(ms);
	if (code_page<0)  return EmptyStr;
	if (code_page==0) code_page = 932;

	//バッファに読み込み
	TBytes Bytes;
	Bytes.Length = src_size;
	ms->Position = 0;
	int read_size = ms->Read(Bytes, src_size);
	if (read_size<=0) return EmptyStr;
	Bytes.Length = read_size;

	//エンコード
	std::unique_ptr<TEncoding> enc(TEncoding::GetEncoding(code_page));
	return enc->GetString(Bytes, 0, Bytes.Length);
}

//---------------------------------------------------------------------------
//サロゲートペア文字をチェック
//戻り値: 見つかった文字を空白区切りで連結して返す。なければ EmptyStr
//---------------------------------------------------------------------------
UnicodeString check_Surrogates(UnicodeString s)
{
	UnicodeString ret_str;
	int s_len = s.Length();
	int i = 1;
	while(i<=s_len) {
		if (s.IsLeadSurrogate(i)) {
			cat_separator(ret_str, L" ");
			ret_str.cat_sprintf(L"%c", s[i++]);
			if (i<=s_len && s.IsTrailSurrogate(i)) ret_str.cat_sprintf(L"%c", s[i++]);
		}
		else i++;
	}
	return ret_str;
}
//---------------------------------------------------------------------------
//環境依存文字(ローマ数字、囲み文字、単位記号、合成文字など)をチェック
//戻り値: 見つかった文字を空白区切りで連結して返す。なければ EmptyStr
//---------------------------------------------------------------------------
UnicodeString check_EnvDepandChars(UnicodeString s)
{
	int tbl[] = {0x2116, 0x2121,							//№ ℡
				 0x2211, 0x221a, 0x221f,					//∑ √ ∟
				 0x2220, 0x2229, 0x222a, 0x222b, 0x222e,	//∠ ∩ ∪ ∫ ∮
				 0x2235, 0x2252, 0x2261, 0x22a5, 0x22bf};	//∵ ≒ ≡ ⊥ ⊿
	int n = sizeof(tbl)/sizeof(tbl[0]);

	UnicodeString ret_str;
	for (int i=1; i<=s.Length(); i++) {
		int c = (unsigned int)s[i];
		bool found = false;
		for (int j=0; j<n && !found; j++) found = (tbl[j]==c);
		if (found ||
			(c>=0x2150 && c<=0x218f) || (c>=0x2194 && c<=0x219f) || (c>=0x2460 && c<=0x24ef) ||
			(c>=0x2600 && c<=0x266f) || (c>=0x3220 && c<=0x324f) || (c>=0x3280 && c<=0x33ff))
		{
			cat_separator(ret_str, L" ");
			ret_str.cat_sprintf(L"%c", s[i]);
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//標準化されたレーベンシュタイン距離を取得
//  最大文字数=256
//戻り値: 0～1000
//---------------------------------------------------------------------------
int get_NrmLevenshteinDistance(UnicodeString s1, UnicodeString s2,
	bool ig_case,	//大小文字を無視	(default = false)
	bool ig_num,	//数字部分を無視	(default = false)
	bool ig_fh)		//全角/半角を無視	(default = false)
{
	if (s1.IsEmpty() || s2.IsEmpty()) return SameStr(s1, s2)? 0 : 1000;

	if (ig_case) {
		s1 = s1.UpperCase();
		s2 = s2.UpperCase();
	}

	if (ig_num) {
		s1 = TRegEx::Replace(s1, L"\\d", EmptyStr);
		s2 = TRegEx::Replace(s2, L"\\d", EmptyStr);
	}

	if (ig_fh) {
		s1 = to_FullWidth(s1);
		s2 = to_FullWidth(s2);
	}
	if (s1.IsEmpty() || s2.IsEmpty()) return SameStr(s1, s2)? 0 : 1000;

	int len1 = std::min(s1.Length(), 256);
	int len2 = std::min(s2.Length(), 256);

	std::vector< std::vector<int> > d(len1 + 1, std::vector<int>(len2 + 1));

	for (int i=0; i<=len1; i++) d[i][0] = i;
	for (int i=0; i<=len2; i++) d[0][i] = i;

	for (int i=1; i<=len1; i++) {
		for (int j=1; j<=len2; j++) {
			int cost = (s1[i]==s2[j])? 0 : 1;
			int a = d[i - 1][j] + 1;
			int b = d[i][j - 1] + 1;
			int c = d[i - 1][j - 1] + cost;
			d[i][j] = (a>b)? std::min(b, c) : std::min(a, c);
		}
	}

	return (int)(1000.0 * d[len1][len2] / (std::max(len1, len2)));
}

//---------------------------------------------------------------------------
UnicodeString get_JsonValStr(TJSONValue *val)
{
	if (!val) return L"null";

	return
		val->ClassNameIs(L"TJSONTrue")  ? UnicodeString(L"true") :
		val->ClassNameIs(L"TJSONFalse") ? UnicodeString(L"false") :
		val->ClassNameIs(L"TJSONNull")  ? UnicodeString(L"null") :
		val->ClassNameIs(L"TJSONString")? (L"\"" + val->Value() + L"\"") : val->Value();
}

//---------------------------------------------------------------------------
//JSON文字列の整形
//---------------------------------------------------------------------------
void format_Json(TJSONValue *val, TStringList *lst, int lvl)
{
	if (!val || !lst) return;
	if (lvl<0) lvl = 0;

	UnicodeString ind_str = StringOfChar(L'\t', lvl + 1);
	if (val->ClassNameIs(L"TJSONObject")) {
		TJSONObject* obj = dynamic_cast<TJSONObject*>(val);
		if (obj) {
			if (lvl==0) lst->Add(L"{");
			for (int i=0; i<obj->Count; i++) {
				TJSONPair* pair = obj->Pairs[i];
				if (!pair || !pair->JsonString) continue;
				TJSONValue *pair_val = pair->JsonValue;
				UnicodeString lbuf = ind_str + L"\"" + pair->JsonString->Value() + L"\": ";
				UnicodeString dlmt = (i<(obj->Count-1))? L"," : L"";
				bool is_ary = pair_val && pair_val->ClassNameIs(L"TJSONArray");
				if (pair_val && (pair_val->ClassNameIs(L"TJSONObject") || is_ary)) {
					lst->Add(lbuf + (is_ary? L"[" : L"{"));
					format_Json(pair_val, lst, lvl + 1);
					lst->Add(ind_str + (is_ary? L"]" : L"}") + dlmt);
				}
				else {
					lst->Add(lbuf + get_JsonValStr(pair_val) + dlmt);
				}
			}
			if (lvl==0) lst->Add(L"}");
		}
	}
	else if (val->ClassNameIs(L"TJSONArray")) {
		TJSONArray* ary = dynamic_cast<TJSONArray*>(val);
		if (ary) {
			if (lvl==0) lst->Add(L"[");
			for (int i=0; i<ary->Count; i++) {
				TJSONValue *itm = ary->Items[i];
				UnicodeString dlmt = (i<(ary->Count-1))? L"," : L"";
				if (!itm) {
					lst->Add(ind_str + L"null" + dlmt);
					continue;
				}
				bool is_ary = itm->ClassNameIs(L"TJSONArray");
				if (itm->ClassNameIs(L"TJSONObject") || itm->ClassNameIs(L"TJSONArray")) {
					lst->Add(ind_str + (is_ary? L"[" : L"{"));
					format_Json(itm, lst, lvl + 1);
					lst->Add(ind_str + (is_ary? L"]" : L"}") + dlmt);
				}
				else {
					lst->Add(ind_str + get_JsonValStr(itm) + dlmt);
				}
			}
			if (lvl==0) lst->Add(L"]");
		}
	}
	else {
		lst->Add(ind_str + L"\"" + val->Value() + L"\": " + get_JsonValStr(val));
	}
}

//---------------------------------------------------------------------------
//#nnnn 形式の値を文字列にデコード
//---------------------------------------------------------------------------
UnicodeString decode_TxtVal(UnicodeString s,
	bool with_q)	//文字列なら引用符で囲む	(default = false)
{
	UnicodeString sbuf;

	bool is_str = false;
	while (!s.IsEmpty()) {
		if (remove_top_s(s, '\'')) {
			sbuf += split_tkn(s, '\'');
			is_str = true;
		}
		else if (remove_top_s(s, L'#')) {
			UnicodeString tmpstr = split_tkn(s, L'\'');
			if (!s.IsEmpty()) s.Insert(L"\'", 1);
			TStringDynArray c_lst = SplitString(tmpstr, L"#");
			UnicodeString tstr;
			for (int j=0; j<c_lst.Length; j++) {
				int c = c_lst[j].ToIntDef(0);
				switch (c) {
				case 0x0d: tstr += L"\\r"; break;
				case 0x0a: tstr += L"\\n"; break;
				default:   tstr += wchar_t(c);
				}
			}
			sbuf += tstr;
			is_str = true;
		}
		else {
			sbuf += s;
			break;
		}
	}

	if (is_str && with_q) sbuf = L"\'" + sbuf + L"\'";
	return sbuf;
}

//---------------------------------------------------------------------------
//.dfm ファイル内の文字をデコード
//---------------------------------------------------------------------------
UnicodeString conv_DfmText(UnicodeString s)
{
	UnicodeString lbuf = s;
	if (lbuf.Pos(L'=')) {
		UnicodeString nbuf = split_tkn(lbuf, L'=') + L"= ";
		lbuf = TrimLeft(lbuf);
		if (starts_tchs(L"\'#", lbuf)) {
			s = nbuf + decode_TxtVal(lbuf, true);
		}
	}
	else {
		lbuf = TrimLeft(lbuf);
		if (starts_tchs(L"\'#", lbuf)) {
			UnicodeString end_s = remove_end_s(lbuf, L')')? L")" : L"";
			s = StringOfChar(L' ', s.Length() - TrimLeft(s).Length()) + decode_TxtVal(lbuf, true) + end_s;
		}
	}
	return s;
}
//---------------------------------------------------------------------------
void conv_DfmText(TStringList *txt_lst)
{
	if (!txt_lst) return;

	for (int i=0; i<txt_lst->Count; i++) txt_lst->Strings[i] = conv_DfmText(txt_lst->Strings[i]);
}

//---------------------------------------------------------------------------
//インデックスからメニュー用アクセラレータ文字列を作成
//---------------------------------------------------------------------------
UnicodeString make_MenuAccStr(
	int idx, 		//インデックス番号
	bool alp_sw)	//true = A～Zを使用	(default = false : 1～9,0 のみ)
{
	UnicodeString ret_str;
	if (idx<0)
		ret_str = L"   ";
	else if (idx<10)
		ret_str.sprintf(L"&%u: ", (idx + 1)%10);
	else if (alp_sw && idx<36)
		ret_str.sprintf(L"&%c: ", (char)('A' + (idx - 10)));
	else
		ret_str = L"   ";
	return ret_str;
}

//---------------------------------------------------------------------------
//次のアルファベット文字列を取得
//---------------------------------------------------------------------------
UnicodeString get_NextAlStr(UnicodeString s)
{
	if (s.IsEmpty()) return EmptyStr;

	bool lo_sw = (s[s.Length()]>='a');
	s = s.UpperCase();

	bool c_flag = true;
	for (int i=s.Length(); i>=1 && c_flag; i--) {
		if (s[i]<'Z') {
			s[i] += 1;
			c_flag = false;
		}
		else {
			s[i] = 'A';
			c_flag = true;
		}
	}
	if (c_flag) s.Insert(L"A", 1);

	if (lo_sw) s = s.LowerCase();

	return s;
}

//---------------------------------------------------------------------------
//文字列を TDateTime に変換
//！変換できない場合例外を送出
//---------------------------------------------------------------------------
TDateTime str_to_DateTime(
	UnicodeString ts,
	bool sw_dt)			//数字を日付に変換	(default = false)
{
	TMatch mt = TRegEx::Match(ts, L"^(\\d{4})[-/](\\d{2})[-/](\\d{2})(?:\\s(\\d{2}):(\\d{2}):(\\d{2}))?\\b");
	if (mt.Success && (mt.Groups.Count==4 || mt.Groups.Count==7)) {
		unsigned short y = mt.Groups.Item[1].Value.ToIntDef(0);
		unsigned short m = mt.Groups.Item[2].Value.ToIntDef(0);
		unsigned short d = mt.Groups.Item[3].Value.ToIntDef(0);
		if (mt.Groups.Count==4) {
			return TDateTime(y, m, d);
		}
		else {
			unsigned short h = mt.Groups.Item[4].Value.ToIntDef(0);
			unsigned short n = mt.Groups.Item[5].Value.ToIntDef(0);
			unsigned short s = mt.Groups.Item[6].Value.ToIntDef(0);
			return TDateTime(y, m, d, h, n, s, 0);
		}
	}

	mt = TRegEx::Match(ts, L"^(\\d{2}):(\\d{2})(?::(\\d{2}))?\\b");
	if (mt.Success && (mt.Groups.Count==3 || mt.Groups.Count==4)) {
		unsigned short h = mt.Groups.Item[1].Value.ToIntDef(0);
		unsigned short n = mt.Groups.Item[2].Value.ToIntDef(0);
		if (mt.Groups.Count==3) {
			return TDateTime(h, n, 0, 0);
		}
		else {
			unsigned short s = mt.Groups.Item[3].Value.ToIntDef(0);
			return TDateTime(h, n, s, 0);
		}
	}

	if (sw_dt && TRegEx::IsMatch(ts, L"^\\d+$")) {
		return TDate(ts.ToIntDef(0));
	}
	else {
		return TDateTime(ts);
	}
}
//---------------------------------------------------------------------------
