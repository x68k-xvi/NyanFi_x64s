//----------------------------------------------------------------------//
// NyanFi																//
//  文字情報															//
//----------------------------------------------------------------------//
#include "UserFunc.h"
#include "UserMdl.h"
#include "Global.h"
#include "ChInfFrm.h"

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TCharInfoForm *CharInfoForm;

namespace
{
const wchar_t *GetUnicodeControlCharName(const unsigned int codePoint)
{
	struct ControlCharName {
		unsigned int CodePoint;
		const wchar_t *Name;
	};
	static const ControlCharName names[] = {
		{0x200e, L"LRM"},  {0x200f, L"RLM"},  {0x200d, L"ZWJ"},  {0x200c, L"ZWNJ"},
		{0x202a, L"LRE"},  {0x202b, L"RLE"},  {0x202d, L"LRO"},  {0x202e, L"RLO"},
		{0x202c, L"PDF"},  {0x206e, L"NADS"}, {0x206f, L"NODS"}, {0x206b, L"ASS"},
		{0x206a, L"ISS"},  {0x206d, L"AAFS"}, {0x206c, L"IAFS"}
	};
	for (int i=0; i<static_cast<int>(sizeof(names)/sizeof(names[0])); i++) {
		if (codePoint==names[i].CodePoint) return names[i].Name;
	}
	return nullptr;
}
}

