//----------------------------------------------------------------------//
// NyanFi																//
//  FTP接続ダイアログ													//
//----------------------------------------------------------------------//
#include <shellapi.h>
#include "Global.h"
#include "InpExDlg.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "remote_task.h"
#include "usr_terminal.h"
#include "FtpDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TFtpConnectDlg *FtpConnectDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TFtpConnectDlg::TFtpConnectDlg(TComponent* Owner)
	: TForm(Owner),
	  TreeImages(nullptr), Building(false),
	  OrgHosts(std::make_unique<TStringList>()), OrgFolders(std::make_unique<TStringList>()), HostIndex(-1)
{
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);

	//今の大きさより小さくはしない
	Constraints->MinWidth  = Width;
	Constraints->MinHeight = Height;

	set_ComboBoxText(SSLComboBox,
		L"暗号化しない\n"
		L"Explicit TLS\n"
		L"Implicit TLS\n"
		L"SFTP (SSH)\n");
	for(int i=0; i<TerminalPresetCount; i++) TermPresetComboBox->Items->Add(TerminalPresets[i].Name);

	UnicodeString hntstr  = LoadUsrMsg(USTR_HintSndID);
	SndConnectEdit->Hint  = hntstr;
	SndDisconEdit->Hint   = hntstr;
	SndTransferEdit->Hint = hntstr;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	WidenDialogForFont(this);
	IniFile->LoadPosInfo(this);

	if(IniFile->ReadIntGen(L"FtpConnectDlgWidth", 0)==0) {
		Width  = Constraints->MinWidth;
		Height = Constraints->MinHeight;
	}
	const int tree_w = IniFile->ReadIntGen(L"FtpDlgTreeWidth", 0);
	if(tree_w>0) LeftPanel->Width = ScaledInt(tree_w, this);
	FormResize(this);

	Data.Load();
	OrgHosts->Assign(Data.Hosts.get());
	OrgFolders->Assign(Data.Folders.get());
	MakeTreeImages();
	Building = true;
	FilterEdit->Text = EmptyStr;
	Building = false;

	HostNameEdit->Text	   = EmptyStr;
	HostAddrEdit->Text	   = EmptyStr;
	UserIdEdit->Text	   = EmptyStr;
	PassWdEdit->Text	   = EmptyStr;
	HostDirEdit->Text	   = EmptyStr;
	LocalDirEdit->Text	   = EmptyStr;
	KeyFileEdit->Text	   = EmptyStr;

	PasvCheckBox->Checked  = true;
	AnonyCheckBox->Checked = false;
	LastDirCheckBox->Checked = false;
	SyncLRCheckBox->Checked  = false;
	SSLComboBox->ItemIndex = -1;
	HostItem			   = EmptyStr;

	switch (FTPRemoteSide) {
	case  1: RSide1Btn->Checked = true; break;
	case  2: RSide2Btn->Checked = true; break;
	default: RSide0Btn->Checked = true;
	}

	TextFExtEdit->Text			= FTPTextModeFExt;
	DisconTimeEdit->Text		= FTPDisconTimeout;
	DlKeepTimeCheckBox->Checked = FTPDlKeepTime;
	UpKeepTimeCheckBox->Checked = FTPUpKeepTime;
	UpToLowerCheckBox->Checked	= FTPUpToLower;
	LogResCheckBox->Checked 	= FTPLogResponse;
	SndConnectEdit->Text		= FTPSndConnect;
	SndDisconEdit->Text 		= FTPSndDiscon;
	SndTransferEdit->Text		= FTPSndTransfer;
	CipherInfoCheckBox->Checked = FTPSaveCipherInfo;

	TermPathEdit->Text			  = TerminalPath;
	TermPrmPassEdit->Text		  = TerminalPrmPass;
	TermPrmKeyEdit->Text		  = TerminalPrmKey;
	TermSendPassCheckBox->Checked = TerminalSendPass;
	TermPresetComboBox->ItemIndex = -1;
	for(int i=0; i<TerminalPresetCount; i++) {
		if(SameStr(TerminalPrmPass, TerminalPresets[i].PrmPass) && SameStr(TerminalPrmKey, TerminalPresets[i].PrmKey))
			TermPresetComboBox->ItemIndex = i;
	}

	PageControl1->ActivePage = HostSheet;
	HostTree->SetFocus();
	SSLComboBoxChange(SSLComboBox);

	//前回選択していた接続先
	UnicodeString sel_path = IniFile->ReadStrGen(L"FtpDlgHostSel");
	int idx = (sel_path.IsEmpty())? IniFile->ReadIntGen(L"FtpDlgHostIdx", 0) : Data.FindByParam(sel_path);
	if(idx<0 || idx>=Data.Hosts->Count) idx = (Data.Hosts->Count>0)? 0 : -1;
	if(idx!=-1) ExpandPath(FtpHostData::FolderOf(Data.Hosts->Strings[idx]));
	RebuildTree(idx);
	if(idx!=-1) ShowHostItem(idx);
}

