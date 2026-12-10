//----------------------------------------------------------------------//
// 構文強調表示															//
//																		//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "usr_file_ex.h"
#include "usr_file_inf.h"
#include "usr_highlight.h"

//---------------------------------------------------------------------------
namespace
{
bool IsRgb6Hex(const UnicodeString &value)
{
	if (value.Length()!=6) return false;

	for (int i=1; i<=value.Length(); i++) {
		const WideChar c = value[i];
		if (!((c>=L'0' && c<=L'9') || (c>=L'a' && c<=L'f') || (c>=L'A' && c<=L'F')))
			return false;
	}

	return true;
}
}

//---------------------------------------------------------------------------
// 構文強調表示定義ファイルのクラス
//---------------------------------------------------------------------------
HighlightFile *UserHighlight = nullptr;

//---------------------------------------------------------------------------
HighlightFile::HighlightFile(UnicodeString fnam)
	: UsrIniFile(fnam),
	  HighlightTime(0),
	  ErrorListOwner(std::make_unique<TStringList>()),
	  CurSection(EmptyStr),
	  ErrorList(ErrorListOwner.get())
{
	HighlightTime = get_file_age(FileName);
	CheckValues();
}

//---------------------------------------------------------------------------
//設定内容のチェック
//---------------------------------------------------------------------------
void HighlightFile::CheckValues()
{
	ErrorList->Clear();
	for (int i=0; i<SectionList->Count; i++) {
		UnicodeString sct = SectionList->Strings[i];
		TStringList *klist = (TStringList*)SectionList->Objects[i];
		if (!klist) continue;
		for (int j=0; j<klist->Count; j++) {
			UnicodeString key  = klist->Names[j];
			UnicodeString vstr = klist->ValueFromIndex[j];

			bool err = false;
			if (TRegEx::IsMatch(key, L"Ptn\\d*$"))
				 err = !chk_RegExPtn(vstr);
			else if (EndsText(L"Col", key))
				err = !IsRgb6Hex(vstr);
			else if (EndsText(L"File",key))
				err = !file_exists(to_absolute_name(vstr));

			if (err) {
				ErrorList->Add(UnicodeString().sprintf(L"    [%s] %s=%s",
					sct.c_str(), key.c_str(), vstr.c_str()));
			}
		}
	}

	if (ErrorList->Count>0) ErrorList->Add(L"    設定に誤りがあります。");
}

//---------------------------------------------------------------------------
//タイムスタンプが変化していたら再読み込み
//---------------------------------------------------------------------------
bool HighlightFile::Recycle()
{
	CurSection = EmptyStr;

	TDateTime ft = get_file_age(FileName);
	if (HighlightTime!=ft) {
		Reload();
		CheckValues();
		HighlightTime = ft;
		return true;
	}

	return false;
}

//---------------------------------------------------------------------------
//構文強調表示定義ファイルから対応セクションを取得
//---------------------------------------------------------------------------
bool HighlightFile::GetSection(
	UnicodeString fnam,		//ファイル名
	bool is_clip,			//クリップボード		(default = false)
	bool is_log,			//タスクログ			(default = false)
	bool is_h2t)			//HTML→TEXT変換モード	(default = false)
{
	CurSection = EmptyStr;
	UnicodeString fext = get_extension(fnam);

	for (int i=0; i<SectionList->Count; i++) {
		UnicodeString sct = SectionList->Strings[i];
		bool match;
		if (is_clip)
			match = SameText(sct, L"CLIPBOARD");
		else if (is_log)
			match = SameText(sct, L"TASKLOG");
		else if (is_h2t && test_FileExt(fext, FEXT_HTML))
			match = SameText(sct, L"HTML2TEXT");
		else
			match = (fext.IsEmpty() && get_tkn(sct, L':')==L'.')
				|| test_FileExt(fext, get_tkn(sct, L':'));
		if (match) CurSection = sct;
		if (CurSection.IsEmpty()) continue;

		if (!is_clip && !is_log) {
			//対象パス
			TStringDynArray path_lst = split_strings_semicolon(ReadKeyStr(L"TargetPath"));
			if (path_lst.Length>0) {
				bool ok = false;
				for (int i=0; i<path_lst.Length && !ok; i++) {
					if (path_lst[i].IsEmpty()) continue;
					if (StartsText(cv_env_str(path_lst[i]), fnam)) ok = true;
				}
				if (!ok) CurSection = EmptyStr;
			}
			//除外対象パス
			if (!CurSection.IsEmpty()) {
				TStringDynArray path_lst = split_strings_semicolon(ReadKeyStr(L"ExcludePath"));
				if (path_lst.Length>0) {
					bool ok = true;
					for (int i=0; i<path_lst.Length && ok; i++) {
						if (path_lst[i].IsEmpty()) continue;
						if (StartsText(cv_env_str(path_lst[i]), fnam)) ok = false;
					}
					if (!ok) CurSection = EmptyStr;
				}
			}
			//対象名
			if (!CurSection.IsEmpty()) {
				TStringDynArray name_lst = split_strings_semicolon(ReadKeyStr(L"TargetName"));
				if (name_lst.Length>0) {
					bool ok = false;
					UnicodeString bnam = get_base_name(fnam);
					for (int i=0; i<name_lst.Length && !ok; i++) {
						if (name_lst[i].IsEmpty()) continue;
						if (StartsText(name_lst[i], bnam)) ok = true;
					}
					if (!ok) CurSection = EmptyStr;
				}
			}
		}

		//マッチ
		if (!CurSection.IsEmpty()) break;
	}

	return !CurSection.IsEmpty();
}

//---------------------------------------------------------------------------
UnicodeString HighlightFile::ReadKeyStr(const _TCHAR *key)
{
	if (!key || CurSection.IsEmpty()) return EmptyStr;

	return ReadString(CurSection, key);
}
//---------------------------------------------------------------------------
int HighlightFile::ReadKeyInt(const _TCHAR *key,
	int def)	//デフォルト値	(default = 0)
{
	if (!key || CurSection.IsEmpty()) return def;
	return ReadInteger(CurSection, key, def);
}
//---------------------------------------------------------------------------
bool HighlightFile::ReadKeyBool(const _TCHAR *key,
	bool def)	//デフォルト値	(default = false)
{
	if (!key || CurSection.IsEmpty()) return def;

	return ReadBool(CurSection, key, def);
}

//---------------------------------------------------------------------------
//正規表現パターン
//---------------------------------------------------------------------------
UnicodeString HighlightFile::ReadRegExPtn(const _TCHAR *key)
{
	if (!key || CurSection.IsEmpty()) return EmptyStr;

	UnicodeString ptn = ReadString(CurSection, key);
	return (chk_RegExPtn(ptn)? ptn : EmptyStr);
}
//---------------------------------------------------------------------------
//16進2桁RRGGBB形式を TColor として取得
//---------------------------------------------------------------------------
TColor HighlightFile::ReadColorRGB6H(const _TCHAR *key,
	TColor def)	//デフォルト値	(default = clBlack)
{
	if (!key || CurSection.IsEmpty()) return def;

	UnicodeString s = ReadString(CurSection, key, EmptyStr);
	return IsRgb6Hex(s)? xRRGGBB_to_col(s) : def;
}

