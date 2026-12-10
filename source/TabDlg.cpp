//----------------------------------------------------------------------//
// NyanFi																//
//  タブの設定															//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "TabDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TTabSetDlg *TabSetDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TTabSetDlg::TTabSetDlg(TComponent* Owner)
	: TForm(Owner), TabIndex(0)
{
}
//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);
}
//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	UnicodeString tit = L"タブの設定";
	if (!TabGroupName.IsEmpty()) tit += L" - " + ExtractFileName(TabGroupName);
	Caption = tit;

	CaptionEdit->Clear();
	IconEdit->Clear();
	HomeDir1Edit->Clear();
	HomeDir2Edit->Clear();
	WorkListEdit->Clear();
	Work0RadioBtn->Checked = true;

	const bool valid_tab = TabList && TabIndex>=0 && TabIndex<TabList->Count;
	OkButton->Enabled = valid_tab;
	if (valid_tab) {
		TStringDynArray itm_buf = get_csv_array(TabList->Strings[TabIndex], TABLIST_CSVITMCNT, true);
		CaptionEdit->Text  = itm_buf[2];
		IconEdit->Text	   = itm_buf[3];
		HomeDir1Edit->Text = itm_buf[4];
		HomeDir2Edit->Text = itm_buf[5];

		switch (itm_buf[6].ToIntDef(0)) {
		case 1:
			Work1RadioBtn->Checked = true;
			WorkListEdit->Text = EmptyStr;
			break;
		case 2:
			Work2RadioBtn->Checked = true;
			WorkListEdit->Text = itm_buf[7];
			break;
		default:
			Work0RadioBtn->Checked = true;
			WorkListEdit->Text = EmptyStr;
		}
	}
	set_EditColor(WorkListEdit, !Work2RadioBtn->Checked);
}

//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (equal_F1(get_KeyStr(Key, Shift))) {
		HtmlHelpTopic(_T(HELPTOPIC_FL) L"#TabDlg");
		Key = 0;
	}
}

//---------------------------------------------------------------------------
//アイコンを参照
//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::RefIconBtnClick(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"タブのアイコン", F_FILTER_ICO);
	UserModule->OpenDlgToEdit(IconEdit, true);
}
//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::IconEditChange(TObject *Sender)
{
	UnicodeString icon_name = to_absolute_name(IconEdit->Text);
	if (!file_exists_ico(icon_name)) icon_name = EmptyStr;
	usr_SH->draw_SmallIcon(icon_name, IcoImage, get_ActTabBgCol(), this);
}
//---------------------------------------------------------------------------
//ホームを参照
//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::RefHomeBtnClick(TObject *Sender)
{
	TComponent *component = dynamic_cast<TComponent *>(Sender);
	if (!component) return;

	TEdit *ep = (component->Tag==1)? HomeDir2Edit : HomeDir1Edit;
	UnicodeString dnam = ep->Text;
	if (UserModule->SelectDirEx(L"タブのホーム", dnam)) ep->Text = to_path_name(dnam);
}
//---------------------------------------------------------------------------
//ワークリストを参照
//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::RefWorkBtnClick(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"ワークリストの指定", F_FILTER_NWL, L"*.nwl", WorkListPath);
	if (UserModule->OpenDlgToEdit(WorkListEdit, true)) {
		Work2RadioBtn->Checked = true;
		WorkRadioBtnClick(Work2RadioBtn);
	}
}

//---------------------------------------------------------------------------
//現在のディレクトリを設定
//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::SetCurDirBtnClick(TObject *Sender)
{
	HomeDir1Edit->Text = CurPath1;
	HomeDir2Edit->Text = CurPath2;
}

//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::WorkRadioBtnClick(TObject *Sender)
{
	set_EditColor(WorkListEdit, !Work2RadioBtn->Checked);
}

//---------------------------------------------------------------------------
//確定
//---------------------------------------------------------------------------
void __fastcall TTabSetDlg::OkButtonClick(TObject *Sender)
{
	if (!TabList || TabIndex<0 || TabIndex>=TabList->Count) {
		ModalResult = mrNone;
		return;
	}

	TStringDynArray itm_buf = get_csv_array(TabList->Strings[TabIndex], TABLIST_CSVITMCNT, true);
	itm_buf[2] = CaptionEdit->Text;
	itm_buf[3] = IconEdit->Text;
	itm_buf[4] = HomeDir1Edit->Text;
	itm_buf[5] = HomeDir2Edit->Text;
	itm_buf[6] = Work1RadioBtn->Checked? L"1" : Work2RadioBtn->Checked? L"2" : L"0";
	itm_buf[7] = Work2RadioBtn->Checked? WorkListEdit->Text : EmptyStr;
	TabList->Strings[TabIndex] = make_csv_rec_str(itm_buf);
}
//---------------------------------------------------------------------------

