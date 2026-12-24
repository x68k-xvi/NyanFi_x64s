//----------------------------------------------------------------------//
// NyanFi																//
//  印刷設定															//
//----------------------------------------------------------------------//
#include "usr_wic.h"
#include "usr_exif.h"
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "MainFrm.h"
#include "PrnImgDlg.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TPrintImgDlg *PrintImgDlg = nullptr;

//---------------------------------------------------------------------------
__fastcall TPrintImgDlg::TPrintImgDlg(TComponent* Owner)
	: TForm(Owner),
	  DlgInitialized(false),
	  FileRec(nullptr)
{
}
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::FormCreate(TObject *Sender)
{
	PrvImage->Center = true;
}
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this, DialogCenter);

	DlgInitialized = false;

	StrFont.reset(IniFile->ReadFontInf(L"PrintImg", Font));

	init_UpDown(CpsUpDown,		Printer()->Copies);
	init_UpDown(ScaleUpDown,	IniFile->ReadIntGen(L"PrintImgScale",	100));
	init_UpDown(OfsXUpDown,		IniFile->ReadIntGen(L"PrintImgOfsX"));
	init_UpDown(OfsYUpDown,		IniFile->ReadIntGen(L"PrintImgOfsY"));
	init_UpDown(StrMgnUpDown,	IniFile->ReadIntGen(L"PrintImgStrMgn",	5));

	if (Printer()->Orientation==poLandscape)
		OriHBtn->Checked = true;
	else
		OriVBtn->Checked = true;

	OptRadioGroup->ItemIndex	= IniFile->ReadIntGen(L"PrintImgSzOpt");
	if (OptRadioGroup->ItemIndex<0 || OptRadioGroup->ItemIndex>=OptRadioGroup->Items->Count)
		OptRadioGroup->ItemIndex = 0;
	GrayCheckBox->Checked		= IniFile->ReadBoolGen(L"PrintImgGray");
	StrCheckBox->Checked		= IniFile->ReadBoolGen(L"PrintImgStr");
	StrFont->Color				= IniFile->ReadColGen(L"PrintImgStrCol",	clBlack);
	StrFmtEdit->Text			= IniFile->ReadStrGen(L"PrintImgStrFmt",	L"$XT(yy/mm/dd)");
	StrPosRadioGroup->ItemIndex = IniFile->ReadIntGen(L"PrintImgStrPos",	1);
	if (StrPosRadioGroup->ItemIndex<0 || StrPosRadioGroup->ItemIndex>=StrPosRadioGroup->Items->Count)
		StrPosRadioGroup->ItemIndex = 1;
	StrAlRadioGroup->ItemIndex	= IniFile->ReadIntGen(L"PrintImgStrAl",	2);
	if (StrAlRadioGroup->ItemIndex<0 || StrAlRadioGroup->ItemIndex>=StrAlRadioGroup->Items->Count)
		StrAlRadioGroup->ItemIndex = 2;

	PrviewPanel->Color		 = TStyleManager::ActiveStyle->GetSystemColor(clAppWorkSpace);
	SizeLabel->Color		 = TStyleManager::ActiveStyle->GetSystemColor(clAppWorkSpace);
	SizeLabel->Font->Color	 = TStyleManager::ActiveStyle->GetSystemColor(clWindowText);

	if (!UnInitializing) {
		DlgInitialized = true;
		UpdatePreview();
	}
}
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::FormClose(TObject *Sender, TCloseAction &Action)
{
	DlgInitialized = false;
	IniFile->SavePosInfo(this);

	IniFile->WriteIntGen(L"PrintImgSzOpt",	OptRadioGroup);
	IniFile->WriteIntGen(L"PrintImgScale",	ScaleUpDown->Position);
	IniFile->WriteIntGen(L"PrintImgOfsX",	OfsXUpDown->Position);
	IniFile->WriteIntGen(L"PrintImgOfsY",	OfsYUpDown->Position);
	IniFile->WriteBoolGen(L"PrintImgGray",	GrayCheckBox);
	IniFile->WriteBoolGen(L"PrintImgStr",	StrCheckBox);
	IniFile->WriteStrGen(L"PrintImgStrFmt",	StrFmtEdit);
	IniFile->WriteIntGen(L"PrintImgStrPos",	StrPosRadioGroup);
	IniFile->WriteIntGen(L"PrintImgStrAl",	StrAlRadioGroup);
	IniFile->WriteIntGen(L"PrintImgStrMgn",	StrMgnUpDown->Position);
	if (StrFont) {
		IniFile->WriteIntGen(L"PrintImgStrCol",	(int)StrFont->Color);
		IniFile->WriteFontInf(L"PrintImg", StrFont.get());
		StrFont.reset();
	}
}
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_IV) L"#Print");
}