//---------------------------------------------------------------------------
//コメント識別文字列を取得
//---------------------------------------------------------------------------
bool HighlightFile::GetCommentList(
	UnicodeString fnam,		//ファイル名
	TStringList *ln_lst,	//1行コメント
	TStringList *bgn_lst,	//ブロック開始
	TStringList *end_lst,	//ブロック終了
	bool is_h2t,			//HTML→TEXT変換モード	(default = false)
	bool only_def)			//デフォルトのみ取得	(default = false)
{
	if (fnam.IsEmpty() || !ln_lst || !bgn_lst || !end_lst) return false;

	//ユーザ定義から取得
	if (!only_def && GetSection(fnam, false, false, is_h2t)) {
		UnicodeString key;
		for (int i=1; ; i++) {
			UnicodeString vstr = ReadKeyStr(key.sprintf(L"Comment%u", i).c_str());
			if (vstr.IsEmpty()) break;
			ln_lst->Add(vstr);
		}
		for (int i=1; ; i++) {
			UnicodeString b_str = ReadKeyStr(key.sprintf(L"CommentBgn%u", i).c_str());
			UnicodeString e_str = ReadKeyStr(key.sprintf(L"CommentEnd%u", i).c_str());
			if (b_str.IsEmpty() || e_str.IsEmpty()) break;
			bgn_lst->Add(b_str);
			end_lst->Add(e_str);
		}
	}
	//デフォルト
	else {
		UnicodeString fext = get_extension(fnam);

		if (test_FileExt(fext, FEXT_NRM_REM)) {
			ln_lst->Add(L"//");
			bgn_lst->Add(L"/*");	end_lst->Add(L"*/");
		}
		else if (test_FileExt(fext, FEXT_SMCL_REM)) {
			ln_lst->Add(L";");
		}
		else if (test_FileExt(fext, FEXT_PASCAL)) {
			ln_lst->Add(L"//");
			bgn_lst->Add(L"{");		end_lst->Add(L"}");
			bgn_lst->Add(L"(*");	end_lst->Add(L"*)");
		}
		//個別
		else if (test_FileExt(fext, L".ahk")) {
			ln_lst->Add(L";");
			bgn_lst->Add(L"/*");	end_lst->Add(L"*/");
		}
		else if (test_FileExt(fext, L".au3")) {
			ln_lst->Add(L";");
			bgn_lst->Add(L"#comments-start");	end_lst->Add(L"#comments-end");
			bgn_lst->Add(L"#cs");	end_lst->Add(L"#ce");
		}
		else if (test_FileExt(fext, L".awk.pl.pm.pod.sh")) {
			ln_lst->Add(L"#");
		}
		else if (test_FileExt(fext, L".bat.cmd")) {
			ln_lst->Add(L"@REM");
			ln_lst->Add(L"REM");
			ln_lst->Add(L"::");
		}
		else if (test_FileExt(fext, L".css.drc")) {
			bgn_lst->Add(L"/*");	end_lst->Add(L"*/");
		}
		else if (test_FileExt(fext, L".fs")) {
			ln_lst->Add(L"//");
			bgn_lst->Add(L"(*");	end_lst->Add(L"*)");
		}
		else if (test_FileExt(fext, L".hs")) {
			ln_lst->Add(L"--");
			bgn_lst->Add(L"{-");	end_lst->Add(L"-}");
		}
		else if (test_FileExt(fext, L".lisp.lsp")) {
			ln_lst->Add(L";");
			bgn_lst->Add(L"#|");	end_lst->Add(L"|#");
		}
		else if (test_FileExt(fext, L".lua")) {
			ln_lst->Add(L"--");
		}
		else if (test_FileExt(fext, L".m")) {
			ln_lst->Add(L"%");
			bgn_lst->Add(L"%{");	end_lst->Add(L"%}");
		}
		else if (test_FileExt(fext, L".rb")) {
			ln_lst->Add(L"#");
			bgn_lst->Add(L"=begin");	end_lst->Add(L"=end");
		}
		else if (test_FileExt(fext, L".sql")) {
			ln_lst->Add(L"--");
			bgn_lst->Add(L"/*");	end_lst->Add(L"*/");
		}
		else if (test_FileExt(fext, L".bas.vb.vbs.mac")) {
			ln_lst->Add(L"'");
		}
		else if (test_FileExt(fext, L".php")) {
			ln_lst->Add(L"//");
			ln_lst->Add(L"#");
			bgn_lst->Add(L"/*");	end_lst->Add(L"*/");
			bgn_lst->Add(L"<!--");	end_lst->Add(L"-->");
		}
		else if (test_FileExt(fext, L".ps1.psm1.psd1")) {
			ln_lst->Add(L"#");
			bgn_lst->Add(L"<#");	end_lst->Add(L"#>");
		}
		else if (test_FileExt(fext, L".py")) {
			ln_lst->Add(L"#");
			bgn_lst->Add(L"\"\"\""); end_lst->Add(L"\"\"\"");
			bgn_lst->Add(L"\'\'\'"); end_lst->Add(L"\'\'\'");
		}
		else if (test_FileExt(fext, L".st")) {
			bgn_lst->Add(L"\"");	end_lst->Add(L"\"");
		}
		else if (test_FileExt(fext, L".vhd")) {
			ln_lst->Add(L"--");
		}
		//その他
		else if (test_FileExt(fext, L".dsp.dsw.nodoka.yml.yaml.PspScript")) {
			ln_lst->Add(L"#");
		}
		else if ((!is_h2t && test_FileExt(fext, FEXT_HTML)) || test_FileExt(fext, FEXT_XML)) {
			bgn_lst->Add(L"<!--");	end_lst->Add(L"-->");
		}
		else if (test_FileExt(fext, L".txt") && StartsStr(L"awstats", ExtractFileName(fnam))) {
			ln_lst->Add(L"#");
		}
	}

	return (ln_lst->Count>0 || bgn_lst->Count>0);
}

