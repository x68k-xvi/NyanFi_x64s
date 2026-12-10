//----------------------------------------------------------------------//
// HTML→テキスト変換処理クラス											//
// Markdown記法にも対応													//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "htmconv.h"
#include <vector>

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
// HtmConv クラス
//---------------------------------------------------------------------------
HtmConv::HtmConv()
	: HtmBufOwner(std::make_unique<TStringList>()),
	  TxtBufOwner(std::make_unique<TStringList>()),
	  HtmBuf(HtmBufOwner.get()),
	  TxtBuf(TxtBufOwner.get())
{
	CodePage = 65001;

	ToMarkdown	 = false;
	InsHdrInf	 = false;
	InsHrSection = InsHrArticle = InsHrNav = false;

	LineWidth	 = DEF_LINE_WIDTH;
}

//---------------------------------------------------------------------------
HtmConv::~HtmConv() = default;

//---------------------------------------------------------------------------
//URLを絶対パスに変換
//---------------------------------------------------------------------------
UnicodeString HtmConv::ToAbsUrl(UnicodeString url)
{
	if (!url.IsEmpty()) {
		if (!Scheme.IsEmpty() && TRegEx::IsMatch(url, L"^//[^/]")) {
			url.Insert(Scheme, 1);
		}
		else if (!TopLevel.IsEmpty() && TRegEx::IsMatch(url, L"^/[^/]")) {
			url.Insert(TopLevel, 1);
		}
		else if (!BaseUrl.IsEmpty() && is_rel_url(url)) {
			url.Insert(BaseUrl, 1);
		}
	}
	return url;
}

//---------------------------------------------------------------------------
//ファイル名を相対パスから絶対パスへ変換
// ドライブ名が指定されていたら、変換せずにそのまま返す
//---------------------------------------------------------------------------
UnicodeString HtmConv::rel_to_abs(
	UnicodeString fnam,		//変換対象ファイル名
	UnicodeString rnam)		//基準ファイル名
{
	if (fnam.IsEmpty() || !ExtractFileDrive(fnam).IsEmpty()) return fnam;

	UnicodeString dnam = ExtractFileDir(rnam);
	if (dnam.IsEmpty()) return fnam;

	for (;;) {
		if (!StartsStr(L"..\\", fnam)) break;
		int p = pos_r(L"\\", dnam); if (p==0) break;
		dnam = dnam.SubString(1, p - 1);
		fnam.Delete(1, 3);
	}

	return IncludeTrailingPathDelimiter(dnam) + fnam;
}