//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	DragScrollTimer->Enabled = false;

	//次に開くときのための、画面の状態
	IniFile->SavePosInfo(this);
	if(SelHost()!=-1) IniFile->WriteStrGen(L"FtpDlgHostSel", Data.HostPath(SelHost()));
	IniFile->WriteIntGen(L"FtpDlgTreeWidth", UnscaledInt(LeftPanel->Width, this));

	//取り消しの場合は、フォルダの開閉状態だけを残して、接続設定は開いたときに戻す
	if(!IsSaveResult()) {
		for(int i=0; i<OrgFolders->Count; i++) {
			const int idx = Data.IndexOfFolder(OrgFolders->Strings[i]);
			if(idx!=-1) OrgFolders->Objects[i] = Data.Folders->Objects[idx];
		}
		//接続設定を変えていなければ、開いている間の他の更新を消さないよう一覧は書かない
		if(IsListModified()) {
			Data.Hosts->Assign(OrgHosts.get());
			Data.Folders->Assign(OrgFolders.get());
			Data.Save();
		}
		else Data.SaveFolders();
		return;
	}

	FTPRemoteSide	 = RSide1Btn->Checked? 1 : RSide2Btn->Checked? 2 : 0;
	FTPTextModeFExt  = TextFExtEdit->Text;
	FTPDisconTimeout = EditToInt(DisconTimeEdit, 300);
	FTPDlKeepTime	 = DlKeepTimeCheckBox->Checked;
	FTPUpKeepTime	 = UpKeepTimeCheckBox->Checked;
	FTPUpToLower	 = UpToLowerCheckBox->Checked;
	FTPLogResponse	 = LogResCheckBox->Checked;
	FTPSndConnect	 = SndConnectEdit->Text;
	FTPSndDiscon	 = SndDisconEdit->Text;
	FTPSndTransfer	 = SndTransferEdit->Text;

	TerminalPath	 = Trim(TermPathEdit->Text);
	TerminalPrmPass  = TermPrmPassEdit->Text;
	TerminalPrmKey	 = TermPrmKeyEdit->Text;
	TerminalSendPass = TermSendPassCheckBox->Checked;

	Data.Save();
	FTPSaveCipherInfo = CipherInfoCheckBox->Checked;
	SaveCipherInfo();
}
//---------------------------------------------------------------------------
//保存して閉じる操作か (接続と「保存して閉じる」)
bool __fastcall TFtpConnectDlg::IsSaveResult()
{
	return ModalResult==mrOk || ModalResult==mrYes;
}
//---------------------------------------------------------------------------
//接続設定かフォルダの構成を変えたか (開閉状態は含めない)
bool __fastcall TFtpConnectDlg::IsListModified()
{
	return !SameStr(Data.Hosts->Text, OrgHosts->Text) || !SameStr(Data.Folders->Text, OrgFolders->Text);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormCloseQuery(TObject *Sender, bool &CanClose)
{
	if(!IsSaveResult() && IsListModified())
		CanClose = msgbox_Y_N(L"接続先の一覧の変更を破棄して閉じますか?");
}

//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_FL) L"#FtpConnect");
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::PageControl1DrawTab(TCustomTabControl *Control,
	int TabIndex, const TRect &Rect, bool Active)
{
	draw_OwnerTab(Control, TabIndex, Rect, Active);
}

//---------------------------------------------------------------------------
//ツリーのアイコン (0:フォルダ 1:開いたフォルダ 2:接続先)
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::MakeTreeImages()
{
	if(TreeImages) return;

	TreeImages = new TImageList(this);
	TreeImages->ColorDepth = cd32Bit;
	TreeImages->Width  = SCALED_THIS(16);
	TreeImages->Height = SCALED_THIS(16);

	const SHSTOCKICONID id_lst[] = {SIID_FOLDER, SIID_FOLDEROPEN, SIID_DESKTOPPC};
	for(SHSTOCKICONID id : id_lst) {
		SHSTOCKICONINFO sii = {sizeof(SHSTOCKICONINFO)};
		if(::SHGetStockIconInfo(id, SHGSI_ICON|SHGSI_SMALLICON, &sii)==S_OK) {
			::ImageList_AddIcon((HIMAGELIST)TreeImages->Handle, sii.hIcon);
			::DestroyIcon(sii.hIcon);
		}
	}
	HostTree->Images = TreeImages;
}

//---------------------------------------------------------------------------
//ツリーの作成
//---------------------------------------------------------------------------
bool __fastcall TFtpConnectDlg::MatchFilter(int idx, const UnicodeString &filter)
{
	if(filter.IsEmpty()) return true;
	UnicodeString item = Data.Hosts->Strings[idx];
	return ContainsText(get_csv_item(item, FTPITM_NAME), filter)
			|| ContainsText(get_csv_item(item, FTPITM_ADDR), filter);
}
//---------------------------------------------------------------------------
//folder の中身を追加する (フォルダが先)
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::AddTreeNodes(TTreeNode *parent, const UnicodeString &folder,
	const UnicodeString &filter)
{
	for(int i=0; i<Data.Folders->Count; i++) {
		UnicodeString path = Data.Folders->Strings[i];
		if(!SameText(FtpHostData::ParentOf(path), folder)) continue;

		Nodes.push_back({-1, path});
		TTreeNode *node = HostTree->Items->AddChild(parent, FtpHostData::LeafOf(path));
		node->Data = (void*)(NativeInt)(Nodes.size() - 1);
		node->ImageIndex	= 0;
		node->SelectedIndex = 0;
		AddTreeNodes(node, path, filter);

		if(!filter.IsEmpty()) {
			if(node->Count==0) node->Delete();		//一致する接続先がない
			else node->Expanded = true;
		}
		else if(Data.Folders->Objects[i]) {
			node->Expanded		= true;
			node->ImageIndex	= 1;
			node->SelectedIndex = 1;
		}
	}

	for(int i=0; i<Data.Hosts->Count; i++) {
		if(!SameText(FtpHostData::FolderOf(Data.Hosts->Strings[i]), folder) || !MatchFilter(i, filter)) continue;

		Nodes.push_back({i, folder});
		TTreeNode *node = HostTree->Items->AddChild(parent, FtpHostData::NameOf(Data.Hosts->Strings[i]));
		node->Data = (void*)(NativeInt)(Nodes.size() - 1);
		node->ImageIndex	= 2;
		node->SelectedIndex = 2;
	}
}
//---------------------------------------------------------------------------
//ツリーを作り直して、接続先かフォルダを選択する
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::RebuildTree(int sel_host, const UnicodeString &sel_folder)
{
	const UnicodeString filter = Trim(FilterEdit->Text);
	const int top_idx = (HostTree->TopItem)? HostTree->TopItem->AbsoluteIndex : 0;

	Building = true;
	HostTree->Items->BeginUpdate();
	TTreeNode *sel_node = nullptr;
	try {
		HostTree->Items->Clear();
		Nodes.clear();
		//一番上の階層を選んだり、そこへ移動したりできるようにする
		Nodes.push_back({-1, EmptyStr});
		TTreeNode *root = HostTree->Items->AddChild(nullptr, L"ルート");
		root->Data			= (void*)(NativeInt)0;
		root->ImageIndex	= 1;
		root->SelectedIndex = 1;
		AddTreeNodes(root, EmptyStr, filter);
		root->Expanded = true;

		TTreeNode *first_host = nullptr;
		for(int i=0; i<HostTree->Items->Count; i++) {
			TTreeNode *node = HostTree->Items->Item[i];
			const NodeInfo &inf = Nodes[(NativeInt)node->Data];
			if(inf.host!=-1 && !first_host) first_host = node;
			if(sel_host!=-1) {
				if(inf.host==sel_host) sel_node = node;
			}
			else if(inf.host==-1 && !sel_folder.IsEmpty() && SameText(inf.folder, sel_folder)) {
				sel_node = node;
			}
		}
		if(!sel_node && !filter.IsEmpty()) sel_node = first_host;
		if(!sel_node) sel_node = HostTree->Items->Item[0];
	}
	__finally {
		HostTree->Items->EndUpdate();
	}

	if(top_idx<HostTree->Items->Count) HostTree->TopItem = HostTree->Items->Item[top_idx];
	if(sel_node) {
		sel_node->Selected = true;
		sel_node->MakeVisible();
	}
	Building = false;
}
//---------------------------------------------------------------------------
//フォルダとその親を開いた状態にする
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ExpandPath(const UnicodeString &folder)
{
	for(UnicodeString path = folder; !path.IsEmpty(); path = FtpHostData::ParentOf(path)) {
		const int idx = Data.IndexOfFolder(path);
		if(idx!=-1) Data.Folders->Objects[idx] = (TObject*)(NativeInt)1;
	}
}
//---------------------------------------------------------------------------
bool __fastcall TFtpConnectDlg::IsFiltering()
{
	return !Trim(FilterEdit->Text).IsEmpty();
}
//---------------------------------------------------------------------------
//選択している接続先の番号 (なければ -1)
int __fastcall TFtpConnectDlg::SelHost()
{
	TTreeNode *node = HostTree->Selected;
	return (node)? Nodes[(NativeInt)node->Data].host : -1;
}
//---------------------------------------------------------------------------
//選択しているフォルダ (なければ空)
UnicodeString __fastcall TFtpConnectDlg::SelFolder()
{
	TTreeNode *node = HostTree->Selected;
	if(!node) return EmptyStr;
	const NodeInfo &inf = Nodes[(NativeInt)node->Data];
	return (inf.host==-1)? inf.folder : EmptyStr;
}
//---------------------------------------------------------------------------
//追加先のフォルダ
UnicodeString __fastcall TFtpConnectDlg::TargetFolder()
{
	TTreeNode *node = HostTree->Selected;
	return (node)? Nodes[(NativeInt)node->Data].folder : EmptyStr;
}

//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ShowHostItem(int idx)
{
	UnicodeString lbuf = Data.Hosts->Strings[idx];
	TStringDynArray itm_buf = get_csv_array(lbuf, FTPITM_COUNT, true);
	HostNameEdit->Text = itm_buf[FTPITM_NAME];
	HostAddrEdit->Text = itm_buf[FTPITM_ADDR];
	UserIdEdit->Text   = itm_buf[FTPITM_USER];
	PassWdEdit->Text   = uncipher(itm_buf[FTPITM_PASS]);
	HostDirEdit->Text  = itm_buf[FTPITM_HOSTDIR];
	LocalDirEdit->Text = itm_buf[FTPITM_LOCDIR];
	KeyFileEdit->Text  = itm_buf[FTPITM_KEY];

	const UnicodeString opt = itm_buf[FTPITM_OPT];
	SSLComboBox->ItemIndex   = (ContainsText(opt, L"SFTP"))? 3 :
								(ContainsText(opt, L"EXPLICIT"))? 1 : (ContainsText(opt, L"IMPLICIT"))? 2 : 0;
	LastDirCheckBox->Checked = ContainsText(opt, L"LastDir");
	SyncLRCheckBox->Checked  = ContainsText(opt, L"SyncLR");
	PasvCheckBox->Checked	 = !ContainsText(opt, L"PORT");
	AnonyCheckBox->Checked	 = SameText(UserIdEdit->Text, L"anonymous");
	SSLComboBoxChange(SSLComboBox);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostTreeChange(TObject *Sender, TTreeNode *Node)
{
	if(Building || !Node) return;
	const int idx = Nodes[(NativeInt)Node->Data].host;
	if(idx!=-1) ShowHostItem(idx);
}
//---------------------------------------------------------------------------
//フォルダの開閉状態を覚える
void __fastcall TFtpConnectDlg::HostTreeExpandChange(TObject *Sender, TTreeNode *Node)
{
	if(Building || !Node) return;
	const int img_idx = (Node->Expanded)? 1 : 0;
	Node->ImageIndex	= img_idx;
	Node->SelectedIndex = img_idx;
	if(IsFiltering()) return;
	const int idx = Data.IndexOfFolder(Nodes[(NativeInt)Node->Data].folder);
	if(idx!=-1) Data.Folders->Objects[idx] = (TObject*)(NativeInt)((Node->Expanded)? 1 : 0);
}
//---------------------------------------------------------------------------
//ルートは閉じない
void __fastcall TFtpConnectDlg::HostTreeCollapsing(TObject *Sender, TTreeNode *Node, bool &AllowCollapse)
{
	AllowCollapse = Node->Level>0;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostTreeDblClick(TObject *Sender)
{
	TPoint pt = HostTree->ScreenToClient(Mouse->CursorPos);
	TTreeNode *node = HostTree->GetNodeAt(pt.x, pt.y);
	if(!node || node!=HostTree->Selected || SelHost()==-1) return;

	ConnectAction->Execute();
	ModalResult = mrOk;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostTreeKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	const bool mod_move = Shift.Contains(ssShift) && Shift.Contains(ssCtrl);
	const bool no_mod	= !Shift.Contains(ssShift) && !Shift.Contains(ssCtrl) && !Shift.Contains(ssAlt);

	if(mod_move && Key==VK_UP)	UpItemAction->Execute();
	else if(mod_move && Key==VK_DOWN)	DownItemAction->Execute();
	else if(no_mod && Key==VK_DELETE)	DelItemAction->Execute();
	else if(no_mod && Key==VK_F2)		RenameItemAction->Execute();
	else if(no_mod && Key==VK_RETURN && HostTree->Selected && SelHost()==-1)
		HostTree->Selected->Expanded = !HostTree->Selected->Expanded;
	else return;
	Key = 0;
}

//---------------------------------------------------------------------------
//絞り込み
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FilterEditChange(TObject *Sender)
{
	if(Building) return;
	RebuildTree(SelHost());
	if(SelHost()!=-1) ShowHostItem(SelHost());
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FilterEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if(Key==VK_DOWN || Key==VK_UP) {
		HostTree->SetFocus();
		Key = 0;
	}
}

//---------------------------------------------------------------------------
//ドラッグ&ドロップ
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostTreeMouseDown(TObject *Sender, TMouseButton Button,
	TShiftState Shift, int X, int Y)
{
	if(Button!=mbLeft || Shift.Contains(ssDouble) || IsFiltering()) return;

	TTreeNode *node = HostTree->GetNodeAt(X, Y);
	THitTests hits  = HostTree->GetHitTestInfoAt(X, Y);
	if(node && (hits.Contains(htOnItem) || hits.Contains(htOnIcon) || hits.Contains(htOnLabel))) {
		node->Selected = true;
		HostTree->BeginDrag(false);
	}
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostTreeDragOver(TObject *Sender, TObject *Source, int X, int Y,
	TDragState State, bool &Accept)
{
	Accept = (Source==HostTree) && HostTree->Selected && !IsFiltering();
	DragScrollTimer->Enabled = Accept;
}
//---------------------------------------------------------------------------
//フォルダに落とすと中へ、接続先に落とすとその前へ、余白に落とすと一番上の階層へ
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostTreeDragDrop(TObject *Sender, TObject *Source, int X, int Y)
{
	DragScrollTimer->Enabled = false;

	TTreeNode *node = HostTree->GetNodeAt(X, Y);
	if(node==HostTree->Selected) return;

	int dst_host = -1;
	UnicodeString dst_folder;
	if(node) {
		const NodeInfo &inf = Nodes[(NativeInt)node->Data];
		dst_host   = inf.host;
		dst_folder = inf.folder;
	}

	const int src_host = SelHost();
	if(src_host!=-1) {
		const int idx = Data.MoveHost(src_host, dst_folder, dst_host);
		if(idx==-1) {
			msgbox_WARN(L"移動先に同じ名前の接続先があります。");
			return;
		}
		ExpandPath(dst_folder);
		RebuildTree(idx);
	}
	else {
		const UnicodeString src = SelFolder();
		if(src.IsEmpty()) return;
		const UnicodeString dst = FtpHostData::Join(dst_folder, FtpHostData::LeafOf(src));
		if(SameText(src, dst)) return;
		if(!Data.RenameFolder(src, dst)) {
			msgbox_WARN(L"そのフォルダには移動できません。");
			return;
		}
		ExpandPath(dst_folder);
		RebuildTree(-1, dst);
	}
}
//---------------------------------------------------------------------------
//ドラッグ中に上下の端へ寄せるとスクロール
void __fastcall TFtpConnectDlg::DragScrollTimerTimer(TObject *Sender)
{
	if(!HostTree->Dragging()) {
		DragScrollTimer->Enabled = false;
		return;
	}

	TPoint pt = HostTree->ScreenToClient(Mouse->CursorPos);
	if(pt.x<0 || pt.x>HostTree->Width) return;
	const int edge = SCALED_THIS(20);
	if(pt.y<edge)								HostTree->Perform(WM_VSCROLL, SB_LINEUP, (NativeInt)0);
	else if(pt.y>HostTree->ClientHeight - edge)	HostTree->Perform(WM_VSCROLL, SB_LINEDOWN, (NativeInt)0);
}

//---------------------------------------------------------------------------
//左右の境界
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostSplitterCanResize(TObject *Sender, int &NewSize, bool &Accept)
{
	const int max_w = HostPanel->Width - HostSplitter->Width - (int)(SCALED_THIS(397) * get_DialogWidthRatio(this));
	if(NewSize>max_w) NewSize = max_w;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::FormResize(TObject *Sender)
{
	//右側の入力欄が隠れないようにする
	const int max_w = HostPanel->Width - HostSplitter->Width - (int)(SCALED_THIS(397) * get_DialogWidthRatio(this));
	if(LeftPanel->Width>max_w && max_w>SCALED_THIS(150)) LeftPanel->Width = max_w;
}
//---------------------------------------------------------------------------
//SFTP で使わない項目と、SFTP だけで使う項目を切り替える
void __fastcall TFtpConnectDlg::SSLComboBoxChange(TObject *Sender)
{
	const bool is_sftp = (SSLComboBox->ItemIndex==3);
	PasvCheckBox->Enabled = !is_sftp;
	KeyFileEdit->Enabled  = is_sftp;
	RefKeyBtn->Enabled	  = is_sftp;
}
//---------------------------------------------------------------------------
//秘密鍵ファイルの選択
void __fastcall TFtpConnectDlg::RefKeyBtnClick(TObject *Sender)
{
	UnicodeString inidir = KeyFileEdit->Text.IsEmpty()?
		IncludeTrailingPathDelimiter(GetEnvironmentVariable(L"USERPROFILE")) + L".ssh" : ExtractFileDir(KeyFileEdit->Text);
	UserModule->PrepareOpenDlg(L"秘密鍵ファイルの指定", L"すべてのファイル (*.*)|*.*", NULL, inidir);
	UnicodeString fnam;
	if (UserModule->OpenDlgToStr(fnam, true)) KeyFileEdit->Text = fnam;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::AnonyCheckBoxClick(TObject *Sender)
{
	if (AnonyCheckBox->Checked) UserIdEdit->Text = L"anonymous";
}

//---------------------------------------------------------------------------
UnicodeString __fastcall TFtpConnectDlg::MakeHostItem(const UnicodeString &folder)
{
	UnicodeString optstr;
	if (!PasvCheckBox->Checked)	  optstr += L"PORT;";

	if		(SSLComboBox->ItemIndex==1) optstr += L"EXPLICIT;";
	else if (SSLComboBox->ItemIndex==2) optstr += L"IMPLICIT;";
	else if (SSLComboBox->ItemIndex==3) optstr += L"SFTP;";

	if (LastDirCheckBox->Checked) optstr += L"LastDir;";
	if (SyncLRCheckBox->Checked)  optstr += L"SyncLR;";

	return make_csv_rec_str({
			HostNameEdit->Text, HostAddrEdit->Text, UserIdEdit->Text,
			cipher(PassWdEdit->Text), HostDirEdit->Text, LocalDirEdit->Text, optstr, KeyFileEdit->Text, folder});
}

//---------------------------------------------------------------------------
//追加
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::AddHostActionExecute(TObject *Sender)
{
	const UnicodeString folder = TargetFolder();
	if(Data.FindHost(folder, HostNameEdit->Text)!=-1) {
		msgbox_WARN(L"このフォルダには同じ名前の接続先があります。");
		return;
	}
	if(Data.Hosts->Count>=MAX_FTP_HOST) {
		msgbox_WARN(UnicodeString().sprintf(L"接続設定は %d 件までです。", MAX_FTP_HOST));
		return;
	}

	const int idx = Data.Hosts->Add(MakeHostItem(folder));
	ExpandPath(folder);
	Building = true;
	FilterEdit->Text = EmptyStr;
	Building = false;
	RebuildTree(idx);
}
//---------------------------------------------------------------------------
//変更
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ChgHostActionExecute(TObject *Sender)
{
	const int idx = SelHost();  if(idx==-1) return;

	const UnicodeString folder = FtpHostData::FolderOf(Data.Hosts->Strings[idx]);
	if(!SameText(HostNameEdit->Text, FtpHostData::NameOf(Data.Hosts->Strings[idx]))
		&& Data.FindHost(folder, HostNameEdit->Text, idx)!=-1)
	{
		msgbox_WARN(L"このフォルダには同じ名前の接続先があります。");
		return;
	}

	Data.Hosts->Strings[idx] = MakeHostItem(folder);
	RebuildTree(idx);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ChgHostActionUpdate(TObject *Sender)
{
	//有効と無効を続けて設定すると点滅するので、1 回で決める
	((TAction*)Sender)->Enabled = SelHost()!=-1 && CanRegisterHost();
}

//---------------------------------------------------------------------------
//削除
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::DelItemActionExecute(TObject *Sender)
{
	const int idx = SelHost();
	if(idx!=-1) {
		int next = Data.SiblingHost(idx, 1);
		if(next==-1) next = Data.SiblingHost(idx, -1);
		const UnicodeString folder = FtpHostData::FolderOf(Data.Hosts->Strings[idx]);
		Data.Hosts->Delete(idx);
		if(next>idx) next--;
		RebuildTree(next, folder);
		if(next!=-1) ShowHostItem(next);
	}
	else {
		const UnicodeString path = SelFolder();
		if(path.IsEmpty()) return;
		int hosts, folders;
		Data.CountUnder(path, hosts, folders);
		if((hosts + folders)>0) {
			UnicodeString msg;
			msg.sprintf(L"フォルダ [%s] を削除しますか?\n\n中の接続先 %d 件、フォルダ %d 件も削除します。",
				path.c_str(), hosts, folders);
			if(!msgbox_Y_N(msg)) return;
		}
		Data.DeleteFolder(path);
		RebuildTree(-1, FtpHostData::ParentOf(path));
	}
	HostTree->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::DelItemActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (SelHost()!=-1) || (!SelFolder().IsEmpty() && !IsFiltering());
}

//---------------------------------------------------------------------------
//同じフォルダ内で順番を変える
//---------------------------------------------------------------------------
bool __fastcall TFtpConnectDlg::CanMove(int dir)
{
	if(IsFiltering()) return false;
	const int idx = SelHost();
	if(idx!=-1) return Data.SiblingHost(idx, dir)!=-1;
	return Data.SiblingFolder(Data.IndexOfFolder(SelFolder()), dir)!=-1;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::MoveItem(int dir)
{
	if(!CanMove(dir)) return;

	const int idx = SelHost();
	if(idx!=-1) {
		const int dst = Data.SiblingHost(idx, dir);
		Data.Hosts->Exchange(idx, dst);
		RebuildTree(dst);
	}
	else {
		const UnicodeString path = SelFolder();
		const int f_idx = Data.IndexOfFolder(path);
		Data.Folders->Exchange(f_idx, Data.SiblingFolder(f_idx, dir));
		RebuildTree(-1, path);
	}
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::UpItemActionExecute(TObject *Sender)
{
	MoveItem(-1);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::UpItemActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = CanMove(-1);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::DownItemActionExecute(TObject *Sender)
{
	MoveItem(1);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::DownItemActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = CanMove(1);
}

//---------------------------------------------------------------------------
//フォルダの作成、名前の変更
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::NewFolderActionExecute(TObject *Sender)
{
	const UnicodeString parent = TargetFolder();
	UnicodeString name;
	if(!input_query_ex(L"新規フォルダ", L"フォルダ名", &name)) return;
	name = Trim(name);
	if(name.IsEmpty()) return;
	if(name.Pos(L'/')>0) {
		msgbox_WARN(L"フォルダ名に / は使えません。");
		return;
	}

	const UnicodeString path = FtpHostData::Join(parent, name);
	if(Data.IndexOfFolder(path)!=-1) {
		msgbox_WARN(L"同じ名前のフォルダがあります。");
		return;
	}
	if(!Data.AddFolder(path)) {
		msgbox_WARN(UnicodeString().sprintf(L"フォルダは %d 件までです。", MAX_FTP_FOLDER));
		return;
	}
	ExpandPath(parent);
	RebuildTree(-1, path);
	HostTree->SetFocus();
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::NewFolderActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = !IsFiltering();
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::RenameItemActionExecute(TObject *Sender)
{
	const int idx = SelHost();
	const UnicodeString path = SelFolder();
	if(idx==-1 && path.IsEmpty()) return;

	const UnicodeString old_name = (idx!=-1)? FtpHostData::NameOf(Data.Hosts->Strings[idx]) : FtpHostData::LeafOf(path);
	UnicodeString name = old_name;
	if(!input_query_ex(L"名前の変更", L"名前", &name)) return;
	name = Trim(name);
	if(name.IsEmpty() || SameStr(name, old_name)) return;

	if(idx!=-1) {
		if(!SameText(name, old_name)
			&& Data.FindHost(FtpHostData::FolderOf(Data.Hosts->Strings[idx]), name, idx)!=-1)
		{
			msgbox_WARN(L"このフォルダには同じ名前の接続先があります。");
			return;
		}
		TStringDynArray itm_buf = get_csv_array(Data.Hosts->Strings[idx], FTPITM_COUNT, true);
		itm_buf[FTPITM_NAME] = name;
		Data.Hosts->Strings[idx] = make_csv_rec_str(itm_buf);
		RebuildTree(idx);
		ShowHostItem(idx);
	}
	else {
		const UnicodeString new_path = FtpHostData::Join(FtpHostData::ParentOf(path), name);
		if(name.Pos(L'/')>0 || !Data.RenameFolder(path, new_path)) {
			msgbox_WARN(L"その名前は使えません。");
			return;
		}
		RebuildTree(-1, new_path);
	}
}

//---------------------------------------------------------------------------
//接続設定の取り込み (取り込み元を選ぶ)
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ImportBtnClick(TObject *Sender)
{
	const TPoint pt = ImportBtn->ClientToScreen(Point(0, ImportBtn->Height));
	ImportPopupMenu->Popup(pt.x, pt.y);
}
//---------------------------------------------------------------------------
//同じ名前の接続設定がある場合の扱いを尋ねる
static FtpDupAction ask_dup_action(const UnicodeString &list, const UnicodeString &title)
{
	const TModalResult res = msgbox_Y_N_C(
		list + L"\n\n上書きしますか?\nYes: 上書きする  No: 飛ばす  Cancel: 取り込みを中止", title);
	return (res==mrYes)? ftpDupOverwrite : (res==mrNo)? ftpDupSkip : ftpDupCancel;
}
//---------------------------------------------------------------------------
//取り込み先のフォルダを決める。中止した場合は false
//フォルダ (その中の接続先) を選んでいなければ、尋ねずにルート
bool __fastcall TFtpConnectDlg::AskImportFolder(const UnicodeString &title, UnicodeString &folder)
{
	folder = TargetFolder();
	if(folder.IsEmpty()) return true;

	const TModalResult res = msgbox_Y_N_C(
		L"フォルダ [" + folder + L"] の下に取り込みますか?\n\nYes: このフォルダの下  No: ルート  Cancel: 中止", title);
	if(res==mrNo) folder = EmptyStr;
	return (res==mrYes || res==mrNo);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ShowImportResult(const UnicodeString &report, const UnicodeString &title,
	const UnicodeString &folder)
{
	if(report.IsEmpty()) return;	//中止

	Building = true;
	FilterEdit->Text = EmptyStr;
	Building = false;
	ExpandPath(folder);
	RebuildTree(SelHost(), SelFolder());
	msgbox_OK(report, title);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ImportWinScpItemClick(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"WinSCP の設定ファイルの指定",
		L"設定ファイル (*.ini)|*.ini|すべてのファイル (*.*)|*.*", NULL, ExePath);
	UnicodeString fnam;
	if(!UserModule->OpenDlgToStr(fnam, true)) return;

	const UnicodeString title = L"WinSCP の取り込み";
	UnicodeString folder;
	if(!AskImportFolder(title, folder)) return;

	UnicodeString report;
	try {
		report = import_WinScpIni(fnam, Data, folder,
			[&](const UnicodeString &list) { return ask_dup_action(list, title); });
	}
	catch (Exception &e) {
		msgbox_ERR(L"取り込みに失敗しました: " + e.Message);
		return;
	}
	ShowImportResult(report, title, folder);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ImportRLoginItemClick(TObject *Sender)
{
	//端末ソフトに RLogin を指定していれば、そのフォルダを最初に開く
	const UnicodeString exe = Trim(TermPathEdit->Text);
	const UnicodeString inidir = ContainsText(ExtractFileName(exe), L"rlogin")?
		ExtractFileDir(to_absolute_name(exe)) : ExePath;
	UserModule->PrepareOpenDlg(L"RLogin の設定ファイルの指定",
		L"設定ファイル (*.ini)|*.ini|すべてのファイル (*.*)|*.*", NULL, inidir);
	UnicodeString fnam;
	if(!UserModule->OpenDlgToStr(fnam, true)) return;

	const UnicodeString title = L"RLogin の取り込み";
	UnicodeString folder;
	if(!AskImportFolder(title, folder)) return;

	UnicodeString report;
	try {
		report = import_RLoginIni(fnam, Data, folder,
			[&](const UnicodeString &list) { return ask_dup_action(list, title); },
			[&](int cnt, UnicodeString &names) {
				//プロンプトは 1 行しか表示できないので、件数はタイトルに出す
				UnicodeString tit;
				tit.sprintf(L"復号できないパスワード %d 件 (空欄なら飛ばす)", cnt);
				return input_query_ex(tit.c_str(), L"以前の ユーザー名@PC名", &names, 480, false,
					L"複数はカンマで区切ります");
			});
	}
	catch (Exception &e) {
		msgbox_ERR(L"取り込みに失敗しました: " + e.Message);
		return;
	}
	ShowImportResult(report, title, folder);
}
//---------------------------------------------------------------------------
//端末ソフトで開く
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::TermActionExecute(TObject *Sender)
{
	UnicodeString exe = Trim(exclude_quot(cv_env_str(TermPathEdit->Text)));
	if(exe.IsEmpty()) {
		msgbox_WARN(L"「端末」タブで、端末ソフトの実行ファイルを指定してください。");
		return;
	}
	//パスのない指定 (ssh.exe など) は、検索パスから探させる
	UnicodeString wdir;
	if(exe.Pos(L'\\')>0 || exe.Pos(L'/')>0) {
		exe = to_absolute_name(exe);
		if(!FileExists(exe)) {
			msgbox_WARN(L"端末ソフトが見つかりません: " + exe);
			return;
		}
		//RLogin.ini のように、フォルダから設定を読むソフトのため
		wdir = ExtractFileDir(exe);
	}

	TerminalValues val;
	int port = 0;
	bool ipv6 = false;
	try {
		ParseFTPAddress(HostAddrEdit->Text, val.Host, port, ipv6);
	}
	catch (Exception &e) {
		msgbox_WARN(e.Message);
		return;
	}
	val.Port = IntToStr((port>0)? port : 22);
	val.User = UserIdEdit->Text;
	val.Name = HostNameEdit->Text;
	if(TermSendPassCheckBox->Checked) val.Passwd = PassWdEdit->Text;
	const UnicodeString keyfile = Trim(KeyFileEdit->Text);
	if(!keyfile.IsEmpty()) val.KeyFile = to_absolute_name(keyfile);

	//'-' で始まる値は、端末ソフトがオプションと解釈する
	if(StartsStr(L"-", val.Host) || StartsStr(L"-", val.User) || StartsStr(L"-", val.Name)) {
		msgbox_WARN(L"アドレス、ユーザーID、接続名は '-' で始められません。");
		return;
	}

	const UnicodeString prm = format_TerminalPrm(
		keyfile.IsEmpty()? TermPrmPassEdit->Text : TermPrmKeyEdit->Text,
		val, ContainsText(ExtractFileName(exe), L"ttermpro"));

	//Execute_ex はパラメータ (パスワードを含む) をログに残すので使わない
	if(::ShellExecute(NULL, L"open", exe.c_str(), prm.c_str(), wdir.IsEmpty()? NULL : wdir.c_str(), SW_SHOWNORMAL)
			<= (HINSTANCE)32)
		msgbox_ERR(L"端末ソフトを起動できません: " + exe);
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::TermActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = SSLComboBox->ItemIndex==3
		&& !HostAddrEdit->Text.IsEmpty() && !UserIdEdit->Text.IsEmpty();
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::TermPresetComboBoxChange(TObject *Sender)
{
	const int idx = TermPresetComboBox->ItemIndex;
	if(idx<0 || idx>=TerminalPresetCount) return;
	TermPrmPassEdit->Text = TerminalPresets[idx].PrmPass;
	TermPrmKeyEdit->Text  = TerminalPresets[idx].PrmKey;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::RefTermBtnClick(TObject *Sender)
{
	const UnicodeString exe = Trim(TermPathEdit->Text);
	UserModule->PrepareOpenDlg(L"端末ソフトの指定", L"実行ファイル (*.exe)|*.exe|すべてのファイル (*.*)|*.*", NULL,
		exe.IsEmpty()? ExePath : ExtractFileDir(to_absolute_name(exe)));
	UnicodeString fnam;
	if(UserModule->OpenDlgToStr(fnam, true)) TermPathEdit->Text = fnam;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::HostItemActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = CanRegisterHost();
}
//---------------------------------------------------------------------------
//入力欄の内容で接続設定を登録できるか
bool __fastcall TFtpConnectDlg::CanRegisterHost()
{
	return !HostNameEdit->Text.IsEmpty() && !HostAddrEdit->Text.IsEmpty() &&
		  !UserIdEdit->Text.IsEmpty() && (AnonyCheckBox->Checked || !PassWdEdit->Text.IsEmpty() ||
		   (SSLComboBox->ItemIndex==3 && !KeyFileEdit->Text.IsEmpty()));
}

//---------------------------------------------------------------------------
//ローカル開始ディレクトリの選択
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::RefDirBtnClick(TObject *Sender)
{
	UnicodeString dnam = LocalDirEdit->Text;
	if (UserModule->SelectDirEx(L"ローカル開始ディレクトリ", dnam)) LocalDirEdit->Text = dnam;
}

//---------------------------------------------------------------------------
//接続
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ConnectActionExecute(TObject *Sender)
{
	HostIndex = SelHost();
	HostItem  = (HostIndex!=-1)? Data.Hosts->Strings[HostIndex] : EmptyStr;
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::ConnectActionUpdate(TObject *Sender)
{
	((TAction*)Sender)->Enabled = (SelHost()!=-1);

	UserIdEdit->Enabled 	 = !AnonyCheckBox->Checked;
	PassWdEdit->PasswordChar = !AnonyCheckBox->Checked? '*' : '\0';
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::RefSoundBtnClick(TObject *Sender)
{
	int tag = ((TComponent*)Sender)->Tag;

	UnicodeString inidir = def_if_empty(
		ExtractFileDir(to_absolute_name((tag==0)? SndConnectEdit->Text : (tag==1)? SndDisconEdit->Text : SndTransferEdit->Text)), ExePath);
	UserModule->PrepareOpenDlg(L"サウンドファイルの指定", F_FILTER_WAV, NULL, inidir);
	UnicodeString fnam;
	if (UserModule->OpenDlgToStr(fnam, true)) {
		switch (tag) {
		case 0: SndConnectEdit->Text  = fnam;	break;
		case 1: SndDisconEdit->Text   = fnam;	break;
		case 2: SndTransferEdit->Text = fnam;	break;
		}
		play_sound(UserModule->OpenDlg->FileName);
	}
}
//---------------------------------------------------------------------------
void __fastcall TFtpConnectDlg::TestSoundBtnClick(TObject *Sender)
{
	switch (((TComponent*)Sender)->Tag) {
	case 0: play_sound(SndConnectEdit->Text);	break;
	case 1: play_sound(SndDisconEdit->Text);	break;
	case 2: play_sound(SndTransferEdit->Text);	break;
	}
}
//---------------------------------------------------------------------------