//---------------------------------------------------------------------------
//リストボックスの指定行のコメント開始位置を取得
//---------------------------------------------------------------------------
int HighlightFile::GetCommentPos(
	UnicodeString fnam,		//ファイル名
	TListBox *lp, int idx,	//リストボックス、インデックス
	bool en_mlt)			//複数行コメントに対応	(default = true)
{
	if (!lp || idx<0 || idx>=lp->Count) return 0;

	int p = 0;

	auto ln_lst = std::make_unique<TStringList>();		//1行コメント
	auto bg_lst = std::make_unique<TStringList>();		//ブロック開始
	auto ed_lst = std::make_unique<TStringList>();		//ブロック終了
	if (GetCommentList(fnam, ln_lst.get(), bg_lst.get(), ed_lst.get())) {
		UnicodeString s = lp->Items->Strings[idx];

		//行コメント
		int p_ln = 0;
		for (int i=0; i<ln_lst->Count && p_ln==0; i++) p_ln = pos_i(ln_lst->Strings[i], s);

		//ブロックコメント(行全体)
		bool flag = false;
		if (en_mlt && p_ln!=1) {
			for (int i=0; i<bg_lst->Count && i<ed_lst->Count && !flag; i++) {
				UnicodeString bg_str = bg_lst->Strings[i];
				UnicodeString ed_str = ed_lst->Strings[i];
				bool is_same = SameStr(bg_str, ed_str);
				UnicodeString lbuf	 = Trim(s);
				//ブロックコメント内か?
				if (!ContainsStr(lbuf, bg_str) && !ContainsStr(lbuf, ed_str)) {
					int range = 50;	//*** チェック範囲
					int idxj = idx - 1;
					//上方チェック
					for (int j=0; j<range && !flag && idxj>=0; j++,idxj--) {
						UnicodeString jbuf = Trim(lp->Items->Strings[idxj]);
						if (EndsStr(ed_str, jbuf)) break;
						if (StartsStr(bg_str, jbuf)) flag = true;
					}
					//下方チェック
					if (flag) {
						flag = false;
						idxj = idx + 1;
						for (int j=0; j<range && !flag && idxj<lp->Count; j++,idxj++) {
							UnicodeString jbuf = Trim(lp->Items->Strings[idxj]);
							if (!is_same && StartsStr(bg_str, jbuf)) break;
							if (EndsStr(ed_str, jbuf)) flag = true;
						}
					}
				}
				//ブロックコメント開始行か?
				else if (remove_top_s(lbuf, bg_str)) {
					flag = EndsStr(ed_str, lbuf) || !ContainsStr(lbuf, ed_str);
				}
				//ブロックコメント終了行か?
				else if (remove_end_s(lbuf, ed_str)) {
					flag = StartsStr(bg_str, lbuf) || !ContainsStr(lbuf, bg_str);
				}
			}
		}

		if (flag) {
			p = 1;
		}
		else {
			//1行に収まるブロックコメント
			int p_mlt = 0;
			for (int i=0; i<bg_lst->Count && i<ed_lst->Count && p_mlt==0; i++) {
				int p_end = EndsStr(ed_lst->Strings[i], s)? (s.Length() - ed_lst->Strings[i].Length() + 1) : 0;
				if (p_end>0) {
					p_mlt = s.Pos(bg_lst->Strings[i]);
					if (p_mlt==p_end) p_mlt = 0;
				}
			}

			if (p_ln>0 && (p_mlt==0 || p_ln<p_mlt)) {
				UnicodeString fext = get_extension(fnam);
				p = p_ln;
				if (test_FileExt(fext, FEXT_NRM_REM FEXT_PASCAL L".fs.php")) {
					int p_u = s.Pos(L"://");
					if (p_u>0 && p==p_u + 1) p = 0;
				}
				else if (test_FileExt(fext, L".ps1.psm1") && p>0 && (s.Pos(L"<#") || s.Pos(L"#>"))) {
					p = 0;
				}
			}

			if (p==0) p = p_mlt;
		}
	}

	return p;
}

