/**
 * @file FtpDlg.h
 * @brief FTP接続ダイアログ
 */
//---------------------------------------------------------------------------
#ifndef FtpDlgH
#define FtpDlgH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <System.Actions.hpp>
#include <Vcl.Controls.hpp>
#include <Vcl.StdCtrls.hpp>
#include <Vcl.Forms.hpp>
#include <Vcl.ActnList.hpp>
#include <Vcl.ExtCtrls.hpp>
#include <Vcl.ComCtrls.hpp>
#include <Vcl.Mask.hpp>
#include <Vcl.ImgList.hpp>
#include <Vcl.Menus.hpp>
#include <memory>
#include <vector>
#include "usr_ftphost.h"

//---------------------------------------------------------------------------
/**
 * @brief FTP接続ダイアログ
 */
class TFtpConnectDlg : public TForm
{
__published:	// IDE で管理されるコンポーネント
	TAction *AddHostAction;
	TAction *ChgHostAction;
	TAction *ConnectAction;	TButton *DelMenuBtn;
	TActionList *ActionList1;
	TButton *AddMenuBtn;
	TButton *CancelBtn;
	TButton *ChgMenuBtn;
	TButton *ConnectBtn;
	TButton *DowButton;
	TButton *RefDirBtn;
	TButton *RefKeyBtn;
	TButton *RefSndConnectBtn;
	TButton *RefSndDisconBtn;
	TButton *RefSndTransferBtn;
	TButton *TestSndConnectBtn;
	TButton *TestSndDisconBtn;
	TButton *TestSndTransferBtn;
	TButton *UpButton;
	TCheckBox *AnonyCheckBox;
	TCheckBox *DlKeepTimeCheckBox;
	TCheckBox *LogResCheckBox;
	TCheckBox *PasvCheckBox;
	TCheckBox *SyncLRCheckBox;
	TCheckBox *UpKeepTimeCheckBox;
	TCheckBox *UpToLowerCheckBox;
	TComboBox *SSLComboBox;
	TGroupBox *AutoDisconGroupBox;
	TGroupBox *RemoteGroupBox;
	TGroupBox *SndFindGroupBox;
	TLabel *Label1;
	TLabel *Label2;
	TLabeledEdit *DisconTimeEdit;
	TLabeledEdit *HostAddrEdit;
	TLabeledEdit *HostDirEdit;
	TLabeledEdit *HostNameEdit;
	TLabeledEdit *KeyFileEdit;
	TLabeledEdit *LocalDirEdit;
	TLabeledEdit *PassWdEdit;
	TLabeledEdit *SndConnectEdit;
	TLabeledEdit *SndDisconEdit;
	TLabeledEdit *SndTransferEdit;
	TLabeledEdit *TextFExtEdit;
	TLabeledEdit *UserIdEdit;
	TAction *DelItemAction;
	TAction *UpItemAction;
	TAction *DownItemAction;
	TAction *NewFolderAction;
	TAction *RenameItemAction;
	TButton *NewFolderBtn;
	TButton *ImportBtn;
	TEdit *FilterEdit;
	TTreeView *HostTree;
	TPanel *ButtonPanel;
	TPanel *LeftPanel;
	TPanel *RightPanel;
	TSplitter *HostSplitter;
	TPopupMenu *TreePopupMenu;
	TMenuItem *NewFolderItem;
	TMenuItem *RenameItem;
	TMenuItem *DeleteItem;
	TTimer *DragScrollTimer;
	TPageControl *PageControl1;
	TPanel *HostPanel;
	TPanel *OptPanel;
	TRadioButton *RSide0Btn;
	TRadioButton *RSide1Btn;
	TRadioButton *RSide2Btn;
	TTabSheet *HostSheet;
	TTabSheet *OptionSheet;
	TCheckBox *LastDirCheckBox;
	TAction *TermAction;
	TButton *TermBtn;
	TButton *RefTermBtn;
	TCheckBox *TermSendPassCheckBox;
	TCheckBox *CipherInfoCheckBox;
	TPanel *BottomPanel;
	TButton *SaveCloseBtn;
	TComboBox *TermPresetComboBox;
	TLabel *PresetLabel;
	TLabel *TermHelpLabel1;
	TLabel *TermHelpLabel2;
	TLabel *TermHelpLabel3;
	TLabeledEdit *TermPathEdit;
	TLabeledEdit *TermPrmKeyEdit;
	TLabeledEdit *TermPrmPassEdit;
	TMenuItem *ImportRLoginItem;
	TMenuItem *ImportWinScpItem;
	TPanel *TermPanel;
	TPopupMenu *ImportPopupMenu;
	TTabSheet *TermSheet;

