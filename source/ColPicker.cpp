//----------------------------------------------------------------------//
// NyanFi																//
//  カラーピッカー														//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "ColPicker.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TColorPicker *ColorPicker;

//---------------------------------------------------------------------------
__fastcall TColorPicker::TColorPicker(TComponent* Owner)
	: TForm(Owner), Repeating(false), RepCount(0), ViewImage(nullptr)
{
}

//---------------------------------------------------------------------------
void __fastcall TColorPicker::FormCreate(TObject *Sender)
{
	set_ComboBoxText(FmtComboBox,
		L"R,G,B\n"
		L"H,S,V(B)\n"
		L"H,S,L\n"
		L"COLORREF\n"
		L"Delphi形式\n"
		L"VB形式\n"
		L"HTML形式\n"
		L"RGB(x,x,x)\n"
		L"RGB(d,d,d)\n"
		L"定数シンボル\n"
		L"BITMAP(32)\n"
		L"BITMAP(128)\n"
		L"BITMAP(256)\n");

	DefColCaption = L"X___ Y___ (x___ y___)\nR___ G___ B___  #______\nH___ S___ V___ / H___ S___ L___";
}
//---------------------------------------------------------------------------
void __fastcall TColorPicker::FormShow(TObject *Sender)
{
	ApplyDialogFont(this);
	IniFile->LoadPosInfo(this);

	int idx = IniFile->ReadIntGen(L"ColorPickerFmt");
	FmtComboBox->ItemIndex = (idx>=0 && idx<FmtComboBox->Items->Count)? idx : 0;
	Ave9pxCheckBox->Checked  = IniFile->ReadBoolGen(L"ColorPickerAve9px");
	CmpColCheckBox->Checked  = IniFile->ReadBoolGen(L"ColorPickerCmpCol");
	SafeColCheckBox->Checked = IniFile->ReadBoolGen(L"ColorPickerSafeCol");
	RepCntEdit->Text		 = IniFile->ReadStrGen(L"ColorPickerRepCnt", 4);
	idx = IniFile->ReadIntGen(L"ColorPickerRepMode", 0);
	RepComboBox->ItemIndex = (idx>=0 && idx<RepComboBox->Items->Count)? idx : 0;

	Repeating = false;
	RepCount  = 0;
	RepSttLabel->Caption = EmptyStr;
	ColLabel->Caption	 = DefColCaption;
	ColEdit->Clear();
	Col2Panel->Color = col_bgImage;

	ColImage->Picture->Bitmap->SetSize(ColImage->Width, ColImage->Width);
	TCanvas *cv = ColImage->Canvas;
	cv->Brush->Color = col_bgImage;
	cv->FillRect(ColImage->ClientRect);

	if (ViewImage) ViewImage->Cursor = UserModule->crSpuitTool;
}
//---------------------------------------------------------------------------
void __fastcall TColorPicker::FormClose(TObject *Sender, TCloseAction &Action)
{
	IniFile->SavePosInfo(this);

	IniFile->WriteIntGen(L"ColorPickerFmt",			FmtComboBox);
	IniFile->WriteBoolGen(L"ColorPickerAve9px",		Ave9pxCheckBox);
	IniFile->WriteBoolGen(L"ColorPickerCmpCol",		CmpColCheckBox);
	IniFile->WriteBoolGen(L"ColorPickerSafeCol",	SafeColCheckBox);
	IniFile->WriteStrGen(L"ColorPickerRepCnt",		RepCntEdit);
	IniFile->WriteIntGen(L"ColorPickerRepMode",		RepComboBox->ItemIndex);

	if (ViewImage) ViewImage->Cursor = crDefault;
}

//---------------------------------------------------------------------------
void __fastcall TColorPicker::ApplicationEvents1Message(TMsg &Msg, bool &Handled)
{
	if (Active && Msg.message==WM_KEYDOWN) {
		WORD Key = Msg.wParam;
		if (get_Shift().Empty()) {
			Handled = true;
			TPoint p = Mouse->CursorPos;
			switch (Key) {
			case VK_LEFT:	p.x -= 1;	break;
			case VK_RIGHT:	p.x += 1;	break;
			case VK_UP:		p.y -= 1;	break;
			case VK_DOWN:	p.y += 1;	break;
			case VK_RETURN:	CopyColor();	break;
			default:		Handled = false;
			}
			if (p!=Mouse->CursorPos) Mouse->CursorPos = p;
		}
	}
}
//---------------------------------------------------------------------------
void __fastcall TColorPicker::FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift)
{
	if (Key==VK_ESCAPE)
		Close();
	else
		SpecialKeyProc(this, Key, Shift, _T(HELPTOPIC_IV) L"#ColorPicker");
}