//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::PageControl1DrawTab(TCustomTabControl *Control,
	int TabIndex, const TRect &Rect, bool Active)
{
	draw_OwnerTab(Control, TabIndex, Rect, Active);
}

//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::OptionChanged(TObject *Sender)
{
	Printer()->Orientation = OriHBtn->Checked? poLandscape : poPortrait;
	UpdatePreview();
}
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::OptionUpDownClick(TObject *Sender, TUDBtnType Button)
{
	UpdatePreview();
}

//---------------------------------------------------------------------------
//プリンターの設定
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::PrnPropBtnClick(TObject *Sender)
{
	PrinterSetupDialog1->Execute();
	UpdatePreview();
}

//---------------------------------------------------------------------------
//フォントの参照
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::RefFontBtnClick(TObject *Sender)
{
	UserModule->FontDlgToFont(StrFont.get());
	UpdatePreview();
}

//---------------------------------------------------------------------------
//描画
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::DrawImage(TCanvas *cv)
{
	if (!ImgViewThread) return;
	if (ImgViewThread->ImgIsWmf) {
		if (!ImgViewThread->MetaBuff) return;
	}
	else if (!ImgViewThread->ImgBuff) {
		return;
	}

	if (!cv) cv = PrvImage->Picture->Bitmap->Canvas;

	auto *printer = Printer();
	const int p_wd = printer->PageWidth;
	const int p_hi = printer->PageHeight;
	if (p_wd<=0 || p_hi<=0) return;

	int i_wd, i_hi;		//描画サイズ
	if (ImgViewThread->ImgIsWmf) {
		i_wd = ImgViewThread->MetaBuff->Width;
		i_hi = ImgViewThread->MetaBuff->Height;
	}
	else {
		i_wd = ImgViewThread->ImgBuff->Width;
		i_hi = ImgViewThread->ImgBuff->Height;
	}
	if (i_wd<=0 || i_hi<=0) return;

	int d_wd, d_hi;		//描画領域
	float r;

	const bool is_prn = (cv==printer->Canvas);
	if (is_prn) {
		d_wd = p_wd;
		d_hi = p_hi;
	}
	else {
		//プレビュー領域を設定
		if (printer->Orientation==poLandscape) {
			r = 1.0 * p_hi / p_wd;
			d_wd = PrvImage->Width;
			d_hi = d_wd * r;
		}
		else {
			r = 1.0 * p_wd / p_hi;
			d_hi = PrvImage->Height;
			d_wd = d_hi* r;
		}
		if (d_wd<=0 || d_hi<=0) return;
		PrvImage->Picture->Bitmap->SetSize(d_wd, d_hi);
		TRect rc = Rect(0, 0, d_wd, d_hi);
		cv->Brush->Color = clWhite;
		cv->FillRect(rc);
	}

	float i_r = 1.0 * i_wd / i_hi;
	float d_r = 1.0 * d_wd / d_hi;

	switch (OptRadioGroup->ItemIndex) {
	case 0:	//ページに会わせる
		if (i_r>d_r) {
			r = 1.0 * i_hi / i_wd;
			i_wd = d_wd;
			i_hi = i_wd * r;
		}
		else {
			r = 1.0 * i_wd / i_hi;
			i_hi = d_hi;
			i_wd = i_hi * r;
		}
		break;
	case 1:	//ページのサイズでトリミング
		if (i_r>d_r) {
			r = 1.0 * i_wd / i_hi;
			i_hi = d_hi;
			i_wd = i_hi * r;
		}
		else {
			r = 1.0 * i_hi / i_wd;
			i_wd = d_wd;
			i_hi = i_wd * r;
		}
		break;
	case 2:	case 3:	//ページ中央/左上
		if (i_r>d_r) {
			r = 1.0 * i_hi / i_wd;
			i_wd = d_wd;
			i_hi = i_wd * r;
		}
		else {
			r = 1.0 * i_wd / i_hi;
			i_hi = d_hi;
			i_wd = i_hi * r;
		}
		r = EditToInt(ScaleEdit, 100) / 100.0;
		i_hi = (int)(i_hi * r + 0.5);
		i_wd = (int)(i_wd * r + 0.5);
		break;
	}

	auto r_bp = std::make_unique<Graphics::TBitmap>();
	//メタファイル
	if (ImgViewThread->ImgIsWmf) {
		r_bp->SetSize(i_wd, i_hi);
		TRect rc = Rect(0, 0, i_wd, i_hi);
		if (!is_prn) {
			r_bp->Canvas->Brush->Color = clWhite;
			r_bp->Canvas->FillRect(rc);
		}
		r_bp->Canvas->StretchDraw(rc, ImgViewThread->MetaBuff);
	}
	//ビットマップ
	else {
		if (!WIC_resize_image(ImgViewThread->ImgBuff, r_bp.get(), 0.0, i_wd, i_hi, WicScaleOpt)) return;
	}

	//グレースケール
	if (GrayCheckBox->Checked) WIC_grayscale_image(r_bp.get());

	//オフセット
	int x, y;
	if (OptRadioGroup->ItemIndex==3) {
		x = MulDiv(d_wd, EditToInt(OfsXEdit), 100);
		y = MulDiv(d_hi, EditToInt(OfsYEdit), 100);
	}
	else {
		x = (d_wd - i_wd)/2;
		y = (d_hi - i_hi)/2;
	}
	cv->Draw(x, y, r_bp.get());

	//文字入れ
	if (StrCheckBox->Checked && StrFont) {
		TDateTime xt;
		UnicodeString fnam = FileRec? (FileRec->is_virtual? FileRec->tmp_name : FileRec->f_name) : EmptyStr;
		if (FileExists(fnam)) {
			if (!EXIF_GetExifTime(fnam, xt)) xt = get_file_age(fnam);
		}
		else {
			xt = Now();
		}

		//書式文字列の展開
		UnicodeString s = StrFmtEdit->Text;
		UnicodeString lbuf;
		s = ReplaceStr(s, L"$F", fnam);
		s = ReplaceStr(s, L"$B", ExtractFileName(fnam));
		int i = 1;
		while (i<=s.Length()) {
			UnicodeString fmt = s.SubString(i, 512);
			if (fmt.Pos(L')')) fmt = get_tkn(fmt, L')') + L")";
			if (StartsStr(L"$XT(", fmt)) {
				lbuf += FormatDateTime(get_in_paren(fmt), xt);
				i += fmt.Length();
			}
			else {
				lbuf += s[i++];
			}
		}

		//描画
		const int vert_size = ::GetDeviceCaps(printer->Handle, VERTSIZE);
		int f_hi = (vert_size>0)?
			std::max(static_cast<int>(StrFont->Size * 0.3527 * p_hi / vert_size), 1) :
			std::max(StrFont->Size, 1);
		if (!is_prn) f_hi = std::max((int)(1.0 * f_hi * d_hi/p_hi + 0.5), 2);
		int mgn  = std::min(d_wd, d_hi) * EditToInt(StrMgnEdit) / 100.0;
		cv->Font->Assign(StrFont.get());
		cv->Font->Height = -f_hi;
		cv->Brush->Style = bsClear;
		int l_wd = cv->TextWidth(lbuf);
		int x = (StrAlRadioGroup->ItemIndex==0)? mgn :
				(StrAlRadioGroup->ItemIndex==1)? (d_wd - l_wd)/2 : d_wd - l_wd - mgn;
		int y = (StrPosRadioGroup->ItemIndex==0)? mgn : d_hi - mgn - f_hi;
		cv->TextOut(x, y, lbuf);
		FormatStr = lbuf;
	}
	else {
		FormatStr = EmptyStr;
	}

	UnicodeString tmp = minimize_str(FormatStr, Canvas, SizeLabel->Width - SCALED_THIS(4));
	SizeLabel->Hint = FormatStr;
	const HDC printer_dc = printer->Handle;
	SizeLabel->Caption = tmp.cat_sprintf(L"\r\n印刷領域: %u × %umm (%u × %upx)",
		::GetDeviceCaps(printer_dc, HORZSIZE), ::GetDeviceCaps(printer_dc, VERTSIZE),
		::GetDeviceCaps(printer_dc, HORZRES), ::GetDeviceCaps(printer_dc, VERTRES));
}

