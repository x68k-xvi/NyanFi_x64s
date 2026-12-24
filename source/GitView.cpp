//----------------------------------------------------------------------//
// NyanFi																//
//  Gitビューア															//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "FileInfDlg.h"
#include "GitTag.h"
#include "GenInfDlg.h"
#include "InpExDlg.h"
#include "GitGrep.h"
#include "GitView.h"
#include <utility>

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TGitViewer *GitViewer = nullptr;

namespace {
UnicodeString GetGitRecordKey(const git_rec *gp)
{
	if (!gp) return EmptyStr;
	if (gp->is_work) return L"work";
	if (gp->is_index) return L"index";
	if (gp->is_stash) return L"stash:" + gp->stash;
	return gp->hash.IsEmpty()? EmptyStr : L"commit:" + gp->hash;
}

UnicodeString GetGitDiffPath(const UnicodeString &line)
{
	if (line.Pos(L" | ")) return Trim(get_tkn(line, L" | "));
	if (line.Pos(L"? ")) return Trim(get_tkn_r(line, L"? "));
	return EmptyStr;
}

class GitBusyGuard
{
	TGitViewer *FViewer;
	bool FPrevious;

public:
	explicit GitBusyGuard(TGitViewer *viewer)
		: FViewer(viewer),
		  FPrevious(viewer->GitBusy)
	{
		FViewer->GitBusy = true;
	}

	~GitBusyGuard()
	{
		FViewer->GitBusy = FPrevious;
	}
};

class HintHandleGuard
{
	UsrHintWindow *FHint;

public:
	explicit HintHandleGuard(UsrHintWindow *hint)
		: FHint(hint)
	{
	}

	~HintHandleGuard()
	{
		Release();
	}

	void Release()
	{
		if (FHint) {
			FHint->ReleaseHandle();
			FHint = NULL;
		}
	}
};

class ListBoxItemsUpdateGuard
{
	TListBox *ListBox;

public:
	explicit ListBoxItemsUpdateGuard(TListBox *list_box) : ListBox(list_box)
	{
		ListBox->Items->BeginUpdate();
	}

	~ListBoxItemsUpdateGuard()
	{
		ListBox->Items->EndUpdate();
	}

	ListBoxItemsUpdateGuard(const ListBoxItemsUpdateGuard&) = delete;
	ListBoxItemsUpdateGuard& operator=(const ListBoxItemsUpdateGuard&) = delete;
};
}