//---------------------------------------------------------------------------
//表示の更新
//---------------------------------------------------------------------------
void __fastcall TColorPicker::UpdateStt(int x, int y, float ratio)
{
	if (!(ratio>0.0f)) ratio = 1.0f;

	ColLabel->Color		  = get_PanelColor();
	ColLabel->Font->Color = TStyleManager::ActiveStyle->GetSystemColor(clBtnText);

	if (!ViewImage || isViewAGif) {
		ColLabel->Caption = EmptyStr;
		ColEdit->Clear();
		Col2Panel->Color = col_bgImage;
		return;
	}

	Graphics::TBitmap *bmp = ViewImage->Picture->Bitmap;

	TRect rc = Rect(0, 0, bmp->Width, bmp->Height);
	if (ViewImage->Center)
		rc.Offset((ViewImage->ClientWidth - bmp->Width)/2, (ViewImage->ClientHeight - bmp->Height)/2);
	x -= rc.Left;
	y -= rc.Top;

	int c_size = ColImage->Width/3;
	TCanvas *cv = ColImage->Canvas;
	if (x<0 || x>=bmp->Width || y<0 || y>=bmp->Height) {
		ColLabel->Caption = DefColCaption;
		cv->Brush->Color  = col_bgImage;
		cv->FillRect(Rect(0, 0, c_size*3, c_size*3));
		Col2Panel->Color  = col_bgImage;
		ColEdit->Text	  = EmptyStr;
	}
	else {
		TColor col[9];
		for (int i=0; i<3; i++) {
			int xp	= i*c_size;
			int x_i = x + i - 1;
			for (int j=0; j<3; j++) {
				int yp	= j*c_size;
				int y_j = y + j - 1;
				cv->Brush->Color = (x_i>=0 && x_i<bmp->Width && y_j>=0 && y_j<bmp->Height)?
										bmp->Canvas->Pixels[x_i][y_j] : col_bgImage;
				col[i*3 + j] = cv->Brush->Color;
				TRect rc = Rect(xp, yp, xp + c_size, yp + c_size);
				cv->FillRect(rc);
			}
		}

		//元色値の表示
		TColor c = col[4];
		int cref = ColorToRGB(c);
		int r = GetRValue(cref);
		int g = GetGValue(cref);
		int b = GetBValue(cref);
		int h, s, v, l;
		UnicodeString msg;
		RgbToHsv(c, &h, &s, &v);
		msg.sprintf(L"X%d Y%d (x%d y%d)\nR%d G%d B%d  #%02x%02x%02x\nH%d S%d V%d",
						(int)(x/ratio + 0.5), (int)(y/ratio + 0.5),  x, y,  r, g, b,  r, g, b,  h, s, v);
		RgbToHsl(c, &h, &s, &l);
		msg.cat_sprintf(L" / H%d S%d L%d", h, s, l);
		ColLabel->Caption = msg;
		//対象枠
		bool same_col = true;
		for (int i=1; i<9 && same_col; i++) same_col = (col[i]==col[i - 1]);
		cv->Brush->Color = RatioCol((h>=90 && h<270)? clRed : clAqua, (std::min(std::max(100 - l, 25), 75))/100.0);
		cv->FrameRect(same_col? Rect(0, 0, c_size*3, c_size*3) : Rect(c_size, c_size, c_size*2, c_size*2));

		//中間処理
		int r2 = r, g2 = g, b2 = b;
		//9点平均
		if (Ave9pxCheckBox->Checked) {
			int sum_r = 0, sum_g = 0, sum_b = 0;
			for (int i=0; i<9; i++) {
				int cref = ColorToRGB(col[i]);
				sum_r += GetRValue(cref);
				sum_g += GetGValue(cref);
				sum_b += GetBValue(cref);
			}
			r2 = sum_r/9;
			g2 = sum_g/9;
			b2 = sum_b/9;
		}
		//補色
		if (CmpColCheckBox->Checked) {
			int x = std::max(r2, std::max(g2, b2)) + std::min(r2, std::min(g2, b2));
			r2 = x - r2;
			g2 = x - g2;
			b2 = x - b2;
		}
		//セーフカラー近似
		if (SafeColCheckBox->Checked) {
			r2 = (int)(r2/51.0 + 0.5) * 51;
			g2 = (int)(g2/51.0 + 0.5) * 51;
			b2 = (int)(b2/51.0 + 0.5) * 51;
		}

		//取得色
		TColor c2 = TColor(RGB(r2, g2, b2));
		int cref2 = ColorToRGB(c2);
		int h2, s2, v2;  RgbToHsv(c2, &h2, &s2, &v2);
		int h3, s3, l2;  RgbToHsl(c2, &h3, &s3, &l2);
		Col2Panel->Color = c2;

		//コピー文字列
		UnicodeString colstr;
		switch (FmtComboBox->ItemIndex) {
		case 0: colstr.sprintf(L"%d,%d,%d",			r2, g2, b2);	break;
		case 1: colstr.sprintf(L"%d,%d,%d",			h2, s2, v2);	break;
		case 2: colstr.sprintf(L"%d,%d,%d",			h3, s3, l2);	break;
		case 3: colstr.sprintf(L"0x%08x",			cref2);			break;
		case 4: colstr.sprintf(L"$00%02X%02X%02X",	b2, g2, r2);	break;
		case 5: colstr.sprintf(L"&H00%02X%02X%02X&",	b2, g2, r2);	break;
		case 6: colstr.sprintf(L"#%02x%02x%02x",		r2, g2, b2);	break;
		case 7: colstr.sprintf(L"RGB(0x%02x,0x%02x,0x%02x)", r2, g2, b2);	break;
		case 8: colstr.sprintf(L"RGB(%d,%d,%d)",		r2, g2, b2);	break;
		case 9:
			colstr = ColorToString(c2);
			if (StartsStr(L'0', colstr)) colstr = RGBToWebColorName(cref2);
			if (StartsStr(L'#', colstr)) colstr.sprintf(L"0x%08x", cref2);
			break;
		default:	//10..12
			if (StartsStr(L"BITMAP(", FmtComboBox->Text)) {
				colstr.sprintf(L"R%d G%d B%d", r2, g2, b2);
			}
		}

		ColEdit->Text = colstr;
	}
}