//---------------------------------------------------------------------------
//整数を a～z による表記に変換
//  a～z, aa～az, ba～bz...
//---------------------------------------------------------------------------
UnicodeString HtmConv::int_to_alpha(int n)
{
	UnicodeString ret_str;
	if (n<=0) {
		ret_str = L"0";
	}
	else {
		while (n>0) {
			n--;
			ret_str.Insert((WideChar)(L'a' + n%26), 1);
			n /= 26;
		}
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//整数(1～999)をローマ数字(小文字)に変換
//---------------------------------------------------------------------------
UnicodeString HtmConv::int_to_roman(int n)
{
	UnicodeString ret_str;
	//100の位
	int rn = (n/100)%10;
	if (rn>0) {
		switch (rn) {
		case 1: case 2: case 3:
			ret_str += StringOfChar(L'c', rn); break;
		case 4: ret_str += L"cd"; break;
		case 5: ret_str += L"d";  break;
		case 6: case 7: case 8:
			ret_str.cat_sprintf(L"d%s", StringOfChar(L'c', rn - 5).c_str()); break;
		case 9: ret_str += L"cm"; break;
		}
	}

	//10の位
	rn = (n/10)%10;
	if (rn>0) {
		switch (rn) {
		case 1: case 2: case 3:
			ret_str += StringOfChar(L'x', rn); break;
		case 4: ret_str += L"xl"; break;
		case 5: ret_str += L"l";  break;
		case 6: case 7: case 8:
			ret_str.cat_sprintf(L"l%s", StringOfChar(L'x', rn - 5).c_str()); break;
		case 9: ret_str += L"xc"; break;
		}
	}

	//1の位
	rn = n%10;
	switch (rn) {
	case 1: case 2: case 3:
		ret_str += StringOfChar(L'i', rn); break;
	case 4: ret_str += L"iv"; break;
	case 5: ret_str += L"v";  break;
	case 6: case 7: case 8:
		ret_str.cat_sprintf(L"v%s", StringOfChar(L'i', rn - 5).c_str()); break;
	case 9: ret_str += L"ix"; break;
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//指定文字列で囲まれた部分を削除
//---------------------------------------------------------------------------
void HtmConv::del_tag_block(TStringList *lst,
	const _TCHAR *start_wd,	//開始文字列
	const _TCHAR *end_wd)		//終了文字列
{
	bool flag = false;
	int i = 0;
	while (i<lst->Count) {
		UnicodeString s = lst->Strings[i];
		if (!flag) {
			if (StartsText(start_wd, s)) {
				flag = !ContainsText(s, end_wd);
				lst->Delete(i);
			}
			else {
				i++;
			}
		}
		else {
			flag = !ContainsText(s, end_wd);
			lst->Delete(i);
		}
	}
}

//---------------------------------------------------------------------------
//指定属性のブロックを削除
//---------------------------------------------------------------------------
void HtmConv::DelAtrBlock(TStringList *lst, UnicodeString anam, UnicodeString aval)
{
	if (!lst) return;

	UnicodeString tag;
	bool del_sw = false;
	int t_level = 0;
	int i = 0;
	while (i<lst->Count) {
		UnicodeString s = lst->Strings[i];
		if (!del_sw) {
			UnicodeString tnam = GetTag(s);
			if (contained_wd_i(L"DIV|SECTION|ARTICLE|NAV|TABLE|UL|OL|DL", tnam)) {
				if (SameStr(GetTagAtr(s, tnam, anam.c_str()), aval)) {
					tag = tnam;
					t_level = 1;
					del_sw = true;
				}
			}
		}
		else {
			UnicodeString tnam = GetTag(s);
			if (StartsStr(L"/", tnam)) {
				tnam.Delete(1, 1);
				if (SameText(tag, tnam)) t_level--;
			}
			else {
				if (SameText(tag, tnam)) t_level++;
			}
		}

		if (del_sw) {
			lst->Delete(i);
			if (t_level==0) del_sw = false;
		}
		else {
			i++;
		}
	}
}

//---------------------------------------------------------------------------
//タグ名を取得
//---------------------------------------------------------------------------
UnicodeString HtmConv::GetTag(UnicodeString s)
{
	UnicodeString ret_str;
	if (s.IsEmpty()) return ret_str;

	int flag = 0;
	for (int i=1; i<=s.Length(); i++) {
		WideChar c = s[i];
		switch (flag) {
		case 0:
			flag = (c!=L'<')? -1 : 1;
			break;
		case 1:
			if (c==L'>' || c==L' ')
				flag = -1;
			else
				ret_str += UpperCase(c);
			break;
		}
		if (flag==-1) break;
	}
	return ret_str;
}

//---------------------------------------------------------------------------
//要素から指定した属性の値を取得
//---------------------------------------------------------------------------
UnicodeString HtmConv::GetTagAtr(UnicodeString s,
	UnicodeString t,	//タグ名
	const _TCHAR *a)	//属性名
{
	if (s.IsEmpty()) return EmptyStr;

	UnicodeString retstr, tag, atr, vstr;
	int flag = 0;
	bool qflag;

	for (int i=1; i<=s.Length(); i++) {
		WideChar c = s[i];
		switch (flag) {
		case 0:
			if (c==L'<') {
				tag  = EmptyStr;
				flag = 1;
			}
			break;
		case 1:
			if (c==L'>') {
				flag = 0;
			}
			else if (c==L' ') {	//タグ確定
				tag  = tag.Trim();
				atr  = EmptyStr;
				flag = 2;
			}
			else {
				tag.cat_sprintf(L"%c", c);
			}
			break;
		case 2:
			if (c==L'=') {		//属性名確定
				atr  = atr.Trim();
				flag = 3;
			}
			else if (c==L' ') {
				atr = EmptyStr;
			}
			else if (c==L'>') {
				flag = 0;
			}
			else {
				atr.cat_sprintf(L"%c", c);
			}
			break;
		case 3:
			if (c==L'>') {
				flag = 0;
			}
			else if (c!=L' ') {	//属性値開始
				qflag = (c==L'\"');
				if (qflag) vstr = EmptyStr; else vstr = c;
				flag = 4;
			}
			break;
		case 4:
			if ((qflag && c==L'\"') || (!qflag && (c==L' ' || c==L'>'))) {
				if (SameText(tag, t) && SameText(atr, a)) {
					retstr = vstr;
					flag   = -1;	//属性値確定!
				}
				else {
					atr = EmptyStr;
					if (c==L'>') flag = 0; else flag = 2;
				}
			}
			else {
				vstr.cat_sprintf(L"%c", c);
			}
			break;
		}

		if (flag==-1) break;
	}

	return retstr;
}

//---------------------------------------------------------------------------
//実体参照の解決
//---------------------------------------------------------------------------
UnicodeString HtmConv::RefEntity(UnicodeString s)
{
	if (!ContainsStr(s, L"&")) return s;

	//文字実体参照から数値文字参照に一旦変換
	s = ChEntRef_to_NumChRef(s);

	//非ユニコードの場合、適当な文字に変換
	if (CodePage!=1200 && CodePage!=1201 && CodePage!=65000 && CodePage!=65001) {
		auto ent_lst = std::make_unique<TStringList>();
		ent_lst->Text =
			L"&#160;\t \n"		//&nbsp;
			L"&#169;\t(c)\n"		//&copy;
			L"&#174;\t(R)\n"		//&reg;
			L"&#8194;\t \n"		//&ensp;
			L"&#8195;\t　\n"		//&emsp;
			L"&#8211;\t-\n"		//&ndash;
			L"&#8212;\t－\n";	//&mdash;
		s = replace_str_by_list(s, ent_lst.get());
	}

	//数値文字参照を解決
	if (ContainsStr(s, L"&")) {
		int stt = 0;
		int p = 1;
		int p0;
		while (p<=s.Length()) {
			if (s[p]==L'&') {
				stt = 1;
				p++;
			}
			else {
				switch (stt) {
				case 1:
					if (s[p]==L'#') {
						p0 = p + 1;
						stt = 2;
					}
					else {
						stt = 0;
					}
					p++;
					break;
				case 2:
					if (s[p]==L';') {
						int cn = s.SubString(p0, p - p0).ToIntDef(0);
						p0 -= 2;
						s.Delete(p0, p - p0 + 1);
						if (ToMarkdown && (cn==60 || cn==62))
							s.Insert((cn==60)? L"&lt;" : L"&gt;", p0);
						else if (cn>=32 && cn<65535)
							s.Insert((WideChar)cn, p0);
						else
							s.Insert(L"?", p0);
						p = p0 + 1;
						stt = 0;
					}
					else {
						p++;
					}
					break;
				default:
					p++;
				}
			}
		}
	}

	s = ReplaceStr(s, L"&amp;", L"&");

	return s;
}

//---------------------------------------------------------------------------
//TxtLineBuf を TxtBuf へ
//---------------------------------------------------------------------------
void HtmConv::FlushText(UnicodeString s)
{
	if (s.IsEmpty()) s = TxtLineBuf;
	if (s.IsEmpty()) return;

	if (!Skip) {
		if (!fXMP) s = RefEntity(s);

		if (s.IsEmpty()) {
			TxtBuf->Add(EmptyStr);
		}
		else {
			if (!fPRE && !fXMP && ToMarkdown) {
				//改行(半角スペース×2)を付加
				if (!TRegEx::IsMatch(s, NO_CRSPC_PTN)) s += L"  ";
			}
			//引用
			if (BQ_level>0) s = StringOfChar(L'>', BQ_level) + s;
			TxtBuf->Add(s);
		}
	}

	TxtLineBuf = EmptyStr;
}

//---------------------------------------------------------------------------
//罫線を追加
//---------------------------------------------------------------------------
void HtmConv::AddHR()
{
	UnicodeString s;
	int line_width = std::max(LineWidth, 1);
	if (ToMarkdown) {
		s = StringOfChar(L'-', line_width);
	}
	else {
		s = StringOfChar(L'─', std::max(line_width/2, 1));
	}
	TxtBuf->Add(s);
}

//---------------------------------------------------------------------------
//変換処理
//---------------------------------------------------------------------------
void HtmConv::Convert()
{
	TxtBuf->Clear();
	Title = Description = Keywords = EmptyStr;
	BaseUrl = TopLevel = Scheme = EmptyStr;

	if (ToMarkdown) {
		HeaderStr = L"# ;## ;### ;#### ;##### ;###### ";
		UlMarkStr = L"- ";
	}
	else {
		UlMarkStr = L"・";
	}

	auto lst = std::make_unique<TStringList>();
	TStringList *tmp_buf = lst.get();

	//------------------------------
	//タグを行毎に分解
	//------------------------------
	for (int i=0; i<HtmBuf->Count; i++) {
		UnicodeString s = HtmBuf->Strings[i];
		if (!s.IsEmpty()) {
			for (;;) {
				int p0 = s.Pos(L'<');
				int p1 = s.Pos(L'>');
				if (p0>1) {
					int n = (p1>0)? ((p0<p1)? p0 - 1 : p1) : p0 - 1;
					tmp_buf->Add(s.SubString(1, n));
					s.Delete(1, n);
				}
				else if (p1>0) {
					tmp_buf->Add(s.SubString(1, p1));
					s.Delete(1, p1);
				}
				else break;
			}
			if (!s.IsEmpty()) tmp_buf->Add(s);
		}
		tmp_buf->Add(L"</>");	//改行マーク
	}

	//------------------------------
	//コメント部分を削除
	//------------------------------
	del_tag_block(tmp_buf, L"<!--", L"-->");

	//------------------------------
	//script、sytle 部分を削除
	//コメントアウトされていない場合の対策
	//------------------------------
	del_tag_block(tmp_buf, L"<SCRIPT", 	 L"</SCRIPT>");
	del_tag_block(tmp_buf, L"<NOSCRIPT",  L"</NOSCRIPT>");
	del_tag_block(tmp_buf, L"<STYLE",	 L"</STYLE>");

	//php 部分を削除
	del_tag_block(tmp_buf, L"<?PHP",	 L"?>");

	//------------------------------
	//行分断されているタグを連結
	//------------------------------
	int i = 0;
	bool flag = false;
	while (i<tmp_buf->Count) {
		UnicodeString s = tmp_buf->Strings[i];
		if (!flag) {
			flag = (StartsStr(L'<', s) && !EndsStr(L'>', s));
			i++;
		}
		else {
			if (SameStr(s, L"</>")) {
				tmp_buf->Delete(i);
			}
			else {
				if (EndsStr(L'>', s)) flag = false;
				tmp_buf->Strings[i - 1] = tmp_buf->Strings[i - 1] + L" " + tmp_buf->Strings[i];
				tmp_buf->Delete(i);
			}
		}
	}

	//------------------------------
	//余分な半角スペースなどを削除
	//------------------------------
	fPRE = fXMP = false;
	i = 0;
	while (i<tmp_buf->Count) {
		UnicodeString s = tmp_buf->Strings[i];
		UnicodeString tag = GetTag(s);
		if (fPRE) {
			if (SameStr(tag, L"/PRE")) fPRE = false;
			i++;
		}
		else if (fXMP) {
			if (SameStr(tag, L"/XMP")) fXMP = false;
			i++;
		}
		else if (!tag.IsEmpty()) {
			if		(SameStr(tag, L"PRE")) fPRE = true;
			else if (SameStr(tag, L"XMP")) fXMP = true;
			tmp_buf->Strings[i++] = Trim(s);
		}
		else {
			//連続した半角スペースを一つに
			s = Trim(s);
			while (ContainsStr(s, L"  ")) s = ReplaceStr(s, L"  ", L" ");
			if (s.IsEmpty()) tmp_buf->Delete(i); else tmp_buf->Strings[i++] = s;
		}
	}

	//指定クラスのブロックを削除
	TStringDynArray cls_lst = SplitString(DelBlkCls, L";");
	for (int i=0; i<cls_lst.Length; i++) DelAtrBlock(tmp_buf, L"class", cls_lst[i]);
	//指定IDのブロックを削除
	TStringDynArray id_lst = SplitString(DelBlkId, L";");
	for (int i=0; i<id_lst.Length; i++)  DelAtrBlock(tmp_buf, L"id", id_lst[i]);
	TStringDynArray hdr_lst = split_strings_semicolon(HeaderStr);

	//------------------------------
	//変換
	//------------------------------
	int  fTITLE   = 0;
	int  DL_level = 0;
	int  LI_level = 0;
	std::vector<int>  LI_No(1);
	std::vector<char> OL_type(1, '1');
	int  fTR    = 0;
	int  fP_al  = 0;
	int  fTABLE = 0;
	bool fRUBY  = false;
	bool fRP	= false;
	bool fRT	= false;
	bool noSPC  = false;

	fPRE = fXMP = false;
	BQ_level = 0;
	Skip = false;

	TxtLineBuf = EmptyStr;
	UnicodeString HrefStr, tmpstr;
	auto tr_list = std::make_unique<TStringList>();
	for (int i=0; i<tmp_buf->Count; i++) {
		UnicodeString lbuf = tmp_buf->Strings[i];
		UnicodeString tag  = GetTag(lbuf);
		if (tag.IsEmpty()) {
			if (fTITLE) {
				Title += lbuf;
			}
			else if (fPRE || fXMP || fRUBY) {
				TxtLineBuf += lbuf;
			}
			else if (!Skip) {
				//半角文字間にスペースを挿入
				do {
					if (TxtLineBuf.IsEmpty() || lbuf.IsEmpty()) break;
					if (EndsStr(L" ", TxtLineBuf) || StartsStr(L" ", lbuf)) break;
					if (noSPC) { noSPC = false; break; }
					if (fRT)   { fRT = false; break; }
					TxtLineBuf += L" ";
				} while (0);
				TxtLineBuf += lbuf;
			}
		}
		else {
			//<P> がブレークされたか？
			if (fP_al>0 && contained_wd_i(L"H1|H2|H3|H4|H5|H6|P|HR|DIV|CENTER|BLOCKQUOTE|TABLE|TR|TH|TD|UL|OL|DL|LI|PRE|XMP", tag)) {
				FlushText();
				fP_al--;
			}

			//インデント文字列
			UnicodeString indent_str;
			int n;
			if (ToMarkdown) {
				n = ((LI_level>0)? LI_level - 1 : 0) + ((DL_level>0)? DL_level - 1 : 0);
				n *= 4;
				indent_str = StringOfChar(L' ', n);
				if (SameStr(tag, L"DD")) indent_str += L":   ";
			}
			else {
				if (SameStr(tag, L"DT"))
					n = (DL_level>0)? LI_level + DL_level - 1 : 0;
				else
					n = LI_level + DL_level;
				n *= 2;
				indent_str = StringOfChar(L' ', n);
			}

			//要素
			if (SameStr(tag, L"/")) {
				if (fPRE || fXMP) {
					UnicodeString s = trim_ex(TxtLineBuf);
					if (s.IsEmpty() && !ToMarkdown) TxtBuf->Add(TxtLineBuf); else FlushText();
				}
			}
			else if (SameStr(tag, L"/XMP")) {
				FlushText();	fXMP = false;
			}
			else if (fXMP) {
				TxtLineBuf += lbuf;
			}
			else if (SameStr(tag, L"P")) {
				FlushText();
				TxtBuf->Add(EmptyStr);
				fP_al++;
			}
			else if (SameStr(tag, L"/P")) {
				FlushText();
				if (fP_al>0) fP_al--;
			}
			else if (SameStr(tag, L"BLOCKQUOTE")) {
				FlushText();
				if (ToMarkdown && BQ_level==0) TxtBuf->Add(EmptyStr);
				BQ_level++;
			}
			else if (SameStr(tag, L"/BLOCKQUOTE")) {
				FlushText();
				DecLevel(BQ_level);
			}
			else if (contained_wd_i(L"BR|BR/|BR /", tag)) {
				if (!TxtLineBuf.IsEmpty()) FlushText(); else TxtBuf->Add(EmptyStr);
				TxtLineBuf += indent_str;
			}
			else if (SameStr(tag, L"PRE")) {
				FlushText();
				if (ToMarkdown) {
					TxtBuf->Add(EmptyStr);
					TxtBuf->Add(L"```");
				}
				fPRE = true;
			}
			else if (SameStr(tag, L"/PRE")) {
				FlushText();
				if (ToMarkdown) {
					TxtBuf->Add(L"```");
					TxtBuf->Add(EmptyStr);
				}
				fPRE = false;
			}
			else if (SameStr(tag, L"XMP")) {
				FlushText();
				fXMP = true;
			}
			else if (contained_wd_i(L"CENTER|/CENTER", tag)) {
				FlushText();
			}
			else if (contained_wd_i(L"DIV|/DIV", tag)) {
				FlushText();
				//指定クラスの前に罫線挿入
				if (SameStr(tag, L"DIV") && !InsHrClass.IsEmpty()) {
					UnicodeString cnam = GetTagAtr(lbuf, tag, L"CLASS");
					if (!cnam.IsEmpty() && ContainsText(L";" + InsHrClass + L";", L";" + cnam + L";")) AddHR();
				}
			}
			else if (contained_wd_i(L"SECTION|/SECTION", tag)) {
				FlushText();	if (SameStr(tag, L"SECTION") && InsHrSection) AddHR();
			}
			else if (contained_wd_i(L"ARTICLE|/ARTICLE", tag)) {
				FlushText();	if (SameStr(tag, L"ARTICLE") && InsHrArticle) AddHR();
			}
			else if (contained_wd_i(L"NAV|/NAV", tag)) {
				FlushText();	if (SameStr(tag, L"NAV") && InsHrNav) AddHR();
			}
			else if (contained_wd_i(L"H1|H2|H3|H4|H5|H6", tag)) {
				FlushText();
				if (TxtBuf->Count>0) TxtBuf->Add(EmptyStr);
				//見出し文字
				int idx = tag.SubString(2, 1).ToIntDef(1) - 1;
				TxtLineBuf = (idx<hdr_lst.Length)? hdr_lst[idx] : EmptyStr;
				noSPC = true;
			}
			else if (contained_wd_i(L"/H1|/H2|/H3|/H4|/H5|/H6", tag)) {
				FlushText();
				if (ToMarkdown) TxtBuf->Add(EmptyStr);
			}
			else if (SameStr(tag, L"HR")) {
				FlushText();  AddHR();
			}
			//箇条書き
			else if (SameStr(tag, L"UL")) {
				FlushText();
				if (LI_level==0 && ToMarkdown) TxtBuf->Add(EmptyStr);
				LI_level++;
				LI_No.resize(LI_level + 1);
				OL_type.resize(LI_level + 1, '1');
				LI_No[LI_level] = -1;
			}
			else if (SameStr(tag, L"OL")) {
				FlushText();
				if (LI_level==0 && ToMarkdown) TxtBuf->Add(EmptyStr);
				LI_level++;
				LI_No.resize(LI_level + 1);
				OL_type.resize(LI_level + 1, '1');
				LI_No[LI_level] = GetTagAtr(lbuf, tag, L"START").ToIntDef(1);
				tmpstr = GetTagAtr(lbuf, tag, L"TYPE");
				if (tmpstr.IsEmpty()) OL_type[LI_level] = '1'; else OL_type[LI_level] = tmpstr[1];
			}
			else if (contained_wd_i(L"/UL|/OL", tag)) {
				FlushText();
				DecLevel(LI_level);
				if (LI_level==0 && ToMarkdown) TxtBuf->Add(EmptyStr);
			}
			else if (SameStr(tag, L"LI")) {
				FlushText();
				if (LI_level>0) {
					//順序付きリスト
					TxtLineBuf += indent_str;
					if (LI_No[LI_level]>0) {
						n = LI_No[LI_level];
						switch (OL_type[LI_level]) {
						case '1': tmpstr = n;			 				break;
						case 'a': tmpstr = int_to_alpha(n); 			break;
						case 'A': tmpstr = int_to_alpha(n).UpperCase(); break;
						case 'i': tmpstr = int_to_roman(n); 			break;
						case 'I': tmpstr = int_to_roman(n).UpperCase(); break;
						}
						tmpstr += L".";
						if (ToMarkdown) tmpstr += L" ";
						TxtLineBuf += tmpstr;
						LI_No[LI_level]++;
					}
					//順序無しリスト
					else {
						TxtLineBuf += UlMarkStr;
					}
					noSPC = true;
				}
			}
			else if (SameStr(tag, L"DL")) {
				FlushText();
				if (DL_level==0 && ToMarkdown) TxtBuf->Add(EmptyStr);
				DL_level++;
			}
			else if (SameStr(tag, L"/DL")) {
				FlushText();
				DecLevel(DL_level);
			}
			else if (SameStr(tag, L"DT")) {
				FlushText();
				TxtLineBuf += indent_str;
			}
			else if (SameStr(tag, L"DD")) {
				if (DL_level>0) {
					FlushText();
					TxtLineBuf += indent_str;
				}
			}
			//テーブル
			else if (SameStr(tag, L"TABLE")) {
				tr_list->Clear();
				FlushText();
				TxtBuf->Add(EmptyStr);
				fTABLE++;
			}
			else if (SameStr(tag, L"/TABLE")) {
				tr_list->Add(TxtLineBuf);
				if (ToMarkdown && tr_list->Count>0) {
					//セル幅を設定
					TStringDynArray wd_lst = split_strings_tab(tr_list->Strings[0]);
					for (int j=0; j<wd_lst.Length; j++) wd_lst[j] = L"0";
					for (int j=0; j<tr_list->Count; j++) {
						TStringDynArray td_lst = split_strings_tab(tr_list->Strings[j]);
						for (int k=0; k<td_lst.Length && k<wd_lst.Length; k++) {
							wd_lst[k] = std::max(str_len_half(RefEntity(Trim(td_lst[k]))), wd_lst[k].ToIntDef(2));
						}
					}
					//行文字列作成
					for (int j=0; j<tr_list->Count; j++) {
						TStringDynArray td_lst = split_strings_tab(tr_list->Strings[j]);
						UnicodeString trbuf;
						for (int k=0; k<td_lst.Length; k++) {
							if (k>0) trbuf += L" ";
							int wd = (k<wd_lst.Length)? wd_lst[k].ToIntDef(2) : str_len_half(td_lst[k]);
							trbuf += align_l_str(Trim(td_lst[k]), wd + 2);	//***
						}
						tr_list->Strings[j] = trbuf;
					}
					//上下罫線を挿入
					UnicodeString hrstr;
					for (int j=0; j<wd_lst.Length; j++) {
						if (j>0) hrstr += L" ";
						hrstr += StringOfChar(L'-', wd_lst[j].ToIntDef(2) + 2);	//***
					}
					tr_list->Insert(0, hrstr);
					tr_list->Add(hrstr);
				}
				for (int j=0; j<tr_list->Count; j++) FlushText(tr_list->Strings[j]);
				if (fTABLE>0) fTABLE--;
			}
			else if (contained_wd_i(L"CAPTION|/CAPTION", tag)) {
				FlushText();
			}
			else if (contained_wd_i(L"TD|TH", tag)) {
				if (fTR>0) fTR = 0; else TxtLineBuf += L"\t";
			}
			else if (SameStr(tag, L"TR")) {
				if (!TxtLineBuf.IsEmpty()) {
					tr_list->Add(TxtLineBuf);
					TxtLineBuf = EmptyStr;
				}
				fTR = 1;
			}
			//ルビ
			else if (SameStr(tag, L"RUBY")) {
				fRUBY = true;
				fRP   = fRT = false;
			}
			else if (SameStr(tag, L"/RUBY")) {
				fRUBY = false;
			}
			else if (SameStr(tag, L"RP")) {
				fRP   = true;
			}
			else if (SameStr(tag, L"RT")) {
				fRT = true;
				if (!fRP) TxtLineBuf += L"(";
			}
			else if (SameStr(tag, L"/RT")) {
				if (!fRP) TxtLineBuf += L")";
			}
			//リンク
			else if (SameStr(tag, L"A")) {
				HrefStr = ToAbsUrl(GetTagAtr(lbuf, tag, L"HREF"));
				if (is_rel_url(HrefStr) && !FileName.IsEmpty()) {
					UnicodeString fnam = ReplaceStr(get_tkn(HrefStr, L'#'), L"/", L"\\");
					UnicodeString anam = get_tkn_r(HrefStr, L'#');
					fnam = rel_to_abs(fnam, FileName);
					if (FileExists(fnam)) {
						HrefStr.sprintf(L"file:///%s", ReplaceStr(fnam, L"\\", L"/").c_str());
						if (!anam.IsEmpty()) HrefStr.cat_sprintf(L"#%s", anam.c_str());
					}
				}
				if (ToMarkdown && !HrefStr.IsEmpty()) TxtLineBuf += L"[";
				noSPC = true;
			}
			else if (SameStr(tag, L"/A")) {
				if (!HrefStr.IsEmpty()) {
					if (ToMarkdown)
						TxtLineBuf.cat_sprintf(L"](%s)", HrefStr.c_str());
					else
						TxtLineBuf.cat_sprintf(L"（%s）", HrefStr.c_str());
				}
				HrefStr = EmptyStr;
			}

			else if (SameStr(tag, L"HEAD")) {
				Skip = true;
			}
			else if (contained_wd_i(L"/HEAD|BODY", tag)) {
				Skip   = false;
				fTITLE = 0;
			}
			else if (SameStr(tag, L"TITLE")) {
				fTITLE ++;
			}
			else if (SameStr(tag, L"/TITLE")) {
				fTITLE = 0;
			}
			else if (SameStr(tag, L"BASE")) {
				tmpstr = GetTagAtr(lbuf, tag, L"HREF");
				if (!tmpstr.IsEmpty()) {
					if (!EndsStr(L"/", tmpstr)) tmpstr += L"/";
					BaseUrl  = tmpstr;
					TopLevel = TRegEx::Replace(BaseUrl, L"(^https?://[\\w\\.\\-]+)(/.*)*", L"$1");
					Scheme   = get_tkn(TopLevel, L"//");
				}
			}
			else if (SameStr(tag, L"META")) {
				UnicodeString mnam = GetTagAtr(lbuf, tag, L"NAME");
				UnicodeString cont = GetTagAtr(lbuf, tag, L"CONTENT");
				if 		(SameText(mnam, L"description"))	Description = cont;
				else if (SameText(mnam, L"Keywords"))	Keywords	= cont;
			}

			//Markdown の場合のみ
			else if (ToMarkdown) {
				if (contained_wd_i(L"B|/B|STRONG|/STRONG", tag)) {
					TxtLineBuf += L"**";
					noSPC = true;
				}
				else if (contained_wd_i(L"I|/I|EM|/EM", tag)) {
					TxtLineBuf += L"*";
					noSPC = true;
				}
				else if (contained_wd_i(L"S|/S|DEL|/DEL", tag)) {
					TxtLineBuf += L"~~";
					noSPC = true;
				}
				//画像
				else if (SameStr(tag, L"IMG")) {
					UnicodeString alt_str = def_if_empty(GetTagAtr(lbuf, tag, L"ALT"), L"画像");
					UnicodeString src_str = ToAbsUrl(GetTagAtr(lbuf, tag, L"SRC"));
					TxtLineBuf.cat_sprintf(L"![%s](%s)", alt_str.c_str(), src_str.c_str());
				}
			}
		}
	}
	FlushText();

	//先頭空行の削除、連続空行の制限
	i = 0;
	int blkln = 0;
	while (i<TxtBuf->Count) {
		if (TxtBuf->Strings[i].IsEmpty()) {
			blkln++;
			if (blkln>DEF_BLANK_LN_LIMIT) {
				TxtBuf->Delete(i);
			}
			else if (ToMarkdown && blkln>1 && i>0 && i<TxtBuf->Count-1) {
				if (TRegEx::IsMatch(TxtBuf->Strings[i + 1], NO_CRSPC_PTN)) {
					if (TxtBuf->Strings[i - 1].IsEmpty()) TxtBuf->Delete(i); else i++;
				}
				else {
					TxtBuf->Strings[i++] = L"<br>";
				}
			}
			else {
				i++;
			}
		}
		else {
			blkln = 0;
			i++;
		}
	}

	//ヘッダ内容を挿入
	if (InsHdrInf) {
		int top = 0;
		if (!Description.IsEmpty()) {
			TxtBuf->Insert(0, L"Description : " + Description);
			top++;
		}
		if (!Title.IsEmpty()) {
			Title = RefEntity(Title);
			TxtBuf->Insert(0, L"Title : " + Title);
			top++;
		}
		if (top>0) TxtBuf->Insert(top, StringOfChar(L'─', std::max(LineWidth/2, 1)));
	}
}
//---------------------------------------------------------------------------
