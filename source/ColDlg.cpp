//----------------------------------------------------------------------//
// NyanFi																//
//  テキストビューアの配色												//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "ColDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TColorDlg *ColorDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TColorDlg::TColorDlg(TComponent* Owner)
	: TForm(Owner),
	  ColBufList(std::make_unique<TStringList>()),
	  SwatchPanel(nullptr),
	  ObjViewer(nullptr)
{
}
//---------------------------------------------------------------------------
void __fastcall TColorDlg::FormCreate(TObject *Sender)
{
	ColorListBox->Items->Text =
		L"bgView=背景色\n"
		L"fgView=文字色\n"
		L"Margin=余白白\n"
		L"bgRuler=ルーラの背景色\n"
		L"fgRuler=ルーラの目盛色\n"
		L"Cursor=ラインカーソルの色\n"
		L"selItem=選択項目の背景色\n"
		L"fgSelItem=選択項目の文字色\n"
		L"bgLineNo=行番号背景色\n"
		L"LineNo=行番号文字色\n"
		L"Mark=行マーク\n"
		L"bdrLine=行番号境界線\n"
		L"Indent=インデントガイド\n"
		L"Indent2=インデントガイド(交互)\n"
		L"bdrFold=折り返し境界線\n"
		L"bdrFixed=固定長表示の縦罫線\n"
		L"Comment=|コメントの文字色\n"
		L"Strings=文字列の文字色\n"
		L"Reserved=予約語の文字色\n"
		L"Symbol=シンボルの文字色\n"
		L"Numeric=数値の文字色\n"
		L"fgEmpBin1=バイナリ強調文字色1\n"
		L"fgEmpBin2=バイナリ強調文字色2\n"
		L"fgEmpBin3=バイナリ強調文字色3\n"
		L"Headline=見出しの文字色\n"
		L"Ruby=ルビ\n"
		L"URL=URLの文字色\n"
		L"LocalLink=ローカルファイルへのリンク\n"
		L"fgEmp=強調文字色\n"
		L"bgEmp=強調背景色\n"
		L"TAB=タブ表示色\n"
		L"CR=改行表示色\n"
		L"HR=横罫線の色\n"
		L"Ctrl=コントロールコード\n"
		L"fgPair=対応する括弧の文字色\n"
		L"Folder=ディレクトリの文字色\n"
		L"Error=エラーの文字色\n";

	SwatchPanel = new UsrSwatchPanel(this);
	SwatchPanel->Parent = this;
}
//---------------------------------------------------------------------------
void __fastcall TColorDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	if (!ObjViewer) ObjViewer = TxtViewer;

	SwatchPanel->SetPanelSize16x8(15);
	SwatchPanel->Left = ClientWidth  - SwatchPanel->Width;
	SwatchPanel->Top  = ClientHeight - SwatchPanel->Height;

	set_ListBoxItemHi(ColorListBox);

	ColBufList->Assign(ObjViewer->ColBufList.get());
}
//---------------------------------------------------------------------------
void __fastcall TColorDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	if (UserModule->SpuitEnabled()) {
		SwatchPanel->Visible = false;
		UserModule->EndSpuit();
	}

	ObjViewer = NULL;
	FileName  = EmptyStr;
}
//---------------------------------------------------------------------------
//ヘルプ
//---------------------------------------------------------------------------
bool __fastcall TColorDlg::FormHelp(WORD Command, THelpEventData Data, bool &CallHelp)
{
	if (Command==HELP_CONTEXT || Command==HELP_CONTEXTPOPUP) {
		HtmlHelpTopic(_T(HELPTOPIC_TV) L"#SetColor");
		CallHelp = false;
	}
	return true;
}
//---------------------------------------------------------------------------
//一覧の描画
//---------------------------------------------------------------------------
void __fastcall TColorDlg::ColorListBoxDrawItem(TWinControl *Control, int Index, TRect &Rect,
	TOwnerDrawState State)
{
	draw_ColorListBox((TListBox*)Control, Rect, Index, State, ColBufList.get());
}

//---------------------------------------------------------------------------
//色の参照
//---------------------------------------------------------------------------
void __fastcall TColorDlg::RefColBtnClick(TObject *Sender)
{
	TListBox *lp = ColorListBox;
	int idx = lp->ItemIndex;	if (idx==-1) return;

	UnicodeString col_nam = lp->Items->Names[idx];
	UserModule->ColorDlg->Color = (TColor)ColBufList->Values[col_nam].ToIntDef(clBlack);
	if (UserModule->ColorDlg->Execute()) {
		ColBufList->Values[col_nam] = IntToStr(UserModule->ColorDlg->Color);
		lp->Repaint();
	}
}