//---------------------------------------------------------------------------
//結果のコピー
//---------------------------------------------------------------------------
void __fastcall TColorPicker::CopyColor()
{
	if (ColEdit->Text.IsEmpty()) return;

	UnicodeString fmt = FmtComboBox->Text;
	//ビットマップ
	if (remove_top_s(fmt, L"BITMAP(")) {
		int size = get_tkn(fmt, L')').ToIntDef(32);
		if (size<=0 || size>4096) return;
		auto bmp = std::make_unique<Graphics::TBitmap>();
		bmp->SetSize(size, size);
		TCanvas *cv = bmp->Canvas;
		cv->Brush->Color = Col2Panel->Color;
		cv->FillRect(Rect(0, 0, size, size));
		copy_to_Clipboard(bmp.get());
	}
	//文字列
	else {
		//連続取得
		if (Repeating) {
			if (RepCount>0) {
				int rep_mode = RepComboBox->ItemIndex;
				if (!RepCopyBuff.IsEmpty() && rep_mode!=3) {
					UnicodeString sep_str;
					switch (rep_mode) {
					case 0:  sep_str = L",";		break;
					case 1:  sep_str = L"\t";	break;
					case 2:  sep_str = L" ";		break;
					case 3:  sep_str = L"\n";	break;
					default: sep_str = EmptyStr;
					}
					RepCopyBuff += sep_str;
				}

				RepCopyBuff += ColEdit->Text;
				if (rep_mode==3) RepCopyBuff += L"\n";
				RepCount--;
			}
			if (RepCount>0) return;			//継続
			copy_to_Clipboard(RepCopyBuff);
		}
		//1回取得
		else {
			copy_to_Clipboard(ColEdit->Text);
		}
	}

	Close();
}

//---------------------------------------------------------------------------
//連続取得開始
//---------------------------------------------------------------------------
void __fastcall TColorPicker::StartRepActionExecute(TObject *Sender)
{
	int count = EditToInt(RepCntEdit);
	if (count<=0) return;

	RepCount	= count;
	RepCopyBuff = EmptyStr;
	Repeating	= true;
}
//---------------------------------------------------------------------------
void __fastcall TColorPicker::StartRepActionUpdate(TObject *Sender)
{
	bool is_bmp = StartsStr(L"BITMAP(", FmtComboBox->Text);
	((TAction *)Sender)->Enabled = !is_bmp && !Repeating && EditToInt(RepCntEdit)>0;

	RepSttLabel->Font->Color = is_bmp? col_Error : get_TextColor();
	UnicodeString stt_str;
	if		(is_bmp)	stt_str = L"ビットマップのコピーでは利用できません。";
	else if (Repeating)	stt_str.sprintf(L"連続取得中...　あと %u 回", RepCount);
	else 				stt_str = L"[開始]で連続取得が始まります。";
	RepSttLabel->Caption = stt_str;
}
//---------------------------------------------------------------------------
