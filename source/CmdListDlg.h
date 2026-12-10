/**
 * @file CmdListDlg.h
 * @brief コマンドファイル一覧
 */
//---------------------------------------------------------------------------
#ifndef CmdListDlgH
#define CmdListDlgH

//---------------------------------------------------------------------------
#include <System.Classes.hpp>
#include <System.Actions.hpp>
#include <Vcl.Controls.hpp>
#include <Vcl.StdCtrls.hpp>
#include <Vcl.Forms.hpp>
#include <Vcl.ExtCtrls.hpp>
#include <Vcl.Grids.hpp>
#include <Vcl.ActnList.hpp>
#include <Vcl.Menus.hpp>
#include <Vcl.ComCtrls.hpp>
#include <Vcl.ToolWin.hpp>
#include <memory>
#include "usr_scrpanel.h"

//---------------------------------------------------------------------------
struct file_rec;

//---------------------------------------------------------------------------
/**
 * @brief コマンドファイル一覧
 */
class TCmdFileListDlg : public TForm
{
__published:	// IDE で管理されるコンポーネント
	TAction *CnfExeAction;
	TAction *EditCopyAction;
	TAction *EditSelectAllAction;
	TAction *MigemoAction;
	TAction *PreviewAction;
	TAction *ReqEditAction;
	TActionList *ActionList1;
	TButton *HiddenCanBtn;
	TButton *OkBtn;
	TEdit *FilterEdit;
	THeaderControl *CmdFileHeader;
	TListBox *PreviewListBox;
	TListBox *ReferListBox;
	TMenuItem *FitSizePosItem;
	TMenuItem *RefEditCopyItem;
	TMenuItem *RefEditSelAllItem;
	TMenuItem *Sep_1;
	TPanel *GridPanel;
	TPanel *MainPanel;
	TPanel *OpePanel;
	TPanel *PreviewPanel;
	TPanel *PrevPanel;
	TPanel *ReferPanel;
	TPanel *ToolPanel;
	TPopupMenu *ListPopupMenu;
	TSplitter *FilterSplitter;
	TSplitter *PreviewSplitter;
	TSplitter *ReferSplitter;
	TStringGrid *CmdFileGrid;
	TTimer *WaitTimer;
	TToolBar *OpeToolBar;
	TToolButton *CnfExeBtn;
	TToolButton *FilterBtn;
	TToolButton *MigemoBtn;
	TToolButton *PreviewBtn;

	void __fastcall FormCreate(TObject *Sender);
	void __fastcall FormShow(TObject *Sender);
	void __fastcall FormClose(TObject *Sender, TCloseAction &Action);
	void __fastcall FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall CmdFileHeaderResize(TObject *Sender);
	void __fastcall CmdFileHeaderSectionResize(THeaderControl *HeaderControl, THeaderSection *Section);
	void __fastcall CmdFileHeaderDrawSection(THeaderControl *HeaderControl, THeaderSection *Section,
		const TRect &Rect, bool Pressed);
	void __fastcall CmdFileGridDrawCell(TObject *Sender, System::LongInt ACol, System::LongInt ARow,
		TRect &Rect, TGridDrawState State);
	void __fastcall FilterBtnClick(TObject *Sender);
	void __fastcall FilterEditEnter(TObject *Sender);
	void __fastcall FilterEditExit(TObject *Sender);
	void __fastcall FilterEditChange(TObject *Sender);
	void __fastcall FilterEditKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall FilterEditKeyPress(TObject *Sender, System::WideChar &Key);
	void __fastcall MigemoActionExecute(TObject *Sender);
	void __fastcall CnfExeActionExecute(TObject *Sender);
	void __fastcall CmdFileGridKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall CmdFileGridDblClick(TObject *Sender);
	void __fastcall WaitTimerTimer(TObject *Sender);
	void __fastcall CmdFileGridClick(TObject *Sender);
	void __fastcall PreviewListBoxDrawItem(TWinControl *Control, int Index, TRect &Rect, TOwnerDrawState State);
	void __fastcall PreviewListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall PreviewActionExecute(TObject *Sender);
	void __fastcall ReferListBoxDrawItem(TWinControl *Control, int Index, TRect &Rect, TOwnerDrawState State);
	void __fastcall OkBtnClick(TObject *Sender);
	void __fastcall EditCopyActionExecute(TObject *Sender);
	void __fastcall EditSelectAllActionExecute(TObject *Sender);
	void __fastcall EditCopyActionUpdate(TObject *Sender);
	void __fastcall ReqEditActionExecute(TObject *Sender);
	void __fastcall ReqEditActionUpdate(TObject *Sender);

private:	// ユーザー宣言
	std::unique_ptr<TStringList> GridItemList;
	std::unique_ptr<TStringList> cmdfile_List;
	std::unique_ptr<TStringList> CmdExeCountList;
	std::unique_ptr<TStringList> CmdFileAliasReadList;

	bool ToSelect;
	bool KeyHandled;

	void __fastcall WmFormShowed(TMessage &msg);
	void __fastcall ClearFileLists();
	void __fastcall LoadCmdFileAlias(file_rec *fp);

	void __fastcall UpdateList();
	void __fastcall UpdateGrid();
	int  __fastcall GetGridIndex();

public:		// ユーザー宣言
	std::unique_ptr<UsrScrollPanel> GridScrPanel;	//!< シンプルスクロールバー
	std::unique_ptr<UsrScrollPanel> PrevScrPanel;	//!< シンプルスクロールバー
	std::unique_ptr<UsrScrollPanel> ReferScrPanel;	//!< シンプルスクロールバー

	UnicodeString CmdFileName;
	bool ToFilter;

	__fastcall TCmdFileListDlg(TComponent* Owner);
	__fastcall ~TCmdFileListDlg();

	int __fastcall ShowToSelect(UnicodeString fnam = EmptyStr);

	BEGIN_MESSAGE_MAP
		VCL_MESSAGE_HANDLER(WM_FORM_SHOWED,	TMessage,	WmFormShowed)
	END_MESSAGE_MAP(TForm)
};
//---------------------------------------------------------------------------
extern PACKAGE TCmdFileListDlg *CmdFileListDlg;
//---------------------------------------------------------------------------
#endif