//---------------------------------------------------------------------------
//拡張子依存のデフォルト見出しパターンを取得
//---------------------------------------------------------------------------
UnicodeString HighlightFile::GetDefHeadlnPtn(UnicodeString fext)
{
	return (
		test_FileExt(fext, L".bat.cmd.qbt") ? L"^:[^:]+" :
		test_FileExt(fext, L".dfm")			? L"^\\s*object\\s" :
		test_FileExt(fext, L".eml")			? L"^Subject:" :
		test_FileExt(fext, L".hsp")			? L"^\\*\\w+" :
		test_FileExt(fext, L".md")			? L"^#+\\s" :
		test_FileExt(fext, L".pod.pl.pm")	? L"^=head\\d\\b" : L"");
}
//---------------------------------------------------------------------------
//見出しパターンを取得
//---------------------------------------------------------------------------
UnicodeString HighlightFile::GetHeadlinePtn(
	UnicodeString fnam,		//ファイル名
	TStringList *hl_lst,	//拡張子対応見出しリスト	(default = NULL)
	bool only_def)			//デフォルトのみを取得		(default = false)
{
	UnicodeString h_ptn;
	UnicodeString fext = get_extension(fnam);
	//ユーザ定義
	if (!only_def && GetSection(fnam)) h_ptn = ReadRegExPtn(L"HeadlinePtn");

	//拡張子関連付け
	if (h_ptn.IsEmpty() && hl_lst && !fext.IsEmpty())
		h_ptn = hl_lst->Values[get_tkn_r(fext, L'.').LowerCase()];

	//デフォルト
	if (h_ptn.IsEmpty()) h_ptn = GetDefHeadlnPtn(fext);
	if (h_ptn.IsEmpty()) {
		h_ptn = test_FileExt(fext, L".ini.inf.reg.url") ? L"^\\[.+?\\]" :
				test_FileExt(fext, FEXT_HTML)		    ? L"<[hH][1-6]" : L"";
	}

	return (chk_RegExPtn(h_ptn)? h_ptn : EmptyStr);
}
//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
//以下はデフォルトの設定を取得
//---------------------------------------------------------------------------
//予約語パターンを取得
//---------------------------------------------------------------------------
UnicodeString GetDefReservedPtn(
	UnicodeString fext,		//拡張子
	bool &sns_case, 		//大小文字を区別
	bool is_xml,			//対象がXML
	bool is_log,			//対象がタスクログ
	bool is_h2t)			//HTML→TEXT変換モード
{
	UnicodeString ret_str;

	sns_case = true;

	if (is_xml) {
		ret_str  = L"<[^<>]+(>|\\s)";
		sns_case = false;
	}
	else if (is_log) {
		ret_str.sprintf(L"%s",
			L"\\s(ALARM|BGIMG|CHMOD|CLIPBOARD|CMPDEL|COPY|CREATE|CVIMG|DELETE|DLEXIF|DROP|EXECUTE|EXTRACT|"
			L"FILEINFO|FTPGET|FTPPUT|GIFBMP|HTM2TX|JOIN|LIST|LOAD|MOVE|NOPTM|PACK|PLAY|RCVMSG|REMOVE|"
			L"RENAME|SAVE|TEST|TIME|TIMER|UNDO|UNPACK|WATCH|WORKLIST)\\s|\\s(OK:|SKIP:)");
	}
	else if (test_FileExt(fext, L".ahk")) {
		ret_str.sprintf(L"%s",
			L"\\b(gosub|goto|if|else|loop)\\b|"
			L"^\\s*#\\w+\\b");
	}
	else if (test_FileExt(fext, L".as")) {
		ret_str.sprintf(L"%s",
			L"\\b(as|break|case|catch|class|const|continue|default|delete|do|else|extends|false|"
			L"finally|for|function|if|implements|import|in|instanceof|interface|internal|is|native|"
			L"new|null|package|private|protected|public|return|super|switch|this|throw|to|true|try|"
			L"typeof|use|var|void|while|with)\\b");
	}
	else if (test_FileExt(fext, L".au3")) {
		ret_str.sprintf(L"%s",
			L"\\b(ContinuelOop|Dim|Global|Local|Const|Do|Until|Exit|Exitloop|For|Next|Func|Return|"
			L"Endfunc|If|Then|Elseif|Else|Endif|Redim|Select|Case|Endselect|While|Wend)\\b|"
			L"^\\s*#\\w+\\b");
		sns_case = false;
	}
	else if (test_FileExt(fext, L".awk")) {
		ret_str.sprintf(L"%s",
			L"\\b(BEGIN|break|close|continue|delete|do|else|END|exit|for|function|getline|gsub|if|index|"
			L"length|match|next|print|printf|return|split|sprintf|sub|substr|system|tolower|toupper|while)\\b");
	}
	else if (test_FileExt(fext, L".bat.cmd.qbt")) {
		ret_str  = L"(@|\\b)(call|cls|cmd|echo|errorlevel|exit|for|goto|if|pause|rem|set|shift|start)\\b";
		sns_case = false;
	}
	else if (test_FileExt(fext, L".cs")) {
		ret_str.sprintf(L"%s",
			L"\\b(abstract|as|async|await|base|bool|break|byte|case|catch|char|checked|class|"
			L"const|continue|decimal|default|delegate|do|double|else|enum|event|explicit|extern|"
			L"false|finally|fixed|float|for|foreach|goto|if|implicit|in|int|interface|internal|"
			L"is|lock|long|namespace|new|null|object|operator|out|override|params|private|protected|"
			L"public|readonly|ref|return|sbyte|sealed|short|sizeof|stackalloc|static|string|struct|"
			L"switch|this|throw|true|try|typeof|uint|ulong|unchecked|unsafe|ushort|using|virtual|"
			L"volatile|void|while)\\b|"
			L"^\\s*#\\w+\\b");
	}
	else if (test_FileExt(fext, FEXT_C_SH L".d.idl")) {
		ret_str.sprintf(L"%s",
			L"\\b(alignas|alignof|_{0,2}asm|auto|_automated|axiom|_Bool|bool|false|true|"
			L"break|case|catch|_{0,2}cdecl|char|char(16|32)_t|class|__classid|__classmethod|"
			L"__closure|_Complex|concept|concept_map|const|const_cast|constexpr|continue|__declspec|"
			L"decltype|default|delete|__delphirtti|deprecated|__dispid|do|double|dynamic_cast|"
			L"enum|__except|explicit|export|_export|__export|extern|_fastcall|__fastcall|final|"
			L"__finally|float|for|friend|goto|if|else|_{1,2}import|(__)?inline|"
			L"int|__int(8|16|32|64)|late_check|long|__msfastcall|__msreturn|mutable|namespace|"
			L"new|noreturn|nullptr|operator|_{0,2}pascal|private|__property|protected|"
			L"public|__published|register|reinterpret_cast|requires|restrict|return|__rtti|short|"
			L"signed|sizeof|static|static_assert|static_cast|_{1,2}stdcall|struct|switch|"
			L"template|this|thread_local|__thread|throw|(__)?try|typedef|typeid|typename|union|"
			L"unsigned|using|virtual|void|volatile|wchar_t|while)\\b|"
			L"^\\s*#\\w+\\b");
	}
	else if (test_FileExt(fext, L".dfm")) {
		ret_str = L"\\b(object|item|end)\\b";
	}
	else if (test_FileExt(fext, L".dsp")) {
		ret_str = L"^!\\w+\\b";
	}
	else if (test_FileExt(fext, L".eml")) {
		ret_str  = L"^(Bcc|Cc|Date|From|Subject|To):";
		sns_case = false;
	}
	else if (test_FileExt(fext, L".fs")) {
		ret_str.sprintf(L"%s",
			L"\\b(abstract|and|as|asr|assert|base|begin|class|default|delegate|do|done|downcast|"
			L"downto|elif|else|end|exception|extern|false|finally|for|fun|function|global|if|"
			L"in|inherit|inline|interface|internal|land|lazy|let|let!|lor|lsl|lsr|lxor|match|"
			L"member|mod|module|mutable|namespace|new|not|null|of|open|or|override|private|public|"
			L"rec|return!?|select|sig|static|struct|then|to|try|type|upcast|use!?|val|void|when|"
			L"while|with|yield!?)\\b|"
			L"^\\s*#\\w+\\b");
	}
	else if (test_FileExt(fext, L".go")) {
		ret_str.sprintf(L"%s",
			L"\\b(break|case|chan|const|continue|default|defer|else|fallthrough|for|func|go|goto|"
			L"if|import|interface|map|package|range|return|select|struct|switch|type|var)\\b");
	}
	else if (test_FileExt(fext, L".hs")) {
		ret_str.sprintf(L"%s",
			L"\\b(as|case|of|class|data|default|deriving|do|forall|foreign|hiding|if|then|else|"
			L"import|infix|infixl|infixr|instance|let|in|mdo|module|newtype|qualified|type|where)\\b");
	}
	else if (test_FileExt(fext, L".hsp")) {
		ret_str.sprintf(L"%s",
			L"\\b(await|break|continue|else|end|exec|exgoto|foreach|gosub|goto|if|loop|on|onclick|"
			L"oncmd|onerror|onexit|onkey|repeat|return|run|stop|wait|array|double|int|str|var)\\b|"
			L"^\\s*#\\w+\\b");
	}
	else if (test_FileExt(fext, L".js.jsx.ts")) {
		ret_str.sprintf(L"%s",
			L"\\b(abstract|await|boolean|break|byte|case|catch|char|class|const|continue|default|do|"
			L"double|else|enum|extends|false|final|finally|float|for|function|goto|if|implements|import|"
			L"in|instanceof|int|interface|let|long|native|new|null|package|private|protected|public|"
			L"return|short|static|super|switch|synchronized|this|throw|throws|transient|true|"
			L"try|typeof|var|void|while|with)\\b");
	}
	else if (test_FileExt(fext, L".java")) {
		ret_str.sprintf(L"%s",
			L"\\b(abstract|assert|boolean|break|byte|case|catch|char|class|const|continue|default|"
			L"do|double|else|enum|extends|final|finally|float|for|goto|if|implements|import|instanceof|"
			L"int|interface|long|native|new|package|private|protected|public|return|short|static|"
			L"strictfp|super|switch|synchrnized|this|throw|throws|transient|try|void|volatile|while)\\b");
	}
	else if (test_FileExt(fext, L".json")) {
		ret_str.sprintf(L"%s",
			L"\\b(true|false|null)\\b");
	}
	else if (test_FileExt(fext, L".kt.kts")) {
		ret_str.sprintf(L"%s",
			//Hard
			L"\\b(as|break|class|continue|do|else|false|for|fun|if|in|interface|is|null|object|package|"
			L"return|super|this|throw|true|try|typealias|typeof|val|var|when|while|"
			//Soft
			L"by|catch|constructor|delegate|dynamic|field|file|finally|get|import|init|param|property|"
			L"receiver|set|setparam|where)\\b|"
			//Modifier
			L"\\b(actual|abstract|annotation|companion|const|crossinline|data|enum|expect|external|final|"
			L"infix|inline|inner|internal|lateinit|noinline|open|operator|out|override|private|"
			L"protected|public|reified|sealed|suspend|tailrec|vararg)\\s");
	}
	else if (test_FileExt(fext, L".lua")) {
		ret_str.sprintf(L"%s",
			L"\\b(and|break|do|else|elseif|end|false|for|function|if|in|local|nil|not|or|repeat|"
			L"return|then|true|until|while)\\b");
	}
	else if (test_FileExt(fext, FEXT_PASCAL)) {
		ret_str.sprintf(L"%s",
			L"\\b(absolute|abstract|and|array|as|asm|assembler|at|automated|begin|case|cdecl|"
			L"class|const|constructor|default|destructor|dispid|div|do|downto|dynamic|else|end|"
			L"except|exports|external|file|finalization|finally|for|forward|function|goto|if|"
			L"implementation|in|index|inherited|initialization|inline|interface|is|label|library|"
			L"message|mod|name|nil|nodefault|not|object|of|on|or|override|packed|pascal|private|"
			L"procedure|program|property|protected|public|published|raise|read|record|register|"
			L"repeat|resident|set|shl|shr|stdcall|stored|string|then|threadvar|to|try|type|unit|"
			L"until|uses|var|virtual|while|with|write|xor)\\b");
		sns_case = false;
	}
	else if (test_FileExt(fext, L".php") && !is_h2t) {
		ret_str.sprintf(L"%s",
			L"\\b(abstract|and|array|as|break|case|catch|cfunction|class|clone|const|continue|"
			L"declare|default|die|do|echo|else|elseif|empty|enddeclare|endfor|endforeach|endif|"
			L"endswitch|endwhile|eval|exception|exit|extends|extends|final|for|foreach|function|"
			L"global|if|implements|include|include_once|interface|isset|list|new|old_function|"
			L"or|php_user_filter|php_user_filter|print|private|protected|public|require|require_once|"
			L"return|static|switch|this|throw|try|unset|use|var|while|xor|__CLASS__|__FILE__|"
			L"__FUNCTION__|__LINE__|__METHOD__)\\b");
	}
	else if (test_FileExt(fext, L".pl.pm")) {
		ret_str.sprintf(L"%s",
			L"\\b(abs|accept|alarm|and|atan2|bind|binmode|bless|caller|chdir|chmod|chomp|chop|"
			L"chown|chr|chroot|close|closedir|cmp|connect|continue|cos|crypt|dbmclose|dbmopen|"
			L"defined|delete|die|do|dump|each|else|elsif|endgrent|endhostent|endnetent|endprotoent|"
			L"endpwent|endservent|eof|eq|eval|exec|exists|exit|exp|fcntl|fileno|flock|for|foreach|"
			L"fork|formline|ge|getc|getgrent|getgrgid|getgrnam|gethostby(addr|name)|gethostent|"
			L"getlogin|getnetby(addr|name)|getnetent|getpeername|getpgrp|getppid|getpriority|"
			L"getprotobyname|getprotobynumber|getprotoent|getpwent|getpwnam|getpwuid|getservbyname|"
			L"getservbyport|getservent|getsock(name|opt)|glob|gmtime|goto|grep|gt|hex|if|import|"
			L"index|int|ioctl|join|keys|kill|last|lc|lcfirst|le|length|link|listen|local|localtime|"
			L"log|lstat|lt|map|mkdir|msgctl|msgget|msgrcv|msgsnd|my|ne|next|no|not|oct|open|opendir|"
			L"or|ord|pack|pipe|pop|pos|print|printf|push|quotemeta|rand|read|readdir|readlink|"
			L"recv|redo|ref|rename|require|reset|return|reverse|rewinddir|rindex|rmdir|scalar|"
			L"seek|seekdir|select|semctl|semget|semop|send|setgrent|sethostent|setnetent|setpgrp|"
			L"setpriority|setprotoent|setpwent|setservent|setsockopt|shift|shmctl|shmget|shmread|"
			L"shmwrite|shutdown|sin|sleep|socket|socketpair|sort|splice|split|sprintf|sqrt|srand|"
			L"stat|study|sub|substr|symlink|syscall|sysread|system|syswrite|tell|telldir|tie|"
			L"time|times|truncate|uc|ucfirst|umask|undef|unless|unlink|unpack|unshift|untie|use|"
			L"utime|values|vec|wait|waitpid|wantarray|warn|while|write|xor|)\\b|"
			L"^=[a-zA-Z]+\\b");
	}
	else if (test_FileExt(fext, L".pod")) {
		ret_str = L"^=[a-zA-Z]+\\b";
	}
	else if (test_FileExt(fext, L".py")) {
		ret_str.sprintf(L"%s",
			L"\\b(access|and|break|class|continue|def|del|elif|else|expect|exec|finally|for|form|"
			L"global|if|import|in|is|lambda|not|or|pass|print|raise|return|try|while)\\b");
	}
	else if (test_FileExt(fext, L".ps1.psm1")) {
		ret_str.sprintf(L"%s",
			L"\\b(Begin|Break|Catch|Class|Continue|Data|Define|Do|DynamicParam|Else|ElseIf|End|Exit|"
			L"Filter|Finally|For|ForEach|From|Function|If|In|InlineScript|Parallel|Param|Process|"
			L"Return|Sequence|Switch|Throw|Trap|Try|Until|Using|Var|While|Workflow)\\b");
		sns_case = false;
	}
	else if (test_FileExt(fext, L".rb")) {
		ret_str.sprintf(L"%s",
			L"\\b(BEGIN|END|alias|and|begin|break|case|class|def|defined|do|else|elsif|end|ensure|"
			L"false|for|if|in|module|next|nil|not|or|redo|rescue|retry|return|self|super|then|"
			L"true|undef|unless|until|when|while|yield)\\b");
	}
	else if (test_FileExt(fext, L".rc.drc")) {
		ret_str = L"^\\s*#\\w+\\b";
	}
	else if (test_FileExt(fext, L".rs")) {
		ret_str.sprintf(L"%s",
			L"\\b(abstract|alignof|as|become|box|break|const|continue|crate|do|else|enum|extern|"
			L"false|final|fn|for|if|impl|in|let|loop|macro|match|mod|move|mut|offsetof|override|"
			L"priv|proc|pub|pure|ref|return|Self|self|sizeof|static|struct|super|trait|true|type|"
			L"typeof|unsafe|unsized|use|virtual|where|while|yiel)\\b");
	}
	else if (test_FileExt(fext, L".scala")) {
		ret_str.sprintf(L"%s",
			L"\\b(abstract|case|catch|class|def|do|else|extends|false|finalfinally|for|forSome|if|"
			L"implicit|import|lazy|match|new|null|object|override|package|private|protected|requires|"
			L"return|sealed|super|this|throw|trait|try|true|type|val|var|while|with|yield|_)\\b|=>|<:|<%|>:");
	}
	else if (test_FileExt(fext, L".st")) {
		ret_str = L"\\b(self|super|nil|true|false|thisContext)\\b";
	}
	else if (test_FileExt(fext, L".swift")) {
		ret_str.sprintf(L"%s",
			L"\\b(as|associativity|break|case|class|continue|default|deinit|didSet|do|dynamicType|"
			L"else|enum|extension|fallthrough|for|func|get|if|import|in|infix|init|inout|is|left|"
			L"let|mutating|new|none|nonmutating|operator|override|postfix|precedence|prefix|protocol|"
			L"return|right|Self|self|set|static|struct|subscript|super|switch|Type|typealias|"
			L"unowned|var|weak|where|while|willSet|__COLUMN__|__FILE__|__FUNCTION__|__LINE__)\\b");
	}
	else if (test_FileExt(fext, L".sh")) {
		ret_str = L"\\b(case|in|esac|for|do|done|function|if|then|fi|elif|else|select|time|until|while)\\b";
	}
	else if (test_FileExt(fext, L".tex")) {
		ret_str = L"\\\\\\w+\\b";
	}
	else if (test_FileExt(fext, L".vb.bas")) {
		ret_str.sprintf(L"%s",
			L"\\b(AddHandler|AddressOf|Alias|And|AndAlso|As|Boolean|ByRef|Byte|ByVal|Call|Case|"
			L"Catch|CBool|CByte|CChar|CDate|CDec|CDbl|Char|CInt|Class|CLng|CObj|Const|Continue|"
			L"CSByte|CShort|CSng|CStr|CType|CUInt|CULng|CUShort|Date|Decimal|Declare|Default|"
			L"Delegate|Dim|DirectCast|Do|Double|Each|Else|ElseIf|End|EndIf|Enum|Erase|Error|Event|"
			L"Exit|False|Finally|For|Friend|Function|Get|GetType|Global|GoSub|GoTo|Handles|If|"
			L"Implements|Imports|In|Inherits|Integer|Interface|Is|IsNot|Let|Lib|Like|Long|Loop|"
			L"Me|Mod|Module|MustInherit|MustOverride|MyBase|MyClass|Namespace|Narrowing|New|Next|"
			L"Not|Nothing|NotInheritable|NotOverridable|Object|Of|On|Operator|Option|Optional|"
			L"Or|OrElse|Overloads|Overridable|Overrides|ParamArray|Partial|Private|Property|Protected|"
			L"Public|RaiseEvent|ReadOnly|ReDim|REM|RemoveHandler|Resume|Return|SByte|Select|Set|"
			L"Shadows|Shared|Short|Single|Static|Step|Stop|String|Structure|Sub|SyncLock|Then|"
			L"Throw|To|True|Try|TryCast|TypeOf|Variant|Wend|UInteger|ULong|UShort|Using|When|"
			L"While|Widening|With|WithEvents|WriteOnly|Xor)\\b|(#(Const|Else|ElseIf|End|If))\\b");
		sns_case = false;
	}
	else if (test_FileExt(fext, L".vbs.mac")) {
		ret_str.sprintf(L"%s",
			L"\\b(And|As|Boolean|ByRef|Byte|ByVal|Call|Case|Class|Const|Currency|Debug|Dim|Do|"
			L"Double|Each|Else|ElseIf|Empty|End|EndIf|Enum|Eqv|Event|Exit|False|For|Function|"
			L"Get|GoTo|If|Imp|Implements|In|Integer|Is|Let|Like|Long|Loop|LSet|Me|Mod|New|Next|"
			L"Not|Nothing|Null|On|Option|Optional|Or|ParamArray|Preserve|Private|Public|RaiseEvent|"
			L"ReDim|Rem|Resume|RSet|Select|Set|Shared|Single|Static|Stop|Sub|Then|To|True|Type|"
			L"TypeOf|Until|Variant|Wend|While|With|Xor)\\b");
		sns_case = false;
	}
	else if (test_FileExt(fext, L".v")) {
		ret_str.sprintf(L"%s",
			L"\\b(always|and|assign|begin|buf|bufif0|bufif1|case|casx|casez|cmos|deassign|default|"
			L"defparam|disable|edge|else|end|endcase|endmodule|endfuncion|endprimitive|endspecify|"
			L"endtable|endtask|event|for|force|forever|fork|function|highz0|highz1|if|ifnone|initial|"
			L"inout|input|integer|join|large|macromodule|medium|module|nand|negedge|nmos|nor|not|"
			L"notif0|notif1|output|parameter|pmos|posedge|primitive|pull0|pull1|pullup|pulldown|rcmos|"
			L"real|realtime|reg|release|repeat|rnmos|rpmos|rtran|rtranif0|rtranif1|scalared|small|"
			L"specify|specparam|strong0|strong1|supply0|supply1|table|task|time|tran|tranif0|tranif1|"
			L"tri|tri0|tri1|triand|trior|trireg|vectored|wait|wand|weak0|weak1|while|wire|wor|xnor|xor)\\b|"
			L"^\\s*`\\w+\\b");
	}
	else if (test_FileExt(fext, L".vhd")) {
		ret_str.sprintf(L"%s",
			L"\\b(abs|access|after|alias|all|and|architecture|array|assert|attribute|begin|block|"
			L"body|buffer|bus|case|component|configuration|constant|disconnect|downto|else|elsif|"
			L"end|entity|exit|file|for|function|generate|generic|group|guarded|if|impure|in|inertial|"
			L"inout|is|label|library|linkage|literal|loop|map|mod|nand|new|next|nor|not|null|of|on|"
			L"open|or|others|out|package|port|posponed|procedure|process|pure|range|record|register|"
			L"reject|rem|report|return|rol|ror|select|severity|shared|signal|sla|sll|sra|srl|subtype|"
			L"then|to|transport|type|unaffected|units|until|use|variable|wait|when|while|with|xnor|xor)\\b");
	}
	else if (test_FileExt(fext, FEXT_HTML)) {
		if (is_h2t)
			ret_str = L"^(Description : |Title : )";
		else {
			ret_str  = L"<[^<>]+>";
			sns_case = false;
		}
	}
	else if (test_FileExt(fext, L".nbt")) {
		ret_str.sprintf(L"%s",
			L"\\b(ActivateWnd|Add|(Append|Filter|Load|Replace|Save)Buffer|Break|CallCommands|Close|Continue|"
			L"Debug|Download|Echo(On|Off|T?)|Edit|Else|End(If|Repeat)|Exit|FileExists|FlashWin|Format(DT|DI|FN)?|"
			L"Git|Goto|Grep(SetMask|Start)|Hint|If[^_]*(_(Break|Continue|Exit||Goto))?|Input|Ins|JumpCommands|"
			L"List(Buffer|Var)|Match(Buffer|Dir|Ext|Name)|MsgBox[YNC]*|Mid|MsgOff|Nop|PlaySound|PopupMenu|"
			L"(Push|Pop)(Index|TopIndex|Var)|Random|ReadINI|Redraw|Repeat|ReturnCommands|Right|SearchDown[FD]?|"
			L"SearchUp[FD]?|SendCommands|Set_|Set(Clipboard|CopyMode|FileTime|Index)|SetExe(File|Param|Dir|Opt)|"
			L"ShellExecute|Sleep|Test|Timer|Trim|WaitForKey|WaitForTask2?|Warn|WriteINI)_?");
		sns_case = false;
	}

	return ret_str;
}

