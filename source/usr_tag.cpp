//----------------------------------------------------------------------//
// タグ管理ユニット														//
//																		//
//----------------------------------------------------------------------//
#include "usr_file_ex.h"
#include "usr_tag.h"

//---------------------------------------------------------------------------
TagManager *usr_TAG = nullptr;

namespace {
class TagReadLockGuard
{
private:
	TMultiReadExclusiveWriteSynchronizer *Lock;

public:
	explicit TagReadLockGuard(TMultiReadExclusiveWriteSynchronizer *lock) : Lock(lock)
	{
		Lock->BeginRead();
	}

	~TagReadLockGuard()
	{
		Lock->EndRead();
	}

	TagReadLockGuard(const TagReadLockGuard&) = delete;
	TagReadLockGuard& operator=(const TagReadLockGuard&) = delete;
};

class TagWriteLockGuard
{
private:
	TMultiReadExclusiveWriteSynchronizer *Lock;

public:
	explicit TagWriteLockGuard(TMultiReadExclusiveWriteSynchronizer *lock) : Lock(lock)
	{
		Lock->BeginWrite();
	}

	~TagWriteLockGuard()
	{
		Lock->EndWrite();
	}

	TagWriteLockGuard(const TagWriteLockGuard&) = delete;
	TagWriteLockGuard& operator=(const TagWriteLockGuard&) = delete;
};

class CanvasColorGuard
{
private:
	TCanvas *Canvas;
	TColor FontColor;
	TColor BrushColor;

public:
	explicit CanvasColorGuard(TCanvas *canvas)
		: Canvas(canvas), FontColor(canvas->Font->Color), BrushColor(canvas->Brush->Color)
	{
	}

	~CanvasColorGuard()
	{
		Restore();
	}

	void Restore()
	{
		Canvas->Font->Color = FontColor;
		Canvas->Brush->Color = BrushColor;
	}

	CanvasColorGuard(const CanvasColorGuard&) = delete;
	CanvasColorGuard& operator=(const CanvasColorGuard&) = delete;
};

void BuildTagNameList(TStringList *data, TStringList *names)
{
	names->Sorted = true;
	names->Duplicates = System::Classes::dupIgnore;
	for (int i=0; i<data->Count; i++) {
		TStringDynArray tag_lst = SplitString(get_post_tab(data->Strings[i]), L';');
		for (int j=0; j<tag_lst.Length; j++) {
			UnicodeString tag = tag_lst[j];
			if (!tag.IsEmpty()) names->Add(tag);
		}
	}
}
}

//---------------------------------------------------------------------------
TagManager::TagManager(UnicodeString fnam)
	: TagDataTime(0),
	  Modified(false),
	  DefColor(clWhite),
	  TagRWLockOwner(std::make_unique<TMultiReadExclusiveWriteSynchronizer>()),
	  TagDataListOwner(std::make_unique<TStringList>()),
	  TagNameListOwner(std::make_unique<TStringList>()),
	  TagColListOwner(std::make_unique<TStringList>()),
	  FileName(fnam),
	  SortTags(false),
	  TagNameList(TagNameListOwner.get()),
	  TagDataList(TagDataListOwner.get()),
	  TagColList(TagColListOwner.get()),
	  TagRWLock(TagRWLockOwner.get())
{
	if (FileExists(FileName)) {
		TagDataTime = get_file_age(FileName);

		{
			TagWriteLockGuard lock(TagRWLock);
			TagDataList->LoadFromFile(FileName);
		}

		MakeTagNameList();
	}
}

//---------------------------------------------------------------------------
//ファイル・インデックスを取得
//！TagRWLock 内で使用すること
//---------------------------------------------------------------------------
int TagManager::GetIndex(UnicodeString fnam)
{
	if (fnam.IsEmpty()) return -1;

	UnicodeString f_str = ExcludeTrailingPathDelimiter(fnam) + L"\t";
	int idx = -1;

	for (int i=0; i<TagDataList->Count; i++) {
		if (StartsText(f_str, TagDataList->Strings[i])) {
			idx = i; break;
		}
	}

	return idx;
}

