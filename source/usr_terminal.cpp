//----------------------------------------------------------------------//
// NyanFi																//
//  端末ソフトに渡すパラメータの組み立て								//
//----------------------------------------------------------------------//
#include <vcl.h>
#pragma hdrstop
#include "usr_terminal.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
const TerminalPreset TerminalPresets[] = {
	{L"RLogin",
		L"/ssh /ip $H /port $P /user $U {/pass $W} /title $N /inuse",
		L"/ssh /ip $H /port $P /user $U /idkey $K {/pass $W} /title $N /inuse"},
	{L"Tera Term",
		L"$A:$P /ssh /2 /user=$U {/auth=password /passwd=$W} /W=$N",
		L"$A:$P /ssh /2 /auth=publickey /user=$U /keyfile=$K {/passwd=$W} /W=$N"},
	{L"PuTTY",
		L"-ssh $H -P $P -l $U {-pw $W}",
		L"-ssh $H -P $P -l $U -i $K"},
	{L"OpenSSH (ssh.exe)",
		L"-p $P -l $U $H",
		L"-p $P -i $K -l $U $H"}
};
const int TerminalPresetCount = sizeof(TerminalPresets)/sizeof(TerminalPresets[0]);

//---------------------------------------------------------------------------
//値を引数の一部にする。quoted は書式側で引用符の中にある場合
static UnicodeString quote_value(const UnicodeString &s, bool quoted, bool dbl_quote)
{
	const bool need = !quoted && (s.Pos(L' ')>0 || s.Pos(L'\t')>0 || s.Pos(L'"')>0 || s.Pos(L';')>0);
	if(!need && !quoted) return s;

	UnicodeString ret;
	int bs_cnt = 0;		//直前に続く '\' の数
	for(int i=1; i<=s.Length(); i++) {
		const wchar_t c = s[i];
		if(c==L'"') {
			if(dbl_quote) ret += L"\"\"";
			else {
				//Windows の規則: " の前の '\' は倍にして、\" にする
				for(int j=0; j<bs_cnt; j++) ret += L"\\";
				ret += L"\\\"";
			}
			bs_cnt = 0;
			continue;
		}
		bs_cnt = (c==L'\\')? bs_cnt + 1 : 0;
		ret += UnicodeString(c);
	}
	//閉じる引用符の前の '\' も倍にする
	if(!dbl_quote) for(int j=0; j<bs_cnt; j++) ret += L"\\";

	return need? L"\"" + ret + L"\"" : ret;
}

//---------------------------------------------------------------------------
UnicodeString format_TerminalPrm(const UnicodeString &fmt, const TerminalValues &val, bool dbl_quote)
{
	UnicodeString ret, block;
	bool in_block = false;
	bool missing  = false;
	bool quoted   = false;

	const int len = fmt.Length();
	for(int i=1; i<=len; i++) {
		const wchar_t c = fmt[i];
		UnicodeString s;
		if(c==L'{' && !in_block) {
			in_block = true;
			missing  = false;
			block	 = EmptyStr;
			continue;
		}
		if(c==L'}' && in_block) {
			in_block = false;
			if(!missing) ret += block;
			continue;
		}

		if(c==L'$' && i<len) {
			const wchar_t k = fmt[++i];
			UnicodeString v;
			bool known = true;
			switch(k) {
			case L'H': v = val.Host;	break;
			case L'A': v = (val.Host.Pos(L':')>0)? L"[" + val.Host + L"]" : val.Host; break;
			case L'P': v = val.Port;	break;
			case L'U': v = val.User;	break;
			case L'W': v = val.Passwd;	break;
			case L'K': v = val.KeyFile;	break;
			case L'N': v = val.Name;	break;
			default:   known = false;
			}

			if(known) {
				if(v.IsEmpty()) missing = true;
				//ブロックの外の空の値は "" にして、後ろの引数がずれないようにする
				s = (v.IsEmpty() && !in_block && !quoted)? UnicodeString(L"\"\"") : quote_value(v, quoted, dbl_quote);
			}
			else {
				s = (k==L'$')? UnicodeString(L"$") : L"$" + UnicodeString(k);
			}
		}
		else {
			if(c==L'"') quoted = !quoted;
			s = UnicodeString(c);
		}

		if(in_block) block += s; else ret += s;
	}
	if(in_block) ret += L"{" + block;	//閉じ忘れはそのまま残す

	return Trim(ret);
}
//---------------------------------------------------------------------------