//---------------------------------------------------------------------------
//数値パターンを取得
//---------------------------------------------------------------------------
UnicodeString GetDefNumericPtn(UnicodeString fext)
{
	return (
		test_FileExt(fext, L".css")  ? L"([: ]+#[0-9a-f]+)|(\\b[0-9][0-9.]*)" :
		test_FileExt(fext, L".dfm")  ? L"\\s-?[0-9]+\\b" :
		test_FileExt(fext, L".fs")   ? L"\\b[0-9][box0-9a-f.]*\\b" :
		test_FileExt(fext, L".json") ? L"\\b-?[0-9][0-9.]*\\b" :
		test_FileExt(fext, L".v")    ? L"\\b[0-9]+('(b[01_]+|o[0-7_]+|d[0-9_]+|h[0-9a-f_]+))?" :
		test_FileExt(fext, L".swift")?
			L"\\b([0-9][0-9._]*(e[\\+\\-]?[0-9]+)?|0x[0-9a-f.]+(p[\\+\\-]?[0-9]+)?|0b[01]+|0o[0-7]+)\\b" :
		test_FileExt(fext, L".vb.vbs.bas.mac")?
			L"(\\b[0-9][0-9.]*\\b)|(&h[0-9a-f]+&?)" :
		test_FileExt(fext, FEXT_PASCAL) ? L"((\\b[0-9][0-9.]*)|(\\$[0-9a-f]+))\\b" :
		test_FileExt(fext, FEXT_PROGRAM)? L"\\b[0-9][x0-9a-f.]*[ul]*\\b" :
		test_FileExt(fext, L".nbt")  ? L"\\b[0-9]+\\b" : L"");
}