//---------------------------------------------------------------------------
//プレビューの更新
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::UpdatePreview()
{
	if (!DlgInitialized) return;

	auto *printer = Printer();
	const int printer_index = printer->PrinterIndex;
	PrnNameLabel->Caption = (printer_index>=0 && printer_index<printer->Printers->Count)?
		printer->Printers->Strings[printer_index] : EmptyStr;

	ScaleEdit->Enabled = OptRadioGroup->ItemIndex==2 || OptRadioGroup->ItemIndex==3;
	OfsXEdit->Enabled  = OptRadioGroup->ItemIndex==3;
	OfsYEdit->Enabled  = OptRadioGroup->ItemIndex==3;

	DrawImage();

	StrFontEdit->Color		 = clSilver;
	StrFontEdit->Font->Color = StrFont->Color;
	StrFontEdit->Font->Style = StrFont->Style;
	UnicodeString tmp;
	StrFontEdit->Text = tmp.sprintf(L"%s  %upt", StrFont->Name.c_str(), StrFont->Size);
}
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::ClearPreview()
{
	TCanvas *cv = PrvImage->Picture->Bitmap->Canvas;
	cv->Brush->Color = clWhite;
	cv->FillRect(PrvImage->ClientRect);
	SizeLabel->Hint    = EmptyStr;
	SizeLabel->Caption = EmptyStr;
}

