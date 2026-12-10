//----------------------------------------------------------------------//
// NyanFi																//
//  CSV/TSVエクスポート													//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "ExpCsv.h"
#include <vector>

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TExpCsvDlg *ExpCsvDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TExpCsvDlg::TExpCsvDlg(TComponent* Owner)
	: TForm(Owner), isTSV(false), ExpBusy(false), Viewer(nullptr)
{
}
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::FormCreate(TObject *Sender)
{
	UserModule->SetUsrPopupMenu(this);
}
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	if (!Viewer || !Viewer->isCSV || !Viewer->TxtBufList || Viewer->TxtBufList->Count<=0) Abort();

	UnicodeString lbuf = Viewer->TxtBufList->Strings[0];
	isTSV = Viewer->isTSV;
	TStringDynArray hlst = isTSV? split_strings_tab(lbuf) : get_csv_array(lbuf, MAX_CSV_ITEM);
	if (hlst.Length<2) Abort();

	IniFile->LoadPosInfo(this, DialogCenter);

	QuotCheckBox->Checked = IniFile->ReadBoolGen(L"ExpCsvDlgQuot",	true);

	set_ListBoxItemHi(SrcListBox);
	set_ListBoxItemHi(DstListBox);

	SrcListBox->Clear();
	DstListBox->Clear();
	OutNameEdit->Text = EmptyStr;
	ExpBusy = false;

	for (int i=0; i<hlst.Length; i++)
		SrcListBox->Items->AddObject(hlst[i], (TObject*)(NativeInt)i);

	if (isTSV) TsvRadioBtn->Checked = true; else CsvRadioBtn->Checked = true;

	UserModule->InitializeListBox(DstListBox);
	UserModule->RefFileName = Viewer->FileName;
}
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	UserModule->UninitializeListBox();
	UserModule->RefFileName = EmptyStr;

	IniFile->SavePosInfo(this);

	IniFile->WriteBoolGen(L"ExpCsvDlgQuot",	QuotCheckBox->Checked);

	ExpBusy = false;
	Viewer = nullptr;
}
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::FormResize(TObject *Sender)
{
	SrcListBox->Width = (ClientWidth - MidPanel->Width) /2;
}

//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::ItemListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = static_cast<TListBox *>(Control);
	if (Index<0 || Index>=lp->Items->Count) return;

	TCanvas  *cv = lp->Canvas;

	SetHighlight(cv, State.Contains(odSelected));
	cv->FillRect(Rect);
	cv->Font->Color = get_TextColor(State.Contains(odSelected));
	cv->TextOut(Rect.Left + SCALED_THIS(4), Rect.Top + get_TopMargin(cv), lp->Items->Strings[Index]);
}
//---------------------------------------------------------------------------
//項目の追加
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::AddItemActionExecute(TObject *Sender)
{
	int idx = SrcListBox->ItemIndex;
	if (idx<0 || idx>=SrcListBox->Items->Count) return;

	DstListBox->Items->AddObject(SrcListBox->Items->Strings[idx], SrcListBox->Items->Objects[idx]);
}
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::AddItemActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled = (SrcListBox->ItemIndex != -1);
}
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::AddAllItemActionExecute(TObject *Sender)
{
	TStrings *dst_items = DstListBox->Items;
	dst_items->BeginUpdate();
	try {
		for (int i=0; i<SrcListBox->Count; i++)
			dst_items->AddObject(SrcListBox->Items->Strings[i], SrcListBox->Items->Objects[i]);
	}
	__finally {
		dst_items->EndUpdate();
	}
}

//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::RefOutNameBtnClick(TObject *Sender)
{
	if (!Viewer) return;

	UnicodeString fnam = Viewer->FileName;
	UserModule->PrepareSaveDlg(L"出力ファイルの指定",
		(TsvRadioBtn->Checked? F_FILTER_TSV : F_FILTER_CSV), fnam.c_str(), ExtractFileDir(fnam));
	fnam = UserModule->SaveDlgExecute();
	if (!fnam.IsEmpty()) OutNameEdit->Text = fnam;
}

//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::SrcListBoxDblClick(TObject *Sender)
{
	AddItemAction->Execute();
}
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::DstListBoxDblClick(TObject *Sender)
{
	UserModule->DelListItemAction->Execute();
}
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::DstListBoxKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (UserModule->ListBoxOpeItem(get_KeyStr(Key, Shift))) Key = 0;
}

//---------------------------------------------------------------------------
//開始
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::ExportActionExecute(TObject *Sender)
{
	if (!Viewer || !Viewer->TxtBufList || ExpBusy || DstListBox->Count<=0 ||
		OutNameEdit->Text.IsEmpty()) return;

	UnicodeString fnam = to_absolute_name(OutNameEdit->Text, ExtractFilePath(Viewer->FileName));
	if (fnam.IsEmpty()) return;
	if (file_exists(fnam) && !msgbox_Sure(USTR_OverwriteQ)) return;

	ExpBusy = true;
	try {
		ExportAction->Update();
		cursor_HourGlass();

		//読み込み
		auto i_buf = std::make_unique<TStringList>();
		if (load_text_ex(Viewer->FileName, i_buf.get())==0) {
			msgbox_ERR(LoadUsrMsg(USTR_FaildLoad));
		}
		else {
			//ソート
			if (Viewer->SortMode!=0) {
				for (int i=0; i<i_buf->Count; i++) i_buf->Objects[i] = (TObject*)(NativeInt)i;
				i_buf->CustomSort(isTSV? comp_TsvNaturalOrder : comp_CsvNaturalOrder);
			}

			//作成
			auto o_buf = std::make_unique<TStringList>();
			const bool o_tsv = TsvRadioBtn->Checked;
			const bool quote_fields = QuotCheckBox->Checked;
			std::vector<int> column_indices;
			column_indices.reserve(DstListBox->Count);
			for (int j=0; j<DstListBox->Count; j++)
				column_indices.push_back(static_cast<int>(reinterpret_cast<NativeInt>(DstListBox->Items->Objects[j])));

			for (int i=0; i<i_buf->Count; i++) {
				TStringDynArray items = isTSV? split_strings_tab(i_buf->Strings[i]) :
					get_csv_array(i_buf->Strings[i], MAX_CSV_ITEM);
				UnicodeString lbuf;
				for (std::size_t j=0; j<column_indices.size(); j++) {
					int idx = column_indices[j];
					UnicodeString s = (idx>=0 && idx<items.Length)? items[idx] : EmptyStr;
					if (quote_fields) s = make_csv_str(s);
					if (j==0)
						lbuf = s;
					else
						lbuf.cat_sprintf((o_tsv? L"\t%s" : L",%s"), s.c_str());
				}
				o_buf->Add(lbuf);
			}

			//保存
			if (!saveto_TextFile(fnam, o_buf.get(), Viewer->TxtBufList->Encoding)) {
				msgbox_ERR(LoadUsrMsg(USTR_FaildSave, L"出力ファイル"));
			}
			else {
				ModalResult = mrOk;
			}
		}
	}
	__finally {
		cursor_Default();
		ExpBusy = false;
	}
}
//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::ExportActionUpdate(TObject *Sender)
{
	((TAction *)Sender)->Enabled =
		(Viewer && !ExpBusy && DstListBox->Count>0 && !OutNameEdit->Text.IsEmpty());
}

//---------------------------------------------------------------------------
void __fastcall TExpCsvDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, L"hid00006.htm#ExportCsv");
}
//---------------------------------------------------------------------------