//---------------------------------------------------------------------------
//シンボル文字を取得
//---------------------------------------------------------------------------
UnicodeString GetDefSymbolChars(
	UnicodeString fext,		//拡張子
	bool is_xml,			//対象がXML
	bool is_h2t)			//HTML→TEXT変換モード
{
	return (
		is_xml?										L"{}/=<>:;?" :
		test_FileExt(fext, L".au3")?				L"{}()[]+-*/%&!~=<>,.:" :
		test_FileExt(fext, L".css")?				L"{}()*:;" :
		test_FileExt(fext, L".dfm")?				L"{}()[]<>=:" :
		test_FileExt(fext, L".dsp.dsw")?			L"{}/=<>:?" :
		test_FileExt(fext, L".json")?				L"{}[],:" :
		test_FileExt(fext, L".ps1.psm1")?			L"{}()[]+-*/%|=,:@" :
		test_FileExt(fext, L".vb.vbs.bas.mac")?		L"{}()[]+-*/%|^!~=<>,:;?" :
		test_FileExt(fext, L".vhd")?				L"{}()[]+-*/%&!=<>,:;" :
		test_FileExt(fext, FEXT_PROGRAM)?			L"{}()[]+-*/%&|^!~=<>,:;?" :
		test_FileExt(fext, L".nbt")?				L"+-*/%!=<>#_" :
		(test_FileExt(fext, FEXT_HTML) && !is_h2t)?	L"{}</>=:;" : L"");
}