//---------------------------------------------------------------------------
//ファイルを更新
//---------------------------------------------------------------------------
bool TagManager::UpdateFile()
{
	try {
		TagWriteLockGuard lock(TagRWLock);
		if (Modified) {
			TagDataList->SaveToFile(FileName, TEncoding::UTF8);
			TagDataTime = get_file_age(FileName);
			Modified = false;
		}
		return true;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//タグ名リスト作成
//---------------------------------------------------------------------------
void TagManager::MakeTagNameList()
{
	auto names = std::make_unique<TStringList>();
	TagWriteLockGuard lock(TagRWLock);
	BuildTagNameList(TagDataList, names.get());
	TagNameList->Assign(names.get());
}

//---------------------------------------------------------------------------
//タイムスタンプが変化していたら再読み込み
//---------------------------------------------------------------------------
bool TagManager::Recycle()
{
	try {
		TagWriteLockGuard lock(TagRWLock);
		if (!FileExists(FileName)) return false;
		if (Modified) return false;

		TDateTime ft = get_file_age(FileName);
		if (TagDataTime==ft) return false;

		auto new_data = std::make_unique<TStringList>();
		auto new_names = std::make_unique<TStringList>();
		new_data->LoadFromFile(FileName);
		BuildTagNameList(new_data.get(), new_names.get());
		TagDataList->Assign(new_data.get());
		TagNameList->Assign(new_names.get());
		TagDataTime = get_file_age(FileName);
		Modified = false;
		return true;
	}
	catch (...) {
		return false;
	}
}

//---------------------------------------------------------------------------
//存在しない項目のタグデータを整理
//---------------------------------------------------------------------------
int TagManager::TrimData()
{
	int cnt = 0;
	int i = 0;

	{
		TagWriteLockGuard lock(TagRWLock);
		while (i<TagDataList->Count) {
			if (!file_exists(get_pre_tab(TagDataList->Strings[i]))) {
				TagDataList->Delete(i); cnt++;
			}
			else i++;
		}
		if (cnt>0) Modified = true;
	}

	UpdateFile();

	return cnt;
}

//---------------------------------------------------------------------------
//タグを取得
//---------------------------------------------------------------------------
UnicodeString TagManager::GetTags(UnicodeString fnam)
{
	TagReadLockGuard lock(TagRWLock);
	return GetDataTags(GetIndex(fnam));
}

//---------------------------------------------------------------------------
//タグの大小文字を既存のものに合わせ、空タグを除去
//既存になければ追加
//---------------------------------------------------------------------------
UnicodeString TagManager::NormTags(
	UnicodeString tags,
	bool sw_add)			//無ければ追加	(default = true)
{
	TagWriteLockGuard lock(TagRWLock);
	UnicodeString ret_str;

	for (;;) {
		UnicodeString tnam = split_tkn(tags, L';');
		if (!tnam.IsEmpty()) {
			int idx = TagNameList->IndexOf(tnam);
			if (idx==-1) {
				if (sw_add) TagNameList->Add(tnam);
			}
			else {
				tnam = TagNameList->Strings[idx];
			}
			cat_str_semicolon(ret_str, tnam);
		}
		if (tags.IsEmpty()) break;
	}

	if (sw_add) TagNameList->Sort();

	return ret_str;
}

//---------------------------------------------------------------------------
//指定ファイルのタグ情報を削除
//---------------------------------------------------------------------------
void TagManager::DelItem(UnicodeString fnam)
{
	TagWriteLockGuard lock(TagRWLock);
	int idx = GetIndex(fnam);
	if (idx!=-1) {
		TagDataList->Delete(idx);
		Modified = true;
	}
}

//---------------------------------------------------------------------------
//タグの設定
//---------------------------------------------------------------------------
void TagManager::SetTags(
	UnicodeString fnam,		//ファイル
	UnicodeString tags)		//追加タグ(;区切り)
{
	fnam = ExcludeTrailingPathDelimiter(fnam);
	if (fnam.IsEmpty()) return;

	TagWriteLockGuard lock(TagRWLock);
	int idx = GetIndex(fnam);
	bool changed = false;
	if (idx!=-1) {
		if (!tags.IsEmpty()) {
			UnicodeString new_data = fnam + L"\t" + tags;
			if (TagDataList->Strings[idx]!=new_data) {
				TagDataList->Strings[idx] = new_data;
				changed = true;
			}
		}
		else {
			TagDataList->Delete(idx);
			changed = true;
		}
	}
	else if (!tags.IsEmpty()) {
		TagDataList->Add(fnam + L"\t" + tags);
		changed = true;
	}
	if (changed) Modified = true;
}

//---------------------------------------------------------------------------
//タグの追加
//---------------------------------------------------------------------------
void TagManager::AddTags(
	UnicodeString fnam,		//ファイル
	UnicodeString tags)		//追加タグ(;区切り)
{
	if (tags.IsEmpty()) return;

	fnam = ExcludeTrailingPathDelimiter(fnam);
	if (fnam.IsEmpty()) return;

	TagWriteLockGuard lock(TagRWLock);
	int idx = GetIndex(fnam);
	if (idx!=-1) {
		UnicodeString tag_str = GetDataTags(idx);

		TStringDynArray tag_lst = SplitString(tag_str, L';');
		TStringDynArray add_lst = SplitString(tags, L';');
		for (int j=0; j<add_lst.Length; j++) {
			if (add_lst[j].IsEmpty()) continue;
			bool found = false;
			for (int k=0; k<tag_lst.Length && !found; k++) {
				found = SameText(add_lst[j], tag_lst[k]);
			}
			if (!found) cat_str_semicolon(tag_str, add_lst[j]);
		}

		UnicodeString new_data = fnam + L"\t" + tag_str;
		if (TagDataList->Strings[idx]!=new_data) {
			TagDataList->Strings[idx] = new_data;
			Modified = true;
		}
	}
	else {
		TagDataList->Add(fnam + L"\t" + tags);
		Modified = true;
	}
}

//---------------------------------------------------------------------------
//ファイル/ディレクトリ名の変更
//---------------------------------------------------------------------------
void TagManager::Rename(UnicodeString old_nam, UnicodeString new_nam)
{
	old_nam = ExcludeTrailingPathDelimiter(old_nam);
	new_nam = ExcludeTrailingPathDelimiter(new_nam);
	if (old_nam.IsEmpty() || new_nam.IsEmpty()) return;
	bool is_dir = ::PathIsDirectory(cv_ex_filename(new_nam).c_str());

	TagWriteLockGuard lock(TagRWLock);
	bool changed = false;
	for (int i=0; i<TagDataList->Count; i++) {
		UnicodeString lbuf = TagDataList->Strings[i];
		UnicodeString fnam = get_pre_tab(lbuf);
		if (SameText(fnam, old_nam)) {
			TagDataList->Strings[i] = new_nam + L"\t" + get_post_tab(lbuf);
			changed = true;
		}
		else if (is_dir) {
			UnicodeString old_path = IncludeTrailingPathDelimiter(old_nam);
			if (StartsText(old_path, fnam)) {
				fnam.Delete(1, old_path.Length());
				fnam.Insert(IncludeTrailingPathDelimiter(new_nam), 1);
				TagDataList->Strings[i] = fnam + L"\t" + get_post_tab(lbuf);
				changed = true;
			}
		}
	}
	if (changed) Modified = true;
}

//---------------------------------------------------------------------------
//タグのコピー
//---------------------------------------------------------------------------
void TagManager::Copy(UnicodeString from_nam, UnicodeString to_nam)
{
	UnicodeString tags = GetTags(from_nam);
	if (!tags.IsEmpty()) AddTags(to_nam, tags);
}

//---------------------------------------------------------------------------
//タグの改名
//---------------------------------------------------------------------------
int TagManager::RenTag(UnicodeString old_tag, UnicodeString new_tag)
{
	if (old_tag.IsEmpty() || new_tag.IsEmpty() || SameStr(old_tag, new_tag)) return 0;

	auto tlst = std::make_unique<TStringList>();
	int cnt = 0;
	{
		TagWriteLockGuard lock(TagRWLock);
		int idx_o = TagNameList->IndexOf(old_tag);
		int idx_c = TagColList->IndexOfName(old_tag);
		if (idx_o!=-1) {
			int idx_n = TagNameList->IndexOf(new_tag);
			//統合
			if (idx_n!=-1 && idx_n!=idx_o) {
				TagNameList->Delete(idx_o);
				if (idx_c!=-1) TagColList->Delete(idx_c);
			}
			//改名
			else {
				TagNameList->Strings[idx_o] = new_tag;
				if (idx_c!=-1) TagColList->Strings[idx_c] = new_tag + L"=" + TagColList->ValueFromIndex[idx_c];
			}
			TagNameList->Sort();
		}

		for (int i=0; i<TagDataList->Count; i++) {
			UnicodeString fnam;
			UnicodeString tags = GetDataTags(i, fnam);
			tlst->Text = ReplaceStr(tags, L";", L"\n") + L"\n";
			int idx_o = tlst->IndexOf(old_tag);
			if (idx_o!=-1) {
				int idx_n = tlst->IndexOf(new_tag);
				if (idx_n!=-1 && idx_n!=idx_o)
					tlst->Delete(idx_o);
				else
					tlst->Strings[idx_o] = new_tag;

				UnicodeString new_tags;
				for (int j=0; j<tlst->Count; j++) cat_str_semicolon(new_tags, tlst->Strings[j]);
				TagDataList->Strings[i] = fnam + L"\t" + new_tags;
				cnt++;
			}
		}
		if (cnt>0) Modified = true;
	}

	UpdateFile();

	return cnt;
}

//---------------------------------------------------------------------------
//タグデータの削除
//---------------------------------------------------------------------------
int TagManager::DelTagData(UnicodeString tag)
{
	if (tag.IsEmpty()) return 0;

	auto tlst = std::make_unique<TStringList>();
	int cnt = 0;
	int i = 0;
	{
		TagWriteLockGuard lock(TagRWLock);
		int idx = TagNameList->IndexOf(tag);
		if (idx==-1) return 0;
		TagNameList->Delete(idx);

		while (i<TagDataList->Count) {
			UnicodeString fnam;
			UnicodeString tags = GetDataTags(i, fnam);
			tlst->Text = ReplaceStr(tags, L";", L"\n") + L"\n";
			int idx = tlst->IndexOf(tag);
			if (idx!=-1) {
				tlst->Delete(idx);
				cnt++;

				UnicodeString upd_tags;
				for (int j=0; j<tlst->Count; j++) cat_str_semicolon(upd_tags, tlst->Strings[j]);

				if (upd_tags.IsEmpty()) {
					TagDataList->Delete(i);
				}
				else {
					TagDataList->Strings[i] = fnam + L"\t" + upd_tags;
					i++;
				}
			}
			else i++;
		}
		if (cnt>0) Modified = true;
	}

	UpdateFile();

	return cnt;
}

//---------------------------------------------------------------------------
//タグチェックリストの初期化
//戻り値: タグの最大表示幅
//---------------------------------------------------------------------------
int TagManager::IniCheckList(
	TCheckListBox *lp,
	UnicodeString tnam,		//選択するタグ		(default = EmptyStr)
	bool count_sw)			//使用数をカウント	(default = false)
{
	if (!lp) return 0;

	auto names = std::make_unique<TStringList>();
	{
		TagReadLockGuard lock(TagRWLock);
		names->Assign(TagNameList);
	}
	lp->Items->Assign(names.get());

	if (count_sw) CountTags(lp);

	int max_wd = 0;
	for (int i=0; i<lp->Count; i++) {
		lp->Checked[i] = false;
		max_wd = std::max(max_wd, lp->Canvas->TextWidth(lp->Items->Strings[i]));
	}

	if (!tnam.IsEmpty()) lp->ItemIndex = lp->Items->IndexOf(tnam);

	return max_wd;
}

//---------------------------------------------------------------------------
//リストチェックボックスからタグ文字列への反映
//---------------------------------------------------------------------------
UnicodeString TagManager::CheckToTags(TCheckListBox *lp, UnicodeString tags)
{
	if (!lp) return tags;

	bool end_sc = EndsStr(L";", tags);

	auto lst = std::make_unique<TStringList>();
	lst->Text = ReplaceStr(tags, L";", L"\n") + L"\n";

	for (int i=0; i<lp->Count; i++) {
		UnicodeString tnam = lp->Items->Strings[i];
		int idx = lst->IndexOf(tnam);
		if (idx==-1 && lp->Checked[i])
			lst->Add(tnam);
		else if (idx!=-1 && !lp->Checked[i])
			lst->Delete(idx);
	}

	UnicodeString ret_str, tag1;
	for (int i=0; i<lst->Count; i++) {
		UnicodeString tnam = lst->Strings[i];
		int idx = lp->Items->IndexOf(tnam);
		if (idx!=-1)
			cat_str_semicolon(ret_str, lp->Items->Strings[idx]);
		else
			cat_str_semicolon(tag1, tnam);
	}

	cat_str_semicolon(ret_str, tag1);

	if (end_sc) ret_str += L";";

	return ret_str;
}

//---------------------------------------------------------------------------
//タグの使用数をカウント
//---------------------------------------------------------------------------
void TagManager::CountTags(TCheckListBox *lp,
	bool clr_sw)	//tru = クリアのみ (default = false)
{
	if (!lp) return;

	for (int i=0; i<lp->Count; i++) lp->Items->Objects[i] = (TObject*)0;

	if (!clr_sw) {
		auto data = std::make_unique<TStringList>();
		{
			TagReadLockGuard lock(TagRWLock);
			data->Assign(TagDataList);
		}
		for (int i=0; i<data->Count; i++) {
			UnicodeString tags = get_post_tab(data->Strings[i]);
			while (!tags.IsEmpty()) {
				int idx = lp->Items->IndexOf(split_tkn(tags, L';'));
				if (idx!=-1) lp->Items->Objects[idx] = (TObject*)((NativeInt)lp->Items->Objects[idx] + 1);
			}
		}
	}

	lp->Repaint();
}

//---------------------------------------------------------------------------
//指定タグにマッチするリストを取得
//---------------------------------------------------------------------------
int TagManager::GetMatchList(
	UnicodeString tags,	//タグ
	bool and_sw,		//AND検索
	TStringList *lst)	//結果リスト
{
	if (!lst) return 0;

	TStringDynArray key_lst = split_strings_semicolon(tags);
	auto matches = std::make_unique<TStringList>();
	{
		TagReadLockGuard lock(TagRWLock);
		for (int i=0; i<TagDataList->Count; i++) {
			UnicodeString lbuf = TagDataList->Strings[i];
			TStringDynArray tag_lst = split_strings_semicolon(get_post_tab(lbuf));

			bool ok = and_sw;
			if (and_sw) {
				for (int j=0; j<key_lst.Length && ok; j++) {
					bool found = false;
					for (int k=0; k<tag_lst.Length && !found; k++) found = SameText(key_lst[j], tag_lst[k]);
					ok = found;
				}
			}
			else {
				for (int j=0; j<key_lst.Length && !ok; j++) {
					bool found = false;
					for (int k=0; k<tag_lst.Length && !found; k++) found = SameText(key_lst[j], tag_lst[k]);
					ok = found;
				}
			}

			if (ok) matches->Add(lbuf);
		}
	}
	lst->AddStrings(matches.get());
	return lst->Count;
}
//---------------------------------------------------------------------------
//すべてのタグ項目のリストを取得
//---------------------------------------------------------------------------
int TagManager::GetAllList(TStringList *lst)
{
	if (!lst) return 0;

	auto data = std::make_unique<TStringList>();
	{
		TagReadLockGuard lock(TagRWLock);
		data->Assign(TagDataList);
	}
	lst->Assign(data.get());
	return lst->Count;
}

//---------------------------------------------------------------------------
//ファイルにタグが付けられているか?
//---------------------------------------------------------------------------
bool TagManager::HasTag(UnicodeString fnam)
{
	TagReadLockGuard lock(TagRWLock);
	return (GetIndex(fnam)!=-1);
}

//---------------------------------------------------------------------------
//ファイルが指定タグにマッチするか?
//---------------------------------------------------------------------------
bool TagManager::Match(
	UnicodeString fnam,		//ファイル名
	UnicodeString ktags,	//タグ
	bool and_sw)			//AND検索
{
	UnicodeString ftags;
	{
		TagReadLockGuard lock(TagRWLock);
		ftags = GetDataTags(GetIndex(fnam));
	}
	if (ftags.IsEmpty() || ktags.IsEmpty()) return false;

	TStringDynArray tag_lst = split_strings_semicolon(ftags);
	TStringDynArray key_lst = split_strings_semicolon(ktags);

	bool ok = and_sw;
	if (and_sw) {
		for (int j=0; j<key_lst.Length && ok; j++) {
			bool found = false;
			for (int k=0; k<tag_lst.Length && !found; k++) found = SameText(key_lst[j], tag_lst[k]);
			ok = found;
		}
	}
	else {
		for (int j=0; j<key_lst.Length && !ok; j++) {
			bool found = false;
			for (int k=0; k<tag_lst.Length && !found; k++) found = SameText(key_lst[j], tag_lst[k]);
			ok = found;
		}
	}

	return ok;
}

//---------------------------------------------------------------------------
//タグ別カラーを取得
//---------------------------------------------------------------------------
TColor TagManager::GetColor(UnicodeString tag, TColor col_def)
{
	TagReadLockGuard lock(TagRWLock);
	TColor col = Graphics::clNone;
	if (!tag.IsEmpty()) {
		UnicodeString vstr = TagColList->Values[tag];
		if (!vstr.IsEmpty()) col = (TColor)vstr.ToIntDef(Graphics::clNone);
	}
	if (col==Graphics::clNone) col = col_def;
	return col;
}
//---------------------------------------------------------------------------
//タグ別カラーを設定
// tag : タグ名 (EmptyStr の場合 DefColor を設定)
// col : 色
//---------------------------------------------------------------------------
void TagManager::SetColor(UnicodeString tag, TColor col)
{
	TagWriteLockGuard lock(TagRWLock);
	if (tag.IsEmpty()) {
		DefColor = col;
		return;
	}

	UnicodeString tmp;
	int idx = TagColList->IndexOfName(tag);
	if (idx!=-1)
		TagColList->ValueFromIndex[idx] = tmp.sprintf(L"%d", col);
	else
		TagColList->Add(tmp.sprintf(L"%s=%d", tag.c_str(), col));
}
//---------------------------------------------------------------------------
//タグの描画
//  #: で始まる場合 AND/OR 付き
//---------------------------------------------------------------------------
void TagManager::DrawTags(
	UnicodeString tags,
	TCanvas *cv,
	int x, int y,		//表示位置
	TColor col_rev,		//指定背景色で反転表示	(default = clNone : 通常表示)
	bool blk_sw)		//ブロック記号を表示	(default = false)
{
	if (!cv) return;
	CanvasColorGuard color_guard(cv);

	UnicodeString tag_hd = L"#:";
	UnicodeString tag_opt;
	if (remove_top_s(tags, tag_hd)) {
		cv->TextOut(x, y, tag_hd);
		x += cv->TextWidth(tag_hd + L" ");
		tag_opt = tags.Pos(L'|')? L"(OR)" : tags.Pos(L';')? L"(AND)" : L"";
		tags = ReplaceStr(tags, L"|", L";");
	}

	auto tlst = std::make_unique<TStringList>();
	UnicodeString tag = Trim(split_tkn(tags, L';'));
	while (!tag.IsEmpty()) {
		tlst->Add(tag);
		tag = Trim(split_tkn(tags, L';'));
	}

	if (SortTags) tlst->Sort();

	bool rev = (col_rev!=Graphics::clNone);
	TColor def_color;
	{
		TagReadLockGuard lock(TagRWLock);
		def_color = DefColor;
	}

	for (int i=0; i<tlst->Count; i++) {
		UnicodeString tag = tlst->Strings[i];
		TColor col_tag = GetColor(tag, def_color);

		if (i==0 && blk_sw) {
			UnicodeString blk = L"\u2588 ";
			cv->Font->Color = col_tag;
			cv->TextOut(x, y, blk);
			x += cv->TextWidth(blk);
		}

		if (rev) {
			cv->Font->Color  = col_rev;
			cv->Brush->Color = col_tag;
		}
		else {
			cv->Font->Color = col_tag;
		}

		cv->TextOut(x, y, tag);
		x += cv->TextWidth(tag + L" ");
	}

	color_guard.Restore();
	if (!tag_opt.IsEmpty()) cv->TextOut(x, y, tag_opt);
}
//---------------------------------------------------------------------------
