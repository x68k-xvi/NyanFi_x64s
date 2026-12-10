//----------------------------------------------------------------------//
// GREP処理スレッド														//
//----------------------------------------------------------------------//
#include "usr_str.h"
#include "usr_file_ex.h"
#include "usr_xd2tx.h"
#include "file_filter.h"
#include "grep_thread.h"
#include "Global.h"
#include <algorithm>

#pragma package(smart_init)

//---------------------------------------------------------------------------
__fastcall TGrepThread::TGrepThread(bool CreateSuspended, int id, TStringList *file_list,
		std::atomic<int> *next_file_index, UnicodeString kwd, GrepOption opt, UnicodeString filter)
	: TThread(CreateSuspended),
	  ID(id),
	  Keyword(kwd),
	  Filter(filter),
	  Options(opt),
	  FileList(file_list),
	  NextFileIndex(next_file_index),
	  FileCount(file_list? file_list->Count : 0),
	  MatchFileCount(0),
	  ResultList(std::make_unique<TStringList>())
{
	Priority		= tpNormal;
	FreeOnTerminate = false;
}

//---------------------------------------------------------------------------
void __fastcall TGrepThread::AddResult()
{
	if (!Closing && GrepResultBuff) GrepResultBuff->AddStrings(ResultList.get());
}