//---------------------------------------------------------------------------
//文字列引用符を取得
//---------------------------------------------------------------------------
UnicodeString GetDefQuotChars(
	UnicodeString fext,		//拡張子
	bool &use_esc,			//[o] エスケープシーケンス有り
	bool is_xml,			//対象がXML
	bool is_ini,			//対象がINIファイル書式
	bool is_h2t)			//HTML→TEXT変換モード
{
	use_esc = (!test_FileExt(fext, L".vbs.bas.vb.mac.qbt") && !is_ini);

	return (
		test_FileExt(fext,
			FEXT_C_SH
			L".ahk.awk.bas.bat.cbproj.cmd.cs.drc.dsp.dsw.fs.hs.hsp.idl"
			L".java.json.lisp.lsp.lua.mac.qbt.qml.rc.rs.scala.swift.vb.vbs.v.vhd")?
														L"\"" :
		test_FileExt(fext, FEXT_PASCAL L".dfm.st")?	L"\'" :
		(test_FileExt(fext, L".php") && !is_h2t)?		L"\"\'" :
		test_FileExt(fext, L".as.au3.css.js.jsx.kt.kts.pl.ps1.psm1.rb.py.sql.PspScript.ts")?
														L"\"\'" :
		test_FileExt(fext, L".go")?						L"\"`" :
		test_FileExt(fext, L".sh")?						L"\"\'`" :
		(test_FileExt(fext, FEXT_HTML) && !is_h2t)?		L"\"" :
		(is_xml || is_ini)?								L"\"" :
		test_FileExt(fext, L".nbt")?					L"\"%" : L"");
}

//---------------------------------------------------------------------------
//関数パターンを取得
//---------------------------------------------------------------------------
UnicodeString GetDefFunctionPtn(
	UnicodeString fext,			//拡張子
	UnicodeString &name_ptn,	//[o] 名前取得パターン
	bool is_h2t)				//HTML→TEXT変換モード
{
	UnicodeString func_ptn;
	name_ptn = EmptyStr;

	UnicodeString std_ptn = L"\\b[_a-zA-Z]\\w*\\(";

	if (test_FileExt(fext, L".ahk")) {
		func_ptn = L"^[_a-zA-Z]\\w*\\(\\w*\\)\\s*{";
		name_ptn = L"^[_a-zA-Z]\\w*\\(";
	}
	else if (test_FileExt(fext, L".au3")) {
		func_ptn = L"^Func\\s+[_a-zA-Z]\\w*\\(";
		name_ptn = std_ptn;
	}
	else if (test_FileExt(fext, FEXT_C_SH)) {
		func_ptn = L"^([_a-zA-Z][^\\(=;:,]*[\\t ]+)*\\**([_a-zA-Z]\\w*::)?[~_a-zA-Z]\\w*\\([^;]*$";
		name_ptn = L"(\\b|~)[_a-zA-Z]\\w*\\(";
	}
	else if (test_FileExt(fext, L".go")) {
		func_ptn = L"^func(\\s\\(.+\\))?\\s+[_a-zA-Z]\\w*";
		name_ptn = std_ptn;
	}
	else if (test_FileExt(fext, L".hsp")) {
		func_ptn = L"^#(defcfunc|deffunc)\\s+\\w+";
		name_ptn = L"\\b\\w+\\b";
	}
	else if (test_FileExt(fext, L".js.jsx.ts.as.awk")) {
		func_ptn = L"^(async\\s+)?function\\s+[_a-zA-Z]\\w*\\(";
		name_ptn = std_ptn;
	}
	else if (test_FileExt(fext, L".java")) {
		func_ptn = L"^\\s*((public|private|protected)\\s+)?[_a-zA-Z][^\\(=;:]*\\s+[_a-zA-Z]\\w*\\([^;]*$";
		name_ptn = std_ptn;
	}
	else if (test_FileExt(fext, L".kt.kts")) {
		func_ptn = L"^\\s*fun\\s+.+\\(.*\\)";
		name_ptn = std_ptn;
	}
	else if (test_FileExt(fext, L".lua")) {
		func_ptn = L"^(local\\s)?function\\s+[_a-zA-Z][\\w\\.:]*\\(";
		name_ptn = std_ptn;
	}
	else if (test_FileExt(fext, L".mac")) {
		func_ptn = L"^(sub|proc|function)\\s+[_a-zA-Z]\\w*";
	}
	else if (test_FileExt(fext, L".pas.dpr.dpk.inc")) {
		func_ptn = L"^(procedure|function)\\s+[_a-zA-Z]\\w*";
	}
	else if (test_FileExt(fext, L".php") && !is_h2t) {
		func_ptn = L"^(function)\\s+[_a-zA-Z]\\w*";
	}
	else if (test_FileExt(fext, L".pl.pm")) {
		func_ptn = L"^(sub\\s+[_a-zA-Z]\\w*|=head\\d\\b)";
	}
	else if (test_FileExt(fext, L".ps1.psm1")) {
		func_ptn = L"^function\\s+[_a-zA-Z](\\w|-)*\\b";
		name_ptn = L"\\s[_a-zA-Z](\\w|-)*\\b";
	}
	else if (test_FileExt(fext, L".rb.py"))
		func_ptn = L"^\\s*def\\s+[_a-zA-Z]\\w*";
	else if (test_FileExt(fext, L".rs"))
		func_ptn = L"^(pub\\s)?(fn)\\s+[_a-zA-Z]\\w*";
	else if (test_FileExt(fext, L".scala")) {
		func_ptn = L"^\\s*def\\s+[_a-zA-Z][^:]*:[^:]*";
		name_ptn = L"\\b[_a-zA-Z]\\w*[\\(\\[:]";
	}
	else if (test_FileExt(fext, L".sh")) {
		func_ptn = L"^(function\\s)?[_a-zA-Z]\\w*\\(";
		name_ptn = std_ptn;
	}
	else if (test_FileExt(fext, L".swift")) {
		func_ptn = L"^\\s*func\\s+[_a-zA-Z]\\w*\\(";
		name_ptn = std_ptn;
	}
	else if (test_FileExt(fext, L".vbs.vb")) {
		func_ptn = L"^\\s*((public|private)\\s)?(shared\\s)?(sub|proc|function)\\s+[_a-zA-Z]\\w*";
	}

	return func_ptn;
}