//---------------------------------------------------------------------------
//スポイト
//---------------------------------------------------------------------------
void __fastcall TColorDlg::SpuitImageMouseDown(TObject *Sender, TMouseButton Button,
		TShiftState Shift, int X, int Y)
{
	TListBox *lp = ColorListBox;
	if (Button!=mbLeft || lp->ItemIndex==-1) return;

	//スウォッチブック
	SetCustomColToSwatch(UserModule->ColorDlg->CustomColors);
	SwatchPanel->Visible = true;
	SwatchPanel->BringToFront();

	TColor col_def = (TColor)ColBufList->Values[lp->Items->Names[lp->ItemIndex]].ToIntDef(col_None);
	UserModule->BeginSpuit(SpuitPanel, SpuitImage, col_def);
}
//---------------------------------------------------------------------------
void __fastcall TColorDlg::SpuitImageMouseUp(TObject *Sender, TMouseButton Button,
	TShiftState Shift, int X, int Y)
{
	SwatchPanel->Visible = false;

	if (UserModule->SpuitEnabled()) {
		TColor col = UserModule->EndSpuit();
		TListBox *lp = ColorListBox;
		if (lp->ItemIndex!=-1) {
			ColBufList->Values[lp->Items->Names[lp->ItemIndex]] = col;
			lp->Repaint();
		}
	}
}

//---------------------------------------------------------------------------
//インポート
//---------------------------------------------------------------------------
void __fastcall TColorDlg::InportBtnClick(TObject *Sender)
{
	UserModule->PrepareOpenDlg(L"配色のインポート", F_FILTER_INI, L"*.INI");
	UnicodeString fnam = UserModule->OpenDlgExecute();
	if (!fnam.IsEmpty()) {
		auto inp_file = std::make_unique<UsrIniFile>(fnam);
		auto inp_list = std::make_unique<TStringList>();
		inp_file->ReadSection(L"Color", inp_list.get());
		for (int i=0; i<ColorListBox->Items->Count; i++) {
			UnicodeString col_nam = ColorListBox->Items->Names[i];
			int idx = inp_list->IndexOfName(col_nam);
			if (idx!=-1) ColBufList->Values[col_nam] = inp_list->ValueFromIndex[idx];
		}
		ColorListBox->Repaint();
	}
	SetFocus();
}
//---------------------------------------------------------------------------
//エクスポート
//---------------------------------------------------------------------------
void __fastcall TColorDlg::ExportBtnClick(TObject *Sender)
{
	UserModule->PrepareSaveDlg(L"配色のエクスポート", F_FILTER_INI, FileName.c_str());
	UnicodeString fnam = UserModule->SaveDlgExecute();
	if (!fnam.IsEmpty()) {
		auto exp_file = std::make_unique<UsrIniFile>(fnam);
		exp_file->AssignSection(L"Color", ColBufList.get());
		if (!exp_file->UpdateFile(true)) msgbox_ERR(USTR_FaildSave);
	}
	SetFocus();
}
//---------------------------------------------------------------------------
//全体に反映
//---------------------------------------------------------------------------
void __fastcall TColorDlg::OptApplyBtnClick(TObject *Sender)
{
	if (msgbox_Sure(L"全体のオプション設定に反映させますか？")) {
		ObjViewer->SetColor(ColBufList.get());
		ObjViewer->SetOptColor();
		ObjViewer->Repaint(true);
	}
}
//---------------------------------------------------------------------------
//適用
//---------------------------------------------------------------------------
void __fastcall TColorDlg::ApplyBtnClick(TObject *Sender)
{
	ObjViewer->SetColor(ColBufList.get());
	ObjViewer->Repaint(true);
}

//---------------------------------------------------------------------------
//確定
//---------------------------------------------------------------------------
void __fastcall TColorDlg::OkActionExecute(TObject *Sender)
{
	ObjViewer->SetColor(ColBufList.get());
}
//---------------------------------------------------------------------------
void __fastcall TColorDlg::OkActionUpdate(TObject *Sender)
{
	if (!UserModule->SpuitEnabled()) SpuitImage->Visible = (ColorListBox->ItemIndex!=-1);
}

//---------------------------------------------------------------------------
//キャンセル
//---------------------------------------------------------------------------
void __fastcall TColorDlg::CancelBtnClick(TObject *Sender)
{
	//スポイトのキャンセル
	if (UserModule->SpuitEnabled()) {
		SwatchPanel->Visible = false;
		UserModule->EndSpuit();
		SpuitImage->Visible = true;
	}
	//閉じる
	else {
		ModalResult = mrCancel;
	}
}

//---------------------------------------------------------------------------
//配色の無効化
//---------------------------------------------------------------------------
void __fastcall TColorDlg::DisableColActionExecute(TObject *Sender)
{
	TListBox *lp = ColorListBox;
	if (lp->ItemIndex!=-1) {
		ColBufList->Values[lp->Items->Names[lp->ItemIndex]] = IntToStr(col_None);
		lp->Invalidate();
	}
}
//---------------------------------------------------------------------------
void __fastcall TColorDlg::DisableColActionUpdate(TObject *Sender)
{
	TListBox *lp = ColorListBox;
	UnicodeString col_id = (lp->ItemIndex!=-1)? lp->Items->Names[lp->ItemIndex] : EmptyStr;
	((TAction*)Sender)->Enabled = contained_wd_i(L"fgSelItem|bdrLine|Indent2|bdrFold|bdrFixed|fgPair", col_id);
}
//---------------------------------------------------------------------------
