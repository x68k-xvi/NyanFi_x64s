//----------------------------------------------------------------------//
// HTML→テキスト変換処理クラス											//
// Markdown記法にも対応													//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "htmconv.h"
#include <vector>
#include <string>
#include <shlwapi.h>
#include <limits>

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
	Skip = PendingSpace = fPRE = fXMP = false;
	InlineStart = 0;
	BQ_level = 0;
	CodeFenceLine = -1;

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
bool HtmConv::is_rel_url(const UnicodeString &s)
{
	if (s.IsEmpty()) return false;
	for (int i=1; i<=s.Length(); i++) {
		WideChar c = s[i];
		if (c==L':') return i==1;
		bool alpha = (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');
		if (!alpha && (i==1 || !((c>=L'0' && c<=L'9') || c==L'+' || c==L'-' || c==L'.'))) break;
	}
	return true;
}

UnicodeString HtmConv::ToAbsUrl(UnicodeString url)
{
	if (url.IsEmpty() || !is_rel_url(url) || BaseUrl.IsEmpty()) return url;
	DWORD size = 256;
	std::vector<wchar_t> buffer(size);
	HRESULT result = UrlCombineW(BaseUrl.c_str(), url.c_str(), buffer.data(), &size, 0);
	if (result==E_POINTER) {
		buffer.resize(size);
		result = UrlCombineW(BaseUrl.c_str(), url.c_str(), buffer.data(), &size, 0);
	}
	return SUCCEEDED(result)? UnicodeString(buffer.data()) : url;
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

namespace {
bool html_space(WideChar c)
{
	return c==L' ' || c==L'\t' || c==L'\r' || c==L'\n' || c==L'\f';
}

bool html_alpha(WideChar c)
{
	return (c>=L'a' && c<=L'z') || (c>=L'A' && c<=L'Z');
}

bool has_html_class(const UnicodeString &classes, const UnicodeString &name)
{
	if (name.IsEmpty()) return false;
	for (int i=1; i<=classes.Length();) {
		while (i<=classes.Length() && html_space(classes[i])) i++;
		int start = i;
		while (i<=classes.Length() && !html_space(classes[i])) i++;
		if (SameStr(classes.SubString(start, i - start), name)) return true;
	}
	return false;
}
}

//---------------------------------------------------------------------------
//引用符内の >、行をまたぐタグ、コメント、raw text を考慮して分解する。
//文字列の先頭削除や、トークンリストの途中削除を行わない。
//---------------------------------------------------------------------------
void HtmConv::Tokenize(TStringList *tokens)
{
	UnicodeString source = HtmBuf->Text;
	const int length = source.Length();
	UnicodeString raw_tag;
	int start = 1, p = 1;
	auto emit_text = [&](int first, int last) {
		int begin = first;
		for (int j=first; j<last; j++) {
			if (source[j]!=L'\r' && source[j]!=L'\n') continue;
			if (j>begin) tokens->AddObject(source.SubString(begin, j - begin), reinterpret_cast<TObject*>(1));
			if (source[j]==L'\r' && j+1<last && source[j+1]==L'\n') j++;
			tokens->Add(L"</>");
			begin = j + 1;
		}
		if (begin<last) tokens->AddObject(source.SubString(begin, last - begin), reinterpret_cast<TObject*>(1));
	};
	while (p<=length) {
		if (source[p]!=L'<') { p++; continue; }
		if (!raw_tag.IsEmpty()) {
			//raw text 内の引用符や比較演算子はタグの解析状態に影響させない。
			int n = raw_tag.Length();
			if (p+n+2>length || source[p+1]!=L'/' ||
				!SameText(source.SubString(p+2, n), raw_tag) ||
				(!html_space(source[p+n+2]) && source[p+n+2]!=L'>')) { p++; continue; }
		}
		else if (source.SubString(p, 4)==L"<!--") {
			emit_text(start, p);
			p += 4;
			while (p<=length && source.SubString(p, 3)!=L"-->") p++;
			p = std::min(p + 3, length + 1);
			start = p;
			continue;
		}
		else if (source.SubString(p, 2)==L"<?") {
			emit_text(start, p);
			p += 2;
			while (p<=length && source.SubString(p, 2)!=L"?>") p++;
			p = std::min(p + 2, length + 1);
			start = p;
			continue;
		}
		else if (p==length || (!html_alpha(source[p+1]) && source[p+1]!=L'!' &&
			!(source[p+1]==L'/' && p+2<=length && html_alpha(source[p+2])))) { p++; continue; }
		int end = p + 1;
		WideChar quote = 0;
		for (; end<=length; end++) {
			WideChar c = source[end];
			if (quote) { if (c==quote) quote = 0; }
			else if (c==L'\'' || c==L'"') quote = c;
			else if (c==L'>') break;
		}
		if (end>length) break; //未完の通常タグはテキストとして残す。
		UnicodeString token = source.SubString(p, end - p + 1);
		UnicodeString tag = GetTag(token);
		if (!raw_tag.IsEmpty()) {
			if (contained_wd_i(L"XMP|TITLE|TEXTAREA", raw_tag)) {
				emit_text(start, p);
				tokens->Add(token);
			}
			raw_tag = EmptyStr;
		}
		else {
			emit_text(start, p);
			if (contained_wd_i(L"SCRIPT|STYLE|NOSCRIPT", tag)) raw_tag = tag;
			else {
				tokens->Add(token);
				if (contained_wd_i(L"XMP|TITLE|TEXTAREA", tag)) raw_tag = tag;
			}
		}
		p = end + 1;
		start = p;
	}
	if (raw_tag.IsEmpty() || contained_wd_i(L"XMP|TITLE|TEXTAREA", raw_tag)) emit_text(start, length + 1);
}

//---------------------------------------------------------------------------
//空の強調要素はMarkdown記号を出さない。内部の空白やbrはそのまま残す。
//テキストと画像の出現数で内容の有無を判定し、入れ子の空要素にも対応する。
//---------------------------------------------------------------------------
void HtmConv::RemoveEmptyEmphasis(TStringList *tokens)
{
	struct Frame {
		UnicodeString Tag;
		int Index;
		std::size_t Content;
	};
	std::vector<Frame> frames;
	std::size_t content = 0;
	bool pre = false;
	for (int i=0; i<tokens->Count; i++) {
		UnicodeString text = tokens->Strings[i];
		if (tokens->Objects[i]) {
			if (!frames.empty()) {
				UnicodeString decoded = RefEntity(text);
				for (int j=1; j<=decoded.Length(); j++) {
					if (!html_space(decoded[j]) && decoded[j]!=0x00a0) { content++; break; }
				}
			}
			continue;
		}
		UnicodeString tag = GetTag(text);
		if (contained_wd_i(L"PRE|XMP|TEXTAREA", tag)) { pre = true; continue; }
		if (contained_wd_i(L"/PRE|/XMP|/TEXTAREA", tag)) { pre = false; continue; }
		if (pre) continue;
		if (SameStr(tag, L"IMG")) { content++; continue; }
		if (contained_wd_i(L"B|STRONG|I|EM|S|DEL", tag)) {
			frames.push_back({tag, i, content});
		}
		else if (StartsStr(L"/", tag)) {
			UnicodeString name = tag.SubString(2, tag.Length() - 1);
			for (std::size_t j=frames.size(); j>0; j--) {
				const Frame &frame = frames[j-1];
				if (!SameStr(frame.Tag, name)) continue;
				if (content==frame.Content) {
					tokens->Strings[frame.Index] = EmptyStr;
					tokens->Strings[i] = EmptyStr;
				}
				frames.erase(frames.begin() + j - 1);
				break;
			}
		}
	}
	//終端まで内容がなかった開始タグも、余分な記号として残さない。
	for (const auto &frame : frames)
		if (content==frame.Content) tokens->Strings[frame.Index] = EmptyStr;
}

//---------------------------------------------------------------------------
//指定属性のブロックを削除。残す要素を前に詰め、末尾だけを削除する。
//---------------------------------------------------------------------------
void HtmConv::DelAtrBlock(TStringList *lst, UnicodeString anam, UnicodeString aval)
{
	aval = aval.Trim();
	if (!lst || aval.IsEmpty()) return;
	UnicodeString tag;
	int level = 0, write = 0;
	for (int i=0; i<lst->Count; i++) {
		UnicodeString s = lst->Strings[i];
		UnicodeString tnam = lst->Objects[i]? EmptyStr : GetTag(s);
		bool remove = level>0;
		if (level==0 && contained_wd_i(L"DIV|SECTION|ARTICLE|NAV|TABLE|UL|OL|DL", tnam)) {
			UnicodeString value = GetTagAtr(s, tnam, anam.c_str());
			if (SameText(anam, L"class")? has_html_class(value, aval) : SameStr(value, aval)) {
				tag = tnam;
				level = 1;
				remove = true;
			}
		}
		else if (level>0) {
			if (SameStr(tnam, tag)) level++;
			else if (SameStr(tnam, L"/" + tag)) level--;
		}
		if (!remove) {
			if (write!=i) {
				lst->Strings[write] = s;
				lst->Objects[write] = lst->Objects[i];
			}
			write++;
		}
	}
	while (lst->Count>write) lst->Delete(lst->Count - 1);
}

//---------------------------------------------------------------------------
//タグ名を取得。末尾の / は名前に含めない。
//---------------------------------------------------------------------------
UnicodeString HtmConv::GetTag(UnicodeString s)
{
	if (s.Length()<2 || s[1]!=L'<') return EmptyStr;
	if (SameStr(s, L"</>")) return L"/";
	int p = (s[2]==L'/')? 3 : 2;
	int start = p;
	while (p<=s.Length() && !html_space(s[p]) && s[p]!=L'>' && s[p]!=L'/') p++;
	if (p==start || (!html_alpha(s[start]) && s[start]!=L'!')) return EmptyStr;
	return s.SubString(2, p - 2).UpperCase();
}

//---------------------------------------------------------------------------
//単一引用符、二重引用符、引用符なしの属性値とHTML空白を扱う。
//---------------------------------------------------------------------------
UnicodeString HtmConv::GetTagAtr(UnicodeString s, UnicodeString t, const _TCHAR *a, bool *present)
{
	if (present) *present = false;
	if (!SameText(GetTag(s), t)) return EmptyStr;
	int p = 2;
	while (p<=s.Length() && !html_space(s[p]) && s[p]!=L'>') p++;
	while (p<=s.Length()) {
		while (p<=s.Length() && (html_space(s[p]) || s[p]==L'/')) p++;
		if (p>s.Length() || s[p]==L'>') break;
		int start = p;
		while (p<=s.Length() && !html_space(s[p]) && s[p]!=L'=' && s[p]!=L'>') p++;
		UnicodeString name = s.SubString(start, p - start);
		while (p<=s.Length() && html_space(s[p])) p++;
		if (p>s.Length() || s[p]!=L'=') {
			if (SameText(name, a)) { if (present) *present = true; return EmptyStr; }
			continue; //boolean属性
		}
		p++;
		while (p<=s.Length() && html_space(s[p])) p++;
		WideChar quote = (p<=s.Length() && (s[p]==L'\'' || s[p]==L'"'))? s[p++] : 0;
		start = p;
		while (p<=s.Length() && (quote? s[p]!=quote : (!html_space(s[p]) && s[p]!=L'>'))) p++;
		if (SameText(name, a)) {
			if (present) *present = true;
			return s.SubString(start, p - start);
		}
		if (quote && p<=s.Length()) p++;
	}
	return EmptyStr;
}

//---------------------------------------------------------------------------
//実体参照の解決
//---------------------------------------------------------------------------
UnicodeString HtmConv::RefEntity(UnicodeString s)
{
	if (s.Pos(L'&')==0) return s;
	std::wstring result;
	result.reserve(s.Length());
	for (int p=1; p<=s.Length();) {
		if (s[p]!=L'&') { result += s[p++]; continue; }
		int end = p + 1;
		unsigned int code = 0;
		bool found = false;
		if (end<=s.Length() && s[end]==L'#') {
			end++;
			int base = 10;
			if (end<=s.Length() && (s[end]==L'x' || s[end]==L'X')) { base = 16; end++; }
			int first = end;
			while (end<=s.Length()) {
				WideChar c = s[end];
				int digit = (c>=L'0' && c<=L'9')? c-L'0' :
					(c>=L'a' && c<=L'f')? c-L'a'+10 : (c>=L'A' && c<=L'F')? c-L'A'+10 : 16;
				if (digit>=base) break;
				//範囲外を保持し、整数のオーバーフローを防ぐ。
				code = (code>0x10ffffU)? 0x110000U : code * base + digit;
				end++;
			}
			found = end>first && end<=s.Length() && s[end]==L';';
		}
		else {
			while (end<=s.Length() && (html_alpha(s[end]) || (s[end]>=L'0' && s[end]<=L'9'))) end++;
			if (end<=s.Length() && s[end]==L';') {
				UnicodeString entity = s.SubString(p, end - p + 1);
				code = SameStr(entity, L"&amp;")? 38 : CharEntityCodePoint(entity);
				found = code!=0;
			}
		}
		if (!found) { result += s[p++]; continue; }
		p = end + 1;
		if (code==0 || code>0x10ffffU || (code>=0xd800U && code<=0xdfffU)) code = 0xfffd;
		//従来の非Unicode出力向け代替表記は、16進参照にも共通に適用する。
		if (CodePage!=1200 && CodePage!=1201 && CodePage!=65000 && CodePage!=65001) {
			switch (code) {
			case 160: case 8194: result += L" "; continue;
			case 169: result += L"(c)"; continue;
			case 174: result += L"(R)"; continue;
			case 8195: result += L"　"; continue;
			case 8211: result += L"-"; continue;
			case 8212: result += L"－"; continue;
			}
		}
		if (code<=0xffffU) result += static_cast<wchar_t>(code);
		else {
			code -= 0x10000U;
			result += static_cast<wchar_t>(0xd800U + (code >> 10));
			result += static_cast<wchar_t>(0xdc00U + (code & 0x3ffU));
		}
	}
	return UnicodeString(result.c_str(), static_cast<int>(result.length()));
}

//---------------------------------------------------------------------------
//本文やラベルの文字だけを保護する。変換処理が生成するMarkdown記号には適用しない。
//---------------------------------------------------------------------------
UnicodeString HtmConv::EscapeMarkdown(const UnicodeString &text)
{
	if (!ToMarkdown) return text;
	static const std::wstring punctuation = L"\\`*_{}[]()#+-.!|~=";
	std::wstring result;
	result.reserve(text.Length());
	for (int i=1; i<=text.Length(); i++) {
		WideChar c = text[i];
		if (c==L'<') result += L"&lt;";
		else if (c==L'>') result += L"&gt;";
		else if (c==L'&') result += L"&amp;";
		else {
			if (punctuation.find(c)!=std::wstring::npos) result += L'\\';
			result += c;
		}
	}
	return UnicodeString(result.c_str(), static_cast<int>(result.length()));
}

UnicodeString HtmConv::MarkdownUrl(const UnicodeString &url)
{
	//括弧や空白をURLのパーセント表記にし、既存の%xxやクエリ区切りは保持する。
	std::wstring result;
	const wchar_t *hex = L"0123456789ABCDEF";
	for (int i=1; i<=url.Length(); i++) {
		unsigned int c = url[i];
		if (c==L'&') result += L"&amp;";
		else if (c<=32 || c==127 || c==L'(' || c==L')' || c==L'<' || c==L'>' ||
			c==L'[' || c==L']' || c==L'\\' || c==L'"') {
			result += L'%'; result += hex[c >> 4]; result += hex[c & 15];
		}
		else result += static_cast<wchar_t>(c);
	}
	return UnicodeString(result.c_str(), static_cast<int>(result.length()));
}

//---------------------------------------------------------------------------
//元の空白だけを畳み込み、インラインタグの境界には空白を補わない。
//---------------------------------------------------------------------------
void HtmConv::AppendPendingSpace()
{
	if (PendingSpace && !TxtLineBuf.IsEmpty()) {
		if (InlineStart>0) {
			//開始記号直後の空白は記号の前へ移す。行頭の空白は出力しない。
			if (InlineStart>1 && !html_space(TxtLineBuf[InlineStart-1])) {
				TxtLineBuf.Insert(L" ", InlineStart);
				InlineStart++;
			}
		}
		else if (!html_space(TxtLineBuf[TxtLineBuf.Length()])) TxtLineBuf += L" ";
	}
	PendingSpace = false;
}

//ブロック境界ごとにリンクを閉じ、次の本文で同じリンク先を開き直す。
void HtmConv::OpenLinkSegment()
{
	if (LinkUrl.IsEmpty() || LinkSegment || fPRE || fXMP) return;
	AppendPendingSpace();
	if (ToMarkdown) {
		InlineStart = TxtLineBuf.Length() + 1;
		TxtLineBuf += L"[";
	}
	LinkSegment = LinkUsed = true;
}

void HtmConv::CloseLinkSegment()
{
	if (!LinkSegment) return;
	if (ToMarkdown) TxtLineBuf += L"](" + MarkdownUrl(LinkUrl) + L")";
	else TxtLineBuf += L"（" + LinkUrl + L"）";
	LinkSegment = false;
	InlineStart = 0;
}

void HtmConv::AppendInlineOpen(const UnicodeString &mark)
{
	OpenLinkSegment();
	AppendPendingSpace();
	if (InlineStart==0) InlineStart = TxtLineBuf.Length() + 1;
	TxtLineBuf += mark;
}

void HtmConv::AppendText(const UnicodeString &text)
{
	std::wstring result;
	result.reserve(text.Length() + 1);
	for (int i=1; i<=text.Length(); i++) {
		if (html_space(text[i])) { PendingSpace = true; continue; }
		if (PendingSpace) {
			if (result.empty()) AppendPendingSpace();
			else { result += L' '; PendingSpace = false; }
		}
		if (result.empty()) OpenLinkSegment();
		InlineStart = 0;
		result += text[i];
	}
	if (!result.empty()) {
		TxtLineBuf += EscapeMarkdown(UnicodeString(result.c_str(), static_cast<int>(result.length())));
		InlineStart = 0;
	}
}

//---------------------------------------------------------------------------
//TxtLineBuf を TxtBuf へ
//---------------------------------------------------------------------------
void HtmConv::FlushText(UnicodeString s, bool force_line)
{
	if (s.IsEmpty()) { CloseLinkSegment(); s = TxtLineBuf; }
	PendingSpace = false;
	InlineStart = 0;
	if (s.IsEmpty() && !force_line) return;

	if (!Skip) {
		s = ContainerPrefix() + s;
		if (!fPRE && !fXMP && ToMarkdown && !s.IsEmpty()) {
			if (!TRegEx::IsMatch(s, NO_CRSPC_PTN)) s += L"  ";
		}
		//引用とリストの接頭辞はContainerPrefixで入れ子順に一度だけ付ける。
		Output()->AddObject(s, (fPRE || fXMP)? reinterpret_cast<TObject*>(1) : nullptr);
	}

	TxtLineBuf = EmptyStr;
}

//---------------------------------------------------------------------------
UnicodeString HtmConv::ContainerPrefix(bool continuation)
{
	std::size_t deepest = ListItems.size();
	for (const auto &block : BlockContexts)
		if (!block.Quote && block.TableDepth==Tables.size() && block.Item<ListItems.size() && ListItems[block.Item].Active)
			deepest = block.Item;
	UnicodeString prefix;
	for (const auto &block : BlockContexts) {
		if (block.TableDepth!=Tables.size()) continue;
		if (block.Quote) {
			if (!prefix.IsEmpty() && !EndsStr(L">", prefix) && !EndsStr(L" ", prefix)) prefix += L" ";
			prefix += L">";
		}
		else if (block.Item<ListItems.size() && ListItems[block.Item].Active) {
			ListItem &item = ListItems[block.Item];
			if (ToMarkdown && EndsStr(L">", prefix)) prefix += L" ";
			prefix += (!continuation && block.Item==deepest && item.FirstLine)? item.Prefix : item.Continuation;
			if (!continuation) item.FirstLine = false;
		}
	}
	return prefix;
}

void HtmConv::RemoveBlockContext(bool quote, std::size_t item)
{
	for (std::size_t i=BlockContexts.size(); i>0; i--) {
		const auto &block = BlockContexts[i-1];
		if (block.Quote==quote && block.TableDepth==Tables.size() && (quote || block.Item==item)) {
			BlockContexts.erase(BlockContexts.begin() + i - 1);
			break;
		}
	}
}

void HtmConv::AddBlankLine()
{
	bool quoted = false, pending_item = false;
	for (const auto &item : ListItems)
		if (item.Active && item.FirstLine && item.TableDepth==Tables.size()) pending_item = true;
	for (const auto &block : BlockContexts)
		if (block.Quote && block.TableDepth==Tables.size()) quoted = true;
	Output()->Add((quoted && !pending_item)? ContainerPrefix(true) : EmptyStr);
}

//文字参照を解決した後のCR/LFも、物理改行と同じ行バッファへ展開する。
void HtmConv::AppendPreText(const UnicodeString &text, bool &first)
{
	int begin = 1;
	for (int i=1; i<=text.Length(); i++) {
		if (text[i]!=L'\r' && text[i]!=L'\n') continue;
		if (i>begin) { TxtLineBuf += text.SubString(begin, i - begin); first = false; }
		if (!first) FlushText(EmptyStr, true);
		first = false;
		if (text[i]==L'\r' && i<text.Length() && text[i+1]==L'\n') i++;
		begin = i + 1;
	}
	if (begin<=text.Length()) { TxtLineBuf += text.SubString(begin, text.Length() - begin + 1); first = false; }
}

//---------------------------------------------------------------------------
void HtmConv::BeginCodeBlock()
{
	CodeFenceLine = -1;
	if (!ToMarkdown) return;
	AddBlankLine();
	CodeFenceOpeningPrefix = ContainerPrefix();
	CodeFencePrefix = ContainerPrefix(true);
	if (EndsStr(L">", CodeFenceOpeningPrefix)) CodeFenceOpeningPrefix += L" ";
	if (EndsStr(L">", CodeFencePrefix)) CodeFencePrefix += L" ";
	CodeFenceLine = Output()->AddObject(CodeFenceOpeningPrefix + L"```", reinterpret_cast<TObject*>(4));
}

void HtmConv::EndCodeBlock()
{
	if (!ToMarkdown || CodeFenceLine<0) return;
	int width = 3;
	for (int i=CodeFenceLine+1; i<Output()->Count; i++) {
		UnicodeString text = Output()->Strings[i];
		int run = 0;
		for (int j=1; j<=text.Length(); j++) {
			run = (text[j]==L'`')? run + 1 : 0;
			width = std::max(width, run + 1);
		}
	}
	UnicodeString fence = CodeFencePrefix + StringOfChar(L'`', width);
	Output()->Strings[CodeFenceLine] = CodeFenceOpeningPrefix + StringOfChar(L'`', width);
	Output()->AddObject(fence, reinterpret_cast<TObject*>(4));
	AddBlankLine();
	CodeFenceLine = -1;
}

//---------------------------------------------------------------------------
//セル内の段落・改行・リストは、文書本体とは別の行バッファで受ける。
//---------------------------------------------------------------------------
TStringList *HtmConv::Output()
{
	if (Tables.empty()) return TxtBuf;
	return Tables.back()->CellOpen? Tables.back()->CellLines.get() : Tables.back()->ExtraLines.get();
}

//Occupiedは現在行を含む残り行数。-1はrowspan=0(行グループ末尾まで)。
void HtmConv::BeginRow()
{
	TableBuffer &table = *Tables.back();
	table.RowOpen = true;
	table.NextColumn = 0;
	table.Used.assign(table.Occupied.size(), false);
}

void HtmConv::BeginCell(const UnicodeString &token, const UnicodeString &tag)
{
	FinishCell();
	TableBuffer &table = *Tables.back();
	if (!table.RowOpen) BeginRow();
	//HTMLで定められた範囲へ収め、異常値による過大な確保を避ける。
	table.ColSpan = std::min(1000, std::max(1, GetTagAtr(token, tag, L"COLSPAN").ToIntDef(1)));
	int rows = GetTagAtr(token, tag, L"ROWSPAN").ToIntDef(1);
	table.RowSpan = rows==0? -1 : std::min(65534, std::max(1, rows));
	std::size_t column = table.NextColumn;
	for (;;) {
		bool free = true;
		for (int k=0; k<table.ColSpan; k++) {
			std::size_t c = column + k;
			if ((c<table.Occupied.size() && table.Occupied[c]!=0) || (c<table.Used.size() && table.Used[c])) {
				column = c + 1;
				free = false;
				break;
			}
		}
		if (free) break;
	}
	table.CellColumn = column;
	table.CellOpen = true;
}

void HtmConv::FinishRowGroup()
{
	FinishRow();
	Tables.back()->Occupied.clear();
	Tables.back()->Used.clear();
}

void HtmConv::FinishCell()
{
	TableBuffer &table = *Tables.back();
	FlushText();
	if (!table.CellOpen) return;
	//セルを一行へ畳み込まない。br・段落・リスト・コードの行をそのまま保持する。
	TableCell cell;
	for (int i=0; i<table.CellLines->Count; i++) {
		UnicodeString line = table.CellLines->Strings[i];
		NativeInt kind = reinterpret_cast<NativeInt>(table.CellLines->Objects[i]);
		//通常行のMarkdown改行は、表を出力するときに一度だけ付け直す。
		if (ToMarkdown && kind==0 && EndsStr(L"  ", line)) line.SetLength(line.Length() - 2);
		cell.push_back({line, kind});
	}
	//段落開始・終了などの装飾用空行だけを端から取り除く。pre内の空行は残す。
	std::size_t first = 0, last = cell.size();
	while (first<last && cell[first].Kind==0 && cell[first].Text.IsEmpty()) first++;
	while (last>first && cell[last-1].Kind==0 && cell[last-1].Text.IsEmpty()) last--;
	if (last<cell.size()) cell.erase(cell.begin() + last, cell.end());
	if (first>0) cell.erase(cell.begin(), cell.begin() + first);
	std::size_t end = table.CellColumn + table.ColSpan;
	if (table.Cells.size()<end) table.Cells.resize(end);
	if (table.Occupied.size()<end) table.Occupied.resize(end, 0);
	if (table.Used.size()<end) table.Used.resize(end, false);
	table.Cells[table.CellColumn] = std::move(cell);
	for (std::size_t c=table.CellColumn; c<end; c++) {
		table.Used[c] = true;
		table.Occupied[c] = table.RowSpan;
	}
	table.NextColumn = end;
	table.CellLines->Clear();
	table.CellOpen = false;
}

void HtmConv::FinishRow()
{
	FinishCell();
	TableBuffer &table = *Tables.back();
	if (!table.RowOpen) return;
	//末尾の列が上の行から結合されている場合も、空きセルを明示する。
	for (std::size_t c=0; c<table.Occupied.size(); c++)
		if (table.Occupied[c]!=0 && table.Cells.size()<=c) table.Cells.resize(c + 1);
	table.Rows.push_back(std::move(table.Cells));
	table.Cells.clear();
	for (int &rows : table.Occupied) if (rows>0) rows--;
	table.Used.clear();
	table.RowOpen = false;
}

void HtmConv::BeginTable()
{
	auto table = std::make_unique<TableBuffer>();
	CloseLinkSegment();
	if (Tables.empty()) { FlushText(); AddBlankLine(); }
	table->ParentText = TxtLineBuf;
	table->ParentSpace = PendingSpace;
	Tables.push_back(std::move(table));
	TxtLineBuf = EmptyStr;
	PendingSpace = false;
	InlineStart = 0;
}

void HtmConv::EndTable()
{
	FinishRow();
	auto table = std::move(Tables.back());
	Tables.pop_back();
	TxtLineBuf = table->ParentText;
	PendingSpace = table->ParentSpace;
	InlineStart = 0;
	const bool nested = !Tables.empty();
	//入れ子の表は親セルの中で行として展開する。前後の本文も行を保って出力する。
	FlushText();
	for (int i=0; i<table->ExtraLines->Count; i++)
		Output()->AddObject(table->ExtraLines->Strings[i], table->ExtraLines->Objects[i]);
	std::vector<int> widths;
	for (const auto &row : table->Rows) {
		if (widths.size()<row.size()) widths.resize(row.size(), 0);
		for (std::size_t column=0; column<row.size(); column++)
			for (const auto &line : row[column]) widths[column] = std::max(widths[column], str_len_half(line.Text));
	}
	UnicodeString rule;
	if (ToMarkdown && !nested) {
		for (int width : widths) { if (!rule.IsEmpty()) rule += L" "; rule += StringOfChar(L'-', std::max(width + 2, 3)); }
		if (!rule.IsEmpty()) FlushText(rule);
	}
	for (const auto &row : table->Rows) {
		std::size_t height = 1;
		for (const auto &cell : row) height = std::max(height, cell.size());
		for (std::size_t index=0; index<height; index++) {
			UnicodeString text;
			NativeInt kind = 0;
			for (std::size_t column=0; column<row.size(); column++) {
				const CellLine *line = index<row[column].size()? &row[column][index] : nullptr;
				UnicodeString value = line? line->Text : EmptyStr;
				if (line && line->Kind==1) kind = 1;
				else if (line && line->Kind==4 && kind==0) kind = 4;
				if (column>0) text += (ToMarkdown || nested)? L" " : L"\t";
				//一列だけの表(ページ全体のレイアウト用など)には桁揃えの空白を付けない。
				if ((ToMarkdown || nested) && row.size()>1 && column+1<row.size())
					text += align_l_str(value, widths[column] + 2);
				else text += value;
			}
			bool saved_pre = fPRE;
			if (kind==1 || kind==4) fPRE = true;
			int previous_count = Output()->Count;
			FlushText(text, true);
			fPRE = saved_pre;
			if (kind!=0 && Output()->Count>previous_count) Output()->Objects[Output()->Count - 1] = reinterpret_cast<TObject*>(kind);
		}
	}
	if (!rule.IsEmpty()) FlushText(rule);
}

//---------------------------------------------------------------------------
//罫線を追加
//---------------------------------------------------------------------------
void HtmConv::AddHR()
{
	UnicodeString s;
	//レイアウト用の表に入ったhrも、文書本体と同じ行幅で出力する。
	int line_width = std::max(LineWidth, 1);
	if (!Tables.empty()) TableRules = true;
	if (ToMarkdown) {
		s = StringOfChar(L'-', std::max(line_width, 3));
	}
	else {
		s = StringOfChar(L'\u2500', std::max(line_width/2, 1));
	}
	Output()->AddObject(ContainerPrefix() + s, Tables.empty()? reinterpret_cast<TObject*>(2) : nullptr);
}

//---------------------------------------------------------------------------
void HtmConv::SetLineWidth(int width)
{
	width = std::max(width, 1);
	if (LineWidth==width) return;
	LineWidth = width;
	if (TableRules) {
		//表の列幅や継続行の構成にも影響するため、罫線を含む行だけの置換は行わない。
		Convert();
		return;
	}
	for (const auto &rule : RuleLines) {
		TxtBuf->Strings[rule.Index] = rule.Prefix + ((ToMarkdown && !rule.Header)?
			StringOfChar(L'-', std::max(LineWidth, 3)) : StringOfChar(L'\u2500', std::max(LineWidth/2, 1)));
	}
}

//---------------------------------------------------------------------------
//変換処理
//---------------------------------------------------------------------------
void HtmConv::Convert()
{
	Tables.clear();
	ListItems.clear();
	BlockContexts.clear();
	LinkUrl = EmptyStr;
	LinkSegment = LinkUsed = false;
	TxtBuf->Clear();
	Title = Description = Keywords = EmptyStr;
	RuleLines.clear();
	TableRules = false;
	CodeFenceLine = -1;
	PendingSpace = false;
	InlineStart = 0;
	//UrlStrは文書自身のURL。前回のbase要素の状態を次の文書へ持ち越さない。
	BaseUrl = UrlStr;
	TopLevel = Scheme = EmptyStr;
	if (BaseUrl.IsEmpty() && !FileName.IsEmpty()) {
		UnicodeString document_path = ExpandFileName(FileName);
		DWORD size = 256;
		std::vector<wchar_t> buffer(size);
		HRESULT result = UrlCreateFromPathW(document_path.c_str(), buffer.data(), &size, 0);
		if (result==E_POINTER) {
			buffer.resize(size);
			result = UrlCreateFromPathW(document_path.c_str(), buffer.data(), &size, 0);
		}
		if (SUCCEEDED(result)) BaseUrl = UnicodeString(buffer.data());
	}

	if (ToMarkdown) {
		HeaderStr = L"# ;## ;### ;#### ;##### ;###### ";
		UlMarkStr = L"- ";
	}
	else {
		UlMarkStr = L"・";
	}

	auto lst = std::make_unique<TStringList>();
	TStringList *tmp_buf = lst.get();

	Tokenize(tmp_buf);

	//指定クラスのブロックを削除
	TStringDynArray cls_lst = SplitString(DelBlkCls, L";");
	for (int i=0; i<cls_lst.Length; i++) DelAtrBlock(tmp_buf, L"class", cls_lst[i]);
	//指定IDのブロックを削除
	TStringDynArray id_lst = SplitString(DelBlkId, L";");
	for (int i=0; i<id_lst.Length; i++)  DelAtrBlock(tmp_buf, L"id", id_lst[i]);
	if (ToMarkdown) RemoveEmptyEmphasis(tmp_buf);
	TStringDynArray hdr_lst = split_strings_semicolon(HeaderStr);

	//------------------------------
	//変換
	//------------------------------
	int  fTITLE   = 0;
	int  DL_level = 0;
	int  LI_level = 0;
	std::vector<__int64> LI_No(1);
	std::vector<bool> LI_Ordered(1, false);
	std::vector<int> LI_Step(1, 1);
	std::vector<char> OL_type(1, '1');
	std::vector<bool> LI_Literal(1, false);
	int  fP_al  = 0;
	bool fRP	= false;
	bool pre_first = false;
	bool base_seen = false;

	fPRE = fXMP = false;
	BQ_level = 0;
	Skip = false;

	TxtLineBuf = EmptyStr;
	UnicodeString tmpstr;
	for (int i=0; i<tmp_buf->Count; i++) {
		UnicodeString lbuf = tmp_buf->Strings[i];
		UnicodeString tag  = tmp_buf->Objects[i]? EmptyStr : GetTag(lbuf);
		if (tag.IsEmpty()) {
			if (fTITLE) {
				Title += lbuf;
			}
			else if (fPRE || fXMP) {
				AppendPreText(fXMP? lbuf : RefEntity(lbuf), pre_first);
			}
			else if (!Skip) AppendText(RefEntity(lbuf));
		}
		else {
			//表の構造はセルの段落処理より先に確定する。セル内の出力は専用バッファへ送る。
			if (!Skip && !fPRE && !fXMP) {
				if (SameStr(tag, L"TABLE")) { BeginTable(); fP_al = 0; continue; }
				if (!Tables.empty()) {
					if (contained_wd_i(L"TD|TH", tag)) {
						BeginCell(lbuf, tag); fP_al = 0; continue;
					}
					if (contained_wd_i(L"/TD|/TH", tag)) { FinishCell(); fP_al = 0; continue; }
					if (SameStr(tag, L"TR")) { FinishRow(); BeginRow(); fP_al = 0; continue; }
					if (SameStr(tag, L"/TR")) { FinishRow(); fP_al = 0; continue; }
					if (contained_wd_i(L"THEAD|/THEAD|TBODY|/TBODY|TFOOT|/TFOOT", tag)) { FinishRowGroup(); fP_al = 0; continue; }
					if (SameStr(tag, L"/TABLE")) { EndTable(); fP_al = 0; continue; }
				}
			}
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
					if (!pre_first) FlushText(EmptyStr, true);
					pre_first = false;
				}
				else if (fTITLE) Title += L" ";
				else PendingSpace = true;
			}
			else if (SameStr(tag, L"/XMP")) {
				FlushText();
				EndCodeBlock();
				fXMP = false;
			}
			else if (fXMP) {
				TxtLineBuf += lbuf;
			}
			else if (fPRE && !contained_wd_i(L"/PRE|/TEXTAREA|BR", tag)) {
				//pre内のインライン要素はMarkdown記号へ変換しない。
			}
			else if (SameStr(tag, L"P")) {
				FlushText();
				AddBlankLine();
				fP_al++;
			}
			else if (SameStr(tag, L"/P")) {
				FlushText();
				if (fP_al>0) fP_al--;
			}
			else if (SameStr(tag, L"BLOCKQUOTE")) {
				FlushText();
				if (ToMarkdown && BQ_level==0) AddBlankLine();
				BlockContexts.push_back({true, 0, Tables.size()});
				BQ_level++;
			}
			else if (SameStr(tag, L"/BLOCKQUOTE")) {
				FlushText();
				RemoveBlockContext(true);
				DecLevel(BQ_level);
			}
			else if (contained_wd_i(L"BR|BR/|BR /", tag)) {
				if (!TxtLineBuf.IsEmpty()) FlushText(); else AddBlankLine();
				if (ListItems.empty() || !ListItems.back().Active || ListItems.back().TableDepth!=Tables.size()) TxtLineBuf += indent_str;
			}
			else if (contained_wd_i(L"PRE|TEXTAREA", tag)) {
				FlushText();
				BeginCodeBlock();
				fPRE = true;
				pre_first = true;
			}
			else if (contained_wd_i(L"/PRE|/TEXTAREA", tag)) {
				FlushText();
				EndCodeBlock();
				fPRE = false;
			}
			else if (SameStr(tag, L"XMP")) {
				FlushText();
				BeginCodeBlock();
				fXMP = true;
				pre_first = false;
			}
			else if (contained_wd_i(L"CENTER|/CENTER", tag)) {
				FlushText();
			}
			else if (contained_wd_i(L"DIV|/DIV", tag)) {
				FlushText();
				//指定クラスの前に罫線挿入
				if (SameStr(tag, L"DIV") && !InsHrClass.IsEmpty()) {
					UnicodeString cnam = GetTagAtr(lbuf, tag, L"CLASS");
					TStringDynArray classes = SplitString(InsHrClass, L";");
					for (int j=0; j<classes.Length; j++) {
						if (has_html_class(cnam, classes[j].Trim())) { AddHR(); break; }
					}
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
				if (Output()->Count>0) AddBlankLine();
				//見出し文字
				int idx = tag.SubString(2, 1).ToIntDef(1) - 1;
				TxtLineBuf = (idx<hdr_lst.Length)? hdr_lst[idx] : EmptyStr;
			}
			else if (contained_wd_i(L"/H1|/H2|/H3|/H4|/H5|/H6", tag)) {
				FlushText();
				if (ToMarkdown) AddBlankLine();
			}
			else if (SameStr(tag, L"HR")) {
				FlushText();  AddHR();
			}
			//箇条書き
			else if (SameStr(tag, L"UL")) {
				FlushText();
				if (LI_level==0 && ToMarkdown) AddBlankLine();
				if (!ListItems.empty() && ListItems.back().Active && ListItems.back().FirstLine) FlushText(L" ");
				ListItems.emplace_back();
				ListItems.back().TableDepth = Tables.size();
				BlockContexts.push_back({false, ListItems.size()-1, Tables.size()});
				LI_level++;
				LI_No.resize(LI_level + 1);
				OL_type.resize(LI_level + 1, '1');
				LI_Ordered.resize(LI_level + 1);
				LI_Step.resize(LI_level + 1, 1);
				LI_Ordered[LI_level] = false;
			}
			else if (SameStr(tag, L"OL")) {
				FlushText();
				if (LI_level==0 && ToMarkdown) AddBlankLine();
				if (!ListItems.empty() && ListItems.back().Active && ListItems.back().FirstLine) FlushText(L" ");
				ListItems.emplace_back();
				ListItems.back().TableDepth = Tables.size();
				BlockContexts.push_back({false, ListItems.size()-1, Tables.size()});
				LI_level++;
				LI_No.resize(LI_level + 1);
				OL_type.resize(LI_level + 1, '1');
				LI_Ordered.resize(LI_level + 1);
				LI_Step.resize(LI_level + 1, 1);
				LI_Ordered[LI_level] = true;
				bool reversed = false;
				GetTagAtr(lbuf, tag, L"REVERSED", &reversed);
				LI_Step[LI_level] = reversed? -1 : 1;
				__int64 first = 1;
				if (reversed) {
					first = 0;
					int depth = 1;
					for (int j=i+1; j<tmp_buf->Count && depth>0; j++) {
						UnicodeString child = tmp_buf->Objects[j]? EmptyStr : GetTag(tmp_buf->Strings[j]);
						if (contained_wd_i(L"OL|UL", child)) depth++;
						else if (contained_wd_i(L"/OL|/UL", child)) depth--;
						else if (depth==1 && SameStr(child, L"LI")) first++;
					}
				}
				LI_No[LI_level] = StrToInt64Def(GetTagAtr(lbuf, tag, L"START"), first);
				tmpstr = GetTagAtr(lbuf, tag, L"TYPE");
				OL_type[LI_level] = (tmpstr.Length()==1 && UnicodeString(L"1aAiI").Pos(tmpstr)>0)? tmpstr[1] : '1';
				LI_Literal.resize(LI_level + 1, false);
				//途中のvalue指定や逆順は、Markdownの自動採番では再現できない。
				//そのリスト全体を文字として採番し、HTMLの番号を保持する。
				bool literal = reversed || OL_type[LI_level]!='1';
				__int64 expected = LI_No[LI_level];
				int depth = 1;
				for (int j=i+1; ToMarkdown && !literal && j<tmp_buf->Count && depth>0; j++) {
					UnicodeString child = tmp_buf->Objects[j]? EmptyStr : GetTag(tmp_buf->Strings[j]);
					if (contained_wd_i(L"OL|UL", child)) depth++;
					else if (contained_wd_i(L"/OL|/UL", child)) depth--;
					else if (depth==1 && SameStr(child, L"LI")) {
						__int64 actual = StrToInt64Def(GetTagAtr(tmp_buf->Strings[j], child, L"VALUE"), expected);
						if (actual!=expected || actual<0 || actual>999999999) literal = true;
						expected = actual;
						if (expected<std::numeric_limits<__int64>::max()) expected++;
					}
				}
				LI_Literal[LI_level] = literal;
			}
			else if (contained_wd_i(L"/UL|/OL", tag)) {
				FlushText();
				if (!ListItems.empty()) { RemoveBlockContext(false, ListItems.size()-1); ListItems.pop_back(); }
				DecLevel(LI_level);
				if (LI_level==0 && ToMarkdown) AddBlankLine();
			}
			else if (SameStr(tag, L"LI")) {
				FlushText();
				if (LI_level>0) {
					//順序付きリスト
					ListItem &item = ListItems.back();
					item.Active = item.FirstLine = true;
					bool parent_item = false;
					for (std::size_t j=0; j+1<ListItems.size(); j++)
						if (ListItems[j].Active && ListItems[j].TableDepth==Tables.size()) parent_item = true;
					item.Prefix = ToMarkdown? EmptyStr : (parent_item? EmptyStr : UnicodeString(L"  "));
					if (LI_Ordered[LI_level]) {
						LI_No[LI_level] = StrToInt64Def(GetTagAtr(lbuf, tag, L"VALUE"), LI_No[LI_level]);
						__int64 number = LI_No[LI_level];
						tmpstr = IntToStr(number);
						if (number>0 && number<=std::numeric_limits<int>::max()) {
							n = static_cast<int>(number);
							switch (OL_type[LI_level]) {
							case 'a': tmpstr = int_to_alpha(n); break;
							case 'A': tmpstr = int_to_alpha(n).UpperCase(); break;
							case 'i': if (n<=999) tmpstr = int_to_roman(n); break;
							case 'I': if (n<=999) tmpstr = int_to_roman(n).UpperCase(); break;
							}
						}
						tmpstr += L".";
						if (ToMarkdown) {
							//Markdownで番号として表せない形式は、文字として番号を保持する。
							if (LI_Literal[LI_level]) tmpstr = EscapeMarkdown(tmpstr);
							tmpstr += L" ";
						}
						item.Prefix += tmpstr;
						if (LI_Step[LI_level]>0 && number<std::numeric_limits<__int64>::max()) LI_No[LI_level]++;
						else if (LI_Step[LI_level]<0 && number>std::numeric_limits<__int64>::min()) LI_No[LI_level]--;
					}
					//順序無しリスト
					else {
						item.Prefix += UlMarkStr;
					}
					//エスケープは表示桁に数えないが、ネイティブリストのマーカー幅には合わせる。
					int width = str_len_half(item.Prefix);
					if (ToMarkdown && LI_Ordered[LI_level] && LI_Literal[LI_level]) width = 0;
					item.Continuation = StringOfChar(L' ', width);
				}
			}
			else if (SameStr(tag, L"/LI")) {
				FlushText();
				if (!ListItems.empty()) ListItems.back().Active = false;
			}
			else if (SameStr(tag, L"DL")) {
				FlushText();
				if (DL_level==0 && ToMarkdown) AddBlankLine();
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
			//ルビ
			else if (SameStr(tag, L"RUBY")) {
				fRP = false;
			}
			else if (SameStr(tag, L"/RUBY")) {
				fRP = false;
			}
			else if (SameStr(tag, L"RP")) {
				fRP   = true;
			}
			else if (SameStr(tag, L"RT")) {
				if (!fRP) TxtLineBuf += L"(";
			}
			else if (SameStr(tag, L"/RT")) {
				if (!fRP) TxtLineBuf += L")";
			}
			//リンク
			else if (SameStr(tag, L"A")) {
				CloseLinkSegment();
				LinkUrl = ToAbsUrl(RefEntity(GetTagAtr(lbuf, tag, L"HREF")));
				LinkUsed = false;
			}
			else if (SameStr(tag, L"/A")) {
				CloseLinkSegment();
				if (!LinkUsed && !LinkUrl.IsEmpty()) {
					//空リンクやコードブロックだけを囲むリンクも、リンク先を失わない。
					TxtLineBuf += ToMarkdown? L"[](" + MarkdownUrl(LinkUrl) + L")" : L"（" + LinkUrl + L"）";
				}
				LinkUrl = EmptyStr;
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
				if (!base_seen && !tmpstr.IsEmpty()) {
					BaseUrl = ToAbsUrl(RefEntity(tmpstr));
					base_seen = true;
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
					if (!StartsStr(L"/", tag)) AppendInlineOpen(L"**");
					else { TxtLineBuf += L"**"; InlineStart = 0; }
				}
				else if (contained_wd_i(L"I|/I|EM|/EM", tag)) {
					if (!StartsStr(L"/", tag)) AppendInlineOpen(L"*");
					else { TxtLineBuf += L"*"; InlineStart = 0; }
				}
				else if (contained_wd_i(L"S|/S|DEL|/DEL", tag)) {
					if (!StartsStr(L"/", tag)) AppendInlineOpen(L"~~");
					else { TxtLineBuf += L"~~"; InlineStart = 0; }
				}
				//画像
				else if (SameStr(tag, L"IMG")) {
					AppendPendingSpace();
					OpenLinkSegment();
					UnicodeString alt_str = EscapeMarkdown(RefEntity(def_if_empty(GetTagAtr(lbuf, tag, L"ALT"), L"画像")));
					UnicodeString src_str = ToAbsUrl(RefEntity(GetTagAtr(lbuf, tag, L"SRC")));
					TxtLineBuf.cat_sprintf(L"![%s](%s)", alt_str.c_str(), MarkdownUrl(src_str).c_str());
					InlineStart = 0;
				}
			}
		}
	}
	if (fPRE || fXMP) { FlushText(); EndCodeBlock(); fPRE = fXMP = false; }
	while (!Tables.empty()) EndTable();
	FlushText();

	//空行整理はpre/xmpの内容を除外し、別バッファへ一度だけコピーする。
	auto cleaned = std::make_unique<TStringList>();
	int blkln = 0;
	for (int j=0; j<TxtBuf->Count; j++) {
		UnicodeString line = TxtBuf->Strings[j];
		TObject *kind = TxtBuf->Objects[j];
		if (kind==reinterpret_cast<TObject*>(1)) {
			blkln = 0;
		}
		else if (line.IsEmpty()) {
			if (cleaned->Count==0 || ++blkln>DEF_BLANK_LN_LIMIT) continue;
			if (ToMarkdown && blkln>1 && j<TxtBuf->Count-1) {
				if (TRegEx::IsMatch(TxtBuf->Strings[j + 1], NO_CRSPC_PTN)) continue;
				line = L"<br>";
			}
		}
		else blkln = 0;
		cleaned->AddObject(line, kind);
	}
	TxtBuf->Assign(cleaned.get());

	//メタデータ自体は通常の文字列で保持し、出力時だけMarkdown用に保護する。
	Title = RefEntity(Title);
	{
		std::wstring normalized;
		bool space = false;
		for (int j=1; j<=Title.Length(); j++) {
			if (html_space(Title[j])) { space = !normalized.empty(); continue; }
			if (space) normalized += L' ';
			space = false;
			normalized += Title[j];
		}
		Title = UnicodeString(normalized.c_str(), static_cast<int>(normalized.length()));
	}
	Description = RefEntity(Description);
	Keywords = RefEntity(Keywords);
	//ヘッダ内容を挿入
	if (InsHdrInf) {
		int top = 0;
		if (!Description.IsEmpty()) {
			TxtBuf->Insert(0, L"Description : " + EscapeMarkdown(Description));
			top++;
		}
		if (!Title.IsEmpty()) {
			TxtBuf->Insert(0, L"Title : " + EscapeMarkdown(Title));
			top++;
		}
		if (top>0) TxtBuf->InsertObject(top, StringOfChar(L'\u2500', std::max(LineWidth/2, 1)), reinterpret_cast<TObject*>(3));
	}
	//変換中のメタデータを回収する。呼出元へはObjectsを渡さない。
	for (int j=0; j<TxtBuf->Count; j++) {
		NativeInt kind = reinterpret_cast<NativeInt>(TxtBuf->Objects[j]);
		if (kind==2 || kind==3) {
			int width = ToMarkdown? std::max(LineWidth, 3) : std::max(LineWidth/2, 1);
			UnicodeString prefix = (kind==2)? TxtBuf->Strings[j].SubString(1, TxtBuf->Strings[j].Length() - width) : EmptyStr;
			RuleLines.push_back({j, kind==3, prefix});
		}
		TxtBuf->Objects[j] = nullptr;
	}

}
//---------------------------------------------------------------------------