//---------------------------------------------------------------------------
//SearchPair コマンド用検索パターンを取得
//---------------------------------------------------------------------------
bool GetSearchPairPtn(UnicodeString fext, TStringList *lst)
{
	if (!lst) return false;

	UnicodeString tab = L"\t";
	if (test_FileExt(fext, L".dfm")) {
		lst->Add(L"^\\s*((object\\s)|item$)" + tab + L"^\\s*end>?$");
	}
	else if (test_FileExt(fext, L".pas")) {
		lst->Add(L"(^\\s*(((else\\s)?begin)|case|try|record)\\b)|(\\w+\\s=\\s(class|interface|record)\\b)"
					+ tab + L"^\\s*end[;).]?\\b");
	}
	else if (test_FileExt(fext, FEXT_C_SH)) {
		lst->Add(L"^\\s*#\\s*if\\w*" + tab + L"^\\s*#\\s*endif");
	}
	else if (test_FileExt(fext, L".vbs.vb.mac")) {
		lst->Add(L"^\\s*sub\\s+\\w+\\b" + tab + L"^\\s*end\\s+sub\\b");
		lst->Add(L"^\\s*function\\s+\\w+\\b" + tab + L"^\\s*end\\s+function\\b");
		lst->Add(L"^\\s*proc\\s+\\w+\\b" + tab + L"^\\s*end\\s+proc\\b");
		lst->Add(L"^\\s*if\\s.+\\s+then\\b" + tab + L"^\\s*end\\s+if\\b");
		lst->Add(L"^\\s*for\\s+.+" + tab + L"^\\s*next\\b");
		lst->Add(L"^\\s*do(\\s+(until|while)\\s)?" + tab + L"^\\s*loop\\b");
		lst->Add(L"^\\s*select\\s+case\\s" + tab + L"^\\s*end\\s+select\\b");
		lst->Add(L"^\\s*class\\s+\\w+\\b" + tab + L"^\\s*end\\s+class\\b");
	}
	else if (test_FileExt(fext, L".pod.pl.pm")) {
		lst->Add(L"^=pod\\b" + tab + L"^=cut\\b");
		lst->Add(L"^=over\\b" + tab + L"^=back\\b");
	}

	return (lst->Count>0);
}

//---------------------------------------------------------------------------
//指定拡張子に対するデフォルトの構文強調表示定義を取得
//---------------------------------------------------------------------------
bool GetDefaultHighlight(
	UnicodeString fext,		//拡張子
	TStringList *lst,		//[o] 結果リスト
	TStringList *hl_lst)	//拡張子対応見出しリスト	(default = NULL)
{
	if (!lst) return false;
	lst->Clear();
	if (!UserHighlight || fext.IsEmpty()) return false;

	if (!StartsStr(L'.', fext)) fext.Insert(L".", 1);

	bool is_xml = test_FileExt(fext, FEXT_XML);
	bool is_ini = test_FileExt(fext, L".ini.inf.reg.url");

	UnicodeString lbuf;
	lst->Add(lbuf.sprintf(L"[%s]", fext.c_str()));

	//コメント
	auto ln_lst = std::make_unique<TStringList>();		//1行コメント
	auto bgn_lst = std::make_unique<TStringList>();	//ブロック開始
	auto end_lst = std::make_unique<TStringList>();	//ブロック終了
	if (UserHighlight->GetCommentList(L"*" + fext, ln_lst.get(), bgn_lst.get(), end_lst.get(), false, true)) {
		for (int i=0; i<ln_lst->Count; i++)
			lst->Add(lbuf.sprintf(L"Comment%u=%s", i + 1, ln_lst->Strings[i].c_str()));

		for (int i=0; i<bgn_lst->Count && i<end_lst->Count; i++) {
			UnicodeString s = bgn_lst->Strings[i];
			if (s.Length()>1) {
				if		(StartsStr(L"\"", s) && EndsStr(L"\"", s)) s = L"\'" + s + L"\'";
				else if (StartsStr(L"\'", s) && EndsStr(L"\'", s)) s = L"\"" + s + L"\"";
			}
			lst->Add(lbuf.sprintf(L"CommentBgn%u=%s", i + 1, s.c_str()));
			s = end_lst->Strings[i];
			if (s.Length()>1) {
				if		(StartsStr(L"\"", s) && EndsStr(L"\"", s)) s = L"\'" + s + L"\'";
				else if (StartsStr(L"\'", s) && EndsStr(L"\'", s)) s = L"\"" + s + L"\"";
			}
			lst->Add(lbuf.sprintf(L"CommentEnd%u=%s", i + 1, s.c_str()));
		}
	}

	//見出し
	UnicodeString hl_ptn = UserHighlight->GetHeadlinePtn(L"*" + fext, hl_lst, true);
	if (!hl_ptn.IsEmpty()) lst->Add(L"HeadlinePtn=" + hl_ptn);

	//予約語
	bool sns_case;
	UnicodeString res_str = GetDefReservedPtn(fext, sns_case, is_xml, false, false);
	if (!res_str.IsEmpty()) {
		lst->Add(L"ReservedPtn=" + res_str);
		lst->Add(lbuf.sprintf(L"ReservedCase=%u", sns_case? 1 : 0));
	}
	//数値
	res_str = GetDefNumericPtn(fext);
	if (!res_str.IsEmpty()) lst->Add(L"NumericPtn=" + res_str);
	//シンボル
	res_str = GetDefSymbolChars(fext, is_xml, false);
	if (!res_str.IsEmpty()) lst->Add(L"Symbol=" + res_str);
	//文字列
	bool use_esc;
	res_str = GetDefQuotChars(fext, use_esc, is_xml, is_ini, false);
	if (!res_str.IsEmpty()) {
		lst->Add(L"Strings=" + res_str);
		lst->Add(lbuf.sprintf(L"UseEsc=%u", use_esc? 1 : 0));
	}

	//関数
	UnicodeString name_ptn;
	res_str = GetDefFunctionPtn(fext, name_ptn, false);
	if (!res_str.IsEmpty()) {
		lst->Add(L"FunctionPtn=" + res_str);
		if (!name_ptn.IsEmpty()) lst->Add(L"FuncNamePtn=" + name_ptn);
	}

	//SearchPair 用パターン
	auto ptn_lst = std::make_unique<TStringList>();
	if (GetSearchPairPtn(fext, ptn_lst.get())) {
		for (int i=0; i<ptn_lst->Count; i++) {
			UnicodeString ptn = ptn_lst->Strings[i];
			UnicodeString tmp;
			lst->Add(tmp.sprintf(L"PairBeginPtn%u=%s", i + 1, get_pre_tab(ptn).c_str()));
			lst->Add(tmp.sprintf(L"PairEndPtn%u=%s",   i + 1, get_post_tab(ptn).c_str()));
		}
	}

	return (lst->Count>1);
}
//---------------------------------------------------------------------------