//---------------------------------------------------------------------------
//印刷を実行
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::PrintActionExecute(TObject *Sender)
{
	cursor_HourGlass();
	{
		struct TCursorRestore {
			~TCursorRestore() { cursor_Default(); }
		} cursorRestore;
		auto *printer = Printer();
		bool print_started = false;
		try {
			printer->Copies = EditToInt(PrnCpsEdit, 1);
			printer->BeginDoc();
			print_started = true;
			DrawImage(printer->Canvas);
			printer->EndDoc();
		}
		catch (...) {
			if (print_started && printer->Printing) printer->Abort();
			throw;
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::PrintActionUpdate(TObject *Sender)
{
	const bool has_image = ImgViewThread && (ImgViewThread->ImgIsWmf?
		ImgViewThread->MetaBuff!=nullptr : ImgViewThread->ImgBuff!=nullptr);
	static_cast<TAction*>(Sender)->Enabled = !Printer()->Printing
		&& Printer()->Printers->Count>0 && has_image && !isViewIcon && !isViewAGif;
}

//---------------------------------------------------------------------------
//前の画像
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::PrevBtn_Click(TObject *Sender)
{
	NyanFiForm->PrevFileAction->Execute();
	if (isViewIcon || isViewAGif) ClearPreview();
}
//---------------------------------------------------------------------------
//次の画像
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::NextBtnClick(TObject *Sender)
{
	NyanFiForm->NextFileAction->Execute();
	if (isViewIcon || isViewAGif) ClearPreview();
}
//---------------------------------------------------------------------------
//先頭の画像
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::TopBtnClick(TObject *Sender)
{
	NyanFiForm->TopFileAction->Execute();
	if (isViewIcon || isViewAGif) ClearPreview();
}
//---------------------------------------------------------------------------
//最後の画像
//---------------------------------------------------------------------------
void __fastcall TPrintImgDlg::EndBtnClick(TObject *Sender)
{
	NyanFiForm->EndFileAction->Execute();
	if (isViewIcon || isViewAGif) ClearPreview();
}
//---------------------------------------------------------------------------