//---------------------------------------------------------------------------
__fastcall TGitViewer::TGitViewer(TComponent* Owner)
	: TForm(Owner),
	  AutoCrlf(false),
	  KeyHandled(false),
	  WarnList(std::make_unique<TStringList>()),
	  StatusList(std::make_unique<TStringList>()),
	  Staged(false),
	  MaxGrWidth(0),
	  MaxAnWidth(0),
	  MaxDfWidth(0),
	  LastBrListIdx(-1),
	  LastCmListIdx(-1),
	  LastDfListIdx(-1),
	  HistoryLimit(GIT_DEF_HISTLIMIT),
	  FGitBusy(false)
{
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FormCreate(TObject *Sender)
{
	BranchScrPanel = std::make_unique<UsrScrollPanel>(BranchPanel, BranchListBox, USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);
	CommitScrPanel = std::make_unique<UsrScrollPanel>(CommitPanel, CommitListBox, USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);
	DiffScrPanel   = std::make_unique<UsrScrollPanel>(DiffPanel,   DiffListBox,   USCRPNL_FLAG_P_WP | USCRPNL_FLAG_L_WP);

	MsgHint = std::make_unique<UsrHintWindow>(this);
	AssignScaledFont(MsgHint->Font, HintFont, this);

	Staged     = false;
	KeyHandled = false;
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	Caption = yen_to_delimiter(WorkDir) + L" - Gitビューア";

	IniFile->LoadPosInfo(this, DialogCenter);

	setup_ToolBar(FindBar);
	setup_ToolBar(DiffBar);

	set_ListBoxItemHi(BranchListBox, ListFont);
	set_UsrScrPanel(BranchScrPanel.get());
	set_ListBoxItemHi(CommitListBox, ListFont);
	set_UsrScrPanel(CommitScrPanel.get());
	set_ListBoxItemHi(DiffListBox,	 ListFont);
	set_UsrScrPanel(DiffScrPanel.get());

	BranchPanel->Width    = IniFile->ReadScaledIntGen(L"GitViewBranchWidth", 200, this);
	RL_Panel->Height      = IniFile->ReadScaledIntGen(L"GitViewDiffHeight",	120, this);
	FindCommitEdit->Width = IniFile->ReadScaledIntGen(L"GitViewFindWidth",	200, this);

	ShowRBranchAction->Checked  = IniFile->ReadBoolGen(L"GitViewShowRBranch", true);
	ShowTagAction->Checked      = IniFile->ReadBoolGen(L"GitViewShowTag", true);
	DescTagAction->Checked      = IniFile->ReadBoolGen(L"GitViewDescTag", false);
	ShowBranchesAction->Checked = IniFile->ReadBoolGen(L"GitViewShowBranches");
	ShowRemoteAction->Checked   = IniFile->ReadBoolGen(L"GitViewShowRemote");
	ShowAuthorAction->Checked   = IniFile->ReadBoolGen(L"GitViewShowAuthor");

	CommitSplitter->Color = get_SplitterCol();
	DiffSplitter->Color   = get_SplitterCol();
	BranchListBox->Color  = get_ListBgCol();
	CommitListBox->Color  = get_ListBgCol();
	DiffListBox->Color	  = get_ListBgCol();

	set_EditColor(FindCommitEdit, true);

	::PostMessage(Handle, WM_FORM_SHOWED, 0, 0);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::WmFormShowed(TMessage &msg)
{
	Repaint();

	AutoCrlf   = SameText(Trim(GitExeStr(L"config --get core.autocrlf")), L"true");
	RetArcFile = EmptyStr;

	UpdateCommitList();
	CommitListBox->SetFocus();
}

//---------------------------------------------------------------------------
void __fastcall TGitViewer::FormClose(TObject *Sender, TCloseAction &Action)
{
	WaitTimer->Enabled = false;

	BranchListBox->Clear();
	DiffListBox->Clear();
	ClearCommitList();

	FilterName  = EmptyStr;
	HistoryCommitID = EmptyStr;
	HistoryLimit = GIT_DEF_HISTLIMIT;

	IniFile->SavePosInfo(this);
	IniFile->WriteScaledIntGen(L"GitViewBranchWidth",	BranchPanel->Width, this);
	IniFile->WriteScaledIntGen(L"GitViewDiffHeight",	RL_Panel->Height, this);
	IniFile->WriteScaledIntGen(L"GitViewFindWidth",		FindCommitEdit->Width, this);
	IniFile->WriteBoolGen(L"GitViewShowRBranch",	ShowRBranchAction);
	IniFile->WriteBoolGen(L"GitViewShowTag",		ShowTagAction);
	IniFile->WriteBoolGen(L"GitViewDescTag",		DescTagAction);
	IniFile->WriteBoolGen(L"GitViewShowBranches",	ShowBranchesAction);
	IniFile->WriteBoolGen(L"GitViewShowRemote",		ShowRemoteAction);
	IniFile->WriteBoolGen(L"GitViewShowAuthor",		ShowAuthorAction);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if (SameText(KeyStr, L"F5"))
		UpdateLogAction->Execute();
	else
		SpecialKeyProc(this, Key, Shift, L"hid00090.htm#GitViewer");
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::BranchPanelResize(TObject *Sender)
{
	BranchScrPanel->UpdateKnob();
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CommitPanelResize(TObject *Sender)
{
	CommitScrPanel->UpdateKnob();
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DiffPanelResize(TObject *Sender)
{
	DiffScrPanel->UpdateKnob();
}

//---------------------------------------------------------------------------
//git実行結果文字列を取得
//  必要に応じて一覧を更新
//---------------------------------------------------------------------------
UnicodeString __fastcall TGitViewer::GitExeStr(UnicodeString prm)
{
	UnicodeString cmd = get_tkn(prm, L' ');
	if (SameText(L"archive", cmd)) CommitListBox->Invalidate();
	auto o_lst = std::make_unique<TStringList>();
	DWORD exit_code;
	bool res;
	{
		GitBusyGuard busy(this);
		res = GitShellExe(prm, WorkDir, o_lst.get(), &exit_code);
	}

	UnicodeString ret_str;
	if (res) {
		if (exit_code!=0) {
			msgbox_ERR(o_lst->Text);
		}
		else {
			ret_str = o_lst->Text;
			//状態を更新
			if (StartsText(L"reset HEAD", prm) || contained_wd_i(L"add|rm", cmd)) {
				UnicodeString stt_str;
				{
					GitBusyGuard busy(this);
					stt_str = get_post_tab(UpdateStatusList());
				}
				if (!stt_str.IsEmpty()) {
					UnicodeString stt_wk = get_pre_tab(stt_str);
					UnicodeString stt_ix = get_post_tab(stt_str);

					TListBox *c_lp = CommitListBox;
					int cnt = 0;
					for (int i=0; i<c_lp->Count && cnt<2; i++) {
						git_rec *gp = (git_rec *)c_lp->Items->Objects[i];
						if (gp->is_work) {
							gp->msg = get_pre_tab(stt_str);
							gp->diff_inf = EmptyStr;
							cnt++;
						}
						else if (gp->is_index) {
							gp->msg = get_post_tab(stt_str);
							gp->diff_inf = EmptyStr;
							cnt++;
						}
					}
					c_lp->Invalidate();
					UpdateDiffList(true);
				}
			}
			//コミット履歴を更新
			else if (!contained_wd_i(L"archive|cat-file|config|difftool|gui|rev-parse|show", cmd)) {
				UpdateCommitList();
			}
		}
	}
	return ret_str;
}
//---------------------------------------------------------------------------
//git実行結果を TStringDynArray で取得
//  エラー表示/ 一覧の更新は行わない/ 警告を分離取得
//---------------------------------------------------------------------------
TStringDynArray __fastcall TGitViewer::GitExeStrArray(UnicodeString prm)
{
	auto o_lst = std::make_unique<TStringList>();
	DWORD exit_code;
	bool res;
	{
		GitBusyGuard busy(this);
		res = GitShellExe(prm, WorkDir, o_lst.get(), &exit_code);
	}

	TStringDynArray ret_array;
	if (res && exit_code==0) {
		split_GitWarning(o_lst.get(), WarnList.get());
		ret_array.Length = o_lst->Count;
		for (int i=0; i<o_lst->Count; i++) ret_array[i] = o_lst->Strings[i];
	}
	return ret_array;
}

//---------------------------------------------------------------------------
//git実行結果をリストで取得 (ヒント表示可)
//---------------------------------------------------------------------------
bool __fastcall TGitViewer::GitExeList(UnicodeString prm, TStringList *o_lst, UnicodeString hint)
{
	std::unique_ptr<TStringList> discard_list;
	if (!o_lst) {
		discard_list = std::make_unique<TStringList>();
		o_lst = discard_list.get();
	}
	if (!hint.IsEmpty()) MsgHint->ShowMsgHint(hint, this, col_bgHint);
	HintHandleGuard hint_guard(!hint.IsEmpty()? MsgHint.get() : nullptr);

	DWORD exit_code;
	bool res;
	{
		GitBusyGuard busy(this);
		res = (GitShellExe(prm, WorkDir, o_lst, &exit_code) && exit_code==0);
	}

	return res;
}

//---------------------------------------------------------------------------
git_rec * __fastcall TGitViewer::cre_GitRec(UnicodeString msg)
{
	auto record  = std::make_unique<git_rec>();
	git_rec *gp  = record.get();
	gp->is_head  = false;
	gp->is_work  = false;
	gp->is_index = false;
	gp->is_stash = false;
	gp->msg 	 = msg;
	CommitRecords.emplace_back(std::move(record));
	return gp;
}

//---------------------------------------------------------------------------
void __fastcall TGitViewer::ClearCommitList()
{
	TListBox *lp = CommitListBox;
	lp->Clear();
	CommitRecords.clear();

	LastBrListIdx = LastCmListIdx = LastDfListIdx = -1;
	MaxGrWidth = lp->ItemHeight;
	MaxAnWidth = 0;

	WarnList->Clear();
	StatusList->Clear();
	Staged = false;
}

//---------------------------------------------------------------------------
//状態リストの更新
//  戻り値: 全体の状態 [TAB ] ワーキングツリー [TAB] インデックス
//---------------------------------------------------------------------------
UnicodeString __fastcall TGitViewer::UpdateStatusList()
{
	StatusList->Clear();
	Staged = false;

	auto o_lst = std::make_unique<TStringList>();
	if (get_GitStatusList(WorkDir, o_lst.get())>=0) {
		StatusList->Assign(o_lst.get());
		return get_GitStatusStr(o_lst.get(), &Staged);
	}

	return EmptyStr;
}

//---------------------------------------------------------------------------
//コミット一覧を更新
//---------------------------------------------------------------------------
void __fastcall TGitViewer::UpdateCommitList(
	UnicodeString commit_id)	//対象コミットID	(default = EmptyStr : HEAD)
{
	GitBusyGuard busy(this);
	WaitTimer->Enabled = false;
	HistoryCommitID = commit_id;
	UnicodeString selected_key = GetGitRecordKey(GetCurCommitPtr());
	TListBox *c_lp = CommitListBox;
	ListBoxItemsUpdateGuard update_guard(c_lp);
	ClearCommitList();
	CommitScrPanel->ClearHitLine();
	MsgHint->ShowMsgHint(L"ファイル抽出中...", c_lp, col_bgHint);
	HintHandleGuard hint_guard(MsgHint.get());

	auto c_lst = std::make_unique<TStringList>();
	auto o_lst = std::make_unique<TStringList>();

	//Stash
	UnicodeString prm = L"stash list";
	if (GitShellExe(prm, WorkDir, o_lst.get(), NULL, WarnList.get()) && o_lst->Count>0) {
		git_rec *gp;
		for (int i=0; i<o_lst->Count; i++) {
			UnicodeString lbuf = o_lst->Strings[i];
			gp = cre_GitRec();
			gp->graph	 = L"*";
			gp->is_stash = true;
			gp->stash	 = split_tkn(lbuf, L": ");
			gp->msg		 = lbuf;
			c_lst->AddObject(EmptyStr, (TObject *)gp);
		}
		//セパレータ
		gp = cre_GitRec();
		gp->graph = L"-";
		c_lst->AddObject(EmptyStr, (TObject *)gp);
	}

	//ワーキングツリー/インデックス
	UnicodeString stt_str = get_post_tab(UpdateStatusList());
	if (!stt_str.IsEmpty()) {
		UnicodeString stt_wk = get_pre_tab(stt_str);
		UnicodeString stt_ix = get_post_tab(stt_str);

		//ワーキングツリー
		git_rec *gp  = cre_GitRec(stt_wk);
		gp->is_work  = true;
		gp->graph	 = L"*";

		c_lst->AddObject(EmptyStr, (TObject *)gp);
		//インデックス
		gp  = cre_GitRec(stt_ix);
		gp->is_index = true;
		gp->graph	 = L"*";
		c_lst->AddObject(EmptyStr, (TObject *)gp);
		//セパレータ
		gp  = cre_GitRec();
		gp->graph	= L"-";
		c_lst->AddObject(EmptyStr, (TObject *)gp);
	}

	//コミット履歴
	prm = L"log --graph --decorate=full";
	if (ShowBranchesAction->Checked && commit_id.IsEmpty()) prm += L" --branches";
	if (HistoryLimit>0) prm.cat_sprintf(L" -%u", HistoryLimit);
	if (!FilterName.IsEmpty()) prm += L" --follow";
	prm += L" --date=format:\"%Y/%m/%d %H:%M:%S\" --pretty=format:\"\t%H\t%P\t%ad\t%s\t%d\t%an\"";
	if (!commit_id.IsEmpty())  prm.cat_sprintf(L" %s", commit_id.c_str());
	if (!FilterName.IsEmpty()) prm.cat_sprintf(L" -- \"%s\"", FilterName.c_str());

	//グラフ / コミットID / 親ID / 日時 / 件名 / ブランチ / タグ / Author名
	int idx_h = -1;
	UnicodeString last_parent;
	DWORD exit_code;
	o_lst->Clear();
	if (GitShellExe(prm, WorkDir, o_lst.get(), &exit_code, WarnList.get()) && exit_code==0 && o_lst->Count>0) {
		int max_gr_len = 0, max_an_wd = 0;
		for (int i=0; i<o_lst->Count; i++) {
			UnicodeString lbuf = o_lst->Strings[i];
			TStringDynArray ibuf = split_strings_tab(lbuf);
			if (ibuf.Length>0) {
				git_rec *gp = cre_GitRec();
				gp->graph	= ibuf[0];
				max_gr_len	= std::max(max_gr_len, gp->graph.Length());

				UnicodeString br_str;
				if (ibuf.Length==7) {
					gp->hash   = ibuf[1];
					gp->parent = last_parent = ibuf[2];
					gp->msg    = ibuf[4];
					gp->author = ibuf[6];
					max_an_wd = std::max(max_an_wd, c_lp->Canvas->TextWidth(gp->author));

					TStringDynArray b_buf = SplitString(get_in_paren(ibuf[5]), L",");
					for (int j=0; j<b_buf.Length; j++) {
						UnicodeString ss = Trim(b_buf[j]);
						if (remove_top_s(ss, L"tag: refs/tags/")) {
							if (!gp->tags.IsEmpty()) gp->tags += L"\t";
							gp->tags += ss;
							ss = L"tag: " + ss;
						}
						else if (remove_top_s(ss, L"refs/remotes/")) {
							if (!EndsStr(L"/HEAD", ss)) gp->branch_r = ss;
						}
						else {
							if (remove_top_s(ss, L"HEAD -> refs/heads/"))
								ss = L"HEAD -> " + ss;
							else
								remove_top_s(ss, L"refs/heads/");
							gp->is_head |= StartsStr(L"HEAD -> ", ss) || SameStr(ss, L"HEAD");
							if (!gp->branch.IsEmpty()) gp->branch += L",";
							gp->branch += ss;
						}
						if (!ss.IsEmpty()) ins_sep_cat(br_str, L", ", ss);
					}

					try {
						gp->f_time = str_to_DateTime(ibuf[3]);
					}
					catch (...) {
						gp->f_time = 0;
						Application->HandleException(this);
					}
				}

				lbuf = gp->hash.SubString(1, 7);
				if (ShowAuthorAction->Checked) lbuf.cat_sprintf(L" %s", gp->author.c_str());
				lbuf.cat_sprintf(L" %s %s", br_str.c_str(), gp->msg.c_str());
				int idx = c_lst->AddObject(lbuf, (TObject *)gp);
				if (gp->is_head) idx_h = idx;
			}
		}

		MaxGrWidth = (max_gr_len + 1) * c_lp->ItemHeight / 3;
		MaxAnWidth = max_an_wd;

		//残りのコミット数
		if (!last_parent.IsEmpty()) {
			prm.sprintf(L"rev-list --count %s", last_parent.c_str());
			if (!FilterName.IsEmpty()) prm.cat_sprintf(L" -- %s", add_quot_if_spc(FilterName).c_str());
			o_lst->Clear();
			if (GitShellExe(prm, WorkDir, o_lst.get(), NULL, WarnList.get()) && o_lst->Count>0) {
				int cnt = o_lst->Strings[0].ToIntDef(0);
				if (cnt>0) {
					git_rec *gp = cre_GitRec(
						UnicodeString().sprintf(L"……… これ以前に %u 個のコミットがあります ………", cnt));
					gp->graph = L"#";
					c_lst->AddObject(EmptyStr, (TObject *)gp);
				}
			}
		}
	}

	bool selection_restored = false;
	if (!selected_key.IsEmpty()) {
		for (int i=0; i<c_lst->Count; i++) {
			git_rec *gp = (git_rec *)c_lst->Objects[i];
			if (SameStr(GetGitRecordKey(gp), selected_key)) {
				idx_h = i;
				selection_restored = true;
				break;
			}
		}
	}

	if (idx_h==-1) idx_h = 0;

	//リストボックスに割り当て
	c_lp->Items->Assign(c_lst.get());
	SetCommitListIndex(idx_h);
	WaitTimer->Enabled = false;
	UpdateDiffList(selection_restored);
	UpdateSearchHighlights();
	CommitScrPanel->UpdateKnob();

	hint_guard.Release();

	UpdateBranchList();

	if (WarnList->Count>0) msgbox_WARN(WarnList->Text);
}

//---------------------------------------------------------------------------
//ブランチ一覧の更新
//---------------------------------------------------------------------------
void __fastcall TGitViewer::UpdateBranchList()
{
	GitBusyGuard busy(this);

	//ローカル
	TListBox *b_lp = BranchListBox;
	ListBoxItemsUpdateGuard update_guard(b_lp);
	b_lp->Clear();
	int idx = -1;
	RefHEAD = EmptyStr;
	auto o_lst = std::make_unique<TStringList>();
	if (GitShellExe(L"branch", WorkDir, o_lst.get(), NULL, WarnList.get())) {
		auto lst = std::make_unique<TStringList>();
		lst->AddObject(L"ブランチ", (TObject *)(NativeInt)(GIT_FLAG_HDRLN|GIT_FLAG_LOCAL));
		for (int i=0; i<o_lst->Count; i++) {
			UnicodeString lbuf = o_lst->Strings[i];
			bool is_hd = remove_top_s(lbuf, L'*');
			lst->AddObject(Trim(lbuf), (TObject *)(NativeInt)(GIT_FLAG_LOCAL | (is_hd? GIT_FLAG_HEAD : 0)));
			if (is_hd) {
				idx = lst->Count - 1;
				RefHEAD = lbuf;
			}
		}
		b_lp->Items->Assign(lst.get());
	}
	//リモート
	if (ShowRBranchAction->Checked) {
		o_lst->Clear();
		if (GitShellExe(L"branch -r", WorkDir, o_lst.get(), NULL, WarnList.get())) {
			auto lst = std::make_unique<TStringList>();
			lst->AddObject(EmptyStr, (TObject *)(NativeInt)GIT_FLAG_BLANK);
			lst->AddObject(L"リモート", (TObject *)(NativeInt)(GIT_FLAG_HDRLN|GIT_FLAG_REMOTE));
			for (int i=0; i<o_lst->Count; i++) {
				UnicodeString lbuf = Trim(o_lst->Strings[i]);
				bool is_hd = ContainsStr(lbuf, L"/HEAD -> ");
				if (is_hd) lbuf = get_tkn_r(lbuf, L"/HEAD -> ");
				if (lst->IndexOf(lbuf)==-1) {
					lst->AddObject(lbuf, (TObject *)(NativeInt)(GIT_FLAG_REMOTE | (is_hd? GIT_FLAG_HEAD : 0)));
				}
			}
			b_lp->Items->AddStrings(lst.get());
		}
	}
	//タグ
	if (ShowTagAction->Checked) {
		o_lst->Clear();
	UnicodeString prm = L"tag --sort=";
	prm += (DescTagAction->Checked? L"-v:refname" : L"v:refname");
		if (GitShellExe(prm, WorkDir, o_lst.get(), NULL, WarnList.get())) {
			//コミット一覧にあるタグのリストを作成
			auto tag_lst = std::make_unique<TStringList>();
			tag_lst->CaseSensitive = true;
			tag_lst->Sorted = true;
			tag_lst->Duplicates = System::Types::TDuplicates::dupIgnore;
			for (int i=0; i<CommitListBox->Count; i++) {
				git_rec *gp = (git_rec *)CommitListBox->Items->Objects[i];
				if (!gp->tags.IsEmpty()) {
					TStringDynArray t_lst = split_strings_tab(gp->tags);
					for (int j=0; j<t_lst.Length; j++) {
						tag_lst->Add(t_lst[j]);
					}
				}
			}
			//タグ項目を追加
			auto lst = std::make_unique<TStringList>();
			lst->AddObject(EmptyStr, (TObject *)(NativeInt)GIT_FLAG_BLANK);
			lst->AddObject(L"タグ", (TObject *)(NativeInt)(GIT_FLAG_HDRLN|GIT_FLAG_TAG));
			for (int i=0; i<o_lst->Count; i++) {
				UnicodeString tag = o_lst->Strings[i];
				if (tag.IsEmpty()) continue;
				int flag = GIT_FLAG_TAG;
				if (tag_lst->IndexOf(tag)==-1) flag |= GIT_FLAG_INVAL;
				lst->AddObject(tag, (TObject *)(NativeInt)flag);
			}
			b_lp->Items->AddStrings(lst.get());
		}
	}

	b_lp->ItemIndex = LastBrListIdx = idx;
	BranchScrPanel->UpdateKnob();

}

//---------------------------------------------------------------------------
void __fastcall TGitViewer::WaitTimerTimer(TObject *Sender)
{
	if (!Visible) {
		WaitTimer->Enabled = false;
		return;
	}
	if (GitBusy) return;
	WaitTimer->Enabled = false;
	UpdateDiffList();
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::UpdateDiffList(
	bool keep_idx)	// Preserve the selected file path (default = false).
{
	GitBusyGuard busy(this);
	UnicodeString selected_file = keep_idx? GetDiffFileName(true) : EmptyStr;
	LastDfListIdx = -1;
	ListBoxItemsUpdateGuard update_guard(DiffListBox);
	DiffListBox->Clear();
	CommitID = ParentID = BranchName = TagNames = StashName = EmptyStr;
	MaxDfWidth = 0;

	TListBox *c_lp = CommitListBox;
	int commit_idx = c_lp->ItemIndex;
	if (commit_idx<0 || commit_idx>=c_lp->Count) return;
	git_rec *gp = (git_rec *)c_lp->Items->Objects[commit_idx];
	if (!gp) return;
	if (gp->is_stash || gp->is_work || gp->is_index || !gp->hash.IsEmpty()) {
		auto o_lst = std::make_unique<TStringList>();
		if (!gp->stash.IsEmpty()) {
			StashName = gp->stash;
			UnicodeString prm = L"stash show " + gp->stash;
			{
				GitBusyGuard busy(this);
				if (GitShellExe(prm, WorkDir, o_lst.get(), NULL, WarnList.get()) && o_lst->Count>0)
					gp->diff_inf = o_lst->Text;
			}
		}
		else {
			CommitID   = gp->hash;
			ParentID   = gp->parent;
			BranchName = gp->branch;
			TagNames   = gp->tags;

			if (gp->diff_inf.IsEmpty()) {
				UnicodeString prm = L"diff --stat-width=120 ";
				UnicodeString parent = get_tkn(ParentID, L' ');
				if (parent.IsEmpty()) parent = GIT_NULL_ID;

				if		(gp->is_work)	;
				else if (gp->is_index)	prm += L"--cached";
				else					prm += (parent + L" " + CommitID);

				if (!FilterName.IsEmpty()) prm.cat_sprintf(L" -- \"%s\"", FilterName.c_str());
				{
					GitBusyGuard busy(this);
					if (GitShellExe(prm, WorkDir, o_lst.get(), NULL, WarnList.get()) && o_lst->Count>0)
						gp->diff_inf = o_lst->Text;
				}
			}
			else {
				o_lst->Text = gp->diff_inf;
			}
		}

		//作業ツリーに ? ファイルを追加
		if (gp->is_work && StatusList->Text.Pos(L'?')) {
			o_lst->Add(EmptyStr);
			o_lst->Add(L"-");
			o_lst->Add(L"*追跡されていないファイル");
			for (int i=0; i<StatusList->Count; i++) {
				UnicodeString lbuf = StatusList->Strings[i];
				if (lbuf.Length()>=2 && lbuf[2]==L'?') o_lst->Add(lbuf);
			}
		}

		//リストボックスに割り当て
		TListBox *d_lp = DiffListBox;
		int max_fwd = 0;
		for (int i=0; i<o_lst->Count; i++) {
			UnicodeString lbuf = o_lst->Strings[i];
			if (lbuf.Pos(L" | "))
				max_fwd = std::max(max_fwd, d_lp->Canvas->TextWidth(get_tkn(lbuf, L" | ") + L" "));
		}
		MaxDfWidth = max_fwd;
		d_lp->Items->Assign(o_lst.get());
		int idx = -1;
		int first_file = -1;
		for (int i=0; i<d_lp->Count; i++) {
			UnicodeString path = GetGitDiffPath(d_lp->Items->Strings[i]);
			if (path.IsEmpty()) continue;
			if (first_file==-1) first_file = i;
			if (!selected_file.IsEmpty() && SameStr(path, selected_file)) {
				idx = i;
				break;
			}
		}
		d_lp->ItemIndex = LastDfListIdx = (idx!=-1)? idx : first_file;
		DiffScrPanel->UpdateKnob();
	}
}

//---------------------------------------------------------------------------
//カーソル位置のブランチ名を取得
//---------------------------------------------------------------------------
UnicodeString __fastcall TGitViewer::GetCurBranchName(
	bool lc_only,	//ローカルのみ	(default = false)
	bool br_only,	//ブランチのみ	(default = false)
	bool av_only)	//有効のみ		(default = true)
{
	TListBox *lp = BranchListBox;
	int idx = lp->ItemIndex;
	if (!lp->Focused() || idx<0 || idx>=lp->Count) return EmptyStr;

	int flag = (int)(NativeInt)lp->Items->Objects[idx];
	if (flag==0 || (flag & (GIT_FLAG_HDRLN | GIT_FLAG_BLANK))) return EmptyStr;
	if (br_only && (flag & GIT_FLAG_TAG))	 return EmptyStr;
	if (lc_only && (flag & GIT_FLAG_REMOTE)) return EmptyStr;
	if (av_only && (flag & GIT_FLAG_INVAL))	 return EmptyStr;
	
	UnicodeString bnam = lp->Items->Strings[idx];
	if (flag & GIT_FLAG_REMOTE) bnam = get_tkn_r(bnam, L'/');
	return bnam;
}

//---------------------------------------------------------------------------
//ブランチ一覧の描画
//---------------------------------------------------------------------------
void __fastcall TGitViewer::BranchListBoxDrawItem(TWinControl *Control, int Index, TRect &Rect,
	TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;

	int flag = (int)(NativeInt)lp->Items->Objects[Index];

	TCanvas *cv = lp->Canvas;
	cv->Brush->Color = State.Contains(odSelected)? (State.Contains(odFocused)? col_selItem : col_oppItem) :
						  (flag & GIT_FLAG_HDRLN)? get_ListHdrBgCol() : lp->Color;
	cv->FillRect(Rect);
	if (flag & GIT_FLAG_BLANK) return;

	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + SCALED_THIS(2);
	UnicodeString lbuf = lp->Items->Strings[Index];
	//ヘッダ
	if (flag & GIT_FLAG_HDRLN) {
		out_TextEx(cv, xp, yp, lbuf, get_ListHdrFgCol(), get_ListHdrBgCol());
	}
	//項目
	else {
		//HEADマーク
		if (flag & GIT_FLAG_HEAD) {
			cv->Font->Color = (flag & GIT_FLAG_REMOTE)? col_GitBraR : col_GitHEAD;
			cv->TextOut(xp, yp, HEAD_Mark);
		}
		xp += cv->TextWidth(HEAD_Mark);
		//ブランチ/タグ
		cv->Font->Color = is_SelFgCol(State)? col_fgSelItem : (flag & GIT_FLAG_INVAL)? col_InvItem : get_ListFgCol();
		cv->TextOut(xp, yp, lbuf);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::BranchListBoxClick(TObject *Sender)
{
	TListBox *b_lp = BranchListBox;
	int idx = b_lp->ItemIndex;	if (idx<0 || idx>=b_lp->Count) return;
	if (idx!=LastBrListIdx) {
		bool found = false;
		if (idx==0) idx = 1;
		bool is_dw = idx>LastBrListIdx;
		for (int i=idx; (is_dw? i<b_lp->Count : i>0) && !found; i+=(is_dw? 1 : -1)) {
			int flag = (int)(NativeInt)b_lp->Items->Objects[i];
			if ((flag & (GIT_FLAG_HDRLN|GIT_FLAG_BLANK))==0) {
				idx = i;  found = true;
			}
		}
		if (!found) idx = LastBrListIdx;
		b_lp->ItemIndex = LastBrListIdx = idx;
	}

	TagNames = EmptyStr;

	//コミット履歴のカーソル位置に反映
	if (idx!=-1) {
		int flag = (int)(NativeInt)b_lp->Items->Objects[b_lp->ItemIndex];
		UnicodeString lbuf	 = b_lp->Items->Strings[idx];
		UnicodeString b_name = (flag & GIT_FLAG_LOCAL)? lbuf : EmptyStr;
		if (flag & GIT_FLAG_TAG) TagNames = lbuf;

		TListBox *c_lp = CommitListBox;
		if (!b_name.IsEmpty()) {
			for (int i=0; i<c_lp->Count; i++) {
				git_rec *gp = (git_rec *)c_lp->Items->Objects[i];
				TStringDynArray branches = SplitString(gp->branch, L",");
				bool found = false;
				for (int j=0; j<branches.Length && !found; j++) {
					UnicodeString name = branches[j];
					remove_top_s(name, L"HEAD -> ");
					found = SameStr(b_name, name);
				}
				if (found) {
					SetCommitListIndex(i);
					c_lp->Invalidate();
					break;
				}
			}
		}
		else if (!TagNames.IsEmpty()) {
			for (int i=0; i<c_lp->Count; i++) {
				git_rec *gp = (git_rec *)c_lp->Items->Objects[i];
				TStringDynArray tags = split_strings_tab(gp->tags);
				bool found = false;
				for (int j=0; j<tags.Length && !found; j++) found = SameStr(tags[j], TagNames);
				if (found) {
					SetCommitListIndex(i);
					c_lp->Invalidate();
					break;
				}
			}
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::BranchListBoxDblClick(TObject *Sender)
{
	ChckoutAction->Execute();
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::BranchListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TListBox *lp = (TListBox*)Sender;
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);

	if (ExeCmdListBox(lp, cmd_F) || ExeCmdListBox(lp, Key_to_CmdV(KeyStr)))
												BranchListBoxClick(BranchListBox);
	else if (is_ToRightOpe(KeyStr, cmd_F))		CommitListBox->SetFocus();
	else if (SameText(cmd_F, L"ReturnList"))		ModalResult = mrCancel;
	else if (SameText(cmd_F, L"RenameDlg")) 		RenBranchAction->Execute();
	else if (equal_ENTER(KeyStr)) 				ChckoutAction->Execute();
	else return;

	Key = 0;
}
//---------------------------------------------------------------------------
// コミット履歴の描画
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CommitListBoxDrawItem(TWinControl *Control, int Index, TRect &Rect,
	TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;

	UnicodeString kwd = FindCommitEdit->Text;
	bool is_match = !kwd.IsEmpty() && ContainsText(lp->Items->Strings[Index], kwd);

	TCanvas *cv = lp->Canvas;
	cv->Brush->Color = is_match? col_matchItem : lp->Color;
	cv->FillRect(Rect);

	int max_h_wd = 0;
	for (int i=0; i<=0x0f; i++) {
		max_h_wd = std::max(max_h_wd, cv->TextWidth(UnicodeString().sprintf(L"%x", i)));
	}

	int s_4 = SCALED_THIS(4);
	int s_8 = SCALED_THIS(8);

	git_rec *gp = (git_rec *)lp->Items->Objects[Index];
	if (!gp) return;
	int xp = Rect.Left + s_4;
	int yp = Rect.Top  + SCALED_THIS(2);

	if (SameStr(gp->graph, L"#")) {
		cv->Font->Color = col_LineNo;
		out_TextEx(cv, xp, yp, gp->msg);
	}
	else if (SameStr(gp->graph, L"...")) {
		cv->Font->Color = col_LineNo;
		out_TextEx(cv, xp, yp, L"……");
	}
	//セパレータ
	else if (SameStr(gp->graph, L"-")) {
		draw_Separator(cv, Rect);
	}
	//グラフ
	else if (!gp->graph.IsEmpty()) {
		git_rec *gp1 = (Index>0)? (git_rec *)lp->Items->Objects[Index - 1] : nullptr;
		git_rec *gp2 = (Index<(lp->Count - 1))? (git_rec *)lp->Items->Objects[Index + 1] : nullptr;
		UnicodeString s1 = (!gp->is_stash && gp1 && !SameStr(gp1->graph, L"-"))? gp1->graph : EmptyStr;
		UnicodeString s2 = (!gp->is_stash && !gp->is_index && gp2)? gp2->graph : EmptyStr;
		TRect rc = Rect; rc.Left = xp;
		draw_GitGraph(gp->graph, s1, s2, cv, rc, gp->is_head, (gp->is_stash || gp->is_work || gp->is_index));
	}

	xp += MaxGrWidth;
	if (gp->is_stash) {
		out_TextEx(cv, xp, yp, gp->stash, col_Folder, col_None, s_8);
		UnicodeString s = gp->msg;
		out_TextEx(cv, xp, yp, split_tkn(s, L": "), col_GitBra, col_None, s_8);
		if (TRegEx::IsMatch(s, L"^[0-9a-f]{7}\\s")) out_TextEx(cv, xp, yp, split_tkn(s, L' '), col_GitHash, col_None, s_8);
		out_TextEx(cv, xp, yp, s, get_ListFgCol(), col_None);
	}
	if (gp->is_work || gp->is_index) {
		UnicodeString s1 = L"作業ツリー ";
		UnicodeString s2 = L"インデックス ";
		UnicodeString s  = gp->is_work? s1 : s2;
		xp += (std::max(cv->TextWidth(s1), cv->TextWidth(s2)) - cv->TextWidth(s));
		out_TextEx(cv, xp, yp, s, col_Folder, col_None, 0);
		out_TextEx(cv, xp, yp, gp->msg, get_ListFgCol());
	}
	else if (!gp->hash.IsEmpty()) {
		//ハッシュ
		cv->Font->Color = col_GitHash;
		for (int i=1; i<8; i++) {
			UnicodeString c = gp->hash.SubString(i, 1);
			cv->TextOut(xp + (max_h_wd - cv->TextWidth(c))/2, yp, c);
			xp += max_h_wd;
		}
		xp += max_h_wd;

		//Author
		if (ShowAuthorAction->Checked) {
			cv->Font->Color = get_ListFgCol();
			cv->TextOut(xp, yp, gp->author);
			xp += (MaxAnWidth + s_8);
		}

		//日時
		out_TextEx(cv, xp, yp, get_TimeStampStr(gp->f_time), get_TimeColor(gp->f_time, get_ListFgCol()), 
			col_None, max_h_wd);

		//タグ
		if (!gp->tags.IsEmpty()) {
			TStringDynArray t_lst = split_strings_tab(gp->tags);
			for (int i=0; i<t_lst.Length; i++) draw_GitTag(cv, xp, yp, t_lst[i], s_4);
			xp += s_4;
		}

		//ブランチ名
		if (!gp->branch.IsEmpty()) {
			TStringDynArray b_buf = SplitString(gp->branch, L",");
			for (int i=0; i<b_buf.Length; i++) {
				UnicodeString ss = b_buf[i];
				if (remove_top_s(ss, L"HEAD -> ") || SameStr(ss, L"HEAD"))
					out_TextEx(cv, xp, yp, HEAD_Mark, col_GitHEAD, col_None, 0);
				out_TextEx(cv, xp, yp, ss, get_ListBgCol(), col_GitBra, s_4);
				xp += s_4;
			}
		}
		if (ShowRemoteAction->Checked && !gp->branch_r.IsEmpty()) {
			out_TextEx(cv, xp, yp, gp->branch_r, get_ListBgCol(), col_GitBraR, s_8);
		}

		//メッセージ
		out_TextEx(cv, xp, yp, gp->msg, get_ListFgCol());
	}

	draw_ListCursor2(lp, Rect, Index, State);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CommitListBoxClick(TObject *Sender)
{
	//コミットではない項目をスキップ
	TListBox *c_lp = CommitListBox;
	if (c_lp->ItemIndex==-1) return;
	if (c_lp->ItemIndex!=LastCmListIdx) {
		int idx = c_lp->ItemIndex;
		bool found = false;
		bool is_dw = idx>LastCmListIdx;
		for (int i=idx; (is_dw? i<c_lp->Count : i>=0) && !found; i+=(is_dw? 1 : -1)) {
			git_rec *gp = (git_rec *)c_lp->Items->Objects[i];
			if (gp->is_stash || gp->is_work || gp->is_index || !gp->hash.IsEmpty()) {
				idx = i;  found = true;
			}
		}
		if (!found) idx = LastCmListIdx;
		c_lp->ItemIndex = LastCmListIdx = idx;
	}

	WaitTimer->Enabled  = false;
	WaitTimer->Interval = REPEAT_WAIT;
	WaitTimer->Enabled  = true;
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CommitListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TListBox *lp = (TListBox*)Sender;
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);

	if (ExeCmdListBox(lp, cmd_F) || ExeCmdListBox(lp, Key_to_CmdV(KeyStr)))
												CommitListBoxClick(NULL);
	else if (is_ToRightOpe(KeyStr, cmd_F))		DiffListBox->SetFocus();
	else if (is_ToLeftOpe(KeyStr, cmd_F))		BranchListBox->SetFocus();
	else if (SameText(cmd_F, L"ReturnList"))		ModalResult = mrCancel;
	else if (SameText(cmd_F, L"IncSearch"))		FindCommitEdit->SetFocus();
	else if (SameText(cmd_F, L"ShowFileInfo") || equal_ENTER(KeyStr))
												CommitInfoAction->Execute();
	else if (SameText(get_CmdStr(cmd_F), L"Pack"))
												ArchiveAction->Execute();
	else return;

	Key = 0;
}

//---------------------------------------------------------------------------
//差分概略の描画
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DiffListBoxDrawItem(TWinControl *Control, int Index, TRect &Rect,
	TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Count) return;

	TCanvas  *cv = lp->Canvas;
	cv->Brush->Color = lp->Color;
	cv->FillRect(Rect);

	int xp = Rect.Left + SCALED_THIS(4);
	int yp = Rect.Top  + SCALED_THIS(2);

	UnicodeString lbuf = lp->Items->Strings[Index];
	if (lbuf.Pos(L" | ")) {
		UnicodeString s = split_tkn(lbuf, L" | ");

		//ディレクトリ名
		int p = pos_r('/', s);
		if (p>1) {
			UnicodeString dnam = s.SubString(1, p);
			s.Delete(1, p);
			if (dnam.Pos(L" => ")) {
				UnicodeString s1 = split_tkn(dnam, L" => ");
				out_TextEx(cv, xp, yp, s1, col_Folder, col_None, 0);
				out_TextEx(cv, xp, yp, L" → ", get_ListFgCol(), col_None, 0);
			}
			out_TextEx(cv, xp, yp, dnam, col_Folder, col_None, 0);
		}

		//ファイル名
		if (s.Pos(L" => ")) {
			UnicodeString s1 = split_tkn(s, L" => ");
			out_TextEx(cv, xp, yp, s1, get_ExtColor(get_extension(s1), get_ListFgCol()), col_None, 0);
			out_TextEx(cv, xp, yp, L" → ", get_ListFgCol());
		}
		out_TextEx(cv, xp, yp, s, get_ExtColor(get_extension(Trim(s)), get_ListFgCol()));

		//罫線
		TRect rc = Rect; rc.Left = xp = MaxDfWidth;
		RuledLnTextOut(L"│", cv, rc, get_ListFgCol());
		xp = rc.Left;
		//統計
		s = split_tkn_spc(lbuf) + L" ";
		if (StartsText(L"Bin", Trim(s))) {
			out_TextEx(cv, xp, yp, s, AdjustColor(get_ListFgCol(), ADJCOL_FGLIST));
			lbuf = ReplaceStr(lbuf, L"->", L"→");
			out_TextEx(cv, xp, yp, lbuf, get_ListFgCol());
		}
		else {
			//変更数
			UnicodeString tmp = ReplaceStr(s, L" ", L"0");
			xp += (cv->TextWidth(tmp) - cv->TextWidth(s));
			out_TextEx(cv, xp, yp, s, get_ListFgCol());
			//グラフ
			int g_w = rc.Height() / 3;
			TRect g_rc = rc;
			g_rc.Left = xp; g_rc.SetWidth(g_w); g_rc.SetHeight(g_w); g_rc.Offset(0, g_w);
			for (int i=1; i<=lbuf.Length(); i++) {
				WideChar c = lbuf[i];
				cv->Brush->Color = (c==L'-')? col_GitDel : (c==L'+')? col_GitIns : col_None;
				if (cv->Brush->Color!=col_None) {
					cv->FillRect(g_rc);
					g_rc.Offset(g_w, 0);
				}
			}
		}
	}
	//セパレータ
	else if (SameStr(lbuf, L"-")) {
		draw_Separator(cv, Rect);
	}
	//追跡されていない～
	else if (lbuf.Pos(L'*')) {
		out_TextEx(cv, xp, yp, ReplaceStr(lbuf, L"*", L"?"), col_Headline);
	}
	//? ファイル
	else if (SameStr(lbuf.SubString(2, 1), L"?")) {
		lbuf.Delete(1, 2);
		out_TextEx(cv, xp, yp, lbuf, get_ExtColor(get_extension(Trim(lbuf)), get_ListFgCol()));
	}
	//計
	else {
		TStringDynArray t_buf = get_csv_array(lbuf, 3);
		if (t_buf.Length==3) {
			for (int i=0; i<3; i++) {
				UnicodeString s = t_buf[i];
				if (i>0) out_TextEx(cv, xp, yp, L",", get_ListFgCol());
				out_TextEx(cv, xp, yp, s,
					remove_end_text(s, L"(-)")? col_GitDel : remove_end_text(s, L"(+)")? col_GitIns : get_ListFgCol(),
					col_None, 0);
			}
			draw_separateLine(cv, Rect);
		}
	}

	cv->Brush->Color = lp->Color;
	draw_ListCursor2(lp, Rect, Index, State);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DiffListBoxEnter(TObject *Sender)
{
	DiffListBoxClick(NULL);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DiffListBoxClick(TObject *Sender)
{
	TListBox *d_lp = DiffListBox;
	if (d_lp->ItemIndex==-1) return;
	if (d_lp->ItemIndex!=LastDfListIdx) {
		int idx = d_lp->ItemIndex;
		bool found = false;
		bool is_dw = idx>LastDfListIdx;
		for (int i=idx; (is_dw? i<d_lp->Count : i>=0) && !found; i+=(is_dw? 1 : -1)) {
			UnicodeString lbuf = d_lp->Items->Strings[i];
			if (lbuf.Pos(L" | ") || lbuf.Pos(L"? ")) {
				idx = i;  found = true;
			}
		}
		if (!found) idx = LastDfListIdx;
		d_lp->ItemIndex = LastDfListIdx = idx;
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DiffListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TListBox *lp = (TListBox*)Sender;
	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	UnicodeString cmd_F  = Key_to_CmdF(KeyStr);

	if (ExeCmdListBox(lp, cmd_F) || ExeCmdListBox(lp, Key_to_CmdV(KeyStr)))
												DiffListBoxClick(NULL);
	else if (SameText(cmd_F, L"ReturnList")) 	ModalResult = mrCancel;
	else if (is_ToLeftOpe(KeyStr, cmd_F))		BranchListBox->SetFocus();
	else if (is_ToRightOpe(KeyStr, cmd_F))		CommitListBox->SetFocus();
	else if (SameText(cmd_F, L"FileEdit"))		EditFileAction->Execute();
	else if (SameText(cmd_F, L"TextViewer"))		ViewFileAction->Execute();
	else if (SameText(cmd_F, L"ShowFileInfo") || equal_ENTER(KeyStr))
												DiffDetailAction->Execute();
	else return;

	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::GitListBoxKeyPress(TObject *Sender, System::WideChar &Key)
{
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::GitListBoxMouseDown(TObject *Sender, TMouseButton Button,
	TShiftState Shift, int X, int Y)
{
	((TListBox *)Sender)->SetFocus();
}

//---------------------------------------------------------------------------
//チェックアウト
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CheckoutActionExecute(TObject *Sender)
{
	UnicodeString bnam = GetCurBranchName();
	if (!bnam.IsEmpty()) {
		CommitID = EmptyStr;
		GitExeStr(L"checkout " + bnam);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CheckoutActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	int flag = GetCurBranchFlag();
	ap->Visible = ((flag & GIT_FLAG_HEAD)==0 || (flag & GIT_FLAG_LOCAL)==0);
	ap->Enabled = ap->Visible && ((flag & GIT_FLAG_INVAL)==0);
}

//---------------------------------------------------------------------------
//ブランチの作成
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CreBranchActionExecute(TObject *Sender)
{
	UnicodeString bnam = InputBox(L"ブランチの作成", L"ブランチ名", EmptyStr);
	if (!bnam.IsEmpty()) GitExeStr(L"branch " + bnam);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CreBranchActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Visible = CurIsHEAD();
}

//---------------------------------------------------------------------------
//ブランチの削除
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DelBranchActionExecute(TObject *Sender)
{
	UnicodeString bnam = GetCurBranchName(true, true);
	if (!bnam.IsEmpty()) {
		UnicodeString msg;
	msg.sprintf(L"ブランチ[%s]を削除してもよいですか?", bnam.c_str());
		Screen->MessageFont->Assign(Font);
		auto MsgDlg = std::unique_ptr<TForm>(CreateMessageDialog(msg, mtConfirmation,
							TMsgDlgButtons() << mbYes << mbNo << mbCancel, mbNo));
		TCheckBox *cp = new TCheckBox(MsgDlg.get());
		MsgDlg->ClientHeight = MsgDlg->ClientHeight + cp->Height + 12;
	cp->Caption = L"強制的に削除(&D)";
		cp->Parent	= MsgDlg.get();
		cp->Left	= 20;
		cp->Top		= MsgDlg->ClientHeight - cp->Height - 12;
		cp->Width	= MsgDlg->ClientWidth - cp->Left;

		if (MsgDlg->ShowModal()==mrYes) {
			UnicodeString prm;
			prm.sprintf(L"branch -%s %s", (cp->Checked? L"D" : L"d"), bnam.c_str());
			GitExeStr(prm);
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DelBranchActionUpdate(TObject *Sender)
{
	int flag = GetCurBranchFlag();
	((TAction *)Sender)->Visible = !(flag & GIT_FLAG_HEAD) && (flag & GIT_FLAG_LOCAL);
}

//---------------------------------------------------------------------------
//ブランチの名前を変更
//---------------------------------------------------------------------------
void __fastcall TGitViewer::RenBranchActionExecute(TObject *Sender)
{
	UnicodeString bnam = GetCurBranchName(true, true, false);
	if (!bnam.IsEmpty()) {
		UnicodeString new_nam = InputBox(L"ブランチの名前を変更", L"ブランチ名", bnam);
		if (!new_nam.IsEmpty()) {
			UnicodeString prm;
			prm.sprintf(L"branch -m %s %s", bnam.c_str(), new_nam.c_str());
			GitExeStr(prm);
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::RenBranchActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Visible = !GetCurBranchName(true, true, false).IsEmpty();
}

//---------------------------------------------------------------------------
//タグを付ける
//---------------------------------------------------------------------------
void __fastcall TGitViewer::SetTagActionExecute(TObject *Sender)
{
	if (!SetGitTagDlg) SetGitTagDlg = new TSetGitTagDlg(this);	//初回に動的作成
	SetGitTagDlg->CommitID	  = BranchListBox->Focused()? GetCurBranchName(true, true) : CommitID;
	SetGitTagDlg->EditMsgFile = IncludeTrailingPathDelimiter(WorkDir) + L".git\\TAG_EDITMSG";
	if (SetGitTagDlg->ShowModal()==mrOk) GitExeStr(SetGitTagDlg->GitParam);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::SetTagActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Visible =
		BranchListBox->Focused()? !GetCurBranchName(true, true).IsEmpty() :
		CommitListBox->Focused()? !CommitID.IsEmpty() : false;
}

//---------------------------------------------------------------------------
//タグの削除
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DelTagActionExecute(TObject *Sender)
{
	UnicodeString tag = get_pre_tab(TagNames);
	if (!tag.IsEmpty()) {
		UnicodeString msg;
	msg.sprintf(L"タグ [%s] を削除してもよいですか?", tag.c_str());
	if (msgbox_Sure(msg)) GitExeStr(L"tag -d " + tag);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DelTagActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Visible = !get_pre_tab(TagNames).IsEmpty();
}

//---------------------------------------------------------------------------
//マージ
//---------------------------------------------------------------------------
void __fastcall TGitViewer::MergeActionExecute(TObject *Sender)
{
	UnicodeString bnam = GetCurBranchName(true, true);
	if (!CurIsHEAD() && !bnam.IsEmpty()) {
		UnicodeString msg;
	msg.sprintf(L"[%s] を [%s] にマージしますか?", bnam.c_str(), RefHEAD.c_str());
	if (msgbox_Sure(msg)) GitExeStr(L"merge " + bnam);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::MergeActionUpdate(TObject *Sender)
{
	int flag = GetCurBranchFlag();
	((TAction *)Sender)->Visible = !(flag & GIT_FLAG_HEAD) && (flag & GIT_FLAG_LOCAL);
}
//---------------------------------------------------------------------------
//チェリーピック
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CherryPickActionExecute(TObject *Sender)
{
	git_rec *gp = GetCurCommitPtr();
	if (gp && !gp->hash.IsEmpty() && !SameText(gp->branch, RefHEAD)) {
		if (msgbox_Sure(L"このコミットをチェリーピックしますか?")) GitExeStr(L"cherry-pick " + gp->hash);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CherryPickActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Visible = !CommitID.IsEmpty();
}

//---------------------------------------------------------------------------
//ブランチ名をコピー
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CopyBranchNameActionExecute(TObject *Sender)
{
	TStringDynArray b_buf = SplitString(BranchName, L",");
	UnicodeString bnam;
	for (int i=0; i<b_buf.Length; i++) {
		UnicodeString ss = b_buf[i];
		remove_top_s(ss, L"HEAD -> ");
		remove_top_s(ss, L"HEAD");
		if (!ss.IsEmpty()) ins_sep_cat(bnam, L",", ss);
	}
	copy_to_Clipboard(bnam);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CopyBranchNameActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Visible = !BranchName.IsEmpty();
}
//---------------------------------------------------------------------------
//コミットIDをコピー
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CopyCommitIDActionExecute(TObject *Sender)
{
	copy_to_Clipboard(CommitID);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CopyCommitIDActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Visible = !CommitID.IsEmpty();
}

//---------------------------------------------------------------------------
//直前のコミットに戻す
//---------------------------------------------------------------------------
void __fastcall TGitViewer::BrPopupMenuPopup(TObject *Sender)
{
	ResetItem->Visible = CurIsHEAD();
	reduction_MenuLine(((TPopupMenu*)Sender)->Items);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ResetItemClick(TObject *Sender)
{
	int tag = ((TMenuItem *)Sender)->Tag;
	UnicodeString prm = (tag==2)? L"Hard" : (tag==0)? L"Soft" : L"Mixed";
	UnicodeString msg;
	msg.sprintf(L"[%s] を直前のコミットに戻しますか(%s)?", RefHEAD.c_str(), prm.c_str());
	if (msgbox_Sure(msg)) GitExeStr(L"reset --" + prm.LowerCase() + L" HEAD^");
}

//---------------------------------------------------------------------------
//アーカイブ作成
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ArchiveActionExecute(TObject *Sender)
{
	if (!CommitID.IsEmpty()) {
	UserModule->PrepareSaveDlg(L"アーカイブの作成", L"アーカイブ (*.zip)|*.zip", L"archive.zip", WorkDir);
		UnicodeString arc_name = UserModule->SaveDlgExecute();
		if (!arc_name.IsEmpty()) {
			UnicodeString prm;
	prm.sprintf(L"archive --format=zip %s --output=\"%s\"", CommitID.c_str(), yen_to_slash(arc_name).c_str());
	GitExeList(prm, NULL, L"アーカイブ作成中...");
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ArchiveActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Visible = !CommitID.IsEmpty();
}
//---------------------------------------------------------------------------
//一時アーカイブとして開く
//---------------------------------------------------------------------------
void __fastcall TGitViewer::OpenTmpArcActionExecute(TObject *Sender)
{
	if (!CommitID.IsEmpty()) {
		UnicodeString tmp_name = TempPathA + CommitID.SubString(1, 8) + L"_" + get_dir_name(WorkDir) + L".zip";
		UnicodeString prm;
		prm.sprintf(L"archive --format=zip %s --output=\"%s\"", CommitID.c_str(), yen_to_slash(tmp_name).c_str());
		if (GitExeList(prm, NULL, L"アーカイブ作成中...") && file_exists(tmp_name)) {
			RetArcFile	= tmp_name;
			ModalResult = mrOk;
		}
	}
}

//---------------------------------------------------------------------------
//このコミットまでの履歴を表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::LogThisCommitActionExecute(TObject *Sender)
{
	UpdateCommitList(CommitID);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::LogThisCommitActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Visible = !CommitID.IsEmpty();
}

//---------------------------------------------------------------------------
//親コミットをblame
//---------------------------------------------------------------------------
void __fastcall TGitViewer::BlameActionExecute(TObject *Sender)
{
	UnicodeString fnam = GetDiffFileName();
	if (!fnam.IsEmpty()) {
		fnam = get_GitDiffFile2(fnam);

		UnicodeString prm;
		prm.sprintf(L"gui blame %s %s", get_tkn(ParentID, L' ').c_str(), fnam.c_str());
		GitExeStr(prm);
	}
}
//---------------------------------------------------------------------------
//このファイルのコミット履歴を表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::LogThisFileActionExecute(TObject *Sender)
{
	FilterName = GetDiffFileName();
	UpdateCommitList();
}

//---------------------------------------------------------------------------
//コミット情報を表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CommitInfoActionExecute(TObject *Sender)
{
	auto i_lst = std::make_unique<TStringList>();
	WarnList->Clear();

	//基本情報
	UnicodeString prm =
		L"show --no-patch --date=format:\"%Y/%m/%d %H:%M:%S\" --pretty=format:\""
		L"コミット=%H\n"
		L"ツリー=%T\n"
		L"親=%P\n\n"
		L"作者=%an\n作者Email=%ae\n作者日付=%ad\n"
		L"コミッタ=%cn\nコミッタEmail=%ce\nコミッタ日付=%cd\n\n"
		L"件名=%s\n\"";
	prm.cat_sprintf(L" %s", CommitID.c_str());
	TStringDynArray r_buf = GitExeStrArray(prm);
	if (r_buf.Length>0) {
		for (int i=0; i<r_buf.Length; i++) {
			UnicodeString nstr = get_tkn(r_buf[i], L"=");
			if (nstr.IsEmpty()) {
				i_lst->Add(EmptyStr);
			}
			else {
				UnicodeString vstr = get_tkn_r(r_buf[i], L'=');
				if (vstr.IsEmpty()) continue;
				int flag = (i<3)? LBFLG_GIT_HASH : EndsStr(L"日付", nstr)? LBFLG_TIME_FIF : 0;
				if (SameText(nstr, L"親")) {
					for (int j=0; !vstr.IsEmpty(); j++) {
						add_PropLine((j==0)? nstr : UnicodeString(L" "), split_tkn_spc(vstr), i_lst.get(), flag);
					}
				}
				else {
					add_PropLine(nstr, vstr, i_lst.get(), flag);
				}
			}
		}
	}

	//メッセージ
	prm.sprintf(L"show --no-patch --pretty=medium %s", CommitID.c_str());
	r_buf = GitExeStrArray(prm);
	if (r_buf.Length>0) {
		int cnt = 0;
		for (int i=0; i<r_buf.Length; i++) {
			UnicodeString lbuf = TrimLeft(r_buf[i]);
			if (cnt==0 && lbuf.IsEmpty()) {
				cnt++;
			}
			else if (cnt>0) {
				cnt++;
				if (cnt==2 || (cnt==3 && lbuf.IsEmpty())) continue;
				add_PropLine(L" ", lbuf, i_lst.get());
			}
		}
	}

	//注釈
	prm.sprintf(L"notes show %s", CommitID.c_str());
	r_buf = GitExeStrArray(prm);
	if (r_buf.Length>0) {
		for (int i=0; i<r_buf.Length; i++) {
			UnicodeString lbuf = r_buf[i];
			if (r_buf.Length==1) lbuf = Trim(lbuf);
			add_PropLine((i==0)? L"注釈" : L" ", lbuf, i_lst.get());
		}
	}

	i_lst->Add(EmptyStr);

	//ブランチ
	prm.sprintf(L"branch --contains %s", CommitID.c_str());
	r_buf = GitExeStrArray(prm);
	if (r_buf.Length>0) {
		for (int i=0; i<r_buf.Length; i++) {
			UnicodeString lbuf = r_buf[i];
			if (r_buf.Length==1) lbuf = Trim(lbuf);
			add_PropLine((i==0)? L"ブランチ" : L" ", lbuf, i_lst.get());
		}
	}

	//タグ
	if (!TagNames.IsEmpty()) {
		TStringDynArray t_lst = split_strings_tab(TagNames);
		for (int i=0; i<t_lst.Length; i++) {
			add_PropLine(L"タグ", t_lst[i], i_lst.get(), LBFLG_GIT_TAG);
			//注釈
			prm = L"show --no-patch --oneline " + t_lst[i];
			r_buf = GitExeStrArray(prm);
			if (r_buf.Length>0) {
				int cnt = 0;
				for (int i=0; i<r_buf.Length; i++) {
					UnicodeString lbuf = r_buf[i];
					if (cnt==0 && lbuf.IsEmpty()) {
						cnt++;
					}
					else if (cnt>0) {
						if (lbuf.IsEmpty()) break;
						if (StartsStr(get_tkn(lbuf, L' '), CommitID)) continue;
						add_PropLine(L" ", lbuf, i_lst.get());
						cnt++;
					}
				}
			}
		}
	}
	//最新タグ
	else {
	prm.sprintf(L"describe --tags --abbrev=0 %s", CommitID.c_str());
		r_buf = GitExeStrArray(prm);
		if (r_buf.Length>0) {
			add_PropLine(L"最新タグ", r_buf[0], i_lst.get(), LBFLG_GIT_TAG);
		}
	}

	//相対参照
	prm.sprintf(L"name-rev --name-only %s", CommitID.c_str());
	r_buf = GitExeStrArray(prm);
	if (r_buf.Length>0) {
		add_PropLine(L"相対参照", r_buf[0], i_lst.get(),
			StartsStr(L"tags/", r_buf[0])? LBFLG_GIT_TAG : 0);
	}

	//警告
	if (WarnList->Count>0) {
		i_lst->Add(EmptyStr);
		i_lst->AddStrings(WarnList.get());
		WarnList->Clear();
	}

	if (i_lst->Count>0) {
		FileInfoDlg->ItemList->Assign(i_lst.get());
		FileInfoDlg->isGitInfo = true;
		FileInfoDlg->inhNxtPre = true;
		FileInfoDlg->ShowModal();
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CommitInfoActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Visible = !CommitID.IsEmpty();
	ap->Enabled = ap->Visible;
}

//---------------------------------------------------------------------------
//このファイルのハッシュをコピー
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CopyFileHashActionExecute(TObject *Sender)
{
	UnicodeString prm;
	prm.sprintf(L"rev-parse %s:%s", CommitID.c_str(), GetDiffFileName().c_str());
	copy_to_Clipboard(GitExeStr(prm));
}
//---------------------------------------------------------------------------
//このファイルのパスをコピー
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CopyPathActionExecute(TObject *Sender)
{
	copy_to_Clipboard(get_GitDiffFile2(GetDiffTextName()));
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CopyFileInfActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Visible = !CommitID.IsEmpty() && !GetDiffFileName().IsEmpty();
	ap->Enabled = ap->Visible;
}

//---------------------------------------------------------------------------
//このファイルの差分詳細を表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DiffDetailActionExecute(TObject *Sender)
{
	git_rec *gp = GetCurCommitPtr();		if (!gp) return;
	UnicodeString fnam = GetDiffFileName();	if (fnam.IsEmpty()) return;

	UnicodeString fnam2;
	UnicodeString fnam1 = get_GitDiffFiles(fnam, fnam2);
	UnicodeString prm = L"diff";

	if (gp->is_stash) {
		prm.cat_sprintf(L" %s %s", gp->stash.c_str(), fnam2.c_str());
	}
	else if (gp->is_work) {
		prm.cat_sprintf(L" -- %s", fnam1.c_str());
	}
	else if (gp->is_index) {
		prm.cat_sprintf(L" --cached -- %s", fnam1.c_str());
	}
	else {
		UnicodeString parent = get_tkn(ParentID, L' ');
		if (parent.IsEmpty()) parent = GIT_NULL_ID;
		if (SameText(fnam1, fnam2)) {
			prm.cat_sprintf(L" %s %s", parent.c_str(), CommitID.c_str());
			prm.cat_sprintf(L" -- %s", add_quot_if_spc(fnam1).c_str());
		}
		else {
			prm.cat_sprintf(L" %s:%s %s:%s",
				parent.c_str(), fnam1.c_str(), CommitID.c_str(), fnam2.c_str());
		}
	}

	auto o_lst = std::make_unique<TStringList>();
	bool ok;
	{
		GitBusyGuard busy(this);
		ok = (GitShellExe(prm, WorkDir, o_lst.get()) && o_lst->Count>0);
	}
	if (ok) {
		UnicodeString tit = L"$ git " + sha1_to_short(prm);
		o_lst->Insert(0, tit);
		GeneralInfoDlg->Caption = tit.sprintf(L"差分詳細 - %s", fnam2.c_str());
		GeneralInfoDlg->fromGitView = true;
		if (gp->is_work || gp->is_index)
			GeneralInfoDlg->FileName = IncludeTrailingPathDelimiter(WorkDir) + slash_to_yen(fnam1);
		GeneralInfoDlg->GenInfoList->Assign(o_lst.get());
		GeneralInfoDlg->ShowModal();
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DiffDetailActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = !GetDiffFileName().IsEmpty();
}
//---------------------------------------------------------------------------
//このファイルの内容を表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ViewFileActionExecute(TObject *Sender)
{
	git_rec *gp = GetCurCommitPtr();	if (!gp) return;

	UnicodeString fnam = GetDiffTextName();
	if (!fnam.IsEmpty()) {
		fnam = get_GitDiffFile2(fnam);

		bool ok;
		auto o_lst = std::make_unique<TStringList>();
		if (gp->is_work) {
			fnam = IncludeTrailingPathDelimiter(WorkDir) + slash_to_yen(fnam);
			ok = load_text_ex(fnam, o_lst.get())!=0;
		}
		else {
			UnicodeString prm = L"cat-file -p";
			if (gp->is_stash)
				prm.cat_sprintf(L" %s:./%s", gp->stash.c_str(), fnam.c_str());
			else if (gp->is_index)
				prm.cat_sprintf(L" :%s", fnam.c_str());
			else
				prm.cat_sprintf(L" %s:%s", CommitID.c_str(), fnam.c_str());

			ok = GitExeList(prm, o_lst.get(), L"ファイル抽出中...");
		}

		if (ok) {
			GeneralInfoDlg->Caption     = UnicodeString().sprintf(L"ファイル内容 - %s", fnam.c_str());
			GeneralInfoDlg->FileName    = fnam;
			GeneralInfoDlg->isNonFile   = !gp->is_work;
			GeneralInfoDlg->fromGitView = true;
			GeneralInfoDlg->fromPopWnd  = true;
			GeneralInfoDlg->GenInfoList->Assign(o_lst.get());
			GeneralInfoDlg->ShowModal();
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ViewFileActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = !GetDiffTextName().IsEmpty();
}

//---------------------------------------------------------------------------
//リモートブランチを表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ShowRBranchActionExecute(TObject *Sender)
{
	ShowRBranchAction->Checked = !ShowRBranchAction->Checked;
	UpdateBranchList();
}
//---------------------------------------------------------------------------
//タグを表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ShowTagActionExecute(TObject *Sender)
{
	ShowTagAction->Checked = !ShowTagAction->Checked;
	UpdateBranchList();
}
//---------------------------------------------------------------------------
//タグを降順で表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DescTagActionExecute(TObject *Sender)
{
	DescTagAction->Checked = !DescTagAction->Checked;
	UpdateBranchList();
}

//---------------------------------------------------------------------------
//他のブランチも表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ShowBranchesActionExecute(TObject *Sender)
{
	ShowBranchesAction->Checked = !ShowBranchesAction->Checked;
	UpdateCommitList();
}
//---------------------------------------------------------------------------
//リモート参照を表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ShowRemoteActionExecute(TObject *Sender)
{
	ShowRemoteAction->Checked = !ShowRemoteAction->Checked;
	UpdateCommitList();
}
//---------------------------------------------------------------------------
//Author の名前を表示
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ShowAuthorActionExecute(TObject *Sender)
{
	ShowAuthorAction->Checked = !ShowAuthorAction->Checked;
	UpdateCommitList();
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::GitPopupMenuPopup(TObject *Sender)
{
	reduction_MenuLine(((TPopupMenu*)Sender)->Items);
}

//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindCommitEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	TListBox *lp = CommitListBox;
	int c_idx = lp->ItemIndex;

	UnicodeString KeyStr = get_KeyStr(Key, Shift);
	if		(contained_wd_i(KeysStr_CsrUp,   KeyStr)) { FindUpAction->Execute();	Key = 0; }
	else if (contained_wd_i(KeysStr_CsrDown, KeyStr)) { FindDownAction->Execute();	Key = 0; }
	else if (contained_wd_i(KeysStr_ToList,  KeyStr) || equal_ENTER(KeyStr)) lp->SetFocus();
	else return;

	if (c_idx!=lp->ItemIndex) lp->Invalidate();
	KeyHandled = true;
	Key = 0;
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindCommitEditKeyPress(TObject *Sender, System::WideChar &Key)
{
	if (KeyHandled || Key==VK_RETURN || Key==VK_ESCAPE) {
		KeyHandled = false;
		Key = 0;
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindCommitEditChange(TObject *Sender)
{
	TListBox *lp = CommitListBox;
	UnicodeString kwd = FindCommitEdit->Text;
	if (!kwd.IsEmpty()) {
		int idx = -1;
		for (int i=0; i<lp->Count && idx==-1; i++)
			if (ContainsText(lp->Items->Strings[i], kwd)) idx = i;
		SetCommitListIndex(idx);
	}
	UpdateSearchHighlights();
	lp->Invalidate();
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::UpdateSearchHighlights()
{
	TListBox *lp = CommitListBox;
	UnicodeString kwd = FindCommitEdit->Text;
	if (CommitScrPanel->KeyWordChanged(kwd, kwd.IsEmpty()? 0 : lp->Count)) {
		for (int i=0; i<lp->Count; i++) {
			if (ContainsText(lp->Items->Strings[i], kwd)) CommitScrPanel->AddHitLine(i);
		}
	}
	CommitScrPanel->Repaint();
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindCommitEditEnter(TObject *Sender)
{
	set_EditColor(FindCommitEdit, true);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindCommitEditExit(TObject *Sender)
{
	CloseIME(Handle);
	InvColIfEmpty(FindCommitEdit);
}

//---------------------------------------------------------------------------
//コミット検索
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindUpActionExecute(TObject *Sender)
{
	TListBox *lp = CommitListBox;
	UnicodeString kwd = FindCommitEdit->Text;
	int idx = -1;
	if (!kwd.IsEmpty() && lp->ItemIndex>0) {
		for (int i=lp->ItemIndex-1; i>=0 && idx==-1; i--)
			if (ContainsText(lp->Items->Strings[i], kwd)) idx = i;
	}
	SetCommitListIndex(idx);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindUpActionUpdate(TObject *Sender)
{
	TListBox *lp = CommitListBox;
	UnicodeString kwd = FindCommitEdit->Text;
	bool found = false;
	if (!kwd.IsEmpty() && lp->ItemIndex>0) {
		for (int i=lp->ItemIndex-1; i>=0 && !found; i--)
			found = ContainsText(lp->Items->Strings[i], kwd);
	}
	((TAction*)Sender)->Enabled = found;
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindDownActionExecute(TObject *Sender)
{
	TListBox *lp = CommitListBox;
	UnicodeString kwd = FindCommitEdit->Text;
	int idx = -1;
	if (!kwd.IsEmpty() && lp->ItemIndex<lp->Count-1) {
		for (int i=lp->ItemIndex+1; i<lp->Count && idx==-1; i++)
			if (ContainsText(lp->Items->Strings[i], kwd)) idx = i;
	}
	SetCommitListIndex(idx);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindDownActionUpdate(TObject *Sender)
{
	TListBox *lp = CommitListBox;
	UnicodeString kwd = FindCommitEdit->Text;
	bool found = false;
	if (!kwd.IsEmpty() && lp->ItemIndex<lp->Count-1) {
		for (int i=lp->ItemIndex+1; i<lp->Count && !found; i++)
			found = ContainsText(lp->Items->Strings[i], kwd);
	}
	((TAction*)Sender)->Enabled = found;
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::FindBtnClick(TObject *Sender)
{
	FindCommitEdit->SetFocus();
}

//---------------------------------------------------------------------------
//更新
//---------------------------------------------------------------------------
void __fastcall TGitViewer::UpdateLogActionExecute(TObject *Sender)
{
	UpdateCommitList(HistoryCommitID);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ClearHistoryFilterActionExecute(TObject *Sender)
{
	FilterName = EmptyStr;
	UpdateCommitList();
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ClearHistoryFilterActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !FilterName.IsEmpty() || !HistoryCommitID.IsEmpty();
}

//---------------------------------------------------------------------------
//Diffツールを起動
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DiffToolActionExecute(TObject *Sender)
{
	git_rec *gp = GetCurCommitPtr();		if (!gp) return;
	UnicodeString fnam = GetDiffFileName();	if (fnam.IsEmpty()) return;

	UnicodeString fnam2;
	UnicodeString fnam1 = get_GitDiffFiles(fnam, fnam2);
	UnicodeString prm = L"difftool -y";

	if (gp->is_stash) {
		prm.cat_sprintf(L" %s %s", gp->stash.c_str(), fnam2.c_str());
	}
	else if (gp->is_work) {
		prm.cat_sprintf(L" %s", fnam2.c_str());
	}
	else if (gp->is_index) {
		prm.cat_sprintf(L" --cached %s", fnam2.c_str());
	}
	else {
		prm.cat_sprintf(L" %s:%s %s:%s", get_tkn(ParentID, L' ').c_str(), fnam1.c_str(), CommitID.c_str(), fnam2.c_str());
	}

	if (!GitShellExe(prm, WorkDir)) msgbox_ERR(USTR_FaildExec);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::DiffActionUpdate(TObject *Sender)
{
	git_rec *gp = GetCurCommitPtr();
	((TAction *)Sender)->Enabled = !GetDiffFileName().IsEmpty()
			&& ((gp && (gp->is_stash || gp->is_work || gp->is_index)) || (!CommitID.IsEmpty() && !ParentID.IsEmpty()));
}

//---------------------------------------------------------------------------
//Git GREP を開く
//---------------------------------------------------------------------------
void __fastcall TGitViewer::GrepActionExecute(TObject *Sender)
{
	if (!GitGrepForm) GitGrepForm = new TGitGrepForm(this);	//初回に動的作成
	GitGrepForm->WorkDir  = WorkDir;
	GitGrepForm->CommitID = CommitID;
	GitGrepForm->ShowModal();
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::GrepActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction*)Sender;
	ap->Enabled = GetCurCommitPtr();
}

//---------------------------------------------------------------------------
//git-guiを起動
//---------------------------------------------------------------------------
void __fastcall TGitViewer::GuiActionExecute(TObject *Sender)
{
	UnicodeString prm = add_quot_if_spc(GitGuiExe);
	if (is_quot(prm)) prm.Insert(L"\"\" ", 1);
	if (!Execute_ex("cmd", "/c start " + prm, WorkDir, "H")) msgbox_ERR(USTR_FaildExec);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::GuiActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !GitGuiExe.IsEmpty();
}

//---------------------------------------------------------------------------
//Consoleを起動
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ConsoleActionExecute(TObject *Sender)
{
	UnicodeString prm = add_quot_if_spc(GitBashExe);
	if (is_quot(prm)) prm.Insert(L"\"\" ", 1);
	if (!Execute_ex("cmd", "/c start " + prm, WorkDir, "H")) msgbox_ERR(USTR_FaildExec);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ConsoleActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !GitBashExe.IsEmpty();
}

//---------------------------------------------------------------------------
//テキストエディタで開く
//---------------------------------------------------------------------------
void __fastcall TGitViewer::EditFileActionExecute(TObject *Sender)
{
	git_rec *gp = GetCurCommitPtr();		if (!gp) return;
	UnicodeString fnam = GetDiffFileName();	if (fnam.IsEmpty()) return;
	fnam = get_GitDiffFile2(fnam);
	if (gp->is_work) {
		fnam = IncludeTrailingPathDelimiter(WorkDir) + slash_to_yen(fnam);
	}
	else {
		MsgHint->ShowMsgHint("ファイル抽出中...", this, col_bgHint);
		HintHandleGuard hint_guard(MsgHint.get());
		{
			GitBusyGuard busy(this);
			fnam = save_GitRevAsTemp(gp->is_index? EmptyStr : CommitID, fnam, WorkDir);
		}
	}
	if (!fnam.IsEmpty() && !open_by_TextEditor(fnam)) msgbox_ERR(GlobalErrMsg);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::EditFileActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	UnicodeString s = L"テキストエディタで開く";
	s += (CommitID.IsEmpty()? L"(&E)" : L" - Temp (&E)");
	ap->Caption = s;
	ap->Enabled = !GetDiffTextName().IsEmpty();
}

//---------------------------------------------------------------------------
//GUIツールの選択
//---------------------------------------------------------------------------
void __fastcall TGitViewer::SelGuiItemClick(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"GUIツールの選択", F_FILTER_EXE2,
		ExtractFileName(GitGuiExe).c_str(), ExtractFileDir(GitGuiExe));
	UnicodeString fnam;
	if (UserModule->OpenDlgToStr(fnam)) GitGuiExe = fnam;
}
//---------------------------------------------------------------------------
//Console の選択
//---------------------------------------------------------------------------
void __fastcall TGitViewer::SelConsoleItemClick(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"Console の選択", F_FILTER_EXE2,
		ExtractFileName(GitBashExe).c_str(), ExtractFileDir(GitBashExe));
	UnicodeString fnam;
	if (UserModule->OpenDlgToStr(fnam)) GitBashExe = fnam;
}

//---------------------------------------------------------------------------
//追加
//---------------------------------------------------------------------------
void __fastcall TGitViewer::AddActionExecute(TObject *Sender)
{
	UnicodeString fnam = GetDiffFileName(true);
	if (!fnam.IsEmpty()) GitExeStr(L"add " + add_quot_if_spc(fnam));
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::AddActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	git_rec *gp = GetCurCommitPtr();
	ap->Enabled = (gp && gp->is_work && !GetDiffFileName(true).IsEmpty());
}

//---------------------------------------------------------------------------
//すべて追加
//---------------------------------------------------------------------------
void __fastcall TGitViewer::AddAActionExecute(TObject *Sender)
{
	GitExeStr(L"add -A");
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::AddUActionExecute(TObject *Sender)
{
	GitExeStr(L"add -u");
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::AddAllActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	git_rec *gp = GetCurCommitPtr();
	ap->Visible = (gp && gp->is_work);
	ap->Enabled = ap->Visible;
}

//---------------------------------------------------------------------------
//取り消し
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ResetActionExecute(TObject *Sender)
{
	UnicodeString fnam = GetDiffFileName(true);
	if (!fnam.IsEmpty()) {
		//HEAD の存在確認
		UnicodeString prm = L"rev-parse --verify --quiet HEAD";
		auto o_lst = std::make_unique<TStringList>();
		DWORD exit_code;
		bool ok;
		{
			GitBusyGuard busy(this);
			ok = (GitShellExe(prm, WorkDir, o_lst.get(), &exit_code) && exit_code==0);
		}
		//取り消し
		prm = (ok? L"reset HEAD " : L"rm --cached ") + add_quot_if_spc(fnam);
		GitExeStr(prm);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ResetActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	git_rec *gp = GetCurCommitPtr();
	ap->Enabled = (gp && gp->is_index && !GetDiffFileName(true).IsEmpty());
}
//---------------------------------------------------------------------------
//すべて取り消し
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ResetAllActionExecute(TObject *Sender)
{
	//HEAD の存在確認
	UnicodeString prm = L"rev-parse --verify --quiet HEAD";
	auto o_lst = std::make_unique<TStringList>();
	DWORD exit_code;
	bool ok;
	{
		GitBusyGuard busy(this);
		ok = (GitShellExe(prm, WorkDir, o_lst.get(), &exit_code) && exit_code==0);
	}
	GitExeStr(ok? L"reset HEAD" : L"rm --cached -r .");
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::ResetAllActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	git_rec *gp = GetCurCommitPtr();
	ap->Visible = (gp && gp->is_index);
	ap->Enabled = ap->Visible;
}

//---------------------------------------------------------------------------
//コミット
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CommitActionExecute(TObject *Sender)
{
	if (!SetGitTagDlg) SetGitTagDlg = new TSetGitTagDlg(this);	//初回に動的作成
	SetGitTagDlg->IsCommit	 = true;
	SetGitTagDlg->EditMsgFile = IncludeTrailingPathDelimiter(WorkDir) + L".git\\COMMIT_EDITMSG";
	if (SetGitTagDlg->ShowModal() == mrOk) GitExeStr(SetGitTagDlg->GitParam);
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::CommitActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = Staged;
}
//---------------------------------------------------------------------------
//待避
//---------------------------------------------------------------------------
void __fastcall TGitViewer::StashActionExecute(TObject *Sender)
{
	UnicodeString msg;
	if (input_query_ex(L"待避 (stash)", L"メッセージ", &msg)) {
		UnicodeString prm;
		prm.sprintf(L"stash save \"%s\"", msg.c_str());
		GitExeStr(prm);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::StashActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = (StatusList->Count>0);
}

//---------------------------------------------------------------------------
//復帰/削除
//---------------------------------------------------------------------------
void __fastcall TGitViewer::StashPopActionExecute(TObject *Sender)
{
	if (!StashName.IsEmpty()) {
		UnicodeString msg;
		msg.sprintf(L"[%s] を復帰/削除しますか?", StashName.c_str());
		if (msgbox_Sure(msg)) GitExeStr(L"stash pop " + StashName);
	}
}
//---------------------------------------------------------------------------
//復帰
//---------------------------------------------------------------------------
void __fastcall TGitViewer::StashApplyActionExecute(TObject *Sender)
{
	if (!StashName.IsEmpty()) {
		UnicodeString msg;
		msg.sprintf(L"[%s] を復帰しますか?", StashName.c_str());
		if (msgbox_Sure(msg)) GitExeStr(L"stash apply " + StashName);
	}
}
//---------------------------------------------------------------------------
//削除
//---------------------------------------------------------------------------
void __fastcall TGitViewer::StashDropActionExecute(TObject *Sender)
{
	if (!StashName.IsEmpty()) {
		UnicodeString msg;
		msg.sprintf(L"[%s] を削除しますか?", StashName.c_str());
		if (msgbox_Sure(msg)) GitExeStr(L"stash drop " + StashName);
	}
}
//---------------------------------------------------------------------------
void __fastcall TGitViewer::StashPopActionUpdate(TObject *Sender)
{
	TAction *ap = (TAction *)Sender;
	ap->Visible = !StashName.IsEmpty();
	ap->Enabled = ap->Visible;
}
//---------------------------------------------------------------------------