//---------------------------------------------------------------------------
void __fastcall TGrepThread::SearchFile()
{
	try {
		if (!file_exists(FileName)) Abort();
		auto f_buf = std::make_unique<TStringList>();
		UnicodeString fext = get_extension(FileName);
		if (xd2tx_TestExt(fext)) {
			if (!xd2tx_Extract(FileName, f_buf.get()))  Abort();
		}
		else {
			if (load_text_ex(FileName, f_buf.get())==0) Abort();
		}

		//フィルタの初期化
		auto FLT = std::make_unique<FileFilter>();
		FilterOption opt;
		opt << foIsGrep;
		if (Options.Contains(goExcludeTag)) opt << foExcludeTag;
		FLT->Initialize(FileName, f_buf.get(), Filter, opt);

		TRegExOptions re_opt;
		if (!Options.Contains(goCaseSens)) re_opt << roIgnoreCase;

		//DFMオブジェクト
		if (!FLT->objType.IsEmpty() && !FLT->propName.IsEmpty()) {
			conv_DfmText(f_buf.get());

			int lp = 0;
			while (lp<f_buf->Count && !Terminated) {
				UnicodeString lbuf = Trim(f_buf->Strings[lp++]);
				if (StartsStr(L"object", lbuf)) {
					lbuf = Trim(get_tkn_r(lbuf, L"object"));
					UnicodeString onam = lbuf.Pos(L":")? get_tkn(lbuf, L":") : UnicodeString(L"<anonymous>");
					UnicodeString otyp = lbuf.Pos(L":")? get_tkn_r(lbuf, L": ") : lbuf;
					if (FLT->objType==L"*" || str_match(FLT->objType, otyp)) {
						while (lp<f_buf->Count && !Terminated) {
							lbuf = Trim(f_buf->Strings[lp++]);
							if (SameText(lbuf, L"end") || !lbuf.Pos(L"=")) break;
							if (FLT->propName==L"*" || str_match(FLT->propName, Trim(get_tkn(lbuf, L"=")))) {
								UnicodeString vbuf = Trim(get_tkn_r(lbuf, L"="));
								if (vbuf==L"(") {
									for (;lp<f_buf->Count && !Terminated; lp++) {
										if (vbuf!=L"(") vbuf += L", ";
										vbuf += f_buf->Strings[lp];
										if (EndsStr(L")", vbuf)) break;
									}
								}
								else if (vbuf==L"{") {
									for (;lp<f_buf->Count && !Terminated; lp++) {
										if (vbuf!=L"{") vbuf += L", ";
										vbuf += f_buf->Strings[lp];
										if (EndsStr(L"}", vbuf)) break;
									}
								}

								bool found = false;
								if (Options.Contains(goRegEx)) {
									TMatch mt = TRegEx::Match(vbuf, Keyword, re_opt);
									if (mt.Success) {
										found = Options.Contains(goWord)? is_word(vbuf, mt.Index, mt.Length) : true;
									}
								}
								else {
									found = find_mlt(Keyword, vbuf, Options.Contains(goAnd), false,
												Options.Contains(goCaseSens), Options.Contains(goWord));
								}
								if (found) {
									UnicodeString itmstr;	//ファイル名 [TAB] 行番号:Idx:0 [TAB] マッチ行
									UnicodeString s = otyp + L"." + onam + L"." + get_tkn(lbuf, L"=") + L"= ";
									itmstr.sprintf(L"%s\t%d:%d:0\t%s\n",
										FileName.c_str(), lp, s.Length() + 1, (s + vbuf).c_str());
									ResultList->AddObject(itmstr, (TObject*)(NativeInt)IndexTag);
									if (Options.Contains(goOneMatch)) break;
								}
							}
						}
					}
					if (Options.Contains(goOneMatch) && ResultList->Count>0) break;
				}
			}
		}
		//通常
		else {
			int top_line = std::max(FLT->topLine, 0);
			int end_line = std::min(FLT->endLine, f_buf->Count - 1);
			for (int lp=top_line; lp<=end_line && !Terminated; lp++) {
				int r_idx, r_len;
				UnicodeString lbuf;
				UnicodeString sbuf = FLT->GetLinePart(lp, r_idx, r_len, lbuf);

				bool found = false;
				if (Options.Contains(goRegEx)) {
					TMatch mt = TRegEx::Match(sbuf, Keyword, re_opt);
					if (mt.Success) {
						found = Options.Contains(goWord)? is_word(sbuf, mt.Index, mt.Length) : true;
					}
				}
				else {
					found = find_mlt(Keyword, sbuf,
								Options.Contains(goAnd), false, Options.Contains(goCaseSens), Options.Contains(goWord));
				}

				if (found) {
					UnicodeString itmstr;	//ファイル名 [TAB] 行番号:Idx:Len [TAB] マッチ行\n次3行
					itmstr.sprintf(L"%s\t%d:%d:%d\t%s\n", FileName.c_str(), lp + 1, r_idx, r_len, lbuf.c_str());
					//次3行分を付加(空行は除くが、\nは挿入)
					int p = lp + 1;
					int lcnt = 0;
					while (p<f_buf->Count && lcnt<3 && !Terminated) {
						UnicodeString tmp = FLT->GetDispLine(p++);
						if (tmp.IsEmpty()) {
							itmstr += L"\n";
							continue;
						}
						itmstr.cat_sprintf(L"%s\n", tmp.c_str());
						lcnt++;
					}

					ResultList->AddObject(itmstr, (TObject*)(NativeInt)IndexTag);
					if (Options.Contains(goOneMatch)) break;
				}
			}
		}

	}
	catch (...) {
		;
	}
}

//---------------------------------------------------------------------------
void __fastcall TGrepThread::Execute()
{
	for (;;) {
		if (Terminated) break;
		int file_index = NextFileIndex->fetch_add(1);
		if (file_index>=FileCount) break;

		FileName = FileList->Strings[file_index];
		IndexTag = file_index + 1;
		int result_count = ResultList->Count;
		SearchFile();
		if (!Terminated && ResultList->Count>result_count) MatchFileCount++;
	}

	if (!Terminated && ResultList->Count>0) Synchronize(&AddResult);

	if (!Closing && Application) {
		HWND main_handle = Application->MainFormHandle;
		if (::IsWindow(main_handle)) {
			int result_count = Terminated? 0 : ResultList->Count;
			::PostMessage(main_handle, WM_NYANFI_GREP_END, (WPARAM)ID, (LPARAM)result_count);
		}
	}

}
//---------------------------------------------------------------------------