//---------------------------------------------------------------------------
__fastcall TCharInfoForm::TCharInfoForm(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::FormShow(TObject *Sender)
{
	IniFile->LoadPosInfo(this);

	setup_Panel(FontNamePanel, Font);
	FontNamePanel->Visible = IniFile->ReadBoolGen(L"CharInfoShowFontName", true);
	Splitter1->MinSize = FontNamePanel->Height * 2;

	SetToolWinBorder(this);
	SamplePanel->Height  = std::max(IniFile->ReadScaledIntGen(L"CharInfoCharHeight", 180, this), Splitter1->MinSize);

	TListBox *lp = InfoListBox;
	lp->Color = get_InfBgCol();
	set_ListBoxItemHi(lp, FileInfFont);

	SetInfoHeight();
	ClientWidth  = get_CharWidth_Font(lp->Font, 41);	//***
	SamplePanel->Constraints->MaxHeight = ClientWidth;

	Splitter1->Color = get_SplitterCol();

	SetCharFont();
}
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::FormHide(TObject *Sender)
{
	IniFile->SavePosInfo(this);

	IniFile->WriteScaledIntGen(L"CharInfoCharHeight", SamplePanel->Height, this);
	IniFile->WriteBoolGen(L"CharInfoShowFontName",	 FontNamePanel->Visible);
}

//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::Splitter1Moved(TObject *Sender)
{
	SetCharFont();
	SetInfoHeight();
}
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::SetInfoHeight()
{
	ClientHeight = SamplePanel->Height + InfoListBox->ItemHeight * (CHARINF_ITEMCOUNT + (!RefInfo.IsEmpty()? 1 : 0));
}

//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::SetCharFont()
{
	CharPanel->Font->Assign(CharInfFont);
	CharPanel->Font->Height = MulDiv(CharPanel->ClientHeight, 4, 5);
	CharPanel->Font->Color	= col_fgChInf;
	CharPanel->Color		= col_bgChInf;

	FontNamePanel->Font->Color = col_fgChInf;
	FontNamePanel->Color	   = col_bgChInf;
	FontNamePanel->Caption	   = CharInfFont->Name;
}

//---------------------------------------------------------------------------
//表示を更新
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::UpdateChar(
	UnicodeString c,		//対象文字(サロゲートペア対応)
	UnicodeString inf)		//付加情報	(default = EmptyStr)
{
	UniCharName = NumRefHex = NumRefDec = RefInfo = EmptyStr;

	auto i_lst = std::make_unique<TStringList>();
	if (!inf.IsEmpty()) {
		RefInfo = inf;
		i_lst->AddObject(RefInfo, (TObject*)(NativeInt)LBFLG_STD_FINF);
	}

	if (!c.IsEmpty()) {
		CharPanel->Caption = SameStr(c, L"&")? L"&&" : c.c_str();
		const bool is_surrogate_pair =
			c.Length()==2 && c.IsLeadSurrogate(1) && c.IsTrailSurrogate(2);

		//欠損、改行のチェック
		bool nc, is_cr;
		if (c.Length()==1) {
			nc    = !SameStr(c, UnicodeString(AnsiString(c)));
			is_cr = (c[1]==L'\n');
		}
		else {
			nc	  = true;
			is_cr = false;
		}

		//ShiftJIS
		UnicodeString cd_str, kt_str, tp_str;
		cd_str = L" Shift_JIS: ";
		if (!nc && !is_cr) {
			std::unique_ptr<TEncoding> enc_sjis(TEncoding::GetEncoding(932));
			DynamicArray<System::Byte> buf_sj = enc_sjis->GetBytes(c);
			for (int i=0; i<buf_sj.Length; i++) cd_str.cat_sprintf(L"%02X", buf_sj[i]);
		}
		i_lst->Add(cd_str);

		//JIS
		cd_str = L"       JIS: ";
		kt_str = L"      区点: ";
		tp_str = L"      種類: ";

		if (!nc && !is_cr) {
			std::unique_ptr<TEncoding> enc_jis(TEncoding::GetEncoding(50220));
			DynamicArray<System::Byte> byt_jis = enc_jis->GetBytes(c);
			//全角
			if (byt_jis.Length==8) {
				cd_str.cat_sprintf(L"%02X%02X", byt_jis[3], byt_jis[4]);
				int k = byt_jis[3] - 32;	//区
				int t = byt_jis[4] - 32;	//点
				kt_str.cat_sprintf(L"%02u-%02u ", k, t);
				if		(k>=16 && k<=47) tp_str += L"第一水準漢字";
				else if (k>=48 && k<=84) tp_str += L"第二水準漢字";
				else tp_str += get_word_i_idx(
						L"|記号|記号|英数字|ひらがな|カタカナ|ギリシア文字|キリル文字|罫線素片", k);
			}
			else if (byt_jis.Length==9 && byt_jis[3]=='D') {
				cd_str.cat_sprintf(L"%02X%02X (X0212)", byt_jis[4], byt_jis[5]);
				tp_str += L"補助漢字";
			}
			//半角
			else if (byt_jis.Length==1) {
				unsigned char c1 = byt_jis[0];
				cd_str.cat_sprintf(L"%02X", c1);
				if (c1<=0x1f) {
					tp_str += L"制御文字";
					if		(c1=='\t') tp_str += L"  TAB";
					else if (c1=='\a') tp_str += L"  BEL";
					else if (c1=='\f') tp_str += L"  FF";
				}
				else if (c1==0x20) {
					tp_str += L"半角空白";
				}
				else if (c1>=0x21 && c1<=0x7e) {
					tp_str.cat_sprintf(L"%s", isalnum(c1)? L"半角英数字" : L"半角記号");
				}
			}
		}
		//改行
		else if (is_cr) {
			tp_str += L"改行";
		}
		//Unicode 制御文字
		else {
			const wchar_t *name = GetUnicodeControlCharName(static_cast<unsigned int>(c[1]));
			if (name) tp_str.cat_sprintf(L"制御文字 %s", name);
		}

		if (is_surrogate_pair) tp_str += L"サロゲートペア";

		i_lst->Add(cd_str);
		i_lst->Add(kt_str);
		i_lst->Add(tp_str);

		//EUC-JP
		cd_str = L"    EUC-JP: ";
		if (!nc && !is_cr) {
			std::unique_ptr<TEncoding> enc_euc(TEncoding::GetEncoding(20932));
			DynamicArray<System::Byte> buf_euc = enc_euc->GetBytes(c);
			for (int i=0; i<buf_euc.Length; i++) cd_str.cat_sprintf(L"%02X", buf_euc[i]);
		}
		i_lst->Add(cd_str);

		//Unicode
		cd_str = L"   Unicode: ";
		int uc = 0;
		if (!is_cr) {
			if (is_surrogate_pair) {
				//サロゲートペア
				uc = SurrogateToUnicodePoint(c);
				cd_str.cat_sprintf(L"U+%05X (%04X %04X)", uc, c[1], c[2]);
				UniCharName.sprintf(L"\\U%08X", uc);
			}
			else {
				uc = (unsigned int)c[1];
				cd_str.cat_sprintf(L"U+%04X", uc);
				UniCharName.sprintf(L"\\u%04X", uc);
			}
			NumRefHex.sprintf(L"&#x%X;", uc);
			NumRefDec.sprintf(L"&#%u;", uc);
		}
		i_lst->Add(cd_str);

		//UTF-8
		cd_str = L"     UTF-8: ";
		if (!is_cr) {
			std::unique_ptr<TEncoding> enc_u8(TEncoding::GetEncoding(CP_UTF8));
			DynamicArray<System::Byte> buf_u8 = enc_u8->GetBytes(c);
			for (int i=0; i<buf_u8.Length; i++) cd_str.cat_sprintf(L"%02X ", buf_u8[i]);
		}
		i_lst->Add(cd_str);

		//ブロック名
		cd_str = L"  ブロック: ";
		if (!is_cr) cd_str += get_UnicodeBlockName(uc);
		i_lst->Add(cd_str);
	}
	else {
		CharPanel->Caption = EmptyStr;
	}

	SetInfoHeight();
	assign_InfListBox(InfoListBox, i_lst.get());

	if (Application->MainForm && Application->MainForm->CanFocus())
		Application->MainForm->SetFocus();
}

//---------------------------------------------------------------------------
//情報の描画
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::InfoListBoxDrawItem(TWinControl *Control, int Index,
	TRect &Rect, TOwnerDrawState State)
{
	TListBox *lp = (TListBox*)Control;
	if (Index<0 || Index>=lp->Items->Count) return;
	draw_InfListBox(lp, Rect, Index, State);
	if (Index==0 && ((NativeInt)lp->Items->Objects[Index] & LBFLG_STD_FINF)) draw_separateLine(lp->Canvas, Rect, 2);
}

//---------------------------------------------------------------------------
//右クリックメニュー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::PopupMenu1Popup(TObject *Sender)
{
	CopyUniChNameItem->Enabled = !UniCharName.IsEmpty();
	NumRefDecItem->Enabled	   = !NumRefDec.IsEmpty();
	NumRefHexItem->Enabled	   = !NumRefHex.IsEmpty();
	FontNameItem->Checked	   = FontNamePanel->Visible;
}

//---------------------------------------------------------------------------
//情報をコピー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::CopyItemClick(TObject *Sender)
{
	auto i_lst = std::make_unique<TStringList>();
	i_lst->Add(SameStr(CharPanel->Caption, L"&&")? L"&" : CharPanel->Caption);
	i_lst->AddStrings(InfoListBox->Items);
	copy_to_Clipboard(i_lst->Text);
}
//---------------------------------------------------------------------------
//ユニバーサル文字名をコピー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::CopyUniChNameItemClick(TObject *Sender)
{
	copy_to_Clipboard(UniCharName);
}
//---------------------------------------------------------------------------
//数値文字参照(10進数)をコピー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::NumRefDecItemClick(TObject *Sender)
{
	copy_to_Clipboard(NumRefDec);
}
//---------------------------------------------------------------------------
//数値文字参照(16進数)をコピー
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::NumRefHexItemClick(TObject *Sender)
{
	copy_to_Clipboard(NumRefHex);
}

//---------------------------------------------------------------------------
//フォントの変更
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::ChgFontItemClick(TObject *Sender)
{
	UserModule->FontDlg->Options.Clear();
	UserModule->FontDlg->Options << fdTrueTypeOnly << fdAnsiOnly;
	if (UserModule->FontDlgToFont(CharInfFont)) SetCharFont();
}
//---------------------------------------------------------------------------
//サンプルの配色を設定
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::SetColItemClick(TObject *Sender)
{
	int tag = ((TComponent*)Sender)->Tag;
	UserModule->ColorDlg->Color = (tag==0)? col_bgChInf : col_fgChInf;
	if (UserModule->ColorDlg->Execute()) {
		TColor col = UserModule->ColorDlg->Color;
		((tag==0)? col_bgChInf : col_fgChInf) = col;
		ColorList->Values[(tag==0)? L"bgChInf" : L"fgChInf"] = IntToStr((int)col);
		SetCharFont();
	}
}
//---------------------------------------------------------------------------
//フォント名を表示
//---------------------------------------------------------------------------
void __fastcall TCharInfoForm::FontNameItemClick(TObject *Sender)
{
	FontNamePanel->Visible = !FontNamePanel->Visible;
	SetCharFont();
}
//---------------------------------------------------------------------------