	void __fastcall FormCreate(TObject *Sender);
	void __fastcall FormShow(TObject *Sender);
	void __fastcall FormClose(TObject *Sender, TCloseAction &Action);
	void __fastcall FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall PageControl1DrawTab(TCustomTabControl *Control, int TabIndex, const TRect &Rect, bool Active);
	void __fastcall AnonyCheckBoxClick(TObject *Sender);
	void __fastcall AddHostActionExecute(TObject *Sender);
	void __fastcall ChgHostActionExecute(TObject *Sender);
	void __fastcall HostItemActionUpdate(TObject *Sender);
	void __fastcall RefDirBtnClick(TObject *Sender);
	void __fastcall ConnectActionExecute(TObject *Sender);
	void __fastcall ConnectActionUpdate(TObject *Sender);
	void __fastcall ChgHostActionUpdate(TObject *Sender);
	void __fastcall DelItemActionExecute(TObject *Sender);
	void __fastcall DelItemActionUpdate(TObject *Sender);
	void __fastcall UpItemActionExecute(TObject *Sender);
	void __fastcall UpItemActionUpdate(TObject *Sender);
	void __fastcall DownItemActionExecute(TObject *Sender);
	void __fastcall DownItemActionUpdate(TObject *Sender);
	void __fastcall NewFolderActionExecute(TObject *Sender);
	void __fastcall NewFolderActionUpdate(TObject *Sender);
	void __fastcall RenameItemActionExecute(TObject *Sender);
	void __fastcall ImportBtnClick(TObject *Sender);
	void __fastcall FilterEditChange(TObject *Sender);
	void __fastcall FilterEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall HostTreeChange(TObject *Sender, TTreeNode *Node);
	void __fastcall HostTreeExpandChange(TObject *Sender, TTreeNode *Node);
	void __fastcall HostTreeDblClick(TObject *Sender);
	void __fastcall HostTreeKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall HostTreeMouseDown(TObject *Sender, TMouseButton Button, TShiftState Shift, int X, int Y);
	void __fastcall HostTreeDragOver(TObject *Sender, TObject *Source, int X, int Y, TDragState State, bool &Accept);
	void __fastcall HostTreeDragDrop(TObject *Sender, TObject *Source, int X, int Y);
	void __fastcall DragScrollTimerTimer(TObject *Sender);
	void __fastcall HostSplitterCanResize(TObject *Sender, int &NewSize, bool &Accept);
	void __fastcall FormResize(TObject *Sender);
	void __fastcall RefSoundBtnClick(TObject *Sender);
	void __fastcall TestSoundBtnClick(TObject *Sender);
	void __fastcall SSLComboBoxChange(TObject *Sender);
	void __fastcall RefKeyBtnClick(TObject *Sender);
	void __fastcall FormCloseQuery(TObject *Sender, bool &CanClose);
	void __fastcall HostTreeCollapsing(TObject *Sender, TTreeNode *Node, bool &AllowCollapse);
	void __fastcall ImportWinScpItemClick(TObject *Sender);
	void __fastcall ImportRLoginItemClick(TObject *Sender);
	void __fastcall TermActionExecute(TObject *Sender);
	void __fastcall TermActionUpdate(TObject *Sender);
	void __fastcall TermPresetComboBoxChange(TObject *Sender);
	void __fastcall RefTermBtnClick(TObject *Sender);

private:	// ユーザー宣言
	//ツリーの項目 (host が -1 ならフォルダ)
	struct NodeInfo {
		int host;
		UnicodeString folder;
	};

	FtpHostData Data;
	std::vector<NodeInfo> Nodes;
	TImageList *TreeImages;
	bool Building;		//ツリーを作り直している
	std::unique_ptr<TStringList> OrgHosts;		//開いたときの接続設定 (取り消し用)
	std::unique_ptr<TStringList> OrgFolders;

	bool __fastcall AskImportFolder(const UnicodeString &title, UnicodeString &folder);
	void __fastcall ShowImportResult(const UnicodeString &report, const UnicodeString &title,
		const UnicodeString &folder);
	UnicodeString __fastcall MakeHostItem(const UnicodeString &folder);
	void __fastcall MakeTreeImages();
	void __fastcall RebuildTree(int sel_host = -1, const UnicodeString &sel_folder = EmptyStr);
	void __fastcall AddTreeNodes(TTreeNode *parent, const UnicodeString &folder, const UnicodeString &filter);
	bool __fastcall MatchFilter(int idx, const UnicodeString &filter);
	void __fastcall ShowHostItem(int idx);
	void __fastcall ExpandPath(const UnicodeString &folder);
	bool __fastcall IsFiltering();
	bool __fastcall IsSaveResult();
	bool __fastcall IsListModified();
	bool __fastcall CanRegisterHost();
	int  __fastcall SelHost();
	UnicodeString __fastcall SelFolder();
	UnicodeString __fastcall TargetFolder();
	bool __fastcall CanMove(int dir);
	void __fastcall MoveItem(int dir);

public:		// ユーザー宣言
	UnicodeString HostItem;
	int HostIndex;		//HostItem の接続設定の番号

	__fastcall TFtpConnectDlg(TComponent* Owner);
};
//---------------------------------------------------------------------------
extern PACKAGE TFtpConnectDlg *FtpConnectDlg;
//---------------------------------------------------------------------------
#endif
